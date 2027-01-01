#include "Simulation/Enemies/Ghoul.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/ObjectFlags.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** GHOULS.DOG_*: its creep, its dash's frames and pace, its ranges. */
		namespace Parameter
		{
			constexpr std::size_t MoveSpeed = 0xD61, MoveAcceleration = 0xD62, MoveDeceleration = 0xD63;
			constexpr std::size_t RunTime = 0xD64, RunSpeed = 0xD65, RunAcceleration = 0xD66;
			constexpr std::size_t RangeNearest = 0xD67, RangeShort = 0xD68, RangeMiddle = 0xD69, RangeLong = 0xD6A;
		}

		/** Its dash's attack. */
		constexpr int32 DashAttack = 0x211;
		/** Its zone among the ghouls'. */
		constexpr int32 DogZone = 0;
		/** The walls that turn it about. */
		constexpr uint32 Walls = Contact::WallLeft | Contact::WallRight;
	}

	FGhoulDog::FGhoulDog(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FGhoul(BodyAnimations, InParameters, InRandom, DogType, InVariant)
	{
		// The factory's set-up: its height within a spread of none.
		Height = 100.0f + Combat::RandomBetween(Random, -0.0f, 0.0f);
	}

	int32 FGhoulDog::MapAnimation(int32 Request)
	{
		// Ghostly (its shield raised) or solid, each its own pose.
		const int32 Raised = ShieldRaised() ? 1 : 0;
		switch (Request)
		{
		case 10000:
			return Raised | 0x1A;
		case 10002:
			return Raised * 4 + 4;
		case 10003:
			return Raised * 4 + 3;
		case 10004:
			return Raised * 4 + 5;
		case 10005:
			return Raised * 4 + 6;
		case 10007:
			return Raised * 4 + 0xC;
		case 10008:
			return Raised * 4 + 0xB;
		case 10009:
			return Raised * 4 + 0xD;
		case 10010:
			return Raised * 4 + 0xE;
		case 10013:
		case 20012:
			return Raised * 3 + 0x14;
		case 10014:
		case 20013:
			return Raised * 3 + 0x15;
		case 10015:
		case 20014:
			return Raised * 3 + 0x16;
		case 10019:
			return Raised + 0x27;
		case 10020:
			return Raised + 0x29;
		case 10030:
			return 0x21;
		case 10050:
		case 10061:
			return Raised != 0 ? -1 : 0x20;
		case 10062:
			return Raised + 0x1D;
		case 10063:
			return Raised + 1;
		case 20010:
			return 0x25;
		case 20011:
			return 0x26;
		default:
			return -1;
		}
	}

	std::array<float, 4> FGhoulDog::Ranges() const
	{
		return {Parameters.Float(Parameter::RangeNearest), Parameters.Float(Parameter::RangeShort),
			Parameters.Float(Parameter::RangeMiddle), Parameters.Float(Parameter::RangeLong)};
	}

	FMoveSpeeds FGhoulDog::WalkSpeeds() const
	{
		return {Parameters.Float(Parameter::MoveSpeed), Parameters.Float(Parameter::MoveAcceleration),
			Parameters.Float(Parameter::MoveDeceleration)};
	}

	void FGhoulDog::ClassAction(uint16 Number)
	{
		bool bDone = false;
		switch (Number)
		{
		case GhoulAction::Prowl:
			bDone = Prowl();
			break;
		case GhoulAction::Strike:
			bDone = Dash();
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	bool FGhoulDog::Prowl()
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
		// Creeping on, gaining to its walk's speed without drag.
		if (Sequence.OnEntry(Level, true))
		{
			SetAnimation(10004);
		}
		Drag = 0.0f;
		VelocityX = Gain(VelocityX, Speeds.Acceleration, Speeds.Speed);
		// Its target within its zone, it strikes; at a wall, or its target behind it past its middle range, it turns.
		if ((Body.Motion.ContactFlags & Walls) == 0)
		{
			if (!EngagedTargetable())
			{
				return true;
			}
			if (TargetInZone(Engaged, DogZone))
			{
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

	bool FGhoulDog::Dash()
	{
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		case 1:
			StrikeStart(Level);
			return false;
		case 2:
			// Solid, it dashes at its run's pace without drag, for its run's frames.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20013);
				VelocityX = FacingX * 0.1f;
			}
			Drag = 0.0f;
			VelocityX = Gain(VelocityX, Parameters.Float(Parameter::RunAcceleration), Parameters.Float(Parameter::RunSpeed));
			AttackId = DashAttack;
			if (static_cast<uint32>(Parameters.Float(Parameter::RunTime)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			// Its dash's end played out and its slide all but over: stopped.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(20014);
			}
			if (!AnimationEnded() || 0.1f < std::fabs(VelocityX))
			{
				return false;
			}
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
			Sequence.SetStep(Level, 4);
			return false;
		case 4:
			return RaiseShieldSteps(Level + 1);
		default:
			return false;
		}
	}
}
