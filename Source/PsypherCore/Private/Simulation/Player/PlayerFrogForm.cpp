#include "Simulation/Player/RefinedPlayer.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;

	namespace
	{
		/** The body a curse changes her into: the common frog's. */
		constexpr int32 FrogType = 85, FrogVariant = 0;

		namespace Parameter
		{
			/** The frog's tongue: the speed its hop takes on and the share of it kept a frame; its gravity in the air. */
			constexpr std::size_t TongueSpeed = 426, TongueKeep = 427, AirTongueGravity = 428;
			/** Its leap: the frames held for each level, its lunges across and up by level, its gravities rising and
			 * falling, and its slowing across. */
			constexpr std::size_t LeapLevelTimes[] = {4304, 4305, 4306};
			constexpr std::size_t LeapAcross[] = {4311, 4313, 4315}, LeapUp[] = {4312, 4314, 4316};
			constexpr std::size_t LeapRiseGravity = 4317, LeapFallGravity = 4318, LeapSlowing = 4319;
			/** Its lift up, from the ground and in the air. */
			constexpr std::size_t UpLift = 443, AirUpLift = 444;
			/** Its dash: speed, frames, the share of its speed kept a frame, its hop, its gravities hopping and dashing;
			 * after it the share kept, struck or not, and its top speed as it strikes. */
			constexpr std::size_t DashSpeed = 437, DashFrames = 438, DashKeep = 439, DashHop = 440, DashHopGravity = 441,
				DashGravity = 442, DashKeepAfter = 283, DashKeepAfterStrike = 284, DashStrikeSpeed = 281;
		}

		/** The frog's attacks: its tongue on the ground and in the air, its lift up, its leap and its dash. */
		constexpr int32 TongueAttack = 200, UpAttack = 0xC9, LeapAttack = 0xCA, DashAttack = 0xCB;

		/** The frog's animations by request where they read nothing of her (-1: none). */
		struct FFrogPose
		{
			int32 Request, Animation;
		};
		constexpr FFrogPose FrogPoses[] = {
			{10000, 1}, {10001, 0x39}, {10002, 0xC}, {10003, 0xB}, {10004, 0xF}, {10017, 0x17}, {10018, 0x18},
			{10019, 0x1C}, {10020, 0x19}, {10021, 0x3B}, {10022, 0x3D}, {10023, 0x3E}, {10028, 0x3F}, {10029, 0x40},
			{10041, 0x1F}, {10050, 0x84}, {10051, 0x85}, {10058, 0x80}, {10059, 0x81}, {10060, 0x83}, {10061, 0x84},
			{10070, 0x49}, {10071, 0x4A}, {10072, 0x4B}, {10073, 0x4C}, {10074, 0x4D}, {10075, 0x4E}, {10076, 0x50},
			{10077, 0x51}, {10078, 0x52}, {10079, 0x4F}, {10080, 0x53}, {10081, 0x48}, {10082, 0x54}, {20001, 0x1A},
			{20003, 3}, {20004, 4}, {20005, 6}, {20007, 0x2B}, {20011, 0x30}, {20014, 0x30}, {20015, 7}, {20016, 8},
			{20018, 9}, {20019, 10}, {20020, 0x58}, {20025, 0x59}, {20026, 0x5A}, {20027, 0x5B}, {20028, 0x5C},
			{20029, 0x55}, {20030, 0x55}, {20031, 0x55}, {20032, 0x55}, {20036, 0x62}, {20037, 0x62}, {20038, 0x62},
			{20039, 0x62}, {20042, 0x63}, {20043, 0x63}, {20044, 0x64}, {20045, 0x64}, {20051, 0x42}, {20052, 0x43},
			{20053, 0x44}, {20054, 0x45}, {20055, 0x46}, {20056, 0x47},
		};
	}

	void FRefinedPlayer::SetFrogForm(bool bOn)
	{
		const FSpriteAnimationSet* Frog = Objects != nullptr ? Objects->BodyAnimations(FrogType, FrogVariant) : nullptr;
		WearBody(bOn && Frog != nullptr ? *Frog : Animations);
		if (!bOn && Objects != nullptr)
		{
			// What a frog was to eat in turn is let go of.
			Objects->Screens.Food.Clear();
			EndFoodInTurn();
		}
		if (bOn)
		{
			BecameFrog();
		}
		RaiseChangeSmoke();
		bFrogForm = bOn;
	}

	void FRefinedPlayer::CurseTakenUp()
	{
		SetFrogForm(true);
		if (Grounded())
		{
			EndAction(0);
			return;
		}
		KnockDown(-FacingX, 6, nullptr);
	}

	void FRefinedPlayer::EndLiftedFrogForm()
	{
		if (!bFrogForm || HasEffect(EffectKind::Curse))
		{
			return;
		}
		RaiseChangeSmoke();
		SetFrogForm(false);
		if (HitPoints == 0)
		{
			KnockDown(-FacingX, 6, nullptr);
			return;
		}
		EndAction(0);
	}

	int32 FRefinedPlayer::FrogAnimation(int32 Request)
	{
		const int16 Playing = BodySprite.Animation;
		switch (Request)
		{
		case 10005:
			if (static_cast<uint16>(Playing - 11) < 2)
			{
				return (Body.Motion.ContactFlags & Contact::CancelWindow) != 0 ? 0x11 : 0x10;
			}
			return 0x12;
		case 10016:
			if (IsCrouchAnimation())
			{
				return 0x15;
			}
			return Commands[CommandSlot::Jump].Repeats != 0 ? 0x16 : 0x14;
		case 10031:
			return !Grounded() ? 0x22 : (static_cast<uint16>(Playing - 0x22) < 3 ? 0x26 : 0x1D);
		case 10032:
			if (Grounded() && (Playing == 0x22 || Playing == 0x24))
			{
				return 0x26;
			}
			return Grounded() ? 0x1E : 0x23;
		case 10033:
			return Grounded() ? 0x20 : 0x24;
		case 10034:
			return Grounded() ? 0x21 : 0x25;
		case 20008:
			return Grounded() ? 0x2C : 0x2E;
		case 20009:
			return Grounded() ? 0x2D : 0x2E;
		case 20012:
			return Grounded() ? 0x31 : 0x33;
		case 20013:
			return Grounded() ? 0x32 : 0x33;
		case 20041:
			return Grounded() ? 0x56 : 0x57;
		default:
			break;
		}
		for (const FFrogPose& Pose : FrogPoses)
		{
			if (Pose.Request == Request)
			{
				return Pose.Animation;
			}
		}
		return -1;
	}

	int32 FRefinedPlayer::FrogFallAnimation()
	{
		return BodySprite.Animation == MapAnimation(10017) ? MapAnimation(10018) : MapAnimation(10019);
	}

	bool FRefinedPlayer::RunFrogAction(uint16 Number)
	{
		switch (Number)
		{
		case PlayerAction::GroundAttack: FrogTongue(); return true;
		case PlayerAction::AirAttack: FrogAirTongue(); return true;
		case PlayerAction::ChargedThrust: FrogLeap(); return true;
		case PlayerAction::RisingSlash: FrogUp(); return true;
		case PlayerAction::RunningCharge: FrogDash(); return true;
		default: return false;
		}
	}

	int32 FRefinedPlayer::FrogChargeLevel() const
	{
		const int32 First = static_cast<int32>(Parameters.Float(Parameter::LeapLevelTimes[0]));
		const int32 Second = static_cast<int32>(Parameters.Float(Parameter::LeapLevelTimes[1]));
		const int32 Third = static_cast<int32>(Parameters.Float(Parameter::LeapLevelTimes[2]));
		if (ChargeTicks < First)
		{
			return -1;
		}
		if (ChargeTicks < Second)
		{
			return 0;
		}
		return Third <= ChargeTicks ? 2 : 1;
	}

	void FRefinedPlayer::FrogTongue()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			FacingX = HeldDirection(FacingX);
			SetAnimation(0x55);
		}
		SetAttack(TongueAttack);
		ObjectFlags[0] |= Object::Landing;
		if (AnimationEnded())
		{
			EndAction(0);
			return;
		}
		const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
		ContinueGroundAttack(Commands[CommandSlot::GroundAttack].Repeats == 3, bStruck, bStruck);
		if (TakeLaunchEvent())
		{
			VelocityX = Parameters.Float(Parameter::TongueSpeed) * FacingX;
		}
		VelocityX = Keep(VelocityX, Parameters.Float(Parameter::TongueKeep));
	}

	void FRefinedPlayer::FrogAirTongue()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		Gravity = Parameters.Float(Parameter::AirTongueGravity);
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			FacingX = HeldDirection(FacingX);
			SetAnimation(0x62);
		}
		SetAttack(TongueAttack);
		ObjectFlags[0] |= Object::Landing;
		if (AnimationEnded())
		{
			EndAction(0);
			return;
		}
		const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
		ContinueAirAttack(Commands[CommandSlot::AirAttack].Repeats == 3, bStruck, bStruck);
		if (TakeLaunchEvent())
		{
			VelocityX = Parameters.Float(Parameter::TongueSpeed) * FacingX;
		}
		if (Grounded())
		{
			VelocityX = Keep(VelocityX, Parameters.Float(Parameter::TongueKeep));
		}
	}

	void FRefinedPlayer::FrogLeap()
	{
		ActionFlags |= 1u << 4;
		ObjectFlags[0] |= Object::OwnMotion;
		const bool bStarted = Sequence.OnEntry(0, true);
		if (bStarted)
		{
			Commands[CommandSlot::ChargedCrouchAttack].State |= Command::Held;
			Commands[CommandSlot::DiveAttack].State |= Command::Held;
		}
		HoldOutOfPlayUntilStrike(bStarted);
		SetAttack(LeapAttack);
		std::size_t Gravities = Parameter::LeapRiseGravity;
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				FacingX = HeldDirection(FacingX);
				SetAnimation(0x5D);
				// Its lunge by the level it was charged to; none past the levels.
				float Across = 0.0f, Up = 0.0f;
				const uint32 Level = static_cast<uint32>(ThrustLevel);
				if (Level < 4)
				{
					const std::size_t Index = Level < 2 ? 0 : Level - 1;
					Across = Parameters.Float(Parameter::LeapAcross[Index]);
					Up = Parameters.Float(Parameter::LeapUp[Index]);
				}
				VelocityX = Across * FacingX;
				Body.Ground.VerticalVelocity = Up;
			}
			else if (AnimationEnded())
			{
				Sequence.SetStep(1, 1);
			}
			else
			{
				ChangeAnimation(0x5D);
			}
			break;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x5E);
			}
			else if (0.0f <= Body.Ground.VerticalVelocity)
			{
				Sequence.SetStep(1, 2);
			}
			ChangeAnimation(0x5E);
			break;
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x5F);
			}
			else if (Grounded())
			{
				Sequence.SetStep(1, 3);
			}
			ChangeAnimation(0x5F);
			Gravities = Parameter::LeapFallGravity;
			break;
		case 3:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x60);
			}
			else if (AnimationEnded())
			{
				EndAction(0);
			}
			else
			{
				ChangeAnimation(0x60);
			}
			AskCommands(true, 0xA000039u, 2);
			return;
		default:
			return;
		}
		Gravity = Parameters.Float(Gravities);
		VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::LeapSlowing));
	}

	void FRefinedPlayer::FrogUp()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		SetAttack(UpAttack);
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			FacingX = HeldDirection(FacingX);
			SetAnimation(20041);
		}
		// Lifted at its pose's second window, higher from the air.
		const bool bFromGround = BodySprite.Animation == 0x56;
		if (Sequence.Steps()[2] == 0 && (Body.Motion.ContactFlags & Contact::SecondWindow) != 0)
		{
			Body.Ground.VerticalVelocity = Parameters.Float(bFromGround ? Parameter::UpLift : Parameter::AirUpLift);
			Sequence.SetStep(2, Sequence.Steps()[2] + 1);
		}
		if (AnimationEnded())
		{
			EndAction(bFromGround ? 0 : 4);
		}
	}

	void FRefinedPlayer::FrogDash()
	{
		const float Speed = Parameters.Float(Parameter::DashSpeed);
		const float Frames = Parameters.Float(Parameter::DashFrames);
		ObjectFlags[0] |= Object::OwnMotion | Object::Walking;
		// Its attack once the side attack has been counted.
		if (0 <= Commands[CommandSlot::SideAttack].Repeats % 3)
		{
			SetAttack(DashAttack);
		}
		const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
		if (Sequence.Steps()[1] == 1)
		{
			if (Sequence.OnEntry(1, true))
			{
				if (bStruck)
				{
					// Struck, it stops at no more than its strike's top speed.
					const float Length = std::sqrt(VelocityX * VelocityX
						+ Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity);
					const float Kept = std::min(Parameters.Float(Parameter::DashStrikeSpeed), Length);
					float AlongX = 0.0f, AlongY = 0.0f;
					if (1.1920929e-07f <= Length)
					{
						const float Inverse = 1.0f / Length;
						AlongX = Inverse * VelocityX;
						AlongY = Inverse * Body.Ground.VerticalVelocity;
					}
					VelocityX = Kept * AlongX;
					Body.Ground.VerticalVelocity = Kept * AlongY;
				}
				SetAnimation(BodySprite.Animation == MapAnimation(20042) ? 20044 : 20045);
			}
			const float Share = Parameters.Float(bStruck ? Parameter::DashKeepAfterStrike : Parameter::DashKeepAfter);
			VelocityX = Keep(VelocityX, Share);
			Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, Share);
			if (AnimationEnded())
			{
				EndAction(BodySprite.Animation == MapAnimation(20023) ? 1 : 0);
			}
		}
		else if (Sequence.Steps()[1] == 0)
		{
			Gravity = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				Commands[CommandSlot::SideAttack].State &= ~Command::Triggered;
				FacingX = HeldDirection(FacingX);
				SetAnimation(Grounded() ? 20042 : 20043);
			}
			if (Sequence.Steps()[2] == 1)
			{
				Gravity = Parameters.Float(Parameter::DashGravity);
				Drag = 0.0f;
				DampSpeed(Parameters.Float(Parameter::DashKeep), 0.0f);
				if (AnimationEnded() || static_cast<uint32>(static_cast<int32>(Frames)) <= Sequence.Ages()[2])
				{
					if (bStruck && Objects != nullptr)
					{
						Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 1);
						Objects->RequestHitStop(15);
					}
					Sequence.SetStep(1, 1);
					Sequence.StopRepeating = true;
				}
			}
			else if (Sequence.Steps()[2] == 0)
			{
				// A hop as it gathers itself, then off along the ground at the height of the enemy it chases.
				if (Sequence.OnEntry(2, true))
				{
					Body.Ground.VerticalVelocity = Parameters.Float(Parameter::DashHop);
				}
				Gravity = Parameters.Float(Parameter::DashHopGravity);
				VelocityX = Keep(VelocityX, 0.9f);
				if (TakeLaunchEvent())
				{
					if (const FRefinedObject* Chased = ChargeTarget())
					{
						const std::array<float, 2> Centre = DamageCentre();
						const std::array<float, 2> Its = Chased->DamageCentre();
						Body.Motion.Position[1] = (Body.Motion.Position[1] - Centre[1]) + Its[1];
					}
					DrawTurn = 0.0f;
					VelocityX = Speed * FacingX;
					Sequence.SetStep(2, Sequence.Steps()[2] + 1);
				}
			}
		}
		// Some frames in, the dash may give way to another, to the up attack or to the dash.
		if (Sequence.Ages()[1] < 10 || Sequence.Steps()[1] == 0)
		{
			return;
		}
		if (CommandReady(CommandSlot::SideAttack, 0) && TurnAsked(0))
		{
			ClearTriggers();
			Request(PlayerAction::RunningCharge);
		}
		else if (!AskCommands(true, 0x10u, bStruck ? 0 : 2) && !AskCommands(true, 0x8000000u, 2))
		{
			return;
		}
		DrawTurn = 0.0f;
		Body.Motion.ContactFlags |= Contact::SkipToMarker;
	}
}
