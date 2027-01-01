#include "Simulation/Objects/RefinedObject.h"

#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		constexpr float Epsilon = 1.1920929e-07f;

		/** The knockback kinds' pushes (a struck body's), and a guarding body's. */
		constexpr std::array<std::array<float, 2>, 12> KnockbackKinds = {{{0, 0}, {3, 0}, {8, 0}, {13, 0}, {15, 0},
			{-10, 0}, {-25, 0}, {-35, 0}, {30, 0}, {3, -15}, {3, -10}, {55, -4}}};
		constexpr std::array<float, 12> GuardKinds = {0.0f, 3.3f, 8.5f, 13.5f, 15.8f, -10.0f, -26.0f, -36.0f, 31.0f,
			3.3f, 3.3f, 0.0f};

		/** How much of a knockback each size class keeps (class 0 is never knocked back). */
		constexpr float SizeShares[] = {0.0f, 0.6f, 0.55f, 0.5f, 0.45f, 0.4f, 0.35f, 0.3f};

		namespace Parameter
		{
			/** The down's timers: the long one, the short one (which a body struck again while it runs is knocked down
			 * again in), and what the long one must have left before the short one is cut in proportion. */
			constexpr std::size_t DownRecovery = 0xD6, DownTime = 0xD7, DownTimeLeft = 0xD8;
		}
	}

	void FRefinedObject::ApplyHit(FHitRecord& Hit)
	{
		const int32 Before = HitPoints;
		// A boss gauge standing in for the body takes the damage instead (the hit marked when a bar of it broke).
		if (FBossGauge* Gauge = Objects != nullptr ? Objects->Gauges().StandingFor(*this) : nullptr)
		{
			if (Objects->Gauges().Damage(*Gauge, Hit.Damage))
			{
				Hit.Flags |= HitFlag::GaugeBroken;
			}
		}
		else
		{
			const int32 Left = 0 < Hit.Damage ? TakeDamageFirst(Hit.Damage) : Hit.Damage;
			HitPoints = std::max(0, std::min(MostHitPoints(), HitPoints - Left));
		}
		// An attack that never kills (a status's hurt), or a body spared this frame, keeps one hit point.
		constexpr uint32 NeverKills = 1u << 24, Spared = 1u << 20;
		if (HitPoints == 0 && ((Hit.Record != nullptr && (Hit.Record->Flags() & NeverKills) != 0)
			|| (ObjectFlags[0] & Spared) != 0))
		{
			HitPoints = std::min(MostHitPoints(), 1);
		}
		// Its number rises once the damage is taken.
		if (!Hit.bQuiet)
		{
			RaiseDamageNumber(Hit);
		}
		if (HitPoints == 0 && IsPlayer())
		{
			RiseFromFall();
		}
		if (HitPoints < 1)
		{
			Hit.Flags &= ~HitFlag::Seized;
			if (0 < Before)
			{
				Felled();
				Hit.Flags |= HitFlag::Killed | HitFlag::Died;
				// Its arrangement counts its defeat; a round's boss gives its drops now, but in the tenth round.
				if (Arrangement != nullptr)
				{
					Arrangement->Defeated(*this);
				}
				if (Body.Drops.RoundClearBoss && Settings().Round != 10)
				{
					PrepareDropRelease();
				}
				const FCharacterCombat* Row = FindCharacterCombat(ObjectType, Variant);
				if (Row != nullptr && Group == 0 && Row->Int(0x34) != 5 && Before * 3 < Hit.Damage && Row->Int(0x00) != 7)
				{
					Hit.Flags |= HitFlag::Overkill;
				}
			}
			return;
		}
		// A body that lives through it takes the attack's statuses: its stun's share, then its own status.
		const FAttackRecord& Record = *Hit.Record;
		AddStatus(StatusNumber::Stun, Record.Float(0x44), Record.Float(0x48), 0.0f, Hit);
		AddStatus(Record.Int(0x50), Record.Float(0x54), Record.Float(0x58), Record.Float(0x5C), Hit);
	}

	int32 FRefinedObject::ChooseReaction(FHitRecord& Hit)
	{
		const FAttackRecord& Record = *Hit.Record;
		const int32 Attack = Hit.Attack;
		const bool bLying = (ObjectFlags[0] & ObjectFlags::Object::Lying) != 0;
		const bool bFellAndDown = (Action() & 0xFFFEu) == ObjectAction::Down && !bLying;
		// Whether the down gauge is full, and the stagger gauge.
		const bool bDownFull = 0.0f <= DownThreshold && DownThreshold * DownRate <= DownGauge && 0 < Record.SecondStagger();
		bool bNoDown = !bDownFull && (ObjectFlags[1] & ObjectFlags::Object1::AlwaysDown) == 0;
		// A body already down is knocked down again only while its short down timer runs; the stage's final blow and a
		// status's hurt never knock down.
		if (bFellAndDown)
		{
			bNoDown = DownRecover == 0;
		}
		const bool bFallingAttack = Attack == 0xA5 || Attack == 0xA8;
		if (bFallingAttack)
		{
			bNoDown = true;
		}
		const bool bStaggerFull = 0.0f <= StaggerThreshold && StaggerThreshold * StaggerRate <= Stagger;
		bool bDownReaction = !(bNoDown && Attack != 0xA7) && !RefusesDown();
		bool bFlinch = !RefusesStagger() && !bDownReaction;
		const bool bAlwaysFlinches = (ObjectFlags[1] & ObjectFlags::Object1::AlwaysFlinches) != 0;
		if (!(Attack == 0xA6 || (!bFallingAttack && (bAlwaysFlinches || (0 < Record.Stagger() && bStaggerFull)))))
		{
			bFlinch = false;
		}
		// A body lying after a down, or getting up, is not flinched.
		if (bLying || bFallingAttack || Action() == ObjectAction::GetUp)
		{
			bFlinch = false;
		}
		// The toughness blessing holds the body on its feet: neither down nor flinch.
		if (HasEffect(EffectKind::Toughness))
		{
			bDownReaction = false;
			bFlinch = false;
		}
		int32 Reaction = -1;
		if (HitPoints == 0)
		{
			// Death ends its freeze, burn, stun, poison and curse.
			for (const int32 Kind : {EffectKind::Freeze, EffectKind::Burn, EffectKind::Stun, EffectKind::Poison,
				EffectKind::Curse})
			{
				if (FAttachedEffect* Effect = FindEffect(Kind))
				{
					Effect->End();
				}
			}
			// It dies where it is struck when it can: on the ground or floating, or without a down's pose to fall in
			// (an attack of the record's last flag downs it whenever it has one). Else it is knocked down, and dies as
			// it comes to lie.
			const bool bDeathPose = MapAnimation(10030) >= 0, bDownPose = MapAnimation(10021) >= 0;
			const bool bAlwaysDowns = (Record.Flags() & 0x80000000u) != 0;
			const bool bMayDieAtOnce = bDeathPose && !(bAlwaysDowns && bDownPose);
			if (bMayDieAtOnce && ((ObjectFlags[0] & ObjectFlags::Object::Floating) != 0 || Grounded() || !bDownPose))
			{
				Reaction = bFallingAttack && Action() == ObjectAction::Death ? -1 : ObjectAction::Death;
			}
			else if (bFallingAttack && (Action() == ObjectAction::Down || Action() == ObjectAction::Death))
			{
				Reaction = -1;
			}
			else
			{
				Reaction = bDownPose ? ObjectAction::Down : ObjectAction::Death;
			}
		}
		else if (HolderObject != nullptr)
		{
			// A held body is not moved by a strike: its holder keeps it. It flinches there, unless it is held still.
			if (bFlinch && (HolderObject->ObjectFlags[2] & ObjectFlags::Object2::HoldsStill) == 0 && 0 <= MapAnimation(10051))
			{
				Reaction = ObjectAction::HeldFlinch;
			}
		}
		else if ((Hit.Flags & HitFlag::Seized) != 0)
		{
			Reaction = ObjectAction::Held;
		}
		else if ((Hit.Flags & HitFlag::Guarded) != 0)
		{
			Reaction = ObjectAction::GuardKnockback;
		}
		else if ((Hit.Flags & HitFlag::GuardCrushed) != 0)
		{
			Reaction = GuardCrushedReaction();
		}
		else if ((Hit.Flags & HitFlag::GaugeBroken) != 0)
		{
			// A bar of its boss gauge broke: down when it has the pose, else a flinch when it has that one (every class
			// alike: the object's rule for a crushed guard).
			Reaction = FRefinedObject::GuardCrushedReaction();
		}
		else if (Hit.Kind == EffectKind::Stun)
		{
			// The strike stunned it: it falls (in the air, unless an enemy that is never downed), or flinches, or with
			// no flinch it reels (falls, without the pose).
			const bool bInAir = !IsPlayer() && RefusesDown() ? false : !Grounded();
			Reaction = ObjectAction::Down;
			if (!bDownReaction && !bInAir)
			{
				Reaction = ObjectAction::Flinch;
				if (RefusesStagger())
				{
					Reaction = MapAnimation(10059) == -1 ? ObjectAction::Down : ObjectAction::Stunned;
				}
			}
		}
		else if (1 < FreezeLevel())
		{
			// Frozen solid, it is only knocked back where it stands.
			Reaction = ObjectAction::Frozen;
		}
		else if (bDownReaction)
		{
			Reaction = ObjectAction::Down;
		}
		else if (bFlinch)
		{
			Reaction = ObjectAction::Flinch;
		}
		// The speed the body is sent back with: toward the striker's facing, or away from it.
		float Speed = FacingX;
		if (Hit.Attacker != nullptr)
		{
			Speed = KnockbackFacing(*Hit.Attacker, Hit);
		}
		Hit.Flags |= HitFlag::Reacted;
		Hit.KnockbackDirection = Speed;
		// A strike made to break shields breaks a raised one; a body it moves no other way lowers what is left of it.
		if ((Hit.Flags & HitFlag::BreaksShield) != 0 && ShieldRaised())
		{
			ShieldBroken();
			constexpr int32 LowerShield = 134;
			if (Reaction < 0)
			{
				Reaction = LowerShield;
			}
		}
		switch (Reaction)
		{
		case ObjectAction::Flinch:
			// No flinch without its pose, or for a body struck as it lies.
			if (MapAnimation(10001) < 0 || (ObjectFlags[1] & ObjectFlags::Object1::RefusesStagger) != 0)
			{
				return -1;
			}
			Knockback(Speed, Record.Knockback(), false);
			Stagger = 0.0f;
			Request(ObjectAction::Flinch);
			return Reaction;
		case ObjectAction::GuardKnockback:
			Hit.Flags &= ~HitFlag::Reacted;
			FacingX = -Speed;
			if (WeightClass() != 0)
			{
				VelocityX = GuardKinds[static_cast<std::size_t>(std::clamp(Record.Knockback(), 0, 11))] * Speed;
				Body.Ground.VerticalVelocity = 0.0f;
			}
			Request(ObjectAction::GuardKnockback);
			return Reaction;
		case ObjectAction::Death:
			Request(ObjectAction::Death);
			return Reaction;
		case ObjectAction::Held:
		{
			// Seized: its down's timers set whole, and its striker holds it.
			DownTimer = Parameters.Int(Parameter::DownTime);
			DownRecover = Parameters.Int(Parameter::DownRecovery);
			Hit.Flags &= ~HitFlag::Reacted;
			if (Hit.Attacker != nullptr)
			{
				Hit.Attacker->Seize(*this);
			}
			Request(ObjectAction::Held);
			if (Hit.Attacker != nullptr)
			{
				Hit.Attacker->SeizedBody();
			}
			return Reaction;
		}
		case ObjectAction::Frozen:
			Knockback(Speed, Record.Knockback(), true);
			return Reaction;
		case ObjectAction::Down:
		{
			// The down's timers: whole for a body standing; for one already down, the short one in proportion to what
			// is left of the long one, and the attack's kind for a body down.
			const int32 Long = Parameters.Int(Parameter::DownTime), Short = Parameters.Int(Parameter::DownRecovery);
			int32 Kind = Record.DownKind();
			if (bFellAndDown)
			{
				const int32 Span = Long - Parameters.Int(Parameter::DownTimeLeft);
				int32 Recovery = Short;
				if (DownTimer <= Span)
				{
					Recovery = static_cast<int32>(static_cast<float>(Short)
						* (static_cast<float>(DownTimer) / static_cast<float>(Span)));
				}
				DownRecover = Recovery;
				constexpr int32 SameKind = 0xB4;
				Kind = Record.DownTime() == SameKind ? Record.DownKind() : Record.DownTime();
			}
			else
			{
				DownTimer = Long;
				DownRecover = Short;
			}
			return KnockDown(Speed, Kind, &Hit) ? Reaction : -1;
		}
		case -1:
			// Struck by Mercedes (a striker of type 2 and variant 2, or a shot of hers), it is still knocked back.
			if ((Hit.Attacker != nullptr && Hit.Attacker->ObjectType == 2 && Hit.Attacker->Variant == 2)
				|| (Hit.AttackerPosture == 2 && Hit.AttackerPosture2 == 2))
			{
				Knockback(Speed, Record.Knockback(), true);
			}
			return -1;
		default:
			Request(static_cast<uint16>(Reaction));
			return Reaction;
		}
	}

	int32 FRefinedObject::GuardCrushedReaction()
	{
		if (0 <= MapAnimation(10021))
		{
			return ObjectAction::Down;
		}
		return 0 <= MapAnimation(10001) ? ObjectAction::Flinch : -1;
	}

	float FRefinedObject::KnockbackFacing(const FRefinedObject& Attacker, const FHitRecord& Hit) const
	{
		const auto Side = [](float X, float OtherX) { return X >= OtherX ? -1.0f : 1.0f; };
		// Away from the striker's place, against its facing, or away from its owner's place (a shot's owner, a made
		// body's maker; without one, its own).
		if ((Hit.Flags & HitFlag::Seven) != 0)
		{
			return -Side(Body.Motion.Position[0], Attacker.Body.Motion.Position[0]);
		}
		if ((Hit.Flags & HitFlag::Eight) != 0)
		{
			return -Attacker.FacingX;
		}
		if ((Hit.Flags & HitFlag::Nine) != 0)
		{
			const FRefinedObject* Owner = Attacker.OwnedBy();
			return -Side(Body.Motion.Position[0], (Owner != nullptr ? *Owner : Attacker).Body.Motion.Position[0]);
		}
		// A shot sends the body the way it flies.
		if (Attacker.AsShot() != nullptr)
		{
			return Attacker.FacingX;
		}
		const FAttackRecord* Own = FindAttack(Attacker.Attack());
		if (Own != nullptr && (Own->Flags() & 0x20u) != 0)
		{
			return Attacker.FacingX;
		}
		// The body box's edge on the side the body faces, against the striker offset by that same edge.
		const FStrikeBox Placed = LocalBoxes.Kinds[StrikeKind::Body];
		const FStrikeBox Strike = LocalBoxes.Kinds[StrikeKind::Attack];
		const bool bForward = 0.0f <= FacingX;
		float Edge = Body.Motion.Position[0];
		float From = Attacker.Body.Motion.Position[0];
		if (!Placed.Empty())
		{
			Edge = (bForward ? Placed.X0 : Placed.X1) + Body.Motion.Position[0];
			From += bForward ? Placed.X0 : Placed.X1;
		}
		else if (!Strike.Empty())
		{
			From += bForward ? Strike.X0 : Strike.X1;
		}
		return From < Edge ? 1.0f : -1.0f;
	}

	bool FRefinedObject::Flinch(float Facing, int32 Kind)
	{
		if (MapAnimation(10001) < 0 || (ObjectFlags[1] & Object1::RefusesStagger) != 0)
		{
			return false;
		}
		Knockback(Facing, Kind, false);
		Stagger = 0.0f;
		Request(ObjectAction::Flinch);
		return true;
	}

	void FRefinedObject::Knockback(float Speed, int32 Kind, bool bKeepFacing)
	{
		// The kind's push, shortened by the body's weight class (none for class 0, as while it is weightless) and further
		// in the air.
		std::array<float, 2> Push = KnockbackKinds[static_cast<std::size_t>(std::clamp(Kind, 0, 11))];
		const int32 Weight = WeightClass();
		const float Current = std::sqrt(Push[0] * Push[0] + Push[1] * Push[1]);
		if (Weight == 0 || Current < Epsilon)
		{
			Push = {0.0f, 0.0f};
		}
		else
		{
			const float Length = Current * SizeShares[static_cast<std::size_t>(std::clamp(Weight, 0, 7))]
				* (Grounded() ? 1.0f : 0.8f);
			const float Scale = Length / Current;
			Push = {Scale * Push[0], Scale * Push[1]};
		}
		constexpr uint32 Anchored = 1u << 24;
		if ((ObjectFlags[0] & Anchored) == 0)
		{
			if (!bKeepFacing && (ObjectFlags[1] & Object1::KeepsFacing) == 0)
			{
				FacingX = -Speed;
			}
			if (Epsilon <= Push[0] * Push[0] + Push[1] * Push[1])
			{
				KnockbackX = Push[0] * Speed;
				KnockbackY = Push[1];
			}
		}
	}

	bool FRefinedObject::SetStopTimer(const FRefinedObject* Attacker, int32 Attack, int32 Frames)
	{
		// The stop is set (none for a body its frame's flags keep from stopping); the caller then starts the reaction's
		// pose.
		if ((ObjectFlags[1] & Object1::Unstoppable) != 0)
		{
			return true;
		}
		StopTimer = Frames;
		FramesSinceStop = 0;
		Stopper = Attacker;
		StopperAttack = Attack;
		return true;
	}
}
