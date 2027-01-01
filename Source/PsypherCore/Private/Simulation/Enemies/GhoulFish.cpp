#include "Simulation/Enemies/Ghoul.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** GHOULS.FISH_*: its height, its search's wave, its dart's frames and paces, its ranges. */
		namespace Parameter
		{
			constexpr std::size_t FloatHeight = 0xD6B, FloatSpread = 0xD6C;
			constexpr std::size_t WaveStep = 0xD6D, WaveReach = 0xD6E;
			constexpr std::size_t SwimTime = 0xD6F, SwimRate = 0xD70, SwimSpeed = 0xD71, SwimAcceleration = 0xD72;
			constexpr std::size_t SwimDeceleration = 0xD73;
			constexpr std::size_t RangeNearest = 0xD74, RangeShort = 0xD75, RangeMiddle = 0xD76, RangeLong = 0xD77;
		}

		/** Its dart's attack. */
		constexpr int32 DartAttack = 0x212;
		/** Its zone among the ghouls'. */
		constexpr int32 FishZone = 1;
		/** The walls that turn it about. */
		constexpr uint32 Walls = Contact::WallLeft | Contact::WallRight;
	}

	FGhoulFish::FGhoulFish(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FGhoul(BodyAnimations, InParameters, InRandom, FishType, InVariant)
	{
		// The factory's set-up: its height within its spread.
		const float Spread = Parameters.Float(Parameter::FloatSpread);
		Height = Parameters.Float(Parameter::FloatHeight) + Combat::RandomBetween(Random, -Spread, Spread);
	}

	int32 FGhoulFish::MapAnimation(int32 Request)
	{
		const int32 Raised = ShieldRaised() ? 1 : 0;
		switch (Request)
		{
		case 10000:
			return Raised + 0x67;
		case 10002:
			return Raised * 4 + 0x6A;
		case 10003:
			return Raised * 4 + 0x69;
		case 10004:
			return Raised * 4 + 0x6B;
		case 10005:
			return Raised * 4 + 0x6C;
		case 10030:
			return 0x74;
		case 10050:
		case 10061:
			return Raised != 0 ? -1 : 0x73;
		case 10062:
			return Raised + 0x71;
		case 10063:
			return Raised + 0x65;
		case 20010:
			return 0x79;
		case 20011:
			return 0x7A;
		case 20012:
			return Raised != 0 ? -1 : 0x76;
		case 20013:
			return Raised != 0 ? -1 : 0x77;
		case 20014:
			return Raised != 0 ? -1 : 0x78;
		default:
			return -1;
		}
	}

	std::array<float, 4> FGhoulFish::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	void FGhoulFish::ClassBeforeStep()
	{
		// It is never stepped down onto a floor, nor lands on one it may ride through.
		FGhoul::ClassBeforeStep();
		ObjectFlags[0] |= Object::Rising | Object::NearFallStart;
	}

	void FGhoulFish::ClassAction(uint16 Number)
	{
		switch (Number)
		{
		case GhoulAction::Prowl:
			if (Prowl())
			{
				EndAction(0);
			}
			return;
		case GhoulAction::Strike:
			Dart();
			return;
		default:
			return;
		}
	}

	bool FGhoulFish::Prowl()
	{
		if (ShieldInLight())
		{
			SetVelocity({0.0f, 0.0f});
			return true;
		}
		constexpr uint32 Level = 1;
		const FMoveSpeeds Speeds = WalkSpeeds();
		if (Sequence.Steps()[Level] != 0)
		{
			return false;
		}
		// Swimming on (sent off at its walk's gain when still), its turn's pose giving way to the swim's as it ends.
		if (Sequence.OnEntry(Level, true))
		{
			ChangeAnimation(10004);
			if (VelocityX == 0.0f)
			{
				VelocityX = Speeds.Acceleration * FacingX;
			}
		}
		if (BodySprite.Animation == MapAnimation(10062) && AnimationEnded())
		{
			ChangeAnimation(10004);
		}
		Drag = 0.0f;
		VelocityX = Gain(VelocityX, Speeds.Acceleration, Speeds.Speed);
		// Up and down on a slow wave, by its frames at the level.
		const float Phase = static_cast<float>(Sequence.Ages()[Level]) * Parameters.Float(Parameter::WaveStep);
		Body.Ground.VerticalVelocity = Simulation::TableSine(GameQuarterSine(),
			Simulation::TableAngle((Phase + Phase) * 0.017453292f)) * Parameters.Float(Parameter::WaveReach);
		// Its target within its zone, it darts; at a wall, or its target behind it past its long range, it turns.
		if ((Body.Motion.ContactFlags & Walls) == 0)
		{
			if (!EngagedTargetable())
			{
				return true;
			}
			if (TargetInZone(Engaged, FishZone))
			{
				Request(GhoulAction::Strike);
				return false;
			}
			if (!NotFacing(Engaged) || DistanceAcrossTo(Engaged->Body.Motion.Position[0]) <= Ranges()[3])
			{
				return false;
			}
		}
		ChangeAnimation(10062);
		FacingX = -FacingX;
		VelocityX = Speeds.Acceleration * FacingX;
		return false;
	}

	void FGhoulFish::Dart()
	{
		constexpr uint32 Level = 1;
		const FMoveSpeeds Speeds = WalkSpeeds();
		switch (Sequence.Steps()[Level])
		{
		case 0:
		case 1:
			StrikeStart(Level);
			return;
		case 2:
			// Solid, it darts on, quickened, gaining to its swim's pace, for its swim's frames.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20013);
				VelocityX = FacingX * 0.1f;
			}
			AnimationRate = Parameters.Float(Parameter::SwimRate);
			VelocityX = Gain(VelocityX, Parameters.Float(Parameter::SwimAcceleration),
				Parameters.Float(Parameter::SwimSpeed));
			AttackId = DartAttack;
			if (static_cast<uint32>(Parameters.Float(Parameter::SwimTime)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 3);
			}
			return;
		case 3:
			// Slowed to a stop.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20014);
			}
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::SwimDeceleration));
			if (0.1f < std::fabs(VelocityX))
			{
				return;
			}
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
			Sequence.SetStep(Level, 4);
			return;
		case 4:
			// Still slowing, its shield raised again.
			VelocityX = Ease(VelocityX, Speeds.Deceleration);
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, Speeds.Deceleration);
			if (RaiseShieldSteps(Level + 1))
			{
				Sequence.SetStep(Level, 5);
			}
			return;
		case 5:
		{
			// Back to the height it first floated at, gaining both ways; there, it swims again.
			const float Above = Body.Motion.Position[1];
			if (std::fabs(Above - Home[1]) <= Speeds.Speed)
			{
				Body.Ground.VerticalVelocity = 0.0f;
				Request(GhoulAction::Prowl);
				return;
			}
			if (Sequence.OnEntry(Level, true))
			{
				const float Way = Home[1] < Above ? -1.0f : 1.0f;
				VelocityX = Speeds.Acceleration * FacingX;
				Body.Ground.VerticalVelocity = Speeds.Acceleration * Way;
			}
			VelocityX = Gain(VelocityX, Speeds.Acceleration, Speeds.Speed);
			Body.Ground.VerticalVelocity = Gain(Body.Ground.VerticalVelocity, Speeds.Acceleration, Speeds.Speed);
			return;
		}
		default:
			return;
		}
	}
}
