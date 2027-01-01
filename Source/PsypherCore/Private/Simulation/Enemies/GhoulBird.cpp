#include "Simulation/Enemies/Ghoul.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/ObjectFlags.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** GHOULS.BIRD_*: its height, its glide's height over the floor, wait, pace, slowing, rest and rise, its
		 * ranges. */
		namespace Parameter
		{
			constexpr std::size_t FloatHeight = 0xD78, FloatSpread = 0xD79;
			constexpr std::size_t GlideHeight = 0xD7A, GlideStart = 0xD7B, GlideSpeed = 0xD7C;
			constexpr std::size_t GlideSlowingAcross = 0xD7D, GlideSlowingDown = 0xD7E, GlideLeast = 0xD7F;
			constexpr std::size_t GlideRest = 0xD80, RiseSpeed = 0xD81, RiseGain = 0xD82;
			constexpr std::size_t RangeNearest = 0xD83, RangeShort = 0xD84, RangeMiddle = 0xD85, RangeLong = 0xD86;
		}

		/** Its glide's attack. */
		constexpr int32 GlideAttack = 0x213;
		/** Its zone among the ghouls'. */
		constexpr int32 BirdZone = 2;
		/** The walls that turn it about; a ceiling met rising. */
		constexpr uint32 Walls = Contact::WallLeft | Contact::WallRight;
		constexpr uint32 Ceiling = 1u << 3;
		constexpr float Epsilon = 1.1920929e-07f;
	}

	FGhoulBird::FGhoulBird(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FGhoul(BodyAnimations, InParameters, InRandom, BirdType, InVariant)
	{
		// The factory's set-up: its height within its spread.
		const float Spread = Parameters.Float(Parameter::FloatSpread);
		Height = Parameters.Float(Parameter::FloatHeight) + Combat::RandomBetween(Random, -Spread, Spread);
	}

	int32 FGhoulBird::MapAnimation(int32 Request)
	{
		const int32 Raised = ShieldRaised() ? 1 : 0;
		switch (Request)
		{
		case 10000:
			return Raised + 0x37;
		case 10002:
			return Raised * 4 + 0x3A;
		case 10003:
			return Raised * 4 + 0x39;
		case 10004:
			return Raised * 4 + 0x3B;
		case 10005:
			return Raised * 4 + 0x3C;
		case 10008:
			return Raised * 4 + 0x41;
		case 10009:
			return Raised * 4 + 0x43;
		case 10010:
			return Raised * 4 + 0x44;
		case 10030:
			// Struck: its glide's poses keep theirs (its glide's end by whether it is on the ground); any other its
			// first.
			switch (BodySprite.Animation)
			{
			case 0x4F:
			case 0x53:
			case 0x58:
				return BodySprite.Animation;
			case 0x51:
				return MapAnimation(Grounded() ? 20016 : 20015);
			default:
				return 0x4F;
			}
		case 10050:
		case 10061:
			return Raised != 0 ? -1 : 0x4E;
		case 10062:
			return Raised | 0x4A;
		case 10063:
			return Raised + 0x35;
		case 20010:
			return 0x5A;
		case 20011:
			return 0x5B;
		case 20012:
		case 20013:
		case 20014:
		case 20015:
		case 20016:
			return Raised * 5 + 0x50 + (Request - 20012);
		default:
			return -1;
		}
	}

	std::array<float, 4> FGhoulBird::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	bool FGhoulBird::Hovers() const
	{
		return Action() != GhoulAction::Strike && FGhoul::Hovers();
	}

	void FGhoulBird::ClassAction(uint16 Number)
	{
		bool bDone = false;
		switch (Number)
		{
		case GhoulAction::Prowl:
			bDone = Prowl();
			break;
		case GhoulAction::Strike:
			// As the glide begins its point is held its glide's height over the floor below it.
			if (Sequence.OnEntry(0, true))
			{
				const float Floor = FloorHeightAt({Point[0], Point[1] - 1.0f});
				if (Floor < 100000.0f)
				{
					Point[1] = std::min(Floor - Parameters.Float(Parameter::GlideHeight), Point[1]);
				}
			}
			bDone = Glide();
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FGhoulBird::Prowl()
	{
		if (ShieldInLight())
		{
			SetVelocity({0.0f, 0.0f});
			return true;
		}
		constexpr uint32 Level = 1;
		const FMoveSpeeds Speeds = WalkSpeeds();
		const uint16 Step = Sequence.Steps()[Level];
		if (Step < 2)
		{
			// Setting off (0), or turned about (1): its pose, sent off at its walk's gain.
			if (Sequence.OnEntry(Level, true))
			{
				if (Step == 1)
				{
					FacingX = -FacingX;
				}
				SetAnimation(Step == 1 ? 10002 : 10003);
				VelocityX = Speeds.Acceleration * FacingX;
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		}
		if (Step != 2)
		{
			return false;
		}
		if (Sequence.OnEntry(Level, true))
		{
			SetAnimation(10004);
		}
		Drag = 0.0f;
		VelocityX = Gain(VelocityX, Speeds.Acceleration, Speeds.Speed);
		// Its target within its zone, it glides at its centre; at a wall, or its target behind it past its middle
		// range, it turns.
		if ((Body.Motion.ContactFlags & Walls) == 0)
		{
			if (!EngagedTargetable())
			{
				return true;
			}
			if (TargetInZone(Engaged, BirdZone))
			{
				Point = Engaged->DamageCentre();
				Request(GhoulAction::Strike);
				return false;
			}
			if (!NotFacing(Engaged) || DistanceAcrossTo(Engaged->Body.Motion.Position[0]) <= Ranges()[2])
			{
				return false;
			}
		}
		Sequence.SetStep(Level, 1);
		return false;
	}

	bool FGhoulBird::Glide()
	{
		constexpr uint32 Level = 1;
		const FMoveSpeeds Speeds = WalkSpeeds();
		const uint16 Step = Sequence.Steps()[Level];
		const auto TurnAlong = [this] { DrawTurn = Simulation::VectorAngle(Velocity(), FacingX, DrawTurn); };
		switch (Step)
		{
		case 0:
		case 1:
			StrikeStart(Level);
			return false;
		case 2:
			// A wait before the glide.
			if (static_cast<uint32>(Parameters.Float(Parameter::GlideStart)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			// Sent at its glide's pace straight at its point, turned along the way, until level with it or landed.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20013);
				const std::array<float, 2> Way = UnitWayTo(Point);
				const float Pace = Parameters.Float(Parameter::GlideSpeed);
				const float Length = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
				if (Epsilon <= Length)
				{
					const float Share = Pace / Length;
					VelocityX = Way[0] * Share;
					Body.Ground.VerticalVelocity = Way[1] * Share;
				}
				else
				{
					VelocityX = 0.0f;
					Body.Ground.VerticalVelocity = 0.0f;
				}
			}
			AttackId = GlideAttack;
			TurnAlong();
			if (Point[1] <= Body.Motion.Position[1] || Grounded())
			{
				Sequence.SetStep(Level, 4);
			}
			return false;
		case 4:
			// Slowed across to its least and to a stop down, harmless, turned along the way; still, its rest out.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20014);
			}
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::GlideSlowingAcross),
				Parameters.Float(Parameter::GlideLeast));
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity,
				Parameters.Float(Parameter::GlideSlowingDown));
			TurnAlong();
			AttackId = -1;
			if (std::fabs(Body.Ground.VerticalVelocity) <= 0.0f
				&& static_cast<uint32>(Parameters.Float(Parameter::GlideRest)) < Sequence.Ages()[Level])
			{
				DrawTurn = 0.0f;
				Sequence.SetStep(Level, 5);
			}
			return false;
		case 5:
		{
			// Rising, gaining both ways, back to the height it first flew at (or a ceiling).
			const float Rise = Parameters.Float(Parameter::RiseGain), Most = Parameters.Float(Parameter::RiseSpeed);
			if (Sequence.OnEntry(Level, true))
			{
				Body.Ground.VerticalVelocity = -Rise;
			}
			VelocityX = Gain(VelocityX, Rise, Most);
			Body.Ground.VerticalVelocity = Gain(Body.Ground.VerticalVelocity, Rise, Most);
			if (Body.Motion.Position[1] <= Home[1] || (Body.Motion.ContactFlags & Ceiling) != 0)
			{
				Sequence.SetStep(Level, 6);
			}
			return false;
		}
		case 6:
			// Slowed across to its walk's pace and to a stop up.
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::GlideSlowingAcross), Speeds.Speed);
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity,
				Parameters.Float(Parameter::GlideSlowingDown));
			if (std::fabs(Body.Ground.VerticalVelocity) <= 0.0f)
			{
				Sequence.SetStep(Level, 7);
			}
			return false;
		case 7:
			return RaiseShieldSteps(Level + 1);
		default:
			return false;
		}
	}
}
