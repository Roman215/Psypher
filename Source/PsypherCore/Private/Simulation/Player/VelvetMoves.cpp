#include "Simulation/Player/Velvet.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Simulation/Player/VelvetParameters.h"
#include "Simulation/Shots/VelvetShots.h"

#include <algorithm>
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
			/** The up attack's drift across as it falls, its gravity falling; the homing's reach ahead and behind. */
			constexpr std::size_t UpperDrift = 297, UpperFallGravity = 302, HomingFront = 384, HomingBack = 385;
		}

		constexpr float Epsilon = 1.1920929e-07f;
		/** The keyframe event her poses mark a moment of their own with (the side attack's lunge, the dive's throw). */
		constexpr uint32 MarkEvent = 1u << 5;
		/** Her pose's box the chain's pull follows. */
		constexpr uint32 PullBox = 0x1D;
		/** The second frame word's bit her side attack, dive and pull raise. */
		constexpr uint32 SideAttackFlag = 1u << 14;
		/** The pull's struck form strikes as it goes (the chain raid's charge). */
		constexpr int32 StruckPullAttack = 0x6A0;

		/** The way her dive's chain leads from its first link: toward the next, else a link's step ahead and down. */
		std::array<float, 2> ChainWay(const FVelvetChain& Chain)
		{
			if (const FVelvetChain* Next = Chain.Next())
			{
				return {Next->Place()[0] - Chain.Place()[0], Next->Place()[1] - Chain.Place()[1]};
			}
			return {Chain.Facing() * 40.0f, 112.0f};
		}
	}

	void FVelvet::ChargedSwing()
	{
		const bool bStarted = Sequence.OnEntry(0, true);
		if (bStarted)
		{
			Commands[CommandSlot::ChargedCrouchAttack].State |= Command::Held;
			Commands[CommandSlot::DiveAttack].State |= Command::Held;
		}
		HoldOutOfPlayUntilStrike(bStarted);
		const uint16 Step = Sequence.Steps()[1];
		switch (Step)
		{
		case 0:
			// Its second level is the grand chain.
			Sequence.SetStep(1, ThrustLevel == 1 ? 5 : 1);
			return;
		case 1:
		case 2:
			// The swing: its strike until her pose carries it (and, once it has, until it no longer does).
			if (Step == 1 && Sequence.OnEntry(1, true))
			{
				FacingX = HeldDirection(FacingX);
				SetAnimation(0x7C);
			}
			SetAttack(0x5F2);
			if (SpriteHasBox(BodySprite, 1) == (Step == 2) && !AnimationEnded())
			{
				return;
			}
			Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			return;
		case 3:
			SetAttack(0x5F3);
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 4);
			}
			return;
		case 4:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(CommandReady(CommandSlot::Crouch, 0) ? 0x7E : 0x7F);
			}
			else
			{
				AskCommands(true, 0xDFFFFFBBu, 2);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		case 5:
			if (GrandChain(2, 0x80, CommandReady(CommandSlot::Crouch, 0) ? 0x81 : 0x82, 0x5F7, VelvetShot::GrandChain))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	bool FVelvet::GrandChain(uint32 Level, int32 Swing, int32 End, int32 Attack, int32 LinkKind)
	{
		if (!Grounded())
		{
			Sequence.StopRepeating = true;
			return true;
		}
		// Its swing's and its slam's frames go by her pose's pace.
		const float Pace = static_cast<float>(BodySprite.Speed) * 0.001f;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Swing);
			}
			SetAttack(Attack);
			if (Pace * static_cast<float>(Parameters.Int(Parameter::GrandChainTime))
				< static_cast<float>(Sequence.Ages()[Level]))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				// The slam: the view shakes, and a row of links strikes up along the floor ahead, one after another,
				// each turned against the last, two forward and one back by a pitch drawn a little longer or shorter.
				if (Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 1);
				}
				const int32 Count = Parameters.Int(Parameter::GrandChainCount);
				const int32 Interval = Parameters.Int(Parameter::GrandChainInterval);
				const float X = Body.Motion.Position[0], Y = Body.Motion.Position[1];
				float Reach = 0.0f;
				int32 Delay = 0;
				for (int32 Index = 0; Index < Count; ++Index)
				{
					const float Ahead = (Parameters.Float(Parameter::GrandChainStart) + Reach) * DrawScale[0] * FacingX + X;
					LaunchGroundShot(LinkKind, {Ahead, Y}, {FacingX, 0.0f}, Delay, 1.0f, 100000.0f, 320.0f);
					if (Index % 3 == 2)
					{
						const float Back = Parameters.Float(Parameter::GrandChainBackPitch);
						Reach = Reach - (Combat::RandomBetween(Random, -5.0f, 5.0f) + Back);
					}
					else
					{
						const float Pitch = Parameters.Float(Parameter::GrandChainPitch);
						Reach = Reach + Combat::RandomBetween(Random, -5.0f, 5.0f) + Pitch;
					}
					Delay += Interval;
				}
			}
			if (Pace * static_cast<float>(Parameters.Int(Parameter::GrandChainTime2))
				< static_cast<float>(Sequence.Ages()[Level]))
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(End);
			}
			if (AnimationEnded())
			{
				return true;
			}
			AskCommands(true, 0xDFFFFFFFu, 2);
			return false;
		default:
			return false;
		}
	}

	void FVelvet::UpAttack()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		Drag = 0.0f;
		Gravity = 0.0f;
		const auto End = [this]
		{
			ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
			EndAction(2);
		};
		const uint16 Step = Sequence.Steps()[1];
		if (Step == 1)
		{
			End();
			return;
		}
		if (Step != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			Commands[CommandSlot::UpAttack].State |= Command::Held;
			FacingX = HeldDirection(FacingX);
			SetAnimation(20041);
		}
		const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
		const auto LandedEnds = [&]
		{
			if (Grounded() && 0.0f <= Body.Ground.VerticalVelocity)
			{
				End();
				return true;
			}
			return false;
		};
		switch (Sequence.Steps()[2])
		{
		case 0:
			if (Sequence.OnEntry(2, true)
				&& TargetX(Parameters.Float(PlayerParameter::HomingFront), Parameters.Float(PlayerParameter::HomingBack),
					-1.0f, true) == 100000.0f)
			{
				// None to home on: launched across by her facing (the facing's way held, or not).
				VelocityX = ClampMagnitude(VelocityX, Parameters.Float(Parameter::UpperMostAcross));
				const bool bAhead = Current->Inputs->Held(FacingX < 0.0f ? ELogicalInput::Left : ELogicalInput::Right);
				std::size_t Launch = bAhead ? Parameter::UpperLaunchAir : Parameter::UpperLaunchNeutralAir;
				if (Grounded())
				{
					Launch = bAhead ? Parameter::UpperLaunch : Parameter::UpperLaunchNeutral;
				}
				VelocityX = Parameters.Float(Launch) * FacingX;
			}
			HomeOnTarget(-1.0f, false, true);
			SetAttack(0x5FB);
			if (TakeLaunchEvent())
			{
				Body.Ground.VerticalVelocity = Parameters.Float(Grounded() ? Parameter::UpperRise : Parameter::UpperRiseAir);
				Sequence.SetStep(2, 1);
			}
			return;
		case 1:
		{
			const uint32 Age = Sequence.Ages()[2];
			SetAttack(static_cast<uint32>(Parameters.Int(Parameter::UpperCriticalTime)) < Age ? 0x5FC : 0x5FB);
			if (Current->Inputs->Held(ELogicalInput::Left))
			{
				VelocityX = VelocityX - Parameters.Float(Parameter::UpperSteer);
			}
			else if (Current->Inputs->Held(ELogicalInput::Right))
			{
				VelocityX = Parameters.Float(Parameter::UpperSteer) + VelocityX;
			}
			VelocityX = Keep(VelocityX, 0.96f);
			if (Body.Ground.VerticalVelocity <= 0.0f)
			{
				// Rising: homing a few frames, held within its speed, and after a wait the dive may cut it.
				Gravity = Parameters.Float(Parameter::UpperRiseGravity);
				if (Age < static_cast<uint32>(Parameters.Int(Parameter::UpperHomingFrames)))
				{
					HomeOnTarget(-1.0f, false, true);
				}
				VelocityX = ClampMagnitude(VelocityX, Parameters.Float(Parameter::UpperMostAcross));
				if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::UpperDiveWait))) <= Age
					&& AskCommands(true, 1u << CommandSlot::DiveAttack, 0))
				{
					return;
				}
			}
			else
			{
				if (bStruck)
				{
					Gravity = Parameters.Float(PlayerParameter::UpperFallGravity);
				}
				Sequence.SetStep(2, 2);
			}
			LandedEnds();
			return;
		}
		case 2:
			// Falling: held within its speed, a while floating unless it struck, then the fall's gravity and drift.
			VelocityX = ClampMagnitude(VelocityX, Parameters.Float(Parameter::UpperMostAcrossFalling));
			if (Sequence.Ages()[2] < 10)
			{
				if (!bStruck)
				{
					Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.1f);
					Gravity = 0.0f;
				}
			}
			else
			{
				Gravity = Parameters.Float(PlayerParameter::UpperFallGravity);
			}
			if (!LandedEnds())
			{
				FacingX = HeldDirection(FacingX);
				VelocityX = Parameters.Float(PlayerParameter::UpperDrift) * HeldDirection(0.0f) + VelocityX;
			}
			AskCommands(true, 0x9FFFFFFBu, 0);
			return;
		default:
			return;
		}
	}

	void FVelvet::SideAttack()
	{
		// Her camera's sample snaps across through it, its offset eased toward a lead ahead and back.
		CameraTracking.SnapHorizontal = true;
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		ObjectFlags[1] |= SideAttackFlag;
		std::array<float, 2>& Offset = CameraTracking.Offset;
		const auto End = [this]
		{
			ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
			EndAction(0);
		};
		switch (Sequence.Steps()[1])
		{
		case 0:
			Drag = 0.0f;
			Gravity = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				FacingX = HeldDirection(FacingX);
				SetAnimation(Grounded() ? 0x88 : 0x8C);
				CameraLead = {FacingX * 180.0f, 0.0f};
			}
			SetAttack(0x5F9);
			if (static_cast<uint32>(Parameters.Int(Parameter::DashCameraTime)) < Sequence.Ages()[1])
			{
				Offset[0] = (CameraLead[0] - Offset[0]) * 0.11f + Offset[0];
				Offset[1] = (CameraLead[1] - Offset[1]) * 0.11f + Offset[1];
			}
			if (Sequence.Steps()[2] == 1)
			{
				if (AnimationEnded() || static_cast<uint32>(Parameters.Int(Parameter::DashMoveTime)) <= Sequence.Ages()[2])
				{
					Sequence.SetStep(1, 1);
				}
				DampSpeed(0.9f, 0.0f);
			}
			else if (Sequence.Steps()[2] == 0)
			{
				if (CommandWindowOpen())
				{
					Sequence.SetStep(2, 1);
				}
				DampSpeed(0.96f, 0.0f);
			}
			return;
		case 1:
		{
			Drag = 0.0f;
			Gravity = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				Body.Motion.ContactFlags &= ~Contact::Struck;
				PullPoint = {};
				if (BodySprite.Animation == 0x8C)
				{
					SetAnimation(0x8D);
				}
				else if (BodySprite.Animation == 0x88)
				{
					SetAnimation(0x89);
				}
			}
			SetAttack(0x5FA);
			const uint16 Lunge = Sequence.Steps()[2];
			if (Lunge == 1 || Lunge == 2)
			{
				if (static_cast<uint32>(Parameters.Int(Parameter::DashCameraBackTime)) < Sequence.Ages()[1])
				{
					Offset[0] = std::fabs(Offset[0]) < Epsilon ? 0.0f : Offset[0] + Offset[0] * -0.12f;
				}
				if (Lunge != 1)
				{
					DampSpeed(Parameters.Float(Parameter::DashOutKeep), 0.0f);
				}
				else
				{
					// The lunge: thrown ahead at its speed, until it lets go.
					VelocityX = Parameters.Float(Parameter::DashMoveX) * FacingX;
					Body.Ground.VerticalVelocity = Parameters.Float(Parameter::DashMoveY);
					if (static_cast<uint32>(Parameters.Int(Parameter::DashOutTime)) < Sequence.Ages()[2])
					{
						Sequence.SetStep(2, 2);
					}
				}
			}
			else if (Lunge == 0 && (BodyEvents.Flags & MarkEvent) != 0)
			{
				BodyEvents.Flags &= ~MarkEvent;
				Sequence.SetStep(2, 1);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, 2);
			}
			return;
		}
		case 2:
		{
			Drag = 0.0f;
			Gravity = 0.15f;
			if (Sequence.OnEntry(1, true))
			{
				const int16 Lunged = BodySprite.Animation;
				if (Lunged == 0x8D || Lunged == 0x89)
				{
					if (Grounded())
					{
						SetAnimation(Lunged == 0x8D ? 0x8E : 0x8A);
					}
					else
					{
						SetAnimation(Lunged == 0x8D ? 0x8F : 0x8B);
						Body.Ground.VerticalVelocity = Parameters.Float(Parameter::DashAirEndRise);
					}
				}
			}
			const uint16 Settle = Sequence.Steps()[2];
			bool bNext = false;
			switch (Settle)
			{
			case 0:
				if (!Grounded())
				{
					Sequence.SetStep(2, 3);
				}
				else
				{
					bNext = true;
				}
				break;
			case 1:
				if ((BodyEvents.Flags & MarkEvent) != 0)
				{
					BodyEvents.Flags &= ~MarkEvent;
					bNext = true;
				}
				break;
			case 2: DampSpeed(Parameters.Float(Parameter::DashOutKeep3), 0.0f); break;
			case 3: DampSpeed(Parameters.Float(Parameter::DashOutKeep2), 0.0f); break;
			default: break;
			}
			if (bNext)
			{
				Sequence.SetStep(2, static_cast<uint16>(Settle + 1));
			}
			// In its window the stick drawn back lets it go at once; else any command in its window, or its end.
			if (CommandWindowOpen()
				&& Current->Inputs->Held(FacingX <= 0.0f ? ELogicalInput::Right : ELogicalInput::Left))
			{
				End();
				return;
			}
			AskCommands(true, 0xBFFFFFFFu, 2);
			if (AnimationEnded())
			{
				End();
			}
			return;
		}
		default:
			return;
		}
	}

	void FVelvet::Dive()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		ObjectFlags[1] |= SideAttackFlag;
		Gravity = 0.0f;
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				FacingX = HeldDirection(FacingX);
				SetAnimation(0x92);
			}
			// Her chain thrown down ahead at a slant at its mark; once it has been, its first link stays at her hand.
			if (DiveChain == nullptr && (BodyEvents.Flags & MarkEvent) != 0)
			{
				LaunchShot(VelvetShot::DiveChain, Body.Motion.Position, {FacingX * 0.78f, 1.0f});
			}
			VelocityX = Keep(VelocityX, 0.98f);
			Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.82f);
			if (DiveChain != nullptr)
			{
				DiveChain->PlaceAt(Body.Motion.Position);
				if (DiveChain->Action() == ShotAction::Vanish)
				{
					Sequence.SetStep(1, 1);
				}
				if (DiveChain != nullptr && DiveChain->Landed())
				{
					VelocityX = Keep(VelocityX, 0.88f);
				}
			}
			return;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				// Pulled along it: down its links at the dive's speed (straight down without one).
				SetAnimation(0x93);
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				if (DiveChain == nullptr)
				{
					Body.Ground.VerticalVelocity = Parameters.Float(Parameter::DiveSpeed);
				}
				else
				{
					std::array<float, 2> Way = ChainWay(*DiveChain);
					const float Length = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
					if (Epsilon <= Length)
					{
						const float Inverse = 1.0f / Length;
						Way = {Way[0] * Inverse, Way[1] * Inverse};
					}
					else
					{
						Way = {};
					}
					const float Speed = Parameters.Float(Parameter::DiveSpeed);
					VelocityX = Speed * Way[0];
					Body.Ground.VerticalVelocity = Speed * Way[1];
				}
			}
			SetAttack(0x5F5);
			if (Grounded())
			{
				Sequence.SetStep(1, 2);
			}
			AskCommands(true, 0x8000020u, 2);
			return;
		case 2:
			VelocityX = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0x94);
				Current->Inputs->ClearHeldTicks(ELogicalInput::DownSquare);
			}
			SetAttack(0x5F6);
			if (AnimationEnded())
			{
				EndAction(0);
			}
			if (!AskCommands(true, 0x800000Cu, 0) && !AskCommands(true, 0x60000010u, 2) && !AskCommands(true, 1u, 2))
			{
				AskCommands(true, 0x8000000u, 2);
			}
			return;
		default:
			return;
		}
	}

	void FVelvet::ChainPull()
	{
		if (Sequence.OnEntry(0, true))
		{
			FacingX = HeldDirection(FacingX);
		}
		ObjectFlags[0] |= Object::Sixteen;
		ObjectFlags[1] |= SideAttackFlag;
		switch (Sequence.Steps()[1])
		{
		case 0:
			// A charge of the chain raid's gives the pull its struck form (the raid's own form is given by nothing).
			if (0 < StruckPulls)
			{
				StartSkillFlash();
				--StruckPulls;
				Sequence.SetStep(1, 1);
				return;
			}
			Sequence.SetStep(1, 3);
			return;
		case 1:
		case 3:
		{
			const bool bStruckForm = Sequence.Steps()[1] == 1;
			if (bStruckForm)
			{
				SetAttack(StruckPullAttack);
			}
			if (PullOnChain(2, bStruckForm))
			{
				Sequence.SetStep(1, 4);
			}
			return;
		}
		case 4:
			ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
			EndAction(0);
			return;
		default:
			return;
		}
	}

	bool FVelvet::PullOnChain(uint32 Level, bool bStruckForm)
	{
		const auto LockSlot = [this]
		{
			const int32 Lock = static_cast<int32>(Parameters.Float(Parameter::ChainLockFrames));
			Commands[CommandSlot::Glide].Countdown = Lock;
			Commands[CommandSlot::Glide].CountdownCopy = Lock;
		};
		switch (Sequence.Steps()[Level])
		{
		case 2:
			return true;
		case 1:
		{
			// Let go: thrown on ahead (further with the stick ahead, less against it) and up, her pose's next.
			ObjectFlags[0] |= Object::OwnMotion;
			if (Sequence.OnEntry(Level, true))
			{
				const float Held = HeldDirection(0.0f);
				float Across = FacingX * Parameters.Float(Parameter::ChainEndAcross);
				if (Epsilon <= std::fabs(Held))
				{
					Across = Held * FacingX <= 0.0f ? Across * 0.5f : Across * 1.45f;
				}
				VelocityX = Across;
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::ChainEndRise);
				SetAnimation(BodySprite.Animation + 1);
			}
			if (CommandWindowOpen()
				&& Current->Inputs->Held(FacingX <= 0.0f ? ELogicalInput::Right : ELogicalInput::Left))
			{
				ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
				EndAction(0);
				return false;
			}
			AskCommands(true, 0xBFFFFFFFu, 2);
			if (AnimationEnded())
			{
				LockSlot();
				Sequence.SetStep(Level, 2);
			}
			return false;
		}
		case 0:
		{
			ObjectFlags[0] |= Object::OwnMotion;
			if (Sequence.OnEntry(Level, true))
			{
				Current->Inputs->Suppress(ELogicalInput::Jump);
				PullPoint = {};
				SetAnimation(bStruckForm ? 0x139 : 0x36);
			}
			const uint32 Inner = Level + 1;
			switch (Sequence.Steps()[Inner])
			{
			case 0:
				// Thrown: floating while the chain flies out (the struck form holds her POW's recovery back).
				Drag = 0.0f;
				Gravity = 0.0f;
				ObjectFlags[0] |= Object::NoPush | Object::Sixteen;
				bGaugeRecoveryHeld |= bStruckForm;
				if (0.0f <= Body.Ground.VerticalVelocity)
				{
					Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.1f);
					Gravity = 0.5f;
				}
				else
				{
					Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.9f);
					Gravity = 0.7f;
				}
				if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::ChainStartFrames)))
					< Sequence.Ages()[Inner])
				{
					Sequence.SetStep(Inner, 1);
				}
				break;
			case 1:
			{
				// Pulled: her speed is the way her pose's box moves, eased into from the speed she had; cross lets
				// go, and so do its frames.
				if (Sequence.OnEntry(Inner, true))
				{
					PullStart = {VelocityX, Body.Ground.VerticalVelocity};
				}
				Drag = 0.0f;
				Gravity = 0.0f;
				ObjectFlags[0] |= Object::NoPush | Object::Sixteen;
				bGaugeRecoveryHeld |= bStruckForm;
				std::array<float, 2> Pull = {VelocityX, Body.Ground.VerticalVelocity};
				std::array<float, 2> Point = PullPoint;
				if (const std::optional<std::array<float, 2>> Corner = LocalBoxCorner(PullBox, 3))
				{
					Point = {NearerX(PullPoint[0], (*Corner)[0]), (*Corner)[1]};
					Pull = {(Point[0] - PullPoint[0]) * FacingX, Point[1] - PullPoint[1]};
				}
				PullPoint = Point;
				const uint32 Age = Sequence.Ages()[Inner];
				if (static_cast<uint32>(static_cast<int64>(Parameters.Float(Parameter::ChainEndFrames))) < Age)
				{
					Sequence.SetStep(Inner, 2);
				}
				else if (Current->Inputs->Held(ELogicalInput::Jump))
				{
					Sequence.SetStep(Level, 1);
					break;
				}
				// The ease reads the age after its frames' end has started the next step over (none: her starting
				// speed).
				const float Ease = std::min(1.0f,
					static_cast<float>(Sequence.Ages()[Inner]) / Parameters.Float(Parameter::ChainEase));
				VelocityX = Pull[0] * Ease + (1.0f - Ease) * PullStart[0];
				Body.Ground.VerticalVelocity = Pull[1] * Ease + (1.0f - Ease) * PullStart[1];
				break;
			}
			default:
				break;
			}
			if (AnimationEnded())
			{
				LockSlot();
				Sequence.SetStep(Level, 1);
			}
			return false;
		}
		default:
			return false;
		}
	}
}
