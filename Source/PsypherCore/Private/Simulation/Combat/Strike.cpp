#include "Simulation/Objects/RefinedObject.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/EncounterScore.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/ObjectGroups.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Simulation/StageCamera.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		constexpr float Epsilon = 1.1920929e-07f;

		namespace Parameter
		{
			/** The critical strike's odds: the luck that gives the full rate, and the rate (in thousandths). */
			constexpr std::size_t FullLuck = 0xDA, CriticalRate = 0x19E4;
			/** A guard's share of the attack's power as guard damage: an enemy's guard, the player's; a fixed one. */
			constexpr std::size_t GuardShare = 0xEB, PlayerGuardShare = 0xEC, FixedGuardDamage = 0xF1;
			/** A guarded strike on the player repels the striker when its interval and power reach these: then the
			 * striker's stop timer and its shake. */
			constexpr std::size_t RepelInterval = 0xE5, RepelPower = 0xE6, RepelStop = 0xE7, RepelShake = 0xE8;
		}
	}

	bool FRefinedObject::CanBeStruck(const FRefinedObject* Attacker, const FAttackRecord* Record) const
	{
		constexpr uint32 OutOfPlay = 1u << 16, ThroughOutOfPlay = 1u << 19;
		if ((ObjectFlags[0] & OutOfPlay) != 0 && (ObjectFlags[0] & ThroughOutOfPlay) == 0)
		{
			return false;
		}
		if (Attacker == nullptr || Attacker == this || Attacker->bTaskEnded || !Attacker->MayStrike(*this))
		{
			return false;
		}
		// A shot does not strike the body it was loosed by, unless its kind lets it.
		if (const FRefinedShot* Shot = Attacker->AsShot(); Shot != nullptr && Shot->Owner() == this
			&& !Shot->StrikesItsOwner())
		{
			return false;
		}
		if (Record == nullptr)
		{
			Record = FindAttack(Attacker->Attack());
			if (Record == nullptr)
			{
				return false;
			}
		}
		const uint32 Flags = Record->Flags();
		// A strike only a body on the ground takes.
		if ((Flags & 8u) != 0 && !Grounded())
		{
			return false;
		}
		// One only a body still standing takes, when it is down and not getting up.
		if ((Flags & 0x4000u) != 0 && HitPoints == 0)
		{
			return false;
		}
		if ((Flags & 0x40u) != 0 && Action() == ObjectAction::Down && (ObjectFlags[0] & ObjectFlags::Object::Lying) == 0)
		{
			return false;
		}
		// A raised shield turns away a strike not made to pass or break it; a body behind its raised shield strikes no
		// shot; a strike made for shields meets only a class that carries one.
		constexpr uint32 PassesShield = 0x82000u, ForShields = 0x100000u;
		if ((Flags & (PassesShield | ForShields)) == 0 && CarriesShield() && ShieldRaised())
		{
			return false;
		}
		if (Attacker->CarriesShield() && Attacker->ShieldRaised() && AsShot() != nullptr)
		{
			return false;
		}
		if ((Flags & ForShields) != 0 && !CarriesShield() && !ShieldRaised())
		{
			return false;
		}
		// A player lying on the ground takes only a strike made to reach her there (its flag 2), unless she lies stunned
		// or frozen.
		if ((ObjectFlags[0] & ObjectFlags::Object::Lying) != 0 && IsPlayer() && (Flags & 2u) == 0
			&& !HasEffect(EffectKind::Stun) && !HasEffect(EffectKind::Freeze))
		{
			return false;
		}
		// Whom it may strike: the other side (an item only by the player's side), its own side, the body its striker
		// holds, its striker's owner (the body it strikes for), no one, or anyone.
		switch (Record->Targets())
		{
		case 0:
			if (!ObjectGroups::Hostile(Attacker->SideStriking(), SideStruck(), false))
			{
				return false;
			}
			break;
		case 1:
			if (!ObjectGroups::Friendly(Attacker->SideStriking(), SideStruck()))
			{
				return false;
			}
			break;
		case 3:
			if (Attacker->HeldObject != this)
			{
				return false;
			}
			break;
		case 4:
			if (&Attacker->StrikesFor() != this)
			{
				return false;
			}
			break;
		case -1:
			return false;
		default:
			break;
		}
		// The same attack strikes the same body again only once its interval has passed; then the class has its say.
		return !Attacker->Struck.contains({this, Attacker->Attack()}) && TakesStrikeFrom(*Attacker);
	}

	int32 FRefinedObject::StaggerShare(const FHitRecord& Hit) const
	{
		int32 Amount = Hit.Record->Stagger();
		// Gwendolyn's shelter takes off its second value's share.
		constexpr int32 Gwendolyn = 0;
		if (IsPlayer() && Variant == Gwendolyn && HasEffect(EffectKind::Shelter))
		{
			const float Share = FindEffect(EffectKind::Shelter)->Values[1] * 0.01f;
			Amount = std::max(0, static_cast<int32>(static_cast<float>(Amount) - static_cast<float>(Amount) * Share));
		}
		const FRefinedObject* Striker = Hit.Attacker;
		if (Striker == nullptr)
		{
			return Amount;
		}
		// A shot's owner may add to it; then the striker's own blessings do.
		if (const FRefinedObject* Owner = &Striker->StrikesFor(); Owner != Striker)
		{
			Amount = Owner->ShotStagger(Amount, *Hit.Record);
		}
		if (const FAttachedEffect* Effect = Striker->HasEffect(EffectKind::ShotStagger)
			? Striker->FindEffect(EffectKind::ShotStagger) : nullptr)
		{
			Amount += static_cast<int32>(static_cast<float>(static_cast<int32>(Effect->Values[0]))
				* static_cast<float>(Amount) * 0.01f);
		}
		if (const FAttachedEffect* Effect = Striker->HasEffect(EffectKind::VelvetGuardStrike)
			? Striker->FindEffect(EffectKind::VelvetGuardStrike) : nullptr)
		{
			Amount += static_cast<int32>(Effect->Values[0] * 0.01f * static_cast<float>(Amount));
		}
		if (const FAttachedEffect* Effect = Striker->HasEffect(EffectKind::ShotHeaviness)
			? Striker->FindEffect(EffectKind::ShotHeaviness) : nullptr)
		{
			Amount += static_cast<int32>(static_cast<float>(Amount) * Effect->Values[0] * 0.01f);
		}
		return Striker->BodyStagger(Amount);
	}

	bool FRefinedObject::RollCritical(const FRefinedObject& Attacker, const FHitRecord& Hit)
	{
		const uint32 Flags = Hit.Record->Flags();
		if ((Flags & 0x10000u) != 0)
		{
			return true;
		}
		if ((Flags & 0x8000u) != 0 || Attacker.Group != 1 || Attacker.InFrogForm())
		{
			return false;
		}
		const float FullLuck = Parameters.Float(Parameter::FullLuck);
		// A player's shot rolls on its own luck, as it left her, unless the fix gives it her full luck.
		const FRefinedObject& Owner = Attacker.StrikesFor();
		const bool bOwnersLuck = Settings().ShotLuck == EShotLuck::Full && Owner.IsPlayer();
		const float AttackerLuck = bOwnersLuck ? Owner.CurrentLuck() : Attacker.CurrentLuck();
		if (std::fabs(AttackerLuck) < Epsilon)
		{
			return false;
		}
		const int32 Odds = static_cast<int32>(Parameters.Float(Parameter::CriticalRate) * (AttackerLuck / FullLuck)
			* 1000.0f);
		return Odds != 0 && static_cast<int32>(Random.Next() % 100000u) < Odds;
	}

	std::array<float, 2> FRefinedObject::PointIn(const FStrikeBox& Box)
	{
		const uint32 X = Random.Next(), Y = Random.Next();
		return {(static_cast<float>(X & 31u) * (Box.X1 - Box.X0)) / 31.0f + Box.X0,
			(static_cast<float>(Y & 31u) * (Box.Y1 - Box.Y0)) / 31.0f + Box.Y0};
	}

	void FRefinedObject::RaiseDamageNumber(const FHitRecord& Hit)
	{
		// The number rises from a point of the hit's box (the body's centre when the box is empty); a shot shows none.
		if (!ShowsNumbers())
		{
			return;
		}
		ShowNumber(Hit.Damage, Hit.Box.Empty() ? DamageCentre() : PointIn(Hit.Box));
	}

	void FRefinedObject::ShowNumber(int32 Damage, std::array<float, 2> Place)
	{
		FDamageNumber Number{Group == 1 ? FDamageNumber::EKind::ToPlayer : FDamageNumber::EKind::ToFoe, Damage, Place};
		if (Damage < 0)
		{
			constexpr float Lower = 50.0f;
			constexpr int32 HealSound = 100615;
			Number = {FDamageNumber::EKind::Healed, -Damage, {Place[0], Place[1] + Lower}};
			PlaySound(HealSound);
		}
		if (Objects != nullptr)
		{
			constexpr float Fast = 5.0f;
			const FRefinedObject* Player = Objects->Player();
			Number.bOnScreen = Player != nullptr && std::fabs(Player->Body.Platform.Drift[0]) > Fast;
			Objects->Screens.Numbers.Raise(Number);
		}
	}

	void FRefinedObject::TakeFinalBlow()
	{
		constexpr int32 FinalBlow = 0xA5;
		FHitRecord Hit;
		Hit.Attack = FinalBlow;
		Hit.Record = FindAttack(FinalBlow);
		Hit.Damage = HitPoints;
		TakeHit(Hit);
	}

	void FRefinedObject::TakeBlowOf(FRefinedObject& Striker, int32 Attack)
	{
		FHitRecord Hit;
		Hit.Attack = Attack;
		Hit.Record = FindAttack(Attack);
		Hit.Attacker = &Striker;
		TakeHit(Hit);
	}

	void FRefinedObject::Repelled()
	{
		constexpr int32 RepelKind = 1, RepelKnockback = 2, RepelFlash = 0xB9;
		// The way it is thrown back: away from where it faced, or the down's launch.
		std::array<float, 2> Sent{-FacingX, 0.0f};
		switch (const int32 Reaction = RepelledReaction())
		{
		case -1:
			return;
		case ObjectAction::Death:
			TakeFinalBlow();
			break;
		case ObjectAction::Down:
			if (!RefusesDown() && !KnockDown(-FacingX, RepelKind, nullptr, &Sent))
			{
				return;
			}
			break;
		case ObjectAction::Flinch:
			if (!RefusesStagger())
			{
				if (!Flinch(-FacingX, RepelKnockback))
				{
					return;
				}
			}
			break;
		default:
			Request(static_cast<uint16>(Reaction));
			break;
		}
		// A flash at its front, facing back.
		if (FStageEffect* Flash = RaiseCommonEffect(RepelFlash, true))
		{
			const std::array<float, 2> Centre = DamageCentre();
			Flash->Place = {ScaledWidth() * FacingX + Centre[0], Centre[1]};
			Flash->Direction[0] = -FacingX;
			Flash->Turn = Simulation::VectorAngle(Sent, -FacingX, DrawTurn);
		}
	}

	void FRefinedObject::Heal(int32 Amount, bool bShown, bool bEvenAtNone)
	{
		if (HitPoints == 0 && !bEvenAtNone)
		{
			return;
		}
		// A boss gauge standing in for the body takes the heal instead.
		if (FBossGauge* Gauge = Objects != nullptr ? Objects->Gauges().StandingFor(*this) : nullptr)
		{
			Objects->Gauges().Damage(*Gauge, -Amount);
		}
		else
		{
			HitPoints = std::clamp(HitPoints + Amount, 0, MostHitPoints());
		}
		if (!bShown)
		{
			return;
		}
		Flash(20, FlashColour::Healed);
		const FStrikeBox Box = LocalBoxes.Kinds[StrikeKind::Body].At(Body.Motion.Position[0], Body.Motion.Position[1]);
		if (ShowsNumbers())
		{
			ShowNumber(-Amount, Box.Empty() ? DamageCentre() : PointIn(Box));
		}
	}

	void FRefinedObject::RaiseHitEffect(const FHitRecord& Hit, int32 Spark, bool bBig)
	{
		// The spark faces as its striker does; a strike of the stage's own, either way by a draw.
		float Facing = 0.0f;
		if (Hit.Attacker == nullptr)
		{
			Facing = Random.Next() % 100u < 50u ? -1.0f : 1.0f;
		}
		else
		{
			Facing = Hit.Attacker->FacingX;
		}
		const std::array<float, 2> Point = PointIn(Hit.Box);
		if (Spark == -1 || Spark == 2)
		{
			return;
		}
		// A powered-up striker's are all of one kind.
		if (Hit.Attacker != nullptr && Hit.Attacker->StrikeJoltsCamera())
		{
			Spark = 3;
		}
		constexpr float Pi = 3.14159274f;
		const float Spin = Combat::RandomBetween(Random, -Pi, Pi);
		// The spark's look: one of two by a draw; a critical's, a big hit's by the struck body's kind (a type-8 body's
		// always the same).
		constexpr int32 Looks[] = {0, 1};
		constexpr int32 Even[] = {0x3FFF, 0x3FFF};
		const int32 Pick = Combat::WeightedPick(Random, Looks, Even, 0x7FFE);
		const bool bCritical = (Hit.Flags & HitFlag::Critical) != 0;
		int32 Animation = -1;
		if (!bBig)
		{
			switch (Spark)
			{
			case 0: Animation = bCritical ? 0x1AA : 0x1A8 + Pick; break;
			case 1: Animation = bCritical ? 0x1A7 : 0x1A5 + Pick; break;
			case 3: Animation = 0x1B1 + (Objects != nullptr ? Objects->TakeSparkAlternate() : 0); break;
			case 4: Animation = 0x1AD; break;
			default: break;
			}
		}
		else if (Spark == 4)
		{
			Animation = 0x1AD;
		}
		else
		{
			constexpr int32 BigLooks[] = {0x1B0, 0x1AF, 0x1AE, 0x1AE, 0x1AE, 0x1AE, 0x1AE};
			const FCharacterCombat* Row = FindCharacterCombat(ObjectType, Variant);
			const uint32 BodyKind = static_cast<uint32>((Row != nullptr ? Row->Int(0x38) : 3) - 1);
			Animation = BodyKind < 7u ? BigLooks[BodyKind] : 0x1AE;
		}
		if (ObjectType == 8)
		{
			Animation = 0x1AA;
		}
		if (Animation < 0)
		{
			return;
		}
		// The look takes a turn of its own, which the spin then replaces.
		Combat::RandomBetween(Random, 0.0f, Pi);
		if (Objects == nullptr)
		{
			return;
		}
		// The sparks go to the stage's second effect manager, which a hit stop never holds.
		FStageEffect& Effect = Objects->HitEffects().MakeCommon(StageEffectKind::Hit, Animation,
			bBig ? DamageCentre() : Point);
		Effect.Layer = 6;
		if (Hit.Attacker != nullptr)
		{
			Effect.Scale = Hit.Attacker->BodyScale();
		}
		Effect.Direction = {Facing, 0.0f};
		Effect.Turn = Spin;
		if ((Hit.Flags & HitFlag::Overkill) != 0)
		{
			Effect.Scale = {2.0f, 2.0f};
		}
	}

	namespace
	{
		/** The kinds of body a flash tints instead of covering, by type: those of the last books' great foes; the one that
		 * is on and off tints one kind more. */
		bool Tinted(int32 Type, bool bOnAndOff)
		{
			switch (Type)
			{
			case 24: case 26: case 27: case 35: case 36: case 38: case 39: case 53: return true;
			case 54: return bOnAndOff;
			default: return false;
			}
		}
	}

	void FRefinedObject::BeginFlash(bool bBlinking, int32 Frames, const FFlashColour& Colour, bool bKindsWay)
	{
		FBodyFlashes::FFlash& Begun = bBlinking ? BodyFlashes.Blinking : BodyFlashes.Fading;
		if (bKindsWay)
		{
			Begun.bTints = Tinted(ObjectType, bBlinking);
		}
		Begun.Begin(Frames, Colour);
		FlashBegun(bBlinking);
	}

	void FRefinedObject::Flash(int32 Frames, const FFlashColour& Colour, bool bKindsWay)
	{
		BeginFlash(false, Frames, Colour, bKindsWay);
	}

	void FRefinedObject::PassFlash(FRefinedObject& To, bool bBlinking, bool bKindsWay) const
	{
		const FBodyFlashes::FFlash& Own = bBlinking ? BodyFlashes.Blinking : BodyFlashes.Fading;
		const FBodyFlashes::FFlash& Theirs = bBlinking ? To.BodyFlashes.Blinking : To.BodyFlashes.Fading;
		if ((ObjectFlags[1] & Object1::Unshaded) == 0 && (Theirs.Frames != Own.Frames || Theirs.Colour != Own.Colour))
		{
			To.BeginFlash(bBlinking, Own.Frames, Own.Colour, bKindsWay);
		}
	}

	void FRefinedObject::FlashStruck(const FHitRecord& Hit)
	{
		// Red, as Mercedes strikes paler and on and off by twos (a body that is tinted fades all the same); green for a
		// heal. Either ends the other.
		constexpr int32 Frames = 20;
		FFlashColour Colour = FlashColour::Healed;
		bool bOnAndOff = false;
		if (0 <= Hit.Damage)
		{
			const FRefinedObject* Striker = Hit.Attacker != nullptr ? &Hit.Attacker->StrikesFor() : nullptr;
			const bool bMercedes = Striker != nullptr && Striker->IsPlayer() && Striker->Variant == PlayerCharacter::Mercedes;
			Colour = bMercedes ? FlashColour::StruckByMercedes : FlashColour::Struck;
			bOnAndOff = bMercedes && !Tinted(ObjectType, false);
		}
		HitFlashColour(Colour);
		Flash(bOnAndOff ? 0 : Frames, Colour, true);
		BeginFlash(true, bOnAndOff ? Frames : 0, Colour, true);
	}

	void FRefinedObject::RaiseGuardFlash(const FHitRecord& Hit)
	{
		// The guard's flash at a point of the hit's box, facing as the guard does; the crushed guard's look apart.
		const std::array<float, 2> Point = PointIn(Hit.Box);
		if (Objects == nullptr)
		{
			return;
		}
		constexpr int32 GuardLook = 0x1AB;
		FStageEffect& Flash = Objects->Effects().MakeCommon(StageEffectKind::Hit,
			GuardLook + ((Hit.Flags & HitFlag::GuardCrushed) != 0 ? 1 : 0), Point);
		Flash.Layer = 6;
		Flash.Direction = {FacingX, 0.0f};
	}

	void FRefinedObject::QueueCameraSkill(const FHitRecord& Hit)
	{
		if (Objects != nullptr)
		{
			const float Facing = Hit.Attacker != nullptr ? Hit.Attacker->FacingX : FacingX;
			Objects->Camera().Sequence.Shake.QueueSkill(Hit.Record->Shake(), Facing, Parameters);
		}
	}

	void FRefinedObject::TakeHit(FHitRecord& Hit)
	{
		constexpr uint32 OutOfPlay = 1u << 16;
		if (Action() == ObjectAction::Death || (ObjectFlags[0] & OutOfPlay) != 0)
		{
			return;
		}
		// A body struck as it lies (a player only while stunned or frozen) is not flinched by it.
		if ((!IsPlayer() || HasEffect(EffectKind::Stun) || HasEffect(EffectKind::Freeze))
			&& (ObjectFlags[0] & Object::Lying) != 0)
		{
			ObjectFlags[1] |= Object1::RefusesStagger;
		}
		const FAttackRecord* Record = FindAttack(Hit.Attack);
		if (Record == nullptr)
		{
			return;
		}
		FRefinedObject* Attacker = Hit.Attacker;
		if (Attacker != nullptr && Attacker->HitPoints == 0 && Record->Kind() == 1)
		{
			return;
		}
		Hit.Record = Record;
		const uint32 Flags = Record->Flags();
		// The critical is the striker's own: its side, and its luck (a shot's, its owner's as it was loosed).
		if (Attacker != nullptr && RollCritical(*Attacker, Hit))
		{
			Hit.Flags |= HitFlag::Critical;
		}
		// A big strike crushes the guard that takes it: its attack's flag 4, or the striker's own (a charged thrust); never
		// against Gwendolyn while an effect of kind 33 holds.
		constexpr int32 HoldsAgainstBig = 33;
		bool bBigStrike = (Flags & 4u) != 0 || (Attacker != nullptr && Attacker->StrikesBig());
		if (IsPlayer() && Variant == 0 && HasEffect(HoldsAgainstBig))
		{
			bBigStrike = false;
		}
		if ((Flags & 0x6000000u) != 0)
		{
			Hit.bQuiet = true;
		}
		Hit.Target = this;
		const auto Carry = [&](uint32 RecordFlag, uint32 HitBit)
		{
			Hit.Flags = (Flags & RecordFlag) != 0 ? Hit.Flags | HitBit : Hit.Flags & ~HitBit;
		};
		Carry(0x10u, HitFlag::Seven);
		Carry(0x1000u, HitFlag::Eight);
		Carry(0x20000u, HitFlag::Nine);
		Carry(0x2000u, HitFlag::BreaksShield);
		bool bGuarding = (ObjectFlags[0] & Object::Guarding) != 0 || (Hit.Flags & HitFlag::Guarding) != 0;

		// The guard: a guardable strike meets a body in its guarding pose, facing the striker.
		if ((Flags & 0x200u) == 0)
		{
			const int32 GuardPose = MapAnimation(Grounded() ? 10033 : 10044);
			constexpr uint32 GuardStance = 1u << 27;
			// Stunned, frozen solid or bound, no body guards.
			const bool bHeldByStatus = HasEffect(EffectKind::Stun) || 1 < FreezeLevel() || HasEffect(EffectKind::Bound);
			if (GuardPose < 0 || (Flags & 0x10000u) != 0 || (ObjectFlags[0] & GuardStance) == 0 || bHeldByStatus
				|| !CanGuard())
			{
				Hit.Flags &= ~HitFlag::Guarding;
			}
			else
			{
				Hit.Flags |= HitFlag::Guarding;
			}
			if (bGuarding)
			{
				Hit.Flags = FacesStriker(Hit) ? Hit.Flags | HitFlag::Guarded : Hit.Flags & ~HitFlag::Guarded;
			}
		}
		// A seizing strike (its record's kind 1) takes a body its row lets be held (some only while down), that has a
		// held pose and no holder, by a striker holding none; it is not guarded.
		{
			const FCharacterCombat* Row = FindCharacterCombat(ObjectType, Variant);
			const int32 Holdable = Row != nullptr ? Row->Int(0x6C) : 0;
			constexpr uint32 Unholdable = 1u << 0;
			const bool bSeizes = Attacker != nullptr && Record->Kind() == 1 && AsShot() == nullptr && Holdable != 0
				&& (Holdable != 1 || Action() == ObjectAction::Down) && (ObjectFlags[1] & Unholdable) == 0
				&& 0 <= MapAnimation(10050) && HolderObject == nullptr && Attacker->HeldObject == nullptr;
			Hit.Flags = bSeizes ? Hit.Flags | HitFlag::Seized : Hit.Flags & ~HitFlag::Seized;
			if (bSeizes)
			{
				Hit.Flags &= ~HitFlag::Guarded;
			}
		}
		if (std::fabs(Hit.GuardDamage) < Epsilon)
		{
			Hit.GuardDamage = static_cast<float>(GuardDamage(Hit));
		}
		// A guarded strike spends its guard damage from the gauge, and an empty gauge or a big strike crushes the guard; a
		// guard gives way to a strike it did not face once it was guarding, unless the strike leaves guards whole.
		bool bCrushed = bGuarding && (Flags & 0x200u) == 0;
		if ((Hit.Flags & HitFlag::Guarded) != 0)
		{
			SetGuardGauge(GuardGauge + -Hit.GuardDamage);
			bCrushed = GuardGauge == 0.0f || bBigStrike;
		}
		if (bCrushed)
		{
			Hit.Flags |= HitFlag::GuardCrushed;
			Hit.Flags &= ~HitFlag::Guarded;
		}
		// A strike not guarded that meets the body in its dash's moment of evasion is turned away whole, unless an effect
		// of kind 22 on either side (or one of kind 24 on it) holds the evasion off a strike that hurts.
		constexpr int32 EvasionHeld = 22, EvasionHeldOnTarget = 24;
		const bool bHurts = 0 <= Hit.Damage;
		if ((!bHurts || !HasEffect(EvasionHeld)) && (Attacker == nullptr || !Attacker->HasEffect(EvasionHeld))
			&& (!bHurts || !HasEffect(EvasionHeldOnTarget)))
		{
			if ((Hit.Flags & HitFlag::Guarded) == 0 && (ObjectFlags[0] & Object::DashGrace) != 0)
			{
				AfterDodge(Hit);
				return;
			}
		}
		if (Attacker != nullptr && !Attacker->MayHurt(Hit))
		{
			return;
		}
		// A store of sparks about it takes a strike that would hurt or seize it, unless the attack goes through shields:
		// one of its sparks answers the striker, and the strike does nothing more (a player so shielded is out of play a
		// while).
		constexpr uint32 ThroughShields = 0x08000000u;
		if ((Flags & ThroughShields) == 0 && HasEffect(EffectKind::SparkStore)
			&& ((Hit.Flags & HitFlag::Seized) != 0 || (0 <= Hit.Damage && (Hit.Flags & HitFlag::Guarded) == 0)))
		{
			if (FAttachedEffect* Store = FindEffect(EffectKind::SparkStore))
			{
				Store->Shield(Hit);
			}
			Shielded();
			return;
		}

		if ((Hit.Flags & HitFlag::Guarded) == 0)
		{
			// The stagger gauges fill by the attack's share, to their thresholds (a body lying after a down only while
			// stunned, or by a strike made to reach it there).
			if (HasEffect(EffectKind::Stun) || (Flags & 2u) != 0 || (ObjectFlags[0] & Object::Lying) == 0)
			{
				if (!RefusesStagger())
				{
					const float Value = static_cast<float>(StaggerShare(Hit)) + Stagger;
					Stagger = Value < 0.0f ? 0.0f : std::min(StaggerThreshold * StaggerRate, Value);
				}
				if (!RefusesDown())
				{
					const float Value = static_cast<float>(Record->SecondStagger()) + DownGauge;
					DownGauge = Value < 0.0f ? 0.0f : std::min(DownThreshold * DownRate, Value);
				}
			}
			// The attack's own jolt of the camera, the way its striker faces.
			QueueCameraSkill(Hit);
		}
		else if ((Hit.Flags & HitFlag::Seized) != 0)
		{
			Stagger = DownGauge = 0.0f;
		}

		const bool bGuardedOrCrushed = (Hit.Flags & (HitFlag::Guarded | HitFlag::GuardCrushed)) != 0;
		const bool bDamaged = (Hit.Flags & HitFlag::Guarded) == 0 && !(IsPlayer()
			&& (Hit.Flags & HitFlag::GuardCrushed) != 0);
		if (bDamaged)
		{
			// The attack's power, or the power given its striker in its place (an item's shot, a circle's spark).
			Hit.Power = Attacker != nullptr && 0.0f <= Attacker->GivenPower ? Attacker->GivenPower : Record->Power();
			if (Hit.Damage == 0)
			{
				Hit.Damage = Damage(Hit);
			}
			ApplyHit(Hit);
		}
		const int32 Reaction = ChooseReaction(Hit);
		// The struck body stops for the attack's frames (ten more when its guard gave way); types 12 and 13 never do.
		int32 Stop = Record->HitStop() + ((Hit.Flags & HitFlag::GuardCrushed) != 0 ? 10 : 0);
		if ((ObjectType & ~1) == 12)
		{
			Stop = 0;
		}
		if (Attacker != nullptr)
		{
			Stop = Attacker->StopFrames(Hit, Stop);
		}
		if ((Hit.Flags & HitFlag::Seized) != 0 || Stop < 1 || Hit.Damage < 0
			|| SetStopTimer(Attacker, Hit.Attack, Stop) || 0 < Record->Blow())
		{
			StartReaction(Reaction);
		}
		const bool bFlashes = (Record->Flags() & 0x400u) == 0;
		if (!bGuardedOrCrushed)
		{
			if (bFlashes)
			{
				FlashStruck(Hit);
			}
			// It shakes for the attack's blow, twenty to thirty frames (types 12 and 13 never do).
			if ((Record->Flags() & 0x800u) == 0 && 0 <= Hit.Damage)
			{
				ShakeFrames = (ObjectType & ~1) == 12 ? 0 : std::clamp(Record->Blow(), 20, 30);
				ShakeLength = ShakeFrames;
				// The commonest spark shakes the camera a little up and down.
				if (Record->Spark() == 0 && Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 0);
				}
			}
			// A kill shown as one (else a body of type 12 or 13; of type 12 always) jolts the camera across a moment,
			// and raises the big spark; any other strike gives the attack's own jolt.
			bool bJolt = (ObjectType & ~1) == 12, bBig = false;
			if ((Hit.Flags & HitFlag::Killed) != 0)
			{
				bJolt = bBig = !bQuietEnd;
			}
			int32 Spark = Record->Spark();
			const FRefinedObject* Striker = Attacker != nullptr ? &Attacker->StrikesFor() : nullptr;
			if (Striker != nullptr && Striker->IsPlayer() && Striker->Variant == PlayerCharacter::Mercedes)
			{
				// Mercedes's strikes that knock a body down or kill it shake the view across and raise the big spark
				// in place of their second; some stop the play a moment besides.
				constexpr int32 SecondSpark = 2, BigSpark = 4;
				if (Spark == SecondSpark && (Reaction == ObjectAction::Down || Reaction == ObjectAction::Death))
				{
					if (Objects != nullptr)
					{
						Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Horizontal,
							{8.0f, 8.0f, 16.0f, 0.95f, 16});
						constexpr uint32 StopsPlay = 0x400000u;
						if ((Record->Flags() & StopsPlay) != 0)
						{
							Objects->RequestHitStop(8);
						}
					}
					Spark = BigSpark;
					bBig = true;
				}
			}
			else
			{
				// A striker that jolts the camera with every strike (a player's power-up) does so in place of the
				// attack's own jolt.
				bJolt = bJolt || ObjectType == 12 || (Attacker != nullptr && Attacker->StrikeJoltsCamera());
			}
			if (bJolt)
			{
				if (Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Horizontal, {8.0f, 8.0f, 16.0f, 0.8f, 4});
				}
			}
			else
			{
				QueueCameraSkill(Hit);
			}
			RaiseHitEffect(Hit, Spark, bBig);
			constexpr uint32 Silent = 1u << 12;
			if ((ObjectFlags[1] & Silent) == 0)
			{
				PlayStruckSound(Hit);
			}
		}
		else
		{
			// A striker the guard turns back is repelled.
			if (Attacker != nullptr)
			{
				Attacker->Body.Motion.ContactFlags |= 1u << 21;
				if ((Attacker->ObjectFlags[0] & Object::Repellable) != 0)
				{
					Attacker->Repelled();
				}
			}
			RaiseGuardFlash(Hit);
			if (bFlashes)
			{
				Flash((Hit.Flags & HitFlag::GuardCrushed) != 0 ? 10 : 20, FlashColour::Guarded);
			}
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 0);
			}
		}
		// A body that reacts to a strike so marked, unless it weighs nothing, follows its striker across (the record's
		// flag 0x80) or up and down (0x100) while the strike holds it.
		if ((Hit.Flags & HitFlag::Reacted) != 0 && WeightClass() != 0)
		{
			if ((Record->Flags() & 0x80u) != 0)
			{
				Body.Motion.ContactFlags |= 1u << 30;
			}
			if ((Record->Flags() & 0x100u) != 0)
			{
				Body.Motion.ContactFlags |= Contact::OwnGravity;
			}
		}
		constexpr uint32 StruckContact = 1u << 25;
		Body.Motion.ContactFlags |= StruckContact;
		LastStriker = Attacker;
		LastStrikerAttack = Attacker != nullptr ? Attacker->Attack() : -1;
		LastStrikeFrames = 20;
		if ((Hit.Flags & HitFlag::GuardCrushed) != 0)
		{
			// A crushed guard is down at once, this frame's and the last's.
			ObjectFlags[0] &= ~Object::Guarding;
			ObjectHistory[0] &= ~Object::Guarding;
			// In the ordinary game a player whose guard gave way is stunned outright, for 65 frames.
			if (IsPlayer() && CombatSettings().GameMode == 0)
			{
				constexpr float CrushedGuardStun = 65.0f;
				FHitRecord Unstruck;
				AddStatus(StatusNumber::Stun, 100.0f, CrushedGuardStun, CrushedGuardStun, Unstruck);
			}
			GuardCrushed();
			if (FEncounterScore* Score = Attacker != nullptr && Attacker->IsPlayer() && Objects != nullptr
				? Objects->Score() : nullptr)
			{
				Score->Count(EScoreTally::GuardsCrushed);
			}
		}
		Hit.Reaction = Reaction;
		AfterHit(Hit);
		if (Attacker != nullptr)
		{
			Attacker->RegisterStrike(Hit);
		}
	}

	void FRefinedObject::PlayStruckSound(const FHitRecord& Hit)
	{
		// Each group's sounds are a run drawn from; three groups sound of the player alone, by her character.
		const auto OneOf = [this](int32 First, int32 End) { return Combat::RandomInt(Random, First, End); };
		const int32 Sounds = Hit.Record->Voice();
		const int32 Striker = Hit.Attacker != nullptr && Hit.Attacker->IsPlayer() ? Hit.Attacker->Variant : -1;
		int32 Number = 100504;
		if (28 < Sounds)
		{
			return;
		}
		switch (Sounds)
		{
		case 3: case 4: case 5: Number = OneOf(100500, 100504); break;
		case 6: case 7: case 8: Number = OneOf(100516, 100518); break;
		case 9: case 10: case 11:
			switch (Striker)
			{
			case 0: Number = OneOf(110101, 110104); break;
			case 1: Number = OneOf(120101, 120104); break;
			case 3: Number = OneOf(140101, 140104); break;
			default: return;
			}
			break;
		case 12: case 13: case 14: Number = OneOf(150101, 150104); break;
		case 15: case 16: case 17:
			if (Striker != 2)
			{
				return;
			}
			Number = 130262;
			break;
		case 18: case 19: case 20: Number = OneOf(140314, 140317); break;
		case 21: case 22: case 23: Number = 100509; break;
		default: break;
		}
		PlaySound(Number);
	}

	void FRefinedObject::StartReaction(int32 Reaction)
	{
		// Flinch, down, death, guard and the guard's knockback start their poses at once.
		constexpr std::pair<int32, int32> Poses[] = {{11, 10001}, {12, 10021}, {15, 10030}, {17, 10031}, {18, 10032}};
		for (const auto& [Asked, Pose] : Poses)
		{
			if (Asked == Reaction)
			{
				if (const int32 Index = MapAnimation(Pose); Index >= 0)
				{
					SetAnimation(Index);
				}
				return;
			}
		}
	}

	bool FRefinedObject::FacesStriker(const FHitRecord& Hit) const
	{
		const FRefinedObject* Attacker = Hit.Attacker;
		if (Attacker == nullptr)
		{
			return false;
		}
		constexpr uint32 AlwaysGuards = 1u << 26;
		if ((ObjectFlags[0] & AlwaysGuards) != 0 || (Hit.Record->Flags() & 0x10000000u) != 0)
		{
			return true;
		}
		if ((Hit.Record->Flags() & 0x20u) == 0)
		{
			// Facing the striker's side; or a still striker within 75 of the body's left edge.
			const FStrikeBox Placed = LocalBoxes.Kinds[StrikeKind::Body];
			const float Edge = Placed.Empty() ? 100000.0f : Placed.X0 + Body.Motion.Position[0];
			const float Side = SideOf(Body.Motion.Position[0], Attacker->Body.Motion.Position[0]);
			if ((0.0f < FacingX && 0.0f < Side) || (FacingX < 0.0f && Side < 0.0f))
			{
				return true;
			}
			return std::fabs(Attacker->VelocityX) <= 1.0f && Edge - 75.0f < Attacker->Body.Motion.Position[0]
				&& Attacker->Body.Motion.Position[0] < Edge + 75.0f;
		}
		// The record's facing rule: by the striker's facing against the body's.
		const float Facings = Attacker->FacingX * FacingX;
		return (Hit.Flags & HitFlag::Eight) == 0 ? Facings <= 0.0f : 0.0f < Facings;
	}

	int32 FRefinedObject::GuardDamage(const FHitRecord& Hit) const
	{
		if (Hit.Attacker == nullptr)
		{
			return 0;
		}
		const uint32 Flags = Hit.Record->Flags();
		float Value = (Flags & 4u) == 0
			? Parameters.Float(IsPlayer() ? Parameter::PlayerGuardShare : Parameter::GuardShare) * Hit.Record->Power()
			: Parameters.Float(Parameter::FixedGuardDamage);
		// A player's endurance spares her guard a share of it.
		if (IsPlayer())
		{
			Value = Value * (1.0f - GuardDamageCut());
		}
		return static_cast<int32>(Value);
	}

	void FRefinedObject::RegisterStrike(FHitRecord& Hit)
	{
		const FAttackRecord* Record = Hit.Record;
		if (Record == nullptr)
		{
			return;
		}
		FRefinedObject* Target = Hit.Target;
		// Hit stop: the attack's frames, held to 2 against a target this attack has already struck; none against a body
		// that spares it (Oswald's mark).
		constexpr uint32 SparesHitStop = 1u << 7;
		if ((Target->ObjectFlags[1] & SparesHitStop) == 0)
		{
			int32 Stop = Record->Blow();
			if ((Body.Motion.ContactFlags & Contact::Struck) != 0 && LastStrikeAttack == Record->Number() && 2 < Stop)
			{
				Stop = 2;
			}
			if (Objects != nullptr)
			{
				Objects->RequestHitStop(Stop);
			}
		}
		// A guarded strike on the player repels a striker whose attack is long and heavy enough (never a shot).
		if ((Hit.Flags & HitFlag::Guarded) != 0 && (Hit.Flags & HitFlag::GuardCrushed) == 0 && Target->IsPlayer()
			&& AsShot() == nullptr)
		{
			if (static_cast<int32>(Parameters.Float(Parameter::RepelInterval)) <= Record->Interval()
				&& Parameters.Float(Parameter::RepelPower) <= Record->Power())
			{
				StopTimer = static_cast<int32>(Parameters.Float(Parameter::RepelStop));
				ShakeFrames = static_cast<int32>(Parameters.Float(Parameter::RepelShake)) + StopTimer;
				ShakeLength = ShakeFrames;
			}
		}
		// A moving shot, guarded by a body that turns shots, is turned back.
		if ((Hit.Flags & HitFlag::Guarded) != 0 && AsShot() != nullptr
			&& (Target->ObjectFlags[0] & Object::TurnsShots) != 0
			&& Epsilon <= std::hypot(VelocityX, Body.Ground.VerticalVelocity))
		{
			static_cast<FRefinedShot&>(*this).TurnBackOffGuard(*Target);
		}
		HoldStruck(*Target);
		Body.Motion.ContactFlags |= Contact::Struck;
		if ((Hit.Flags & HitFlag::GuardCrushed) != 0)
		{
			Body.Motion.ContactFlags |= Contact::StruckMarked;
		}
		LastStrikeAttack = Record->Number();
		StruckTarget = Target;
		LastStrikeFrames = 0;
		if (Hit.Reaction == ObjectAction::Down)
		{
			Body.Motion.ContactFlags |= Contact::StruckDown;
		}
		AfterStrike(Hit);
	}

	void FRefinedObject::HoldStruck(const FRefinedObject& Target)
	{
		// Held for its attack's interval (an attack without one holds nothing).
		if (AttackId == -1)
		{
			return;
		}
		if (const FAttackRecord* Own = FindAttack(AttackId); Own != nullptr && 0 < Own->Interval())
		{
			Struck[{&Target, AttackId}] = Own->Interval();
		}
	}
}
