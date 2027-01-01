#include "Simulation/Player/Cornelius.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Simulation/Shots/CorneliusShots.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;

	namespace
	{
		namespace Parameter
		{
			/** The arc wheel: its leap across and up and its gravity, its roll's gravity, the stick's share of its speed,
			 * its least and most speed. */
			constexpr std::size_t WheelLeapX = 701, WheelLeapY = 702, WheelLeapGravity = 703, WheelGravity = 705,
				WheelSteer = 706, WheelLeast = 707, WheelMost = 708;
			/** The streak slash: its wind-up's rate, its dash across and its frames, its slowing dashing and finishing, the
			 * camera's lead ahead; its slashes' added length, height, scatter, first wait and interval, and least and most
			 * scale. */
			constexpr std::size_t SlashWindUpRate = 669, SlashAcross = 670, SlashFrames = 671, SlashSlowing = 672,
				SlashFinishSlowing = 673, SlashCameraLead = 674, SlashLength = 675, SlashHeight = 677,
				SlashScatter = 678, SlashFirstWait = 679, SlashInterval = 680, SlashLeastScale = 681,
				SlashMostScale = 682;
			/** The whirling blade: its frames, its whirlwind's scale, the stick's gain and the most speed across. */
			constexpr std::size_t WhirlFrames = 686, WhirlScale = 687, WhirlSteer = 688, WhirlMost = 689;
			/** The spiral claw: its lunge across and up and its gravity, its landing's drag, the stick's step up or down,
			 * its least and most, and its frames. */
			constexpr std::size_t ClawAcross = 718, ClawUp = 719, ClawGravity = 720, ClawLandingDrag = 721,
				ClawSteer = 722, ClawSteerLeast = 723, ClawSteerMost = 724, ClawFrames = 725;
			/** The reverse claw: its leap up and gravity and its frames; where it reappears from (behind and above), its
			 * dive across and down and its gravity, its landing's drag. */
			constexpr std::size_t ReverseLeapUp = 727, ReverseLeapGravity = 728, ReverseLeapFrames = 729,
				ReverseBehind = 730, ReverseAbove = 731, ReverseAcross = 732, ReverseDown = 733, ReverseGravity = 734,
				ReverseLandingDrag = 735;
			/** The spiral fall: its leap across and up and its gravity, its wait landed, its plunge. */
			constexpr std::size_t FallLeapX = 736, FallLeapY = 737, FallLeapGravity = 738, FallLanded = 739,
				FallPlunge = 740;
		}

		constexpr uint32 RunsThroughPauseFlag = 1u << 6;
		/** The body's keyframe event that moves a strike on from its gathering. */
		constexpr uint32 LaunchEvent = 1u << 5;
		/** The slash's cross slashes. */
		constexpr int32 CrossSlashShot = 0x83;
		/** The commands a spiral claw may be cut by: a jump and a dash; and the slashes that follow a whirling blade. */
		constexpr uint32 JumpOrDash = (1u << CommandSlot::Jump) | (1u << CommandSlot::Dash);
		constexpr uint32 UpOrSideAttack = (1u << CommandSlot::UpAttack) | (1u << CommandSlot::SideAttack);
	}

	void FCornelius::SpiralClaw()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[1] |= RunsThroughPauseFlag;
		SetAttack(0x160);
		const uint16 Step = Sequence.Steps()[1];
		const auto Next = [this, Step] { Sequence.SetStep(1, static_cast<uint16>(Step + 1)); };
		switch (Step)
		{
		case 0:
			// He gathers, the stage paused about him.
			if (Objects != nullptr)
			{
				Objects->Pause().Objects.Request(1);
			}
			ObjectFlags[0] |= Object::TwentyFour;
			ObjectFlags[1] |= Object1::AirAttacking;
			if (Sequence.OnEntry(1, true))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				SetAnimation(0xB0);
				ClawSteer = 0.0f;
			}
			if (AnimationEnded())
			{
				Next();
			}
			return;
		case 1:
		{
			if (Sequence.OnEntry(1, true))
			{
				VelocityX = Parameters.Float(Parameter::ClawAcross) * FacingX;
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::ClawUp);
				ClawSteer = 0.0f;
				SetAnimation(0xB2);
			}
			Gravity = Parameters.Float(Parameter::ClawGravity);
			Drag = 0.0f;
			DrawTurn = Simulation::VectorAngle({VelocityX, Body.Ground.VerticalVelocity}, FacingX, DrawTurn);
			// Up held lifts its flight a step a frame, down lowers it, each to its bound.
			const float SteerStep = Parameters.Float(Parameter::ClawSteer);
			const float Least = Parameters.Float(Parameter::ClawSteerLeast), Most = Parameters.Float(Parameter::ClawSteerMost);
			const FLogicalInputs& Inputs = *Current->Inputs;
			if (Inputs.Held(ELogicalInput::Up))
			{
				if (Least < ClawSteer)
				{
					const float Change = std::max(-SteerStep, Least - ClawSteer);
					ClawSteer += Change;
					if (Least <= ClawSteer)
					{
						Body.Ground.VerticalVelocity = Change + Body.Ground.VerticalVelocity;
					}
					else
					{
						ClawSteer = Least;
					}
				}
			}
			else if (Inputs.Held(ELogicalInput::Down) && ClawSteer < Most)
			{
				const float Change = std::min(SteerStep, Most - ClawSteer);
				ClawSteer += Change;
				if (Grounded() && 0.0f < Body.Ground.VerticalVelocity)
				{
					ClawSteer = 0.0f;
					Body.Ground.VerticalVelocity = 0.0f;
				}
				if (ClawSteer <= Most)
				{
					Body.Ground.VerticalVelocity = Change + Body.Ground.VerticalVelocity;
				}
				else
				{
					ClawSteer = Most;
				}
			}
			// A jump or a dash cuts it; pressed and refused, they still end it.
			if (!AskCommands(true, JumpOrDash, 0)
				&& (Inputs.Pressed(ELogicalInput::Jump) || Inputs.Pressed(ELogicalInput::DashTap)))
			{
				Next();
			}
			if (static_cast<uint32>(Parameters.Int(Parameter::ClawFrames)) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, static_cast<uint16>(Sequence.Steps()[1] + 1));
			}
			return;
		}
		case 2:
			ActionFlags &= ~Action::Quiet;
			if (Sequence.OnEntry(1, true))
			{
				Drag = Parameters.Float(Parameter::ClawLandingDrag);
				SetAnimation(0xB3);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			FinishSkill();
			return;
		default:
			return;
		}
	}

	void FCornelius::ReverseClaw()
	{
		Gravity = 0.0f;
		ObjectFlags[0] |= Object::Rising | Object::OwnMotion;
		ObjectFlags[1] |= RunsThroughPauseFlag;
		const float Left = Objects != nullptr ? Objects->Camera().Left() : 0.0f;
		const float Right = Objects != nullptr ? Objects->Camera().Right() : 0.0f;
		const float LeapFrames = Parameters.Float(Parameter::ReverseLeapFrames);
		const uint16 Step = Sequence.Steps()[1];
		const auto Next = [this, Step] { Sequence.SetStep(1, static_cast<uint16>(Step + 1)); };
		const auto Leaping = [this]
		{
			// Leaping out of the view, the stage paused about him, out of play and passed through.
			if (Objects != nullptr)
			{
				Objects->Pause().Objects.Request(1);
			}
			ObjectFlags[1] |= RunsThroughPauseFlag | Object1::AirAttacking;
			ObjectFlags[0] |= Object::Sixteen | Object::NoPush;
		};
		const auto Seen = [this](float X) { return Objects != nullptr ? Objects->NearerTheView(X) : X; };
		switch (Step)
		{
		case 0:
		{
			Drag = 0.0f;
			Leaping();
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xB4);
			}
			// Up and across to the view's edge ahead in the leap's frames.
			const float Up = Parameters.Float(Parameter::ReverseLeapUp);
			const float X = Seen(Body.Motion.Position[0]);
			const float Edge = 0.0f < FacingX ? Right : Left;
			VelocityX = (Edge - X) / static_cast<float>(static_cast<int32>(LeapFrames));
			Body.Ground.VerticalVelocity = Up;
			Next();
			return;
		}
		case 1:
		{
			Leaping();
			Gravity = Parameters.Float(Parameter::ReverseLeapGravity);
			Drag = 0.0f;
			ActionFlags |= Action::HoldsCamera;
			// Kept within the view.
			const float X = Seen(Body.Motion.Position[0]);
			if (X < Left)
			{
				Body.Motion.Position[0] = Left;
			}
			if (Right < X)
			{
				Body.Motion.Position[0] = Right;
			}
			if (Sequence.Ages()[1] < static_cast<uint32>(static_cast<int32>(LeapFrames)))
			{
				return;
			}
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
			Next();
			return;
		}
		case 2:
			// Turned about at the edge.
			ActionFlags |= Action::HoldsCamera;
			ObjectFlags[0] |= Object::NoPush;
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
			Drag = 0.0f;
			Gravity = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				FacingX = -FacingX;
				SetAnimation(0xB5);
			}
			if (AnimationEnded())
			{
				Next();
			}
			return;
		case 3:
			// The dive back across from behind and above, its strike stronger once it has struck.
			Drag = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				Body.Motion.Position[0] = Parameters.Float(Parameter::ReverseBehind) * FacingX + Body.Motion.Position[0];
				Body.Motion.Position[1] = Parameters.Float(Parameter::ReverseAbove) + Body.Motion.Position[1];
				Body.Motion.ContactFlags &= ~Contact::Struck;
				VelocityX = Parameters.Float(Parameter::ReverseAcross) * FacingX;
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::ReverseDown);
				SetAnimation(0xB6);
			}
			DrawTurn = Simulation::VectorAngle({VelocityX, Body.Ground.VerticalVelocity}, FacingX, DrawTurn);
			SetAttack((Body.Motion.ContactFlags & Contact::Struck) != 0 ? 0x16A : 0x165);
			Gravity = Parameters.Float(Parameter::ReverseGravity);
			if (Grounded())
			{
				Next();
			}
			return;
		case 4:
			ActionFlags &= ~Action::Quiet;
			if (Sequence.OnEntry(1, true))
			{
				Drag = Parameters.Float(Parameter::ReverseLandingDrag);
				SetAnimation(0xB7);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			FinishSkill();
			return;
		default:
			return;
		}
	}

	void FCornelius::SpiralFall()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		ObjectFlags[1] |= RunsThroughPauseFlag;
		SetAttack(0x16F);
		const uint16 Step = Sequence.Steps()[1];
		switch (Step)
		{
		case 0:
			// From the ground he leaps first; in the air he plunges at once.
			Sequence.SetStep(1, Grounded() ? 1 : 2);
			break;
		case 1:
			Drag = 0.0f;
			if (Objects != nullptr)
			{
				Objects->Pause().Objects.Request(1);
			}
			ObjectFlags[1] |= RunsThroughPauseFlag;
			ObjectFlags[0] |= Object::Sixteen;
			if (Sequence.OnEntry(2, true))
			{
				VelocityX = Parameters.Float(Parameter::FallLeapX) * FacingX;
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::FallLeapY);
				SetAnimation(0xB8);
			}
			Gravity = Parameters.Float(Parameter::FallLeapGravity);
			if (0.0f < Body.Ground.VerticalVelocity)
			{
				// At the top of the leap.
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			break;
		case 2:
			if (Sequence.Steps()[2] == 1)
			{
				if (Grounded())
				{
					Sequence.SetStep(1, static_cast<uint16>(Step + 1));
				}
			}
			else if (Sequence.Steps()[2] == 0)
			{
				// It hangs, slowing, until its plunge.
				if (Sequence.OnEntry(2, true))
				{
					SkillStartY = Body.Motion.Position[1];
					Body.Motion.ContactFlags &= ~Contact::Struck;
					VelocityX = 0.0f;
					SetAnimation(0xB9);
				}
				if ((BodyEvents.Flags & LaunchEvent) == 0)
				{
					DampSpeed(0.98f, 0.0f);
				}
				else
				{
					VelocityX = 0.0f;
					Body.Ground.VerticalVelocity = Parameters.Float(Parameter::FallPlunge);
					Sequence.SetStep(2, static_cast<uint16>(Sequence.Steps()[2] + 1));
				}
			}
			break;
		case 3:
			if (static_cast<uint32>(Parameters.Int(Parameter::FallLanded)) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			break;
		case 4:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xBA);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			FinishSkill();
			break;
		default:
			break;
		}
		// Each strike jolts the view across.
		if ((Body.Motion.ContactFlags & Contact::Struck) != 0)
		{
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.Queue(ECameraShakeAxis::Horizontal, {-4.0f, 4.0f, 2.0f, 1.0f, 4});
			}
			Body.Motion.ContactFlags &= ~Contact::Struck;
		}
	}

	void FCornelius::ArcWheel()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		const uint16 Step = Sequence.Steps()[1];
		switch (Step)
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x98);
			}
			Gravity = Parameters.Float(Parameter::WheelLeapGravity);
			if (!AnimationEnded())
			{
				return;
			}
			VelocityX = Parameters.Float(Parameter::WheelLeapX) * FacingX;
			Body.Ground.VerticalVelocity = Parameters.Float(Parameter::WheelLeapY);
			Sequence.SetStep(1, 1);
			return;
		case 1:
		{
			// Rolling down, the stick held slowing it (the way he faces) within its least and most speed.
			SetAttack(0x121);
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x99);
			}
			const float Held = std::fabs(HeldDirection(0.0f));
			VelocityX = Held * Parameters.Float(Parameter::WheelSteer) * FacingX + VelocityX;
			const float Least = Parameters.Float(Parameter::WheelLeast), Most = Parameters.Float(Parameter::WheelMost);
			if (std::fabs(VelocityX) < Least)
			{
				VelocityX = VelocityX < 0.0f ? -Least : Least;
			}
			VelocityX = ClampMagnitude(VelocityX, Most);
			Gravity = Parameters.Float(Parameter::WheelGravity);
			if (Grounded() && 0.0f <= Body.Ground.VerticalVelocity)
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			return;
		}
		case 2:
			// Landed, shaking the view each frame its finish plays.
			ActionFlags &= ~Action::Quiet;
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 1);
			}
			SetAttack(0x126);
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x9A);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			FinishSkill();
			return;
		default:
			return;
		}
	}

	void FCornelius::StreakSlash()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		CameraTracking.SnapHorizontal = true;
		Drag = 0.0f;
		const uint16 Step = Sequence.Steps()[1];
		switch (Step)
		{
		case 0:
			ObjectFlags[0] |= Object::Sixteen;
			AnimationRate = Parameters.Float(Parameter::SlashWindUpRate);
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xA2);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			return;
		case 1:
		{
			// The dash, out of play, through the bodies it passes, the camera leading behind him.
			ObjectFlags[0] |= Object::Sixteen;
			SetAttack(0x150);
			ObjectFlags[0] |= Object::NoPush;
			if (!Sequence.OnEntry(1, true))
			{
				VelocityX = Keep(VelocityX, Parameters.Float(Parameter::SlashSlowing));
			}
			else
			{
				SlashCameraTarget = Parameters.Float(Parameter::SlashCameraLead) * FacingX;
				SlashStart = Body.Motion.Position;
				VelocityX = Parameters.Float(Parameter::SlashAcross) * FacingX;
				SetAnimation(0xA3);
			}
			std::array<float, 2>& Offset = CameraTracking.Offset;
			Offset[0] = (SlashCameraTarget - Offset[0]) * 0.15f + Offset[0];
			Offset[1] = (0.0f - Offset[1]) * 0.15f + Offset[1];
			if (static_cast<uint32>(Parameters.Int(Parameter::SlashFrames)) <= Sequence.Ages()[1])
			{
				if ((Body.Motion.ContactFlags & Contact::Struck) != 0 && Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 1);
					Objects->RequestHitStop(15);
				}
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			return;
		}
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xA4);
				RaiseChargeTrail(DrawTurn * 0.017453292f);
				LooseCrossSlashes();
			}
			VelocityX = Keep(VelocityX, Parameters.Float(Parameter::SlashFinishSlowing));
			if (AnimationEnded())
			{
				EndAction(0);
			}
			FinishSkill();
			return;
		default:
			return;
		}
	}

	void FCornelius::LooseCrossSlashes()
	{
		const FSkillRecord* Record = AbilityRecord(CorneliusSkill::StreakSlash);
		const int32 Count = Record != nullptr ? Record->Values[0] : 0;
		if (Count <= 0)
		{
			return;
		}
		// Strewn along the way back to where the dash began, and a length further, each a little above or below its
		// line and a little later than the last.
		const float Across = Body.Motion.Position[0] - NearerX(Body.Motion.Position[0], SlashStart[0]);
		const float Down = Body.Motion.Position[1] - SlashStart[1];
		const float Length = std::sqrt(Across * Across + Down * Down);
		const float Added = Parameters.Float(Parameter::SlashLength);
		const float Height = Parameters.Float(Parameter::SlashHeight);
		const float Scatter = Parameters.Float(Parameter::SlashScatter);
		const float LeastScale = Parameters.Float(Parameter::SlashLeastScale);
		const float MostScale = Parameters.Float(Parameter::SlashMostScale);
		const float FirstWait = Parameters.Float(Parameter::SlashFirstWait);
		const float Interval = Parameters.Float(Parameter::SlashInterval);
		float StepX = 0.0f, StepY = 0.0f;
		if (1.1920929e-07f <= Length)
		{
			const float Share = static_cast<float>(static_cast<int32>(
				static_cast<float>(static_cast<int32>(Added) + static_cast<int32>(Length)) / static_cast<float>(Count)))
				/ Length;
			StepX = Share * Across;
			StepY = Share * Down;
		}
		int32 Delay = static_cast<int32>(FirstWait);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			std::array<float, 2> Place{static_cast<float>(Index) * StepX + SlashStart[0],
				static_cast<float>(Index) * StepY + SlashStart[1]};
			const int32 Offset = Combat::RandomBelow(Random, static_cast<int32>(Scatter));
			const float Side = static_cast<float>(((Index * 2) & 2) - 1);
			Place[1] = static_cast<float>(Offset) * Side + static_cast<float>(static_cast<int32>(Height)) + Place[1];
			if (FRefinedShot* Slash = LaunchShot(CrossSlashShot, Place, {FacingX, 0.0f}, Delay))
			{
				const float Scale = Combat::RandomBetween(Random, LeastScale, MostScale);
				Slash->SetScale({Scale, Scale});
			}
			Delay += static_cast<int32>(Interval);
		}
	}

	void FCornelius::WhirlingBlade()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush | Object::Rising;
		const uint16 Step = Sequence.Steps()[1];
		switch (Step)
		{
		case 0:
			// A whirlwind about him.
			if (Sequence.OnEntry(1, true))
			{
				DirectionOverride = 0.0f;
				EndHeldShot();
				HeldShot = LaunchShot(CorneliusShot::Whirlwind, Body.Motion.Position, {FacingX, 0.0f});
				if (HeldShot != nullptr)
				{
					HeldShot->SetScale({Parameters.Float(Parameter::WhirlScale), HeldShot->BodyScale()[1]});
				}
				SetAnimation(0x93);
			}
			Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			break;
		case 1:
		{
			// Steered across while it lasts.
			const float Held = HeldDirection(0.0f);
			VelocityX = ClampMagnitude(Parameters.Float(Parameter::WhirlSteer) * Held + VelocityX,
				Parameters.Float(Parameter::WhirlMost));
			if (static_cast<uint32>(Parameters.Int(Parameter::WhirlFrames)) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			break;
		}
		case 2:
			// Its finish: the whirlwind swells and strikes; the slashes may follow at once.
			if (Sequence.OnEntry(1, true))
			{
				if (HeldShot != nullptr && HeldShot->Kind() == CorneliusShot::Whirlwind)
				{
					static_cast<FCorneliusWhirlwind*>(HeldShot)->Finish({0.1f, 0.0f}, {2.0f, 0.0f}, 120);
				}
				SetAnimation(0x96);
			}
			if (AnimationEnded())
			{
				EndHeldShot();
				EndAction(0);
			}
			ActionFlags &= ~Action::Quiet;
			AskCommands(true, UpOrSideAttack, 0);
			FinishSkill();
			break;
		default:
			break;
		}
		FollowHeldShot(Body.Motion.Position);
	}

	void FCornelius::FollowHeldShot(std::array<float, 2> Place)
	{
		if (HeldShot != nullptr)
		{
			HeldShot->Body.Motion.Position = Place;
		}
	}

	void FCornelius::EndHeldShot()
	{
		if (HeldShot != nullptr)
		{
			HeldShot->EndTask();
			HeldShot = nullptr;
		}
	}
}
