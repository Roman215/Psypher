#include "Simulation/Enemies/GyroDwarf.h"

#include "Simulation/Enemies/Dwarf.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Shots/DwarfShots.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** GYRODWARF.SH_*: its leaving's walk and run, and its bombs' count, pace and fuse. */
		namespace Parameter
		{
			constexpr std::size_t WalkSpeed = 0xF99, RunSpeed = 0xF9A, WalkAcceleration = 0xF9B;
			constexpr std::size_t RunAcceleration = 0xF9C, WalkDeceleration = 0xF9D, RunDeceleration = 0xF9E;
			constexpr std::size_t BombCount = 0xFA0, BombSpeed = 0xFA1, BombFuse = 0xFA2;
		}

		/** The way its cannon fires at each height (across its facing, and down). */
		constexpr std::array<float, 2> CannonWays[] = {{1.0f, 0.0f}, {0.731359f, 0.681885f}, {0.325558f, 0.945442f}};
		/** The ways its bombs are lobbed (across its facing, and down), each fused five frames longer than the last. */
		constexpr std::array<float, 2> BombWays[] = {{0.275552f, -0.961213f}, {0.052322f, -0.998595f},
			{0.484751f, -0.874571f}};
		constexpr int32 FuseStep = 5;
		/** The box its cannon's mouth (and its bombs' hatch) is. */
		constexpr uint32 MouthBox = 3;
		/** Its cannon's poses (aiming, firing) and its bombs' (winding up, lobbing), at each height. */
		constexpr int32 Aiming[] = {0xD1, 0xE9, 0x100}, Firing[] = {0xD2, 0xEA, 0x101};
		constexpr int32 WindingUp[] = {0xD3, 0xEB, 0x102}, Lobbing[] = {0xD4, 0xEC, 0x103};
		/** How far ahead and above it leaves for. */
		constexpr float LeaveAhead = 450.0f, LeaveAbove = 800.0f;
		/** Its weighed choice while she is behind it: turning to her, or firing at once. */
		constexpr int32 TurnWeight = 0xCCCC, CannonWeight = 0x3333;
	}

	FFlownGyroDwarf::FFlownGyroDwarf(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InVariant)
		: FGyroCraft(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = InVariant;
	}

	int32 FFlownGyroDwarf::MapAnimation(int32 Request)
	{
		// The gyro dwarf's, but for its fall on landing.
		return Request == 10050 ? -1 : FGyroCraft::MapAnimation(Request);
	}

	void FFlownGyroDwarf::ClassSetUp()
	{
		FGyroCraft::ClassSetUp();
		MostAttacks = Arranged.First;
	}

	bool FFlownGyroDwarf::MayChooseAfter(uint16) const
	{
		return true;
	}

	void FFlownGyroDwarf::AfterStep()
	{
		FGyroCraft::AfterStep();
		ObjectFlags[0] |= Object::PassesCeilings;
	}

	void FFlownGyroDwarf::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind == FlownGyroDwarfShot::Shell)
		{
			DressShell(Look);
		}
	}

	bool FFlownGyroDwarf::ChooseAttacking()
	{
		if (Attacks < MostAttacks)
		{
			uint16 Chosen = FlownGyroDwarfAction::Cannon;
			if (Variant == BomberVariant)
			{
				Chosen = FlownGyroDwarfAction::Bombs;
			}
			else if (Engaged != nullptr && NotFacing(Engaged))
			{
				// Mostly it turns to her first (the weights fill the draw: the cannon takes what turning leaves).
				const uint32 Draw = Random.Next() % static_cast<uint32>(TurnWeight + CannonWeight);
				Chosen = Draw <= static_cast<uint32>(TurnWeight) ? ObjectAction::Turn : FlownGyroDwarfAction::Cannon;
			}
			Request(Chosen);
			++Attacks;
			return true;
		}
		// Its attacks made, it leaves up and ahead (from the run's distance any class has, not its own parameter's).
		FMoveOrder Order;
		Order.bFollows = false;
		Order.Point = {FacingX * LeaveAhead + Body.Motion.Position[0], Body.Motion.Position[1] - LeaveAbove};
		Order.Walk = {Parameters.Float(Parameter::WalkSpeed), Parameters.Float(Parameter::WalkAcceleration),
			Parameters.Float(Parameter::WalkDeceleration)};
		Order.Run = {Parameters.Float(Parameter::RunSpeed), Parameters.Float(Parameter::RunAcceleration),
			Parameters.Float(Parameter::RunDeceleration)};
		Order.RunFrom = RunFrom();
		StartMove(Order);
		Request(FlownGyroDwarfAction::Leave);
		return true;
	}

	void FFlownGyroDwarf::ClassAction(uint16 Number)
	{
		switch (Number)
		{
		case FlownGyroDwarfAction::Cannon:
			if (CannonSteps())
			{
				EndAction(0);
			}
			break;
		case FlownGyroDwarfAction::Bombs:
			if (BombsSteps())
			{
				EndAction(0);
			}
			break;
		case FlownGyroDwarfAction::Leave:
			LeaveSteps();
			break;
		default:
			break;
		}
	}

	bool FFlownGyroDwarf::CannonSteps()
	{
		constexpr uint32 Level = 2;
		switch (Sequence.Steps()[1])
		{
		case 0:
		{
			if (Sequence.OnEntry(1, true))
			{
				// As it begins, the height whose way lies nearest hers (level with none to aim at).
				CannonHeight = 0;
				if (Engaged != nullptr)
				{
					const std::array<float, 2> Own = DamageCentre(), Hers = Engaged->DamageCentre();
					const std::array<float, 2> Off{NearerX(Own[0], Hers[0]) - Own[0], Hers[1] - Own[1]};
					const auto Along = [this, &Off](std::size_t Way)
					{
						return FacingX * CannonWays[Way][0] * Off[0] + Off[1] * CannonWays[Way][1];
					};
					const float Level0 = std::max(Along(0), -100000.0f), Level1 = Along(1);
					CannonHeight = std::max(Level1, Level0) < Along(2) ? 2 : (Level0 < Level1 ? 1 : 0);
				}
			}
			if (ChangeHeight(Level + 1, CannonHeight))
			{
				Sequence.SetStep(1, static_cast<uint16>(Sequence.Steps()[1] + 1));
			}
			return false;
		}
		case 1:
		{
			const int32 At = Elevation();
			if (AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, Aiming[At], Firing[At], -1, -1, -1, false))
			{
				return true;
			}
			if (ShotPointPosed())
			{
				if (const std::optional<std::array<float, 2>> Mouth = BoxCorner(MouthBox, 0))
				{
					const std::array<float, 2>& Way = CannonWays[static_cast<std::size_t>(CannonHeight)];
					LaunchShot(FlownGyroDwarfShot::Shell, *Mouth, {Way[0] * FacingX, Way[1]});
				}
			}
			return false;
		}
		default:
			return false;
		}
	}

	bool FFlownGyroDwarf::BombsSteps()
	{
		constexpr uint32 Level = 2;
		const int32 At = Elevation();
		if (AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, WindingUp[At], Lobbing[At], -1, -1, -1, false))
		{
			return true;
		}
		if (!ShotPointPosed())
		{
			return false;
		}
		const std::optional<std::array<float, 2>> Hatch = BoxCorner(MouthBox, 0);
		if (!Hatch)
		{
			return false;
		}
		// Its bombs, lobbed up ahead of it.
		const int32 Count = std::min(Parameters.Int(Parameter::BombCount), static_cast<int32>(std::size(BombWays)));
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const std::array<float, 2>& Way = BombWays[Index];
			if (FRefinedShot* Shot = LaunchShot(DwarfShot::StruckBomb, *Hatch, {Way[0] * FacingX, Way[1]}))
			{
				FDwarfBomb& Bomb = static_cast<FDwarfBomb&>(*Shot);
				Bomb.SetStartSpeed(Parameters.Float(Parameter::BombSpeed));
				Bomb.SetFuse(Parameters.Int(Parameter::BombFuse) + FuseStep * Index);
			}
		}
		return false;
	}

	void FFlownGyroDwarf::LeaveSteps()
	{
		// Gone at its point, or once above the view.
		if (WalkStep(2) || (Body.Motion.ContactFlags & Contact::AboveView) != 0)
		{
			EndTask();
		}
	}

	bool FFlownGyroDwarf::ChangeHeight(uint32 Level, int32 To)
	{
		const int32 From = Elevation();
		if (2 < To || From == To || Sequence.Steps()[Level] != 0)
		{
			return true;
		}
		if (Sequence.OnEntry(Level, true))
		{
			// From one height to another; asked from a height to level, its own remap turns the pose into a rise's.
			int32 Pose = -1;
			switch (From)
			{
			case 1:
				Pose = To == 2 ? 0xF8 : 0xC8;
				break;
			case 2:
				Pose = To == 1 ? 0xE1 : 0xC9;
				break;
			default:
				Pose = To == 2 ? 0xF7 : 0xE0;
				break;
			}
			ChangeAnimation(Pose);
		}
		if (!AnimationEnded())
		{
			return false;
		}
		SetElevation(To);
		return true;
	}
}
