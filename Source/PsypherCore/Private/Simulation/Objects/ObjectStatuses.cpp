#include "Simulation/Objects/RefinedObject.h"
#include "Simulation/EncounterScore.h"
#include "Simulation/PlayerInventory.h"

#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>
#include <iterator>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** A seized body refuses these: freeze, stun, curse and binding. */
		constexpr uint32 RefusedWhileSeized = (1u << StatusNumber::Freeze) | (1u << StatusNumber::Stun)
			| (1u << StatusNumber::Curse) | (1u << StatusNumber::Bound);
		/** The requests a stun lets through (the entrance, a flinch, a down, getting up, death and three more). */
		constexpr uint32 PassedByStun = 0x380D803u;
		/** The requests a freeze, a binding or a curse lets through: the entrance's first two and death. */
		constexpr uint32 PassedByEncasing = 0x8003u;
	}

	FAttachedEffect* FRefinedObject::FindEffect(int32 Kind) const
	{
		if (!HasEffect(Kind))
		{
			return nullptr;
		}
		const auto Found = std::find_if(Attached.begin(), Attached.end(),
			[Kind](const FAttachedEffect* Effect) { return Effect->Kind() == Kind; });
		return Found != Attached.end() ? *Found : nullptr;
	}

	int32 FRefinedObject::FreezeLevel() const
	{
		const FAttachedEffect* Freeze = FindEffect(EffectKind::Freeze);
		return Freeze != nullptr ? Freeze->Level() : 0;
	}

	FAttachedEffect& FRefinedObject::MakeEffect(int32 Kind, int32 Time, const std::array<float, 3>& Values)
	{
		FAttachedEffect* Effect = FindEffect(Kind);
		if (Effect == nullptr)
		{
			if (std::find(std::begin(EffectKind::Circles), std::end(EffectKind::Circles), Kind)
				!= std::end(EffectKind::Circles))
			{
				SupersedeCircles();
			}
			Effects.push_back(FAttachedEffect::Make(*this, Kind));
			Effect = Effects.back().get();
			Attached.push_back(Effect);
			AttachedKinds[Kind >> 5] |= 1u << (Kind & 31);
		}
		Effect->Values = Values;
		Effect->SetTime(static_cast<float>(Time));
		Effect->Grade = 0;
		Effect->Begin();
		Effect->TimeMade = Effect->Time();
		EffectMade(*Effect);
		return *Effect;
	}

	void FRefinedObject::SupersedeCircles()
	{
		for (const int32 Kind : EffectKind::Circles)
		{
			if (FAttachedEffect* Older = FindEffect(Kind))
			{
				Older->Supersede();
				LetGoOf(*Older);
			}
		}
	}

	void FRefinedObject::LetGoOf(const FAttachedEffect& Effect)
	{
		// Every place it holds is let go; its kind's bit with it, even while another of the kind is attached.
		if (std::erase(Attached, &Effect) != 0)
		{
			AttachedKinds[Effect.Kind() >> 5] &= ~(1u << (Effect.Kind() & 31));
		}
	}

	void FRefinedObject::HoldEffectsForMenu(bool bHold)
	{
		bOwnTasksHeldForMenu = bHold;
		for (const std::unique_ptr<FAttachedEffect>& Effect : Effects)
		{
			Effect->bHeldForMenu = bHold;
		}
	}

	void FRefinedObject::RunEffects()
	{
		if (!bOwnTasksHeldForMenu)
		{
			RunOwnTasks();
		}
		for (std::size_t Index = 0; Index < Effects.size(); ++Index)
		{
			if (!bTasksHeld && !Effects[Index]->bHeldForMenu)
			{
				Effects[Index]->Logic();
			}
		}
	}

	void FRefinedObject::FreeEndedEffects()
	{
		for (const std::unique_ptr<FAttachedEffect>& Effect : Effects)
		{
			if (Effect->Ended())
			{
				Effect->Freed();
			}
		}
		std::erase_if(Effects, [](const std::unique_ptr<FAttachedEffect>& Effect) { return Effect->Ended(); });
	}

	FStageEffect* FRefinedObject::RaiseStunEffect()
	{
		constexpr int32 Stars = 0x1C6;
		return RaiseCommonEffect(Stars);
	}

	bool FRefinedObject::InEventAction() const
	{
		const uint16 Number = Action();
		return IsPlayer() && (static_cast<uint16>(Number - 90) < 5 || static_cast<uint16>(Number - 126) < 9);
	}

	bool FRefinedObject::HoldsEffects() const
	{
		return InEventAction() || (IsPlayer() && (InFinishingArt() || HeldBy() != nullptr
			|| (ObjectFlags[2] & Object2::Away) != 0));
	}

	void FRefinedObject::EndStatuses()
	{
		for (int32 Status = 0; Status < StatusNumber::Count; ++Status)
		{
			if (FAttachedEffect* Effect = FindEffect(StatusNumber::EffectOf(Status)))
			{
				Effect->End();
			}
		}
	}

	void FRefinedObject::Restore()
	{
		HitPoints = MostHitPoints();
		EndStatuses();
	}

	void FRefinedObject::BecomeVariant(int32 NewVariant, bool bKeepHitPoints)
	{
		const int32 KeptHitPoints = HitPoints, KeptMost = CurrentStatus.MaxHitPoints;
		if (KeptHitPoints <= 0)
		{
			return;
		}
		Variant = NewVariant;
		ComputeStatus(ObjectType, Variant, StatusLevel, StatusRules(), Settings().Difficulty, CurrentStatus, HitPoints);
		AdjustStatus(CurrentStatus);
		Luck = CurrentStatus.Luck;
		Restore();
		if (bKeepHitPoints)
		{
			CurrentStatus.MaxHitPoints = KeptMost;
			HitPoints = std::clamp(KeptHitPoints, 0, MostHitPoints());
		}
	}

	void FRefinedObject::Vanish()
	{
		if (HitPoints != 0 && Action() != ObjectAction::Vanishing)
		{
			HitPoints = 0;
			Request(ObjectAction::Vanishing);
		}
	}

	void FRefinedObject::VanishAction()
	{
		constexpr uint32 OutOfPlay = 1u << 16;
		constexpr uint32 Frames = 29;
		ObjectFlags[0] |= Object::NoPush | OutOfPlay | Object::TwentyFour;
		FadeSprite(-8);
		if (Frames < Sequence.Ages()[1])
		{
			EndTask();
		}
	}

	bool FRefinedObject::FadeFromMap()
	{
		ObjectFlags[2] |= Object2::FadesOffRadar;
		return MapAlpha == 0;
	}

	void FRefinedObject::TakeStatusHurt(int32 Amount, int32 Attack)
	{
		// The hurt reaches a body out of play or evading: both are let go for it, and kept again after.
		constexpr uint32 OutOfPlay = 1u << 16, Evading = Object::DashGrace;
		const uint32 Kept = ObjectFlags[0] & (OutOfPlay | Evading);
		ObjectFlags[0] &= ~Kept;
		FHitRecord Hit;
		Hit.Attack = Attack;
		Hit.Record = FindAttack(Attack);
		Hit.Damage = Amount;
		TakeHit(Hit);
		ObjectFlags[0] |= Kept;
	}

	FAttachedEffect* FRefinedObject::AddStatus(int32 Status, float Amount, float Time, float Extend, FHitRecord& Hit)
	{
		constexpr uint32 RefusesStatuses = 1u << 13, Seized = 1u << 14;
		if ((ObjectFlags[0] & RefusesStatuses) != 0)
		{
			return nullptr;
		}
		if ((ObjectFlags[0] & Seized) != 0 && static_cast<uint32>(Status) < 32u
			&& (RefusedWhileSeized & (1u << Status)) != 0)
		{
			return nullptr;
		}
		// A body held takes no curse, nor does the player as she uses a skill.
		constexpr uint16 UsingSkill = 125;
		if (Status == StatusNumber::Curse && (HolderObject != nullptr || (IsPlayer() && Action() == UsingSkill)))
		{
			return nullptr;
		}
		// A status the player's abilities give her own strikes (its number -1) takes nothing without them.
		if (Status < 0 && Hit.Attacker != nullptr)
		{
			Status = Hit.Attacker->SkillStatus(Amount, Time, Extend);
		}
		if (Status < 0 || StatusNumber::Count <= Status || Action() == ObjectAction::Cursed
			|| (IsPlayer() && Objects != nullptr && Objects->HoldsUpReward()))
		{
			return nullptr;
		}
		const int32 Kind = StatusNumber::EffectOf(Status);
		const bool bFreeze = Status == StatusNumber::Freeze, bBurn = Status == StatusNumber::Burn;
		bool bTakes = true;
		// Burn and freeze melt each other: the time of one already running is spent first, and the other takes hold
		// only when that runs out.
		if (bFreeze || bBurn)
		{
			if (FAttachedEffect* Opposite = FindEffect(bFreeze ? EffectKind::Burn : EffectKind::Freeze))
			{
				const float Before = Opposite->Time();
				Opposite->AddTime(-Time);
				bTakes = Before < Time;
			}
			// Gwendolyn's ward refuses both (the opposite's time is still spent).
			constexpr int32 Gwendolyn = 0;
			if (IsPlayer() && Variant == Gwendolyn && HasEffect(EffectKind::Ward))
			{
				bTakes = false;
			}
		}
		// A player's antidote refuses poison.
		if (IsPlayer() && Status == StatusNumber::Poison && HasEffect(EffectKind::Antidote))
		{
			bTakes = false;
		}
		// On a stage flown through she is neither stunned nor made small.
		if (IsPlayer() && Objects != nullptr && Objects->Flown()
			&& (Status == StatusNumber::Stun || Status == StatusNumber::Small))
		{
			bTakes = false;
		}
		if ((Hit.Flags & HitFlag::Guarded) != 0)
		{
			bTakes = false;
		}
		// The wards refuse their own status; some abilities hold every status off.
		if ((HasEffect(EffectKind::IceWard) && bFreeze) || (HasEffect(EffectKind::FireWard) && bBurn)
			|| HoldsOffStatuses())
		{
			bTakes = false;
		}
		if (!bTakes)
		{
			// A state a player refuses counts for the battle's score, unless she guarded the blow.
			if (FEncounterScore* Score = IsPlayer() && Objects != nullptr && (Hit.Flags & HitFlag::Guarded) == 0
				? Objects->Score() : nullptr)
			{
				Score->Count(EScoreTally::StatesRefused);
			}
			return nullptr;
		}
		// Accessories that ward off statuses cut what it fills and adds (all of it at most); the striker's abilities
		// strengthen it, the body's own weaken it.
		if (HasWornBonus(EquipmentBonus::StatusWard))
		{
			const float Cut = std::min(100.0f, WornBonus(EquipmentBonus::StatusWard));
			Extend = Extend - Extend * Cut * 0.01f;
			Amount = Amount - Amount * Cut * 0.01f;
		}
		if (Hit.Attacker != nullptr)
		{
			if (const FRefinedObject* Striker = &Hit.Attacker->StrikesFor(); Striker->IsPlayer())
			{
				Striker->StrengthenStatus(Status, Hit, Amount, Time, Extend);
			}
		}
		WeakenStatus(Amount, Extend);
		if (FAttachedEffect* Running = FindEffect(Kind))
		{
			// One already running runs longer; a freeze that crosses its first level ends what the body was doing.
			const int32 Before = Running->Level();
			Running->AddTime(Extend);
			const int32 After = Running->Level();
			if (After < 1 || !bFreeze || Before == After || (Before != 1 && After != 1))
			{
				return nullptr;
			}
			if (Action() == ObjectAction::Flinch || Action() == ObjectAction::Down)
			{
				return nullptr;
			}
			EndAction(0);
			return nullptr;
		}
		FStatusGauge& Gauge = Gauges[Status];
		const float Filled = Amount + Gauge.Value;
		Gauge.Value = 0.0f <= Filled ? std::min(Gauge.Cap * Gauge.Rate, Filled) : 0.0f;
		if (Gauge.Threshold < 0.0f || Gauge.Value < Gauge.Threshold * Gauge.Rate)
		{
			return nullptr;
		}
		Hit.Kind = Kind;
		FAttachedEffect& Effect = MakeEffect(Kind, static_cast<int32>(Time));
		TakeUpStatus(Status);
		Gauge.Value = 0.0f;
		Effect.LimitTime(Time);
		return &Effect;
	}

	void FRefinedObject::TakeUpStatus(int32 Status)
	{
		int32 Next = -1;
		switch (Status)
		{
		case StatusNumber::Freeze:
			Next = 1 < FreezeLevel() ? ObjectAction::Frozen : -1;
			break;
		case StatusNumber::Stun:
			Next = ObjectAction::Stunned;
			break;
		case StatusNumber::Bound:
			Next = ObjectAction::Frozen;
			break;
		case StatusNumber::Curse:
			Next = ObjectAction::Cursed;
			break;
		default:
			break;
		}
		const uint16 Current = Action();
		if (Current == ObjectAction::Death || Current == ObjectAction::Cursed)
		{
			return;
		}
		// A curse is taken up even encased or down.
		if (Status != StatusNumber::Curse
			&& (Current == ObjectAction::Frozen || (Current == ObjectAction::Down && Next == ObjectAction::Stunned)))
		{
			return;
		}
		if (Next == -1)
		{
			return;
		}
		if (Next == ObjectAction::Cursed)
		{
			CurseTakenUp();
			return;
		}
		// A class without a reeling pose is knocked down instead.
		if (Next == ObjectAction::Stunned && MapAnimation(10059) == -1)
		{
			KnockDown(-FacingX, 6, nullptr);
			return;
		}
		Request(static_cast<uint16>(Next));
	}

	bool FRefinedObject::SnareExempt() const
	{
		constexpr uint32 Exempt = (1u << (ObjectAction::Flinch - 11)) | (1u << (ObjectAction::Down - 11))
			| (1u << (ObjectAction::Death - 11)) | (1u << (ObjectAction::Frozen - 11));
		const uint16 Number = Action();
		// The player's action 125 too.
		if (IsPlayer() && Number == 125)
		{
			return true;
		}
		return static_cast<uint16>(Number - 11) < 18 && ((Exempt >> (Number - 11)) & 1u) != 0;
	}

	uint16 FRefinedObject::StatusAction(uint16 Next)
	{
		if (HasEffect(EffectKind::Stun) && ((ObjectFlags[0] & Object::Floating) != 0 || Grounded())
			&& (25 < Next || ((PassedByStun >> Next) & 1u) == 0))
		{
			Next = MapAnimation(10059) == -1 ? ObjectAction::Down : ObjectAction::Stunned;
		}
		if (1 < FreezeLevel() && (15 < Next || ((PassedByEncasing >> Next) & 1u) == 0))
		{
			Next = ObjectAction::Frozen;
		}
		if (HasEffect(EffectKind::Bound) && 1 < Next && Next != ObjectAction::Death)
		{
			if (Next == ObjectAction::Flinch)
			{
				ObjectFlags[1] |= Object1::KeepsFacing;
			}
			else
			{
				Next = ObjectAction::Frozen;
			}
		}
		return Next;
	}
}
