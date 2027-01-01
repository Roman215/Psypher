#include "Simulation/Player/Gwendolyn.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Simulation/Shots/AfterImageShot.h"
#include "Text/GameTables.h"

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
			/** The thrust's levels' lunges across and up, its gravities and its slowing across. */
			constexpr std::size_t ThrustAcross[] = {600, 602, 604}, ThrustUp[] = {601, 603, 605};
			constexpr std::size_t ThrustRiseGravity = 606, ThrustFallGravity = 607, ThrustSlowing = 608;
			/** Its after-images: the frames between them, and the frames each is given. */
			constexpr std::size_t AfterImageWait = 534, AfterImageFrames = 536;
			/** The rising slash: its lift on the ground and in the air, its speed across, its gravities rising and falling,
			 * its steering, its drift falling, and the frames before its fall attack may follow. */
			constexpr std::size_t SlashLift = 299, SlashAirLift = 300, SlashAcross = 298, SlashRiseGravity = 301,
				SlashFallGravity = 302, SlashSteer = 303, SlashDrift = 297, SlashFallAttackWait = 519;
			/** The running charge: its angle in degrees, speed, frames, gravity, the share of its speed it keeps a frame
			 * charging, and after it (struck or not), and its top speed as it strikes. */
			constexpr std::size_t ChargeAngle = 285, ChargeSpeed = 280, ChargeFrames = 286, ChargeGravity = 287,
				ChargeKeep = 282, ChargeKeepAfter = 283, ChargeKeepAfterStrike = 284, ChargeStrikeSpeed = 281;
		}

		/** The thrust's lunge animation by its level; its rise, fall and end follow it. */
		constexpr int32 ThrustAnimations[] = {119, 119, 123, 127};
		/** Its after-images by level (one below the first's), and their tints: blue, fading darker each. */
		constexpr int32 AfterImages[] = {1, 2, 2};

		/** The thrust's animation that follows the one playing at a step (1 the rise, 2 the fall, 3 the end). */
		int32 ThrustFollowing(int32 Playing, int32 Step)
		{
			if (Playing == ThrustAnimations[3] + Step - 1)
			{
				return ThrustAnimations[3] + Step;
			}
			return (Playing == ThrustAnimations[2] + Step - 1 ? ThrustAnimations[2] : ThrustAnimations[0]) + Step;
		}

		constexpr float Degree = 0.017453292f;
	}

	void FGwendolyn::DressShot(int32 Kind, FShotLook& Look)
	{
		if (DressSpellShot(Kind, Look))
		{
			return;
		}
		if (Kind == FAfterImageShot::Kind)
		{
			// Her after-images fly in her own body, posed as she is.
			Look.Animations = &Animations;
			Look.Poses[3] = BodySprite.Animation;
		}
		else if (Kind == GlideDiveTrailShot)
		{
			// The glide dive's trail: one of the common effects' two pairs of waves (the reflected pair over a mirror
			// floor), by turns, at three fifths of her size.
			const int32 Look3 = (Body.Motion.ContactFlags & (1u << 5)) != 0 ? 0x3B : 0x35;
			const int32 Turn = Objects != nullptr ? Objects->TakeTrailAlternate() : 0;
			Look.Poses[3] = Look3 + Turn;
			// Every other one sounds.
			Look.bSilent = Turn == 0;
			Look.Scale = std::array<float, 2>{DrawScale[0] * 0.6f, DrawScale[1] * 0.6f};
		}
	}

	void FGwendolyn::ChargedThrust()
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
		const int32 Level = ThrustLevel;
		const int32 FirstAttack = Level == 1 ? 0x24C : (Level == 0 ? 0x24A : 0x24E);
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (!Sequence.OnEntry(1, true))
			{
				if (AnimationEnded())
				{
					Sequence.SetStep(1, 1);
				}
			}
			else
			{
				FacingX = HeldDirection(FacingX);
				SetAnimation(static_cast<uint32>(Level) < 4 ? ThrustAnimations[Level] : 0x77);
				float Across = 0.0f, Up = 0.0f;
				if (static_cast<uint32>(Level - 2) < 2)
				{
					Across = Parameters.Float(Parameter::ThrustAcross[2]);
					Up = Parameters.Float(Parameter::ThrustUp[2]);
				}
				else if (Level == 1 || Level == 0)
				{
					Across = Parameters.Float(Parameter::ThrustAcross[Level]);
					Up = Parameters.Float(Parameter::ThrustUp[Level]);
				}
				VelocityX = Across * FacingX;
				Body.Ground.VerticalVelocity = Up;
				LooseAfterImages();
			}
			Gravity = Parameters.Float(Parameter::ThrustRiseGravity);
			VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::ThrustSlowing));
			break;
		case 1:
			SetAttack(FirstAttack);
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(ThrustFollowing(BodySprite.Animation, 1));
			}
			else if (0.0f <= Body.Ground.VerticalVelocity)
			{
				Sequence.SetStep(1, 2);
			}
			Gravity = Parameters.Float(Parameter::ThrustRiseGravity);
			VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::ThrustSlowing));
			break;
		case 2:
			SetAttack(FirstAttack);
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(ThrustFollowing(BodySprite.Animation, 2));
			}
			else if (Grounded())
			{
				Sequence.SetStep(1, 3);
			}
			Gravity = Parameters.Float(Parameter::ThrustFallGravity);
			VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::ThrustSlowing));
			break;
		case 3:
			SetAttack(Level == 1 ? 0x24D : (Level == 0 ? 0x24B : 0x24F));
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(ThrustFollowing(BodySprite.Animation, 3));
			}
			else if (AnimationEnded())
			{
				EndAction(0);
			}
			AskCommands(true, 0xA000039u, 2);
			break;
		default:
			break;
		}
	}

	void FGwendolyn::LooseAfterImages()
	{
		const uint32 Index = static_cast<uint32>(ThrustLevel - 1);
		const int32 Count = Index < 3 ? AfterImages[Index] : 1;
		// Not while she is small.
		if (Count < 1 || HasEffect(0x16))
		{
			return;
		}
		int32 Shade = 0xFF;
		uint32 Blue = 0xFF0000u;
		for (int32 Made = 1; Made <= Count; ++Made)
		{
			const int32 Wait = Parameters.Int(Parameter::AfterImageWait) * Made;
			FRefinedShot* Shot = LaunchShot(FAfterImageShot::Kind, Body.Motion.Position, {FacingX, 0.0f}, Wait);
			const int32 Grey = std::clamp(Shade - 0x7F, 0, 0xFF);
			const uint32 Tint = (Shade < 0 ? 0xFF000000u : (Blue | 0xFF000000u)) | static_cast<uint32>(Grey)
				| (static_cast<uint32>(Grey) << 8);
			Blue -= 0x200000u;
			Shade -= 0x20;
			if (Shot == nullptr)
			{
				continue;
			}
			auto& Image = static_cast<FAfterImageShot&>(*Shot);
			Image.SetFrames(Parameters.Int(Parameter::AfterImageFrames));
			Image.Tint = Tint;
			Image.OwnerAction = Action();
		}
	}

	void FGwendolyn::RisingSlash()
	{
		ObjectFlags[0] |= Object::Walking | Object::OwnMotion | Object::Rising;
		Drag = 0.0f;
		Gravity = 0.0f;
		VelocityX = Keep(VelocityX, 0.9f);
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			Body.Motion.ContactFlags &= ~Contact::Struck;
			Commands[CommandSlot::UpAttack].State |= Command::Held;
			FacingX = HeldDirection(FacingX);
			SetAnimation(20041);
		}
		const auto Lands = [this]
		{
			// Landing, she stands where she lands (or falls on, off a ledge).
			ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
			EndAction(2);
		};
		switch (Sequence.Steps()[2])
		{
		case 0:
			SetAttack(0x251);
			if (!TakeLaunchEvent())
			{
				return;
			}
			VelocityX = ClampMagnitude(VelocityX, 5.0f);
			if (Grounded())
			{
				ActionFlags |= Action::Quiet;
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::SlashLift);
			}
			else
			{
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::SlashAirLift);
			}
			Sequence.SetStep(2, 1);
			return;
		case 1:
			if (Sequence.OnEntry(2, true))
			{
				VelocityX = Parameters.Float(Parameter::SlashAcross) * FacingX;
			}
			SetAttack(Sequence.Ages()[2] < 9 ? 0x251 : 0x252);
			if (0.0f < Body.Ground.VerticalVelocity)
			{
				// Past its top it falls; struck, it bounces a little first.
				if ((Body.Motion.ContactFlags & Contact::Struck) != 0)
				{
					Body.Ground.VerticalVelocity = -3.5f;
					Gravity = Parameters.Float(Parameter::SlashFallGravity);
				}
				Sequence.SetStep(2, 2);
				return;
			}
			Gravity = Parameters.Float(Parameter::SlashRiseGravity);
			{
				const EInputSector Held = Sector();
				if ((Held == EInputSector::Left && VelocityX < 0.0f) || (Held == EInputSector::Right && 0.0f < VelocityX))
				{
					VelocityX = Parameters.Float(Parameter::SlashSteer) * HeldDirection(0.0f) + VelocityX;
				}
			}
			if (HomeOnTarget(-1.0f, false, true))
			{
				VelocityX = ClampMagnitude(VelocityX, 5.0f);
			}
			if (Sequence.Ages()[2] < static_cast<uint32>(Parameters.Int(Parameter::SlashFallAttackWait))
				|| !AskCommands(true, 0x40u, 0))
			{
				if (Grounded() && 0.0f <= Body.Ground.VerticalVelocity)
				{
					Lands();
				}
				return;
			}
			Body.Motion.ContactFlags |= Contact::SkipToMarker;
			return;
		case 2:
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
				Gravity = Parameters.Float(Parameter::SlashFallGravity);
			}
			if (Grounded() && 0.0f <= Body.Ground.VerticalVelocity)
			{
				Lands();
				AskCommands(true, 0x9FFFFFFBu, 0);
				return;
			}
			FacingX = HeldDirection(FacingX);
			VelocityX = Parameters.Float(Parameter::SlashDrift) * HeldDirection(0.0f) + VelocityX;
			if (AskCommands(true, 0x7Fu, 0))
			{
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
				return;
			}
			AskCommands(true, 0x9FFFFFFBu, 0);
			return;
		default:
			return;
		}
	}

	void FGwendolyn::RunningCharge()
	{
		if (Sequence.OnEntry(0, true))
		{
			ChargeFollowUp = -1;
		}
		// Once it strikes, its follow-up waits ten frames.
		if ((Body.Motion.ContactFlags & Contact::Struck) == 0 || ChargeFollowUp != -1)
		{
			if (0 < ChargeFollowUp)
			{
				--ChargeFollowUp;
			}
		}
		else
		{
			ChargeFollowUp = 9;
		}
		const float Angle = Parameters.Float(Parameter::ChargeAngle);
		const float Speed = Parameters.Float(Parameter::ChargeSpeed);
		const float Frames = Parameters.Float(Parameter::ChargeFrames);
		ObjectFlags[0] |= Object::OwnMotion | Object::Walking;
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
					const float Kept = std::min(Parameters.Float(Parameter::ChargeStrikeSpeed), Length);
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
			Body.Ground.VerticalVelocity = -5.5f;
			const float Share = Parameters.Float(bStruck ? Parameter::ChargeKeepAfterStrike : Parameter::ChargeKeepAfter);
			VelocityX = Keep(VelocityX, Share);
			Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, Share);
			if (AnimationEnded())
			{
				EndAction(BodySprite.Animation == MapAnimation(20023) ? 1 : 0);
			}
		}
		else if (Sequence.Steps()[1] == 0)
		{
			switch (Commands[CommandSlot::SideAttack].Repeats % 3)
			{
			case 0: SetAttack(0x254); break;
			case 1: SetAttack(0x255); break;
			case 2: SetAttack(0x256); break;
			default: break;
			}
			ObjectFlags[0] |= Object::OwnMotion;
			Gravity = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				Commands[CommandSlot::SideAttack].State &= ~Command::Triggered;
				FacingX = HeldDirection(FacingX);
				SetAnimation(Grounded() ? 20042 : 20043);
			}
			if (Sequence.Steps()[2] == 1)
			{
				Gravity = Parameters.Float(Parameter::ChargeGravity);
				Drag = 0.0f;
				// Its speed is damped both ways; she turns along it.
				const float Keep = Parameters.Float(Parameter::ChargeKeep);
				if (0.0f < std::sqrt(VelocityX * VelocityX + Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity))
				{
					VelocityX *= Keep;
					Body.Ground.VerticalVelocity *= Keep;
				}
				else
				{
					VelocityX = 0.0f;
					Body.Ground.VerticalVelocity = 0.0f;
				}
				float Turn = static_cast<float>(Simulation::TableArctangent(Body.Ground.VerticalVelocity, VelocityX))
					* 9.58738e-05f;
				if (FacingX < 0.0f)
				{
					Turn = 3.1415927f - FacingX * Turn;
				}
				DrawTurn = Turn;
				if (bStruck && (ContactHistory & Contact::Struck) == 0)
				{
					RaiseChargeTrail(Turn * Degree);
				}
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
				// A step back as it gathers itself, then off at its angle, at the height of the enemy it chases.
				if (Sequence.OnEntry(2, true))
				{
					VelocityX = FacingX * -35.0f;
					Body.Ground.VerticalVelocity = -12.0f;
				}
				Gravity = 0.4f;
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
					const uint16 Turn = Simulation::TableAngle(Angle * Degree);
					const std::span<const float> Quarter = GameQuarterSine();
					VelocityX = Speed * FacingX * Simulation::TableSine(Quarter, static_cast<uint16>(Turn + 0x4000));
					Body.Ground.VerticalVelocity = Simulation::TableSine(Quarter, Turn) * Speed;
					Sequence.SetStep(2, 1);
				}
			}
		}
		// Some frames in, the charge may turn round into another, or give way to the up and down attacks or the dash;
		// once it has struck, only ten frames after.
		if (9 < Sequence.Ages()[1] && Sequence.Steps()[1] != 0)
		{
			const auto Followed = [this]
			{
				DrawTurn = 0.0f;
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
			};
			const auto Asked = [&]
			{
				if (AskCommands(true, 0x50u, bStruck ? 0 : 2) || AskCommands(true, 0x8000000u, 2))
				{
					Followed();
				}
			};
			if (ChargeFollowUp == 0 || ChargeFollowUp == -1)
			{
				const uint32 Mode = ChargeFollowUp == 0 ? 0 : 2;
				if (CommandReady(CommandSlot::SideAttack, Mode) && TurnAsked(Mode))
				{
					ClearTriggers();
					Request(PlayerAction::RunningCharge);
					Followed();
				}
				else
				{
					Asked();
				}
			}
		}
	}

	void FGwendolyn::DiveAttack()
	{
		ObjectFlags[0] |= Object::NoPush;
		Sequence.OnEntry(0, true);
		ObjectFlags[0] |= Object::OwnMotion;
		Gravity = 0.0f;
		SetAttack(0x253);
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				FacingX = HeldDirection(FacingX);
				SetAnimation(20046);
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = -20.0f;
			}
			if ((BodyEvents.Flags & (1u << 5)) != 0)
			{
				BodyEvents.Flags &= ~(1u << 5);
				Sequence.SetStep(1, 1);
			}
			ObjectFlags[0] |= Object::NearFallStart;
			return;
		case 1:
			HomeOnTarget(1.0f, false, false);
			Body.Ground.VerticalVelocity = 80.0f;
			if (Grounded())
			{
				if ((Body.Motion.ContactFlags & Contact::Struck) != 0 && Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueueSkill(5, FacingX, Parameters);
					Objects->RequestHitStop(15);
				}
				Body.Ground.VerticalVelocity = 0.0f;
				Sequence.SetStep(1, 2);
			}
			AskCommands(true, 0x8000020u, 2);
			return;
		case 2:
			VelocityX = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				// Down and square start their hold over.
				Current->Inputs->ClearHeldTicks(ELogicalInput::DownSquare);
				SetAnimation(20047);
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			if (!Grounded())
			{
				return;
			}
			if (AskCommands(true, 0x800000Cu, 0) || AskCommands(true, 0x20000000u, 2))
			{
				return;
			}
			if ((Body.Motion.ContactFlags & Contact::Struck) != 0)
			{
				AskCommands(true, 0xA000000u, 0);
			}
			else
			{
				AskCommands(true, 0x8000000u, 2);
			}
			return;
		default:
			return;
		}
	}
}
