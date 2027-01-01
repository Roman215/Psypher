#include "Simulation/Player/Cornelius.h"

#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"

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
			/** The upper slash: his drift across falling (every character's), his fall's gravity after its pause, the
			 * frames before its fall attack may follow, his lift on the ground and in the air, his gravities rising and
			 * falling once it has struck. */
			constexpr std::size_t UpperDrift = 297, UpperFallGravity = 302, UpperFallAttackWait = 804, UpperLift = 805,
				UpperAirLift = 806, UpperRiseGravity = 807, UpperStruckGravity = 808;
			/** The dash attack in the air: its speed across and up, its gravity, the frames before it may turn. */
			constexpr std::size_t LeapAcross = 767, LeapUp = 768, LeapGravity = 769, LeapTurnWait = 774;
			/** The rolling slash: its animation's rate rolling, its start across and up, its gain and limit across, its
			 * slowing as it starts, its gravities rising and falling, and the hit stops of its first and third rolls. */
			constexpr std::size_t RollRate = 779, RollStartAcross = 780, RollStartUp = 781, RollGain = 782,
				RollLimit = 783, RollStartSlowing = 784, RollRiseGravity = 785, RollFallGravity = 786, RollStop = 788,
				RollLastStop = 789;
			/** The plunge: its first rise, the frames it hangs, its fall's speed. */
			constexpr std::size_t PlungeRise = 809, PlungeHang = 810, PlungeFall = 811;
			/** The helicopter spin: the most speed up it starts with. */
			constexpr std::size_t SpinRiseLimit = 648;
			/** The hop: its least speed across and up from a bound, its steering's gain, most and least. */
			constexpr std::size_t HopAcross = 649, HopUp = 650, HopSteerGain = 651, HopSteerMost = 652,
				HopSteerLeast = 653;
			/** The streak saber: its wind-up's rate, its dash across and its frames, its slowing dashing and finishing. */
			constexpr std::size_t SaberWindUpRate = 664, SaberAcross = 665, SaberFrames = 666, SaberSlowing = 667,
				SaberFinishSlowing = 668;
		}

		/** The helicopter spin's gravity, rising and falling. */
		constexpr float SpinGravity[] = {0.02f, 0.4f};

		/** The charged leap's attacks by step for its charge's levels 0, 1 and 2 (and higher). */
		constexpr int32 LeapAttacks[3][4] = {{0xE4, 0xE5, 0xE6, 0xE7}, {0xE8, 0xE9, 0xEA, 0xEB}, {0xEC, 0xED, 0xEE, 0xEF}};
	}

	void FCornelius::ChargedLeap()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		if (Sequence.OnEntry(0, true))
		{
			Commands[CommandSlot::ChargedCrouchAttack].State |= Command::Held;
			Commands[CommandSlot::DiveAttack].State |= Command::Held;
		}
		const int32 Level = ThrustLevel;
		const int32 (&Attacks)[4] = LeapAttacks[Level == 1 ? 1 : (Level == 0 ? 0 : 2)];
		const int32 FirstAnimation = 0x52 + Level * 3;
		const uint32 Age = Sequence.Ages()[1];
		switch (Sequence.Steps()[1])
		{
		case 0:
			// Crouched, then a lunge forward from its thirtieth frame, steered by the held direction.
			SetAttack(Attacks[0]);
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(FirstAnimation);
			}
			if (Age == 30)
			{
				VelocityX = FacingX * 10.0f;
			}
			if (29 < Sequence.Ages()[1])
			{
				VelocityX = HeldDirection(FacingX) * std::fabs(VelocityX);
				Drag = 0.0f;
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			// The leap up: steered for five frames, then turned once and thrown up.
			SetAttack(Attacks[1]);
			Drag = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(FirstAnimation + 1);
			}
			Gravity = 4.0f;
			if (Age < 6)
			{
				VelocityX = HeldDirection(FacingX) * std::fabs(VelocityX);
			}
			else if (Age == 6)
			{
				FacingX = HeldDirection(FacingX);
				VelocityX = FacingX * std::fabs(VelocityX);
				Body.Ground.VerticalVelocity = -65.0f;
			}
			else if (0.0f <= Body.Ground.VerticalVelocity)
			{
				Sequence.SetStep(1, 2);
			}
			break;
		case 2:
			FacingX = HeldDirection(FacingX);
			ObjectFlags[0] |= Object::TwentyFour;
			if (9 < Age)
			{
				Sequence.SetStep(1, 3);
			}
			break;
		case 3:
			// The plunge: straight down, drifting ahead at 5 unless a direction is held (then at 1 its way, by his
			// facing), until he lands, which shakes the view.
			SetAttack(Attacks[2]);
			if (Sequence.OnEntry(1, true))
			{
				Body.Ground.VerticalVelocity = 105.0f;
				VelocityX = FacingX * 0.0f;
				VelocityX = HeldDirection(5.0f) * FacingX + VelocityX;
			}
			Gravity = 0.0f;
			if (Grounded() && 0.0f <= Body.Ground.VerticalVelocity)
			{
				if (Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 2);
				}
				Sequence.SetStep(1, 4);
			}
			break;
		case 4:
			SetAttack(Attacks[3]);
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(FirstAnimation + 2);
				VelocityX = 0.0f;
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			break;
		default:
			break;
		}
	}

	void FCornelius::UpperSlash()
	{
		ObjectFlags[0] |= Object::Walking;
		VelocityX = Keep(VelocityX, 0.9f);
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			Commands[CommandSlot::UpAttack].State |= Command::Held;
			FacingX = HeldDirection(FacingX);
			SetAnimation(Grounded() ? 0x41 : 0x42);
		}
		ObjectFlags[0] |= Object::OwnMotion;
		const auto Drift = [this]
		{
			FacingX = HeldDirection(FacingX);
			VelocityX = Parameters.Float(Parameter::UpperDrift) * HeldDirection(0.0f) + VelocityX;
		};
		switch (Sequence.Steps()[2])
		{
		case 0:
			// From the thirteenth frame of its animation he is thrown up from where he stands, which his strikes
			// launch their targets by.
			SetAttack(0xF0);
			if (BodySprite.Time < 13.0f)
			{
				return;
			}
			BodyEvents.Flags &= ~1u;
			VelocityX = ClampMagnitude(VelocityX, 5.0f);
			LaunchPoint = Body.Motion.Position;
			Body.Ground.VerticalVelocity = Parameters.Float(Grounded() ? Parameter::UpperLift : Parameter::UpperAirLift);
			Sequence.SetStep(2, 1);
			return;
		case 1:
			if (BodySprite.Animation == 0x42)
			{
				SetAttack(0xF1);
			}
			else if (BodySprite.Animation == 0x41)
			{
				SetAttack(0xF0);
			}
			if (Body.Ground.VerticalVelocity <= 0.0f)
			{
				Gravity = Parameters.Float(Parameter::UpperRiseGravity);
				HomeOnTarget(-1.0f, false, true);
			}
			else
			{
				if ((Body.Motion.ContactFlags & Contact::Struck) != 0)
				{
					Gravity = Parameters.Float(Parameter::UpperStruckGravity);
				}
				Sequence.SetStep(2, 2);
			}
			if (44 < Sequence.Ages()[2] && AskCommands(true, 0x20u, 0))
			{
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
			}
			Drift();
			if ((static_cast<uint32>(Parameters.Int(Parameter::UpperFallAttackWait)) <= Sequence.Ages()[2]
					&& AskCommands(true, 0x40u, 0))
				|| !Grounded() || Body.Ground.VerticalVelocity < 0.0f)
			{
				return;
			}
			EndAction(0);
			return;
		case 2:
			// Past its top it hangs ten frames (unless it struck), then falls.
			if (Sequence.Ages()[2] < 10)
			{
				if ((Body.Motion.ContactFlags & Contact::Struck) == 0)
				{
					Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.1f);
					Gravity = 0.0f;
				}
			}
			else
			{
				Gravity = Parameters.Float(Parameter::UpperFallGravity);
			}
			Drift();
			if (AskCommands(true, 0x7Fu, 0))
			{
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
				return;
			}
			if (Sequence.Steps()[3] == 0 && AnimationEnded())
			{
				ChangeAnimation(MapAnimation(10019));
				Sequence.SetStep(3, 1);
			}
			if (!Grounded() || Body.Ground.VerticalVelocity < 0.0f)
			{
				AskCommands(true, 0x9FFFFFFBu, 0);
				return;
			}
			ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
			EndAction(2);
			return;
		default:
			return;
		}
	}

	void FCornelius::DashAttack()
	{
		// Whether square has stayed held since it began (his teleport goes on while it has).
		if (Sequence.OnEntry(0, true))
		{
			bTeleportHeld = true;
		}
		if (!Current->Inputs->Held(ELogicalInput::Square))
		{
			bTeleportHeld = false;
		}
		ObjectFlags[0] |= Object::OwnMotion;
		if (PoweredUp())
		{
			ObjectFlags[0] |= Object::NoPush;
		}
		const uint16 Step = Sequence.Steps()[1];
		switch (Step)
		{
		case 0:
			if (PoweredUp())
			{
				Sequence.SetStep(1, 4);
				return;
			}
			Sequence.SetStep(1, Grounded() ? 1 : 2);
			return;
		case 1:
			GroundRoll();
			return;
		case 2:
			AirLeap();
			return;
		case 3:
			// The leap's landing: its animation, then any command, and it ends.
			if (Sequence.OnEntry(1, true))
			{
				DrawTurn = 0.0f;
				SetAnimation(0x4A);
			}
			VelocityX = Keep(VelocityX, 0.5f);
			AskCommands(true, 0x8FFFFFDFu, 0);
			EndAction(0);
			return;
		case 4:
		case 5:
		case 6:
		case 7:
			Teleport(Step);
			return;
		default:
			return;
		}
	}

	void FCornelius::GroundRoll()
	{
		switch (Sequence.Steps()[2])
		{
		case 0:
		{
			float Rise = Body.Ground.VerticalVelocity;
			if (!Sequence.OnEntry(2, true))
			{
				VelocityX = Keep(VelocityX, Parameters.Float(Parameter::RollStartSlowing));
			}
			else
			{
				FacingX = HeldDirection(FacingX);
				Commands[CommandSlot::Jump].State |= Command::Held;
				EntrySpeed = std::fabs(VelocityX);
				constexpr int32 RollAnimations[] = {0x62, 0x65, 0x68};
				if (static_cast<uint32>(RollChain) < 3u)
				{
					SetAnimation(RollAnimations[RollChain]);
				}
				VelocityX = Parameters.Float(Parameter::RollStartAcross) * FacingX;
				Rise = Parameters.Float(Parameter::RollStartUp);
				Body.Ground.VerticalVelocity = Rise;
			}
			Gravity = Parameters.Float(0.0f <= Rise ? Parameter::RollFallGravity : Parameter::RollRiseGravity);
			VelocityX = ClampMagnitude(Parameters.Float(Parameter::RollGain) * FacingX + VelocityX,
				Parameters.Float(Parameter::RollLimit));
			const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
			if (Sequence.Steps()[3] == 1)
			{
				if (!bStruck)
				{
					constexpr int32 RollAttacks[] = {0xF6, 0xF7, 0xF8};
					if (static_cast<uint32>(RollChain) < 3u)
					{
						SetAttack(RollAttacks[RollChain]);
					}
					AnimationRate = Parameters.Float(Parameter::RollRate);
				}
				else
				{
					// Its strike jolts the view across and stops the play a moment, the third roll's hardest.
					int32 Stop = 10;
					if (RollChain == 2)
					{
						if (Objects != nullptr)
						{
							Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 2);
						}
						Stop = static_cast<int32>(Parameters.Float(Parameter::RollLastStop));
					}
					else if (static_cast<uint32>(RollChain) < 2u)
					{
						if (Objects != nullptr)
						{
							Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 1);
						}
						Stop = static_cast<int32>(Parameters.Float(Parameter::RollStop));
					}
					if (Objects != nullptr)
					{
						Objects->RequestHitStop(Stop);
					}
					Body.Motion.ContactFlags &= ~Contact::Struck;
					Sequence.SetStep(3, 2);
				}
			}
			else if (Sequence.Steps()[3] == 0)
			{
				Sequence.SetStep(3, 1);
			}
			if (AnimationEnded() || (Body.Motion.ContactFlags & Contact::Struck) != 0)
			{
				Sequence.SetStep(2, 1);
			}
			return;
		}
		case 1:
			switch (Sequence.Steps()[3])
			{
			case 0:
				Sequence.SetStep(3, Grounded() ? 4 : 1);
				break;
			case 1:
				if (Sequence.OnEntry(3, true))
				{
					SetAnimation(BodySprite.Animation + 2);
				}
				if (AnimationEnded())
				{
					EndAction(0);
				}
				break;
			case 3:
				if (Sequence.OnEntry(3, true))
				{
					SetAnimation(10020);
				}
				if (Grounded())
				{
					Sequence.SetStep(2, 2);
				}
				break;
			case 4:
				if (Sequence.OnEntry(3, true))
				{
					SetAnimation(BodySprite.Animation + 1);
				}
				if (AnimationEnded())
				{
					Sequence.SetStep(2, 2);
				}
				break;
			default:
				break;
			}
			// Landed (or striking), square again rolls once more, up to the third.
			if ((Grounded() || (Body.Motion.ContactFlags & Contact::Struck) != 0) && RollChain < 2
				&& AskCommands(false, 0x20u, 4))
			{
				RollChain = std::min(RollChain + 1, 2);
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
				Sequence.SetStep(2, 0);
			}
			return;
		case 2:
			EndAction(0);
			return;
		case 3:
			if (!AnimationEnded())
			{
				AskCommands(true, 0x8FFFFFDFu, 0);
				return;
			}
			EndAction(0);
			return;
		default:
			return;
		}
	}

	void FCornelius::AirLeap()
	{
		if (Sequence.OnEntry(1, true))
		{
			DrawTurn = 0.0f;
			Commands[CommandSlot::Jump].State |= Command::Held;
			EntrySpeed = std::fabs(VelocityX);
			SetAnimation(0x49);
			VelocityX = Parameters.Float(Parameter::LeapAcross) * FacingX;
			Body.Ground.VerticalVelocity = Parameters.Float(Parameter::LeapUp);
		}
		Gravity = Parameters.Float(Parameter::LeapGravity);
		constexpr int32 AirLeapAttacks[] = {0xF9, 0xFA, 0xFB};
		const int32 Turn = Commands[CommandSlot::SideAttack].Repeats % 3;
		if (0 <= Turn)
		{
			SetAttack(AirLeapAttacks[Turn]);
		}
		// He may turn back once it has gone a while, rising again if he was falling.
		if (TurnAsked(0) && static_cast<uint32>(Parameters.Float(Parameter::LeapTurnWait)) <= Sequence.Ages()[1])
		{
			FacingX = -FacingX;
			VelocityX = -VelocityX;
			if (0.0f <= Body.Ground.VerticalVelocity)
			{
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::LeapUp);
			}
		}
		if (3 < Sequence.Ages()[1])
		{
			if (Grounded() && 0.0f <= Body.Ground.VerticalVelocity)
			{
				Sequence.SetStep(1, 3);
			}
			if (39 < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 3);
			}
			AskCommands(true, 0x8FFFFE8Du, 0);
		}
	}

	void FCornelius::Plunge()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		Gravity = 0.0f;
		SetAttack(0xF2);
		if (Body.Ground.VerticalVelocity < 0.0f)
		{
			ObjectFlags[0] |= Object::NearFallStart;
		}
		switch (Sequence.Steps()[1])
		{
		case 0:
			// A little rise, held a while.
			if (Sequence.OnEntry(1, true))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::PlungeRise);
			}
			if (static_cast<uint32>(Parameters.Float(Parameter::PlungeHang)) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			// Turned to the nearest enemy below (one ahead first), until its pose's mark or three seconds.
			if (Sequence.OnEntry(1, true))
			{
				FacingX = HeldDirection(FacingX);
				if ((FindPlungeTarget(true) || FindPlungeTarget(false)) && PlungeTarget != nullptr)
				{
					const float Side = SideOf(Body.Motion.Position[0], PlungeTarget->Body.Motion.Position[0]);
					const bool bFacing = (0.0f < Side && 0.0f < FacingX) || (FacingX < 0.0f && Side < 0.0f);
					if (!bFacing)
					{
						FacingX = -FacingX;
					}
				}
				SetAnimation(20046);
			}
			if ((BodyEvents.Flags & (1u << 6)) != 0 || 179 < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 2);
			}
			break;
		case 2:
			// The fall, homing on an enemy below; landing shakes the view, and a strike stops the play a moment.
			HomeOnTarget(1.0f, false, true);
			Body.Ground.VerticalVelocity = Parameters.Float(Parameter::PlungeFall);
			if (Grounded())
			{
				if (Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 2);
					if ((Body.Motion.ContactFlags & Contact::Struck) != 0)
					{
						Objects->RequestHitStop(15);
					}
				}
				Body.Ground.VerticalVelocity = 0.0f;
				Sequence.SetStep(1, 3);
			}
			AskCommands(true, 0x8000020u, 2);
			break;
		case 3:
			VelocityX = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				Current->Inputs->ClearHeldTicks(ELogicalInput::DownSquare);
				SetAnimation(20047);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			if ((Body.Motion.ContactFlags & Contact::Struck) != 0)
			{
				AskCommands(true, 0x800007Fu, 0);
				break;
			}
			if (!AskCommands(true, 0x800000Cu, 0) && !AskCommands(true, 0x20000000u, 2))
			{
				AskCommands(true, 0x8000000u, 2);
			}
			break;
		default:
			break;
		}
	}

	void FCornelius::Helicopter()
	{
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		float Rise = Body.Ground.VerticalVelocity;
		if (Sequence.OnEntry(1, true))
		{
			Commands[CommandSlot::Jump].State |= Command::Held;
			Commands[CommandSlot::Glide].State |= Command::Held;
			EntrySpeed = std::fabs(VelocityX);
			SetAnimation(0xA1);
			const float Limit = Parameters.Float(Parameter::SpinRiseLimit);
			if (Limit <= Body.Ground.VerticalVelocity)
			{
				Body.Ground.VerticalVelocity = Limit;
				Rise = Limit;
			}
		}
		ObjectFlags[0] |= Object::OwnMotion;
		Gravity = SpinGravity[Rise < 0.0f ? 1 : 0];
		if (TurnAsked(0))
		{
			FacingX = -FacingX;
		}
		else if (!AskCommands(true, 1u << 26, 0))
		{
			// Cross let go, or for a find to hold up, the spin ends.
			if (!Current->Inputs->Held(ELogicalInput::Cross) || HoldsUpReward())
			{
				Commands[CommandSlot::Jump].State |= Command::Held;
				Commands[CommandSlot::Glide].State |= Command::Held;
				EndAction(0);
				Sequence.StopRepeating = true;
				return;
			}
			AskCommands(true, 0xFFFFFF7Fu, 0);
		}
		VelocityX = ClampMagnitude(FacingX + VelocityX, 12.0f);
		if (Grounded() && 0.0f <= Body.Ground.VerticalVelocity)
		{
			EndAction(0);
		}
	}

	void FCornelius::StreakSaber()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		switch (Sequence.Steps()[1])
		{
		case 0:
			// The wind-up, out of play.
			ObjectFlags[0] |= Object::Sixteen;
			AnimationRate = Parameters.Float(Parameter::SaberWindUpRate);
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xA2);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			// The dash through, out of play; striking, it jolts the view and stops the play a moment.
			ObjectFlags[0] |= Object::Sixteen;
			SetAttack(0x150);
			if (!Sequence.OnEntry(1, true))
			{
				VelocityX = Keep(VelocityX, Parameters.Float(Parameter::SaberSlowing));
			}
			else
			{
				VelocityX = Parameters.Float(Parameter::SaberAcross) * FacingX;
				SetAnimation(0xA3);
			}
			if (static_cast<uint32>(Parameters.Float(Parameter::SaberFrames)) <= Sequence.Ages()[1])
			{
				if ((Body.Motion.ContactFlags & Contact::Struck) != 0 && Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 1);
					Objects->RequestHitStop(15);
				}
				Sequence.SetStep(1, 2);
			}
			break;
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xA4);
			}
			VelocityX = Keep(VelocityX, Parameters.Float(Parameter::SaberFinishSlowing));
			if (AnimationEnded())
			{
				EndAction(0);
			}
			FinishSkill();
			break;
		default:
			break;
		}
	}

	void FCornelius::Hop()
	{
		// His push box narrows as the hop goes on, from 64 wide to 32.
		const float Half = std::max(16.0f, 32.0f - static_cast<float>(Sequence.Ages()[0]));
		PushShape = {-Half, -150.0f, Half, 0.0f, 0.0f};
		const float LeastAcross = Parameters.Float(Parameter::HopAcross);
		if (Sequence.OnEntry(0, true))
		{
			FacingX = HeldDirection(FacingX);
			Commands[CommandSlot::Jump].State |= Command::Held;
			Current->Inputs->Suppress(ELogicalInput::Jump);
			// His hop's speed takes his facing; his own is set to its size alone (the steering below sets it again).
			const float Size = std::max(LeastAcross, std::fabs(VelocityX) * 0.5f);
			HopSpeed = Size * FacingX;
			VelocityX = Size;
			HopSteer = 0.0f;
			ChangeAnimation(0x5D);
		}
		ObjectFlags[0] |= Object::OwnMotion;
		if (Sequence.Steps()[1] == 1)
		{
			// Falling, his strike bounces him back up, at least so fast.
			if (0.0f < Body.Ground.VerticalVelocity)
			{
				SetAttack(0xE0);
				if ((Body.Motion.ContactFlags & Contact::Struck) != 0)
				{
					const float LeastUp = Parameters.Float(Parameter::HopUp);
					const float Falling = Body.Ground.VerticalVelocity;
					const float Bound = std::fabs(Falling) < LeastUp ? LeastUp : std::fabs(Falling);
					const float Size = std::max(LeastAcross, std::fabs(VelocityX) * 0.5f);
					HopSpeed = Size * FacingX;
					VelocityX = Size;
					Body.Ground.VerticalVelocity = -Bound;
					Sequence.SetStep(1, 0);
				}
			}
		}
		else if (Sequence.Steps()[1] == 0)
		{
			if (Sequence.OnEntry(1, true))
			{
				HopEntrySpeed = std::fabs(VelocityX);
				Body.Motion.ContactFlags &= ~Contact::Struck;
			}
			Sequence.SetStep(1, 1);
		}
		// Let go, he falls.
		if (!AskCommands(false, 1u << 10, 4))
		{
			Commands[CommandSlot::Glide].State |= Command::Held;
			Commands[10].State |= Command::Held;
			RestartAction(PlayerAction::Fall, 0, 0, 0);
			return;
		}
		if (AskCommands(true, 0xBFFFFB5Fu, 0))
		{
			Commands[10].State |= Command::Held;
			Commands[CommandSlot::Jump].State |= Command::Held;
		}
		const float Most = Parameters.Float(Parameter::HopSteerMost);
		const float Least = Parameters.Float(Parameter::HopSteerLeast);
		HopSteer = std::max(-Most, std::min(Most,
			HeldDirection(0.0f) * Parameters.Float(Parameter::HopSteerGain) + HopSteer));
		if (0.0f <= FacingX ? HopSteer < Least : -Least < HopSteer)
		{
			HopSteer = 0.0f <= FacingX ? Least : -Least;
		}
		VelocityX = ClampMagnitude(HopSteer + HopSpeed, Most + HopEntrySpeed);
		if (Grounded())
		{
			EndAction(4);
		}
	}
}
