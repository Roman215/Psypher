#include "Simulation/Player/Velvet.h"

#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Simulation/Player/VelvetParameters.h"

#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;
	namespace Parameter = VelvetParameter;

	namespace
	{
		namespace PlayerParameter
		{
			/** A landing in the air combo's window ends it (every character's). */
			constexpr std::size_t AirComboLandingEnds = 408;
		}

		/** Her ground combo's hits; its fourth (its pose by the stick) and its critical form. */
		constexpr int32 GroundComboAnimations[] = {20029, 20030, 20031};
		constexpr int32 GroundFourth = 20032, GroundCritical = 20033;
		/** Her air combo's hits; its finish and its critical form. */
		constexpr int32 AirComboAnimations[] = {20036, 20037, 20038};
		constexpr int32 AirFinish = 20039, AirCritical = 20040;

		/** The ground combo's steps: the first two hits, the whirl, the fourth away from the stick and toward it, and
		 * their critical forms. */
		enum EGroundStep : uint16
		{
			GroundStart = 0, GroundHit = 1, GroundWhirl = 2, GroundFourthAway = 3, GroundFourthToward = 4,
			GroundCriticalAway = 5, GroundCriticalToward = 6,
		};

		/** The keyframe event a whirling pose marks each strike again with. */
		constexpr uint32 StrikeAgainEvent = 1u << 5;
		/** The commands' masks: the ground attack's slot alone, the air attack's. */
		constexpr uint32 GroundAttackMask = 1u << CommandSlot::GroundAttack, AirAttackMask = 1u << CommandSlot::AirAttack;
	}

	void FVelvet::Whirl()
	{
		if (Current->Inputs->Held(ELogicalInput::Tap))
		{
			const float Quickened = WhirlRate + Parameters.Float(Parameter::WhirlQuicken);
			WhirlRate = Quickened;
			if (Parameters.Float(Parameter::WhirlMostRate) < Quickened)
			{
				WhirlRate = Parameters.Float(Parameter::WhirlMostRate);
			}
		}
		else
		{
			WhirlRate = WhirlRate + (1.0f - WhirlRate) * 0.98f;
		}
		AnimationRate = WhirlRate;
	}

	void FVelvet::LaunchAcross(float Speed)
	{
		VelocityX = std::fabs(HeldDirection(FacingX)) * Speed * FacingX;
	}

	void FVelvet::CountWhirlStrikes()
	{
		// A whirling hit's later strikes take the next of its attacks.
		int32 Next = -1;
		switch (AttackId)
		{
		case 0x5DE: Next = WhirlStrikes == 2 ? 0x5E0 : WhirlStrikes == 1 ? 0x5DF : -1; break;
		case 0x5E1: Next = WhirlStrikes == 1 ? 0x5E2 : -1; break;
		case 0x5E3: Next = WhirlStrikes == 2 ? 0x5E5 : WhirlStrikes == 1 ? 0x5E4 : -1; break;
		case 0x5E6: Next = WhirlStrikes == 1 ? 0x5E7 : -1; break;
		case 0x5E8: Next = WhirlStrikes == 2 ? 0x5EA : WhirlStrikes == 1 ? 0x5E9 : -1; break;
		default: break;
		}
		if (Next != -1)
		{
			SetAttack(Next);
		}
		if ((BodyEvents.Flags & StrikeAgainEvent) != 0)
		{
			++WhirlStrikes;
			BodyEvents.Flags &= ~StrikeAgainEvent;
		}
	}

	void FVelvet::GroundAttack()
	{
		Drag = 0.0f;
		Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.9f);
		const uint16 Step = Sequence.Steps()[1];
		if (6 < Step)
		{
			CountWhirlStrikes();
			return;
		}
		const int32 Repeats = Commands[CommandSlot::GroundAttack].Repeats;
		const uint32 Hit = static_cast<uint32>(Repeats) & 3u;
		const EInputSector Ahead = FacingX < 0.0f ? EInputSector::Left : EInputSector::Right;
		const auto StickAhead = [&] { return Sector() == Ahead; };
		bool bEnded = false;
		switch (Step)
		{
		case GroundStart:
			if (Sequence.OnEntry(1, true))
			{
				WhirlStrikes = 0;
				bNextAsked = false;
				StruckFrames = 0;
				Launches = 0;
				bCritical = false;
				FacingX = HeldDirection(FacingX);
				if (Hit < 3)
				{
					SetAnimation(GroundComboAnimations[Hit]);
					Sequence.SetStep(1, Hit == 2 ? GroundWhirl : GroundHit);
				}
				else
				{
					// The fourth: its pose by whether the stick points ahead, and the critical's own.
					const int32 Critical = MapAnimation(GroundCritical);
					bCritical = RollCritical();
					if (!bCritical)
					{
						SetAnimation(MapAnimation(GroundFourth));
						Sequence.SetStep(1, StickAhead() ? GroundFourthToward : GroundFourthAway);
					}
					else
					{
						Body.Motion.ContactFlags &= ~Contact::SkipToMarker;
						SetAnimation(Critical);
						Sequence.SetStep(1, StickAhead() ? GroundCriticalToward : GroundCriticalAway);
					}
				}
			}
			bEnded = AnimationEnded();
			break;
		case GroundWhirl:
		{
			SetAttack(0x5DE);
			Whirl();
			VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::GroundSlowing2));
			// Her lunge with the whirl: along the stick held across (half back against her facing), for its frames.
			const auto WhirlSpeed = [&]
			{
				const EInputSector Way = Sector();
				const bool bAcross = Way == EInputSector::Left || Way == EInputSector::Right;
				float Speed = Parameters.Float(bAcross ? Parameter::GroundSpeed2 : Parameter::GroundSpeedNeutral2);
				if (Way == (FacingX < 0.0f ? EInputSector::Right : EInputSector::Left))
				{
					Speed *= -0.5f;
				}
				return Speed;
			};
			const uint16 Lunge = Sequence.Steps()[2];
			if (Lunge == 1)
			{
				if (Sequence.Ages()[2] < static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::GroundMoveFrames))))
				{
					LaunchAcross(WhirlSpeed());
				}
			}
			else if (Lunge == 0 && TakeLaunchEvent())
			{
				LaunchAcross(WhirlSpeed());
				Sequence.SetStep(2, 1);
			}
			const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
			const uint32 Cancel = static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::WhirlCancel)));
			const uint32 Reserve = static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::WhirlReserve)));
			const uint32 Age = Sequence.Ages()[1];
			// Struck, her next hit asked in the frames before its cancel is kept for it.
			if (!bNextAsked && bStruck && Age <= Cancel && Cancel - Reserve < Age
				&& AskCommands(false, GroundAttackMask, 0))
			{
				bNextAsked = true;
			}
			if (!ContinueGroundAttack(false, false, bStruck) && bStruck
				&& static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::WhirlCancel))) < Sequence.Ages()[1])
			{
				if (!bNextAsked)
				{
					if (AskCommands(true, GroundAttackMask, 0))
					{
						Body.Motion.ContactFlags |= Contact::SkipToMarker;
					}
				}
				else
				{
					RestartAction(PlayerAction::GroundAttack, -1, -1, -1);
				}
			}
			bEnded = AnimationEnded();
			break;
		}
		case GroundFourthAway:
		case GroundCriticalAway:
			SetAttack(Step == GroundFourthAway ? 0x5E1 : 0x5E6);
			bEnded = AnimationEnded();
			if (!bCritical)
			{
				Whirl();
			}
			else
			{
				bEnded = CriticalChain(2, 0x5A, 0x5E6, false);
			}
			if (!bCritical)
			{
				ContinueGroundAttack(true, false, false);
			}
			else if ((Body.Motion.ContactFlags & Contact::Struck) != 0)
			{
				AskCommands(true, 0xFFFFFFFEu, 2);
			}
			break;
		default:
		{
			// The first two hits, and the fourth toward the stick (and its critical).
			if (Sequence.OnEntry(1, true))
			{
				Launches = 0;
			}
			bool bLast = false;
			if (Hit == 3)
			{
				SetAttack(Step == GroundFourthToward ? 0x5E3 : 0x5E8);
				bLast = true;
			}
			else if (Hit < 2)
			{
				SetAttack(Hit == 1 ? 0x5DD : 0x5DC);
			}
			if (Step == GroundCriticalToward)
			{
				VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::GroundSlowingFinish));
			}
			else if (Step == GroundFourthToward)
			{
				Whirl();
				VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::GroundSlowingFinish));
			}
			else if (Step == GroundHit)
			{
				VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::GroundSlowing1));
			}
			bEnded = AnimationEnded();
			if (bCritical)
			{
				bEnded = CriticalChain(2, 0x56, 0x5E8, false);
			}
			const auto Continue = [&](bool bWithoutWindow)
			{
				const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
				if (!bCritical)
				{
					ContinueGroundAttack(bLast, bWithoutWindow, bStruck);
				}
				else if (bStruck)
				{
					AskCommands(true, 0xFFFFFFFEu, 2);
				}
				++StruckFrames;
			};
			const auto AfterStrike = [&]
			{
				// Once her strike has played its frames, her next hit comes without the window (at once, when it was
				// asked early); before them, asking it keeps it.
				const std::size_t Wait = Hit == 1 ? Parameter::CancelLand2 : Parameter::CancelLand1;
				if (Hit < 2 && static_cast<int32>(Parameters.Float(Wait)) <= StruckFrames)
				{
					if (bNextAsked)
					{
						RestartAction(PlayerAction::GroundAttack, -1, -1, -1);
						return false;
					}
					Continue(true);
					return true;
				}
				if (AskCommands(false, GroundAttackMask, 0))
				{
					bNextAsked = true;
				}
				Continue(false);
				return true;
			};
			if (Launches == 2)
			{
				if (!AfterStrike())
				{
					return;
				}
			}
			else if (Launches == 1)
			{
				if ((Body.Motion.ContactFlags & Contact::Struck) != 0)
				{
					Launches = 2;
					if (!AfterStrike())
					{
						return;
					}
				}
				else
				{
					Continue(false);
				}
			}
			else if (Launches == 0 && TakeLaunchEvent())
			{
				float Speed = 0.0f;
				if (Step == GroundHit)
				{
					Speed = Parameters.Float(StickAhead() ? Parameter::GroundSpeed1 : Parameter::GroundSpeedNeutral1);
				}
				else if (Step == GroundFourthToward || Step == GroundCriticalToward)
				{
					Speed = Parameters.Float(Parameter::GroundSpeedFinish);
				}
				LaunchAcross(Speed);
				++Launches;
			}
			break;
		}
		}
		if (bEnded)
		{
			EndAction(0);
		}
		CountWhirlStrikes();
	}

	void FVelvet::AirAttack()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[1] |= Object1::AirAttacking;
		const uint32 Hit = static_cast<uint32>(Commands[CommandSlot::AirAttack].Repeats) & 3u;
		if (Sequence.OnEntry(0, true) && Hit == 0)
		{
			StruckTarget = nullptr;
			LastStrikeFrames = 0;
			bRideTaken = false;
		}
		const uint16 Step = Sequence.Steps()[1];
		if (Step == 3 || Step == 4)
		{
			// The finish floats as it whirls (outside its window): its own gravity, and a share of its fall kept.
			if (!CommandWindowOpen())
			{
				Gravity = Parameters.Float(Parameter::AirFinishGravity);
				Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, Parameters.Float(Parameter::AirFinishKeep));
			}
		}
		else if (Step < 3)
		{
			AirComboGravity(Parameter::AirComboRideFalling, Parameter::AirComboRideRising, Parameter::AirComboRideGravity,
				Parameter::AirComboFallGravity, Parameter::AirComboRiseGravity, bRideTaken);
		}
		const bool bFloorEnds = Parameters.Float(PlayerParameter::AirComboLandingEnds) != 0.0f
			&& (Body.Motion.ContactFlags & Contact::CancelWindow) != 0 && Grounded();
		const EInputSector Ahead = FacingX < 0.0f ? EInputSector::Left : EInputSector::Right;
		const auto StickAhead = [&] { return Sector() == Ahead; };
		const auto End = [this]
		{
			ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
			EndAction(4);
		};
		switch (Step)
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				bNextAsked = false;
				StruckFrames = 0;
				Launches = 0;
				bCritical = false;
				FacingX = HeldDirection(FacingX);
				if (Hit < 3)
				{
					SetAnimation(AirComboAnimations[Hit]);
					Sequence.SetStep(1, Hit == 2 ? 2 : 1);
				}
				else
				{
					const int32 Critical = MapAnimation(AirCritical);
					bCritical = RollCritical();
					if (!bCritical)
					{
						SetAnimation(MapAnimation(AirFinish));
						Sequence.SetStep(1, 3);
					}
					else
					{
						Body.Motion.ContactFlags &= ~Contact::SkipToMarker;
						SetAnimation(Critical);
						Sequence.SetStep(1, 4);
					}
				}
			}
			break;
		case 1:
		{
			if (Hit < 2)
			{
				SetAttack(Hit == 1 ? 0x5EC : 0x5EB);
			}
			VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::AirSlowing1));
			uint16 Launch = Sequence.Steps()[2];
			if (Launch == 0)
			{
				if (TakeLaunchEvent())
				{
					LaunchAcross(Parameters.Float(StickAhead() ? Parameter::AirSpeed1 : Parameter::AirSpeedNeutral1));
					Sequence.SetStep(2, 1);
				}
				break;
			}
			if (Launch == 1 && (Body.Motion.ContactFlags & Contact::Struck) != 0)
			{
				Sequence.SetStep(2, 2);
				Launch = 2;
			}
			if (Launch == 2)
			{
				const std::size_t Wait = Hit == 1 ? Parameter::CancelAir2 : Parameter::CancelAir1;
				if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Wait))) <= Sequence.Ages()[2])
				{
					if (bNextAsked)
					{
						RestartAction(PlayerAction::AirAttack, -1, -1, -1);
						return;
					}
					const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
					ContinueAirAttack(false, bStruck, bStruck);
					break;
				}
			}
			if (AskCommands(false, AirAttackMask, 0))
			{
				bNextAsked = true;
			}
			break;
		}
		case 2:
		{
			SetAttack(0x5ED);
			Whirl();
			VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::AirSlowing2));
			const auto Speed = [&]
			{
				return Parameters.Float(StickAhead() ? Parameter::AirSpeed2 : Parameter::AirSpeedNeutral2);
			};
			if (Sequence.Steps()[2] == 1)
			{
				if (Sequence.Ages()[2] < static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::AirMoveFrames))))
				{
					LaunchAcross(Speed());
				}
			}
			else if (Sequence.Steps()[2] == 0 && TakeLaunchEvent())
			{
				LaunchAcross(Speed());
				Sequence.SetStep(2, 1);
			}
			const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
			if (!AskCommands(true, 0x0A000000u, 0))
			{
				if (AskCommands(true, 0x13u, 2))
				{
					if (bStruck)
					{
						Body.Motion.ContactFlags |= Contact::SkipToMarker;
					}
				}
				else
				{
					AskCommands(true, 0xBFFFFFECu, 2);
				}
			}
			break;
		}
		case 3:
		case 4:
		{
			SetAttack(Step == 3 ? 0x5EF : 0x5F0);
			VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::AirSlowingFinish));
			if (!bCritical)
			{
				Whirl();
			}
			else
			{
				CriticalChain(2, MapAnimation(AirCritical), 0x5F0, false);
			}
			if (Launches == 1)
			{
				// Launched, it steers across within its speed.
				VelocityX = ClampMagnitude(VelocityX, Parameters.Float(Parameter::AirSpeedFinish));
				const EInputSector Way = Sector();
				if (Way == EInputSector::Left)
				{
					VelocityX = VelocityX - Parameters.Float(Parameter::AirSteerFinish);
				}
				else if (Way == EInputSector::Right)
				{
					VelocityX = Parameters.Float(Parameter::AirSteerFinish) + VelocityX;
				}
			}
			else if (Launches == 0 && TakeLaunchEvent())
			{
				LaunchAcross(Parameters.Float(StickAhead() ? Parameter::AirSpeedFinish : Parameter::AirSpeedNeutralFinish));
				++Launches;
			}
			// The finish lasts until she lands.
			if (bFloorEnds || Grounded())
			{
				End();
				return;
			}
			if (!bCritical)
			{
				if (!AskCommands(true, 0x0A000000u, 0))
				{
					AskCommands(true, 0x44000073u, 2);
				}
			}
			else if ((Body.Motion.ContactFlags & Contact::Struck) != 0)
			{
				AskCommands(true, 0xFFFFFFFDu, 2);
			}
			return;
		}
		default:
			return;
		}
		if (bFloorEnds || AnimationEnded())
		{
			End();
		}
	}
}
