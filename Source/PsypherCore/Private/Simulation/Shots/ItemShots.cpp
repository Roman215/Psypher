#include "Simulation/Shots/ItemShots.h"

#include "Simulation/Math/EasedProgress.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

namespace Psypher
{
	namespace
	{
		/** The circles' sparks fly in the elemental's body. */
		constexpr int32 ElementalType = 0x42;
		/** The dwarf's character row, whose body its bombs wear. */
		constexpr int32 DwarfType = 0x52;
		/** The player's skill action, in which no cursing cloud strikes her. */
		constexpr uint16 PlayerSkillAction = 125;
		/** The drain a bottle sends its owner: hit points. */
		constexpr int32 HealingDrain = 7;
		/** The whirlwind's pull: its strength, its reach up from its foot, and its widening. */
		constexpr float WhirlwindPull = 4.0f, WhirlwindReach = 500.0f, WhirlwindWidth = 3.0f;
		/** DROPITEM.WHIRLWIND_VACUUMRANGE_X: the whirlwind's reach either way across. */
		constexpr std::size_t WhirlwindRange = 0x8F;
		/** The burst's glow: its pose, the height its light rises to and the size it grows to. */
		constexpr int32 GlowPose = 0xEE;
		constexpr float GlowRise = -176.0f, GlowSize = 1200.0f;
		constexpr std::array<float, 4> GlowColour{199.0f, 148.0f, 86.0f, 0.0f};
		/** The circles' sparks' lights in flight. */
		constexpr float CircleSparkLight = 400.0f, StoreSparkLight = 200.0f;
		/** A seed's hop off the ground: across, up; its gravity. */
		constexpr float SeedHop = 8.0f, SeedLift = -30.0f, SeedGravity = 0.4f;
	}

	void DressCommonShot(int32 Kind, FShotLook& Look, const FRefinedObjects& Objects,
		Simulation::FMersenneTwister& Random)
	{
		// Every kind here starts from the stage's common effects, unless its own sprite is given.
		const auto Plain = [&Look, &Objects](int32 Flight)
		{
			Look = FShotLook{};
			Look.Animations = Objects.EffectAnimations();
			Look.Poses[3] = Flight;
		};
		const auto Spark = [&Look, &Objects](int32 Flight, int32 After)
		{
			Look = FShotLook{};
			Look.Animations = Objects.BodyAnimations(ElementalType, 0);
			Look.Poses[3] = Flight;
			Look.Poses[5] = Look.Poses[6] = Look.Poses[7] = Look.Poses[8] = After;
		};
		const auto Bomb = [&Look, &Objects](std::array<int32, 2> Blasts)
		{
			Look = FShotLook{};
			Look.Animations = Objects.BodyAnimations(DwarfType, 0);
			Look.Poses[3] = 0x2D;
			Look.Blasts = Blasts;
		};
		switch (Kind)
		{
		case 0x49: Bomb({0x4A, 0x4B}); break;
		case 0x4C: Bomb({0x4D, 0x4E}); break;
		case 0x4A: case 0x4D: case 0x5B: case 0x5C: Plain(5); break;
		case 0x4B: case 0x4E: Plain(9); break;
		case 0x50: case 0x51: Plain(0x80); break;
		case 0x53: case 0x54: Plain(0x12); break;
		case 0x55: Plain(0xE1); break;
		case 0x56: Plain(0xF2); break;
		case 0x57: Spark(3, 2); break;
		case 0x58: Spark(0x11, 0x10); break;
		case 0x59: case 0x5A: Plain(0xE4); break;
		case 0x5D: case 0x5E: Plain(0xEF); Look.Scale = std::array<float, 2>{4.0f, 2.0f}; break;
		case 0x5F: Plain(0xE1); Look.Scale = std::array<float, 2>{4.0f, 2.0f}; break;
		case 0x60: case 0x61: Plain(0x24); break;
		case 0x62: case 0x63: Plain(0x207); Look.Scale = std::array<float, 2>{2.0f, 2.0f}; break;
		case 0x64: case 0x65: Plain(0xE5); Look.Scale = std::array<float, 2>{1.0f, 1.0f}; break;
		case 0x66: Plain(0x16); Look.Scale = std::array<float, 2>{3.0f, 1.0f}; break;
		case 0x67: Plain(0x28); break;
		case 0x68: case 0x69:
			// A seed flies in the stage's on-memory sprite.
			Look = FShotLook{};
			Look.Animations = Objects.ItemAnimations();
			Look.Sign = ERadarSign::Mark;
			Look.Poses[3] = 0x145;
			break;
		case 0x6A:
		{
			// A leaf of three, by a draw: its flight and its strike alike.
			const uint32 Drawn = Random.Next();
			Plain(static_cast<int32>(Drawn % 3u) + 0x8F);
			Look.Poses[4] = static_cast<int32>(Drawn % 3u) + 0x92;
			break;
		}
		default:
			break;
		}
	}

	void FDrainShot::AfterStrike(FHitRecord& Hit)
	{
		// It goes on: a bottle's drain plays out no strike.
		FRefinedObject* Target = Hit.Target;
		if (Target == nullptr || !Target->IsEnemy() || (Target->HitPoints == 0 && (Hit.Flags & HitFlag::Died) == 0))
		{
			return;
		}
		Target->ReleasePhozons(1.0f, ReleasedPhozons, ReleasedPhozons, nullptr, true);
		if (Owner() != nullptr)
		{
			Target->SendDrain(*Owner(), HealingDrain, DrainedHitPoints);
		}
	}

	bool FCurseShot::StrikesTarget(const FRefinedObject& Target) const
	{
		if (Target.IsPlayer() && Target.Action() == PlayerSkillAction)
		{
			return false;
		}
		return (Target.IsPlayer() || Target.IsEnemy()) && Target.HeldBy() == nullptr;
	}

	void FCurseShot::AfterStrike(FHitRecord& Hit)
	{
		// It goes on: a cursing cloud plays out no strike, but from then on it is drawn before the others.
		DrawRank = 8;
		FRefinedObject* Target = Hit.Target;
		if (Target == nullptr)
		{
			return;
		}
		if (Target->IsPlayer() && Owner() != nullptr && Owner()->Group == 1)
		{
			// Her own side's cloud takes a curse away from her. Without one, the original curses her as an enemy; the
			// fix leaves her be.
			if (FAttachedEffect* Curse = Target->FindEffect(EffectKind::Curse))
			{
				Curse->End();
				return;
			}
			if (Settings().Balance.CurseLeftover == ECurseLeftover::CuresOnly)
			{
				return;
			}
		}
		else if (!Target->IsEnemy())
		{
			return;
		}
		const float Value = static_cast<float>(CurseAmount);
		FHitRecord Unstruck;
		Target->AddStatus(StatusNumber::Curse, Value, Value, Value, Unstruck);
	}

	bool FWhirlwindShot::FlightEnds(uint32 /*Level*/)
	{
		DrawScale[0] = WhirlwindWidth;
		if (Objects != nullptr)
		{
			const auto [X, Y] = Body.Motion.Position;
			const float Range = Parameters.Float(WhirlwindRange);
			FForceZone Zone;
			Zone.Point = Body.Motion.Position;
			Zone.Power = WhirlwindPull;
			Zone.Area = {X - Range, Y - WhirlwindReach, X + Range, Y};
			Zone.Owner = this;
			Objects->AddForceZone(Zone);
		}
		return false;
	}

	bool FBurstGlow::FlightEnds(uint32 Level)
	{
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			SetAnimation(GlowPose);
		}
		// Its light rises and grows over its first ten frames, and then warms from white as it clears.
		const float Age = static_cast<float>(Sequence.Ages()[Level]);
		const float Grown = Simulation::EasedProgress(Age, 0.0f, 10.0f, 10.0f, 5.0f);
		const float Warmed = Simulation::EasedProgress(Age, 10.0f, 40.0f, 0.0f, 20.0f);
		BodyLight.Offset = {Grown * 0.0f, Grown * GlowRise};
		BodyLight.Radius = Grown * GlowSize;
		const float White = (1.0f - Warmed) * 255.0f;
		for (std::size_t Channel = 0; Channel < BodyLight.Colour.size(); ++Channel)
		{
			BodyLight.Colour[Channel] = static_cast<uint8>(static_cast<int32>(Warmed * GlowColour[Channel] + White));
		}
		return false;
	}

	void FCircleSpark::Fly()
	{
		// Its looks by kind: the first spark's rising and held looks, striking with its kind's attack; the second's, out
		// of play and striking with none.
		const bool bFirst = Kind() == ItemShot::CircleSpark;
		ObjectFlags[0] |= ObjectFlags::Object::Rising | ObjectFlags::Object::Floating;
		if (bFirst)
		{
			StrikeWith(Record().Attack());
		}
		else
		{
			ObjectFlags[0] |= 1u << 16;
		}
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		ChangeAnimation(bFirst ? 1 : 0xF);
		if (AnimationEnded())
		{
			SetAnimation(bFirst ? 3 : 0x11);
			Sequence.SetStep(1, static_cast<uint16>(Sequence.Steps()[1] + 1));
		}
	}

	void FCircleSpark::StruckStep()
	{
		if (Kind() != ItemShot::CircleSpark)
		{
			FRefinedShot::StruckStep();
			return;
		}
		ObjectFlags[0] |= ObjectFlags::Object::Rising | ObjectFlags::Object::Floating;
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		ChangeAnimation(2);
		if (AnimationEnded())
		{
			SetAnimation(3);
			EndTask();
		}
	}

	void FCircleSpark::UpdateLight()
	{
		const float Size = Kind() == ItemShot::CircleSpark ? CircleSparkLight : StoreSparkLight;
		BodyLight.Radius = Action() == ShotAction::Flight ? Size : 0.0f;
	}

	bool FSeedShot::FlightEnds(uint32 /*Level*/)
	{
		Drag = 0.0f;
		SetLookGravity(SeedGravity);
		ObjectFlags[0] |= ObjectFlags::Object::Rising;
		const bool bOnGround = (Body.Motion.ContactFlags & (1u << 4)) != 0 || Grounded();
		if (0.0f <= Body.Ground.VerticalVelocity && bOnGround)
		{
			// Come down, it hops on the way it goes.
			VelocityX = 0.0f <= VelocityX ? SeedHop : -SeedHop;
			Body.Ground.VerticalVelocity = SeedLift;
		}
		constexpr uint32 Walls = ObjectFlags::Contact::WallLeft | ObjectFlags::Contact::WallRight;
		return (Body.Motion.ContactFlags & Walls) != 0;
	}
}
