#include "Simulation/Enemies/Myconid.h"

#include "Simulation/Enemies/MyconidParameters.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/StageCamera.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = MyconidParameter;

	namespace
	{
		/** Its keyframes' strike event. */
		constexpr uint32 StrikeEvent = 1u << 5;
		/** The box its fists and feet strike the ground at. */
		constexpr uint32 ShotBox = 3;
		/** Its giant's attacks: its punches (one fist, the other), mushroom punch, stamps (and the last), roll. */
		constexpr int32 PunchAttack = 0x3F9, MushroomPunchAttack = 0x3FE, StampAttack = 0x402,
			StampFinishAttack = 0x403, RollAttack = 0x406;
	}

	bool FMyconid::PunchSteps(uint32 Start, int32 Count)
	{
		constexpr uint32 Level = 1;
		const uint16 Step = Sequence.Steps()[Level];
		switch (Step)
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xA8);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Start < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 4);
			}
			return false;
		case 2:
			if (static_cast<uint32>(Parameters.Float(Parameter::PunchEnd)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			// Its last punch's recovery (by which fist threw it).
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(BodySprite.Animation != 0xAC ? 0xAA : 0xAD);
			}
			return AnimationEnded();
		default:
			// Fist after fist, the count of them, then its wait.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(BodySprite.Animation != 0xA9 ? 0xA9 : 0xAC);
			}
			AttackId = PunchAttack + (Step & 1);
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, Count <= static_cast<int32>(Step) - 3 ? 2 : static_cast<uint16>(Step + 1));
			}
			return false;
		}
	}

	bool FMyconid::MushroomPunchSteps(uint32 Start, int32 Count)
	{
		constexpr uint32 Level = 1;
		AttackId = MushroomPunchAttack;
		const int32 Every = static_cast<int32>(Parameters.Float(Parameter::PunchMushroomEvery));
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xB4);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Start < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			// Its fist into the ground: a row of mushrooms runs out ahead of it, of three kinds in turn.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xB5);
			}
			if (ShotPointPosed())
			{
				if (const auto Fist = BoxCorner(ShotBox, 0))
				{
					LaunchGroundRow(MyconidShot::RowMushroom, *Fist,
						Parameters.Float(Parameter::PunchMushroomApart) * FacingX,
						Parameters.Float(Parameter::PunchMushroomStep), 1.0f, 0.0f, Count, 0, Every, 0, nullptr, 3);
				}
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			// Until each mushroom of the row has come up.
			if (static_cast<float>(Count) * Parameters.Float(Parameter::PunchMushroomEvery)
				< static_cast<float>(Sequence.Ages()[Level]))
			{
				Sequence.SetStep(Level, 4);
			}
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xB6);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	void FMyconid::StampWaves(int32 Count)
	{
		const float Step = Parameters.Float(Parameter::StampWaveStep);
		for (uint32 Foot = 0; Foot < 2; ++Foot)
		{
			const auto Corner = BoxCorner(ShotBox, 0, Foot);
			if (!Corner)
			{
				continue;
			}
			const std::array<float, 2> Way{SideOf(Body.Motion.Position[0], (*Corner)[0]), 0.0f};
			if (LaunchGroundShot(MyconidShot::StampWave, *Corner, Way, 0, 1.0f, (*Corner)[1], Step) == nullptr)
			{
				continue;
			}
			LaunchGroundRow(MyconidShot::LandWave, *Corner, Parameters.Float(Parameter::StampWaveApart) * Way[0], Step,
				Parameters.Float(Parameter::StampWaveScale), -Parameters.Float(Parameter::StampWaveShrink), Count, 0,
				static_cast<int32>(Parameters.Float(Parameter::StampWaveEvery)), 1);
		}
	}

	bool FMyconid::StampSteps(uint32 Level, uint32 Start, int32 Count)
	{
		const uint16 Step = Sequence.Steps()[Level];
		switch (Step)
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xC6);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Start < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, Count < 1 ? 2 : 5);
			}
			return false;
		case 2:
			// The last stamp, its waves running further.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xC8);
			}
			AttackId = StampFinishAttack;
			AnimationRate = Parameters.Float(Parameter::StampFinishPace);
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 3);
			}
			if (ShotPointPosed())
			{
				StampWaves(static_cast<int32>(Parameters.Float(Parameter::StampWavesFinish)));
			}
			return false;
		case 3:
			if (static_cast<uint32>(Parameters.Float(Parameter::StampEnd)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 4);
			}
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xC9);
			}
			return AnimationEnded();
		default:
			// Stamp after stamp, the count of them, then the last.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xC7);
			}
			AttackId = StampAttack - (Step & 1);
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, static_cast<int32>(Step) - 4 < Count ? static_cast<uint16>(Step + 1) : 2);
			}
			if (ShotPointPosed())
			{
				StampWaves(static_cast<int32>(Parameters.Float(Parameter::StampWaves)));
			}
			return false;
		}
	}

	bool FMyconid::RollSteps(uint32 Start, int32 LeastFrames, int32 MostFrames)
	{
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xD2);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Start < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xD3);
			}
			if ((BodyEvents.Flags & StrikeEvent) != 0)
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
		{
			// Bounding on: at least its least frames; past them, until struck or past its target; at most its most.
			constexpr uint32 StruckContact = 1u << 25;
			const int32 Age = static_cast<int32>(Sequence.Ages()[Level]);
			bool bEnds = true;
			if (Age <= MostFrames)
			{
				if (LeastFrames < Age)
				{
					if ((Body.Motion.ContactFlags & StruckContact) == 0 && Engaged != nullptr
						&& Engaged->CanBeTargeted())
					{
						bEnds = NotFacing(Engaged);
					}
				}
				else
				{
					bEnds = false;
					Body.Motion.ContactFlags &= ~StruckContact;
				}
			}
			if (RollBounce(Level + 1, bEnds))
			{
				Sequence.SetStep(Level, 4);
			}
			return false;
		}
		case 4:
			// Rolling to a stop.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xD4);
			}
			Drag = 0.0f;
			KeepSpeedAcross(Parameters.Float(Parameter::RollSlowing), 0.0f);
			if (BodySprite.MainTrackTurnedBack() && std::fabs(VelocityX) < 0.1f)
			{
				Sequence.SetStep(Level, 5);
			}
			return false;
		case 5:
			return PlayToEnd(Level + 1, 0xD5);
		default:
			return false;
		}
	}

	bool FMyconid::RollBounce(uint32 Level, bool bEnds)
	{
		ObjectFlags[0] |= Object::Rising | Object::NoPush | Object::OwnMotion;
		AttackId = RollAttack;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// Sent up and on, until it comes down.
			float Down = Body.Ground.VerticalVelocity;
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Parameters.Float(Parameter::RollAcross) * FacingX;
				Down = -Parameters.Float(Parameter::RollUp);
				Body.Ground.VerticalVelocity = Down;
			}
			if (0.0f < Down)
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		}
		case 1:
			// Landed: the ground jolts, its landing's shot, then up again unless it is to end.
			if (!Grounded())
			{
				return false;
			}
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 1);
			}
			LaunchShot(MyconidShot::RollLanding, Body.Motion.Position, {FacingX, 0.0f});
			if (bEnds)
			{
				return true;
			}
			Sequence.SetStep(Level, 0);
			return false;
		default:
			return false;
		}
	}

	bool FMyconid::MushroomStampSteps(uint32 Start)
	{
		constexpr uint32 Level = 1;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xCB);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Start < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			// Its stamp: a mushroom bursts from the ground at its foot.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xCC);
			}
			AttackId = StampFinishAttack;
			AnimationRate = Parameters.Float(Parameter::StampFinishPace);
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 3);
			}
			if (ShotPointPosed())
			{
				if (const auto Foot = BoxCorner(ShotBox, 0))
				{
					LaunchGroundShot(MyconidShot::StampMushroom, *Foot, {FacingX, 0.0f}, 0, 1.0f, (*Foot)[1],
						Parameters.Float(Parameter::StampWaveStep));
				}
			}
			return false;
		case 3:
			if (static_cast<uint32>(Parameters.Float(Parameter::StampEnd)) < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 4);
			}
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0xCD);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}
}
