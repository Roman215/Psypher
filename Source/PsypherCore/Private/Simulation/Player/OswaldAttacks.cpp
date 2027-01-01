#include "Simulation/Player/Oswald.h"

#include "Simulation/Player/OswaldParameters.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"

#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;
	namespace Parameter = OswaldParameter;

	namespace
	{
		namespace PlayerParameter
		{
			/** The air combo's slowing a frame after its first (every character's); a landing in its window ends it;
			 * the up attack's drift across as it falls. */
			constexpr std::size_t AirComboSlowing = 0x116, AirComboLandingEnds = 0x198, UpperDrift = 0x129;
		}

		/** His ground combo's hits; its fourth, to the side or not, and their critical forms. */
		constexpr int32 GroundComboAnimations[] = {20029, 20030, 20031};
		constexpr int32 FourthHit = 20032, FourthCritical = 20033, SideFourth = 20034, SideFourthCritical = 20035;
		/** His air combo's hits; its fourth and its critical. */
		constexpr int32 AirComboAnimations[] = {20036, 20037, 20038};
		constexpr int32 AirFourth = 20039, AirFourthCritical = 20040;

		/** The keyframe events his combos' fourth hits move him at; the event that marks the end of a pose. */
		constexpr uint32 FourthFirstEvent = 1u << 8, FourthSecondEvent = 1u << 2, EndEvent = 1u << 5;
	}

	void FOswald::GroundAttack()
	{
		ObjectFlags[0] |= Object::Landing;
		const uint32 Hit = static_cast<uint32>(Commands[CommandSlot::GroundAttack].Repeats) & 3u;
		const bool bLast = Hit == 3;
		if (Sequence.OnEntry(1, true))
		{
			Launches = 0;
			bCritical = false;
			bSideFourth = false;
			FacingX = HeldDirection(FacingX);
			if (!bLast)
			{
				SetAnimation(GroundComboAnimations[Hit]);
			}
			else
			{
				// The fourth, to the side when one is held; a critical takes its own pose.
				Body.Motion.ContactFlags &= ~Contact::SkipToMarker;
				const EInputSector Way = Sector();
				bSideFourth = Way == EInputSector::Left || Way == EInputSector::Right;
				const int32 Plain = bSideFourth ? SideFourth : FourthHit;
				const int32 Critical = bSideFourth ? SideFourthCritical : FourthCritical;
				bCritical = RollCritical();
				SetAnimation(MapAnimation(bCritical ? Critical : Plain));
				if (bCritical)
				{
					Body.Motion.ContactFlags &= ~Contact::SkipToMarker;
				}
			}
		}
		// The fourth hit's attack changes partway through it.
		const auto FourthAttack = [this]
		{
			const float Switch = Parameters.Float(bCritical ? Parameter::FourthSwitchCritical : Parameter::FourthSwitch);
			const int32 Offset = bCritical ? 2 : 0;
			SetAttack((Sequence.Ages()[1] < static_cast<uint32>(static_cast<int32>(Switch)) ? 0x458 : 0x459) + Offset);
		};
		if (!bLast)
		{
			SetAttack(0x455 + static_cast<int32>(Hit));
		}
		else
		{
			FourthAttack();
		}
		bool bEnded = AnimationEnded();
		if (bCritical)
		{
			bEnded = CriticalChain(2, MapAnimation(bSideFourth ? SideFourthCritical : FourthCritical), AttackId,
				bSideFourth);
		}
		if (bEnded)
		{
			EndAction(0);
			return;
		}
		Drag = 0.0f;
		Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.9f);
		if (std::fabs(VelocityX) <= Parameters.Float(Parameter::ComboSlowBelow))
		{
			VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::ComboSlowSlowing));
		}
		else if (!bLast)
		{
			constexpr std::size_t Slowings[] = {Parameter::ComboSlowing1, Parameter::ComboSlowing2,
				Parameter::ComboSlowing3};
			VelocityX = TowardZero(VelocityX, Parameters.Float(Slowings[Hit]));
		}
		else
		{
			FourthAttack();
			if ((BodyEvents.Flags & EndEvent) != 0)
			{
				VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::ComboSlowing4));
			}
		}
		// The side fourth's two lunges, each at its keyframe.
		const int16 Playing = BodySprite.Animation;
		if (Playing == MapAnimation(SideFourth) || Playing == MapAnimation(SideFourthCritical)
			|| Playing == MapAnimation(SideFourthCritical) + 1)
		{
			if ((BodyEvents.Flags & FourthFirstEvent) != 0)
			{
				BodyEvents.Flags &= ~FourthFirstEvent;
				VelocityX = Parameters.Float(Parameter::ComboSpeed41) * FacingX;
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::ComboRise41);
			}
			if ((BodyEvents.Flags & FourthSecondEvent) != 0)
			{
				BodyEvents.Flags &= ~FourthSecondEvent;
				VelocityX = Parameters.Float(Parameter::ComboSpeed42) * FacingX;
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::ComboRise42);
			}
		}
		const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
		if (Launches == 1)
		{
			if (bStruck)
			{
				Launches = 2;
			}
		}
		else if (Launches == 0 && !bLast && TakeLaunchEvent())
		{
			constexpr std::size_t Speeds[] = {Parameter::ComboSpeed1, Parameter::ComboSpeed2, Parameter::ComboSpeed3};
			Launch(Parameters.Float(Speeds[Hit]));
			++Launches;
		}
		if (!bCritical)
		{
			ContinueGroundAttack(bLast, bStruck, bStruck);
		}
		else if (bStruck)
		{
			AskCommands(true, 0xFFFFFFFEu, 2);
		}
	}

	void FOswald::BerserkGroundAttack()
	{
		ObjectFlags[0] |= Object::Landing;
		const uint32 Hit = static_cast<uint32>(Commands[CommandSlot::GroundAttack].Repeats) & 3u;
		const bool bLast = Hit == 3;
		if (Sequence.OnEntry(1, true))
		{
			Launches = 0;
			bCritical = false;
			FacingX = HeldDirection(FacingX);
			if (!bLast)
			{
				SetAnimation(GroundComboAnimations[Hit]);
			}
			else
			{
				bCritical = RollCritical();
				SetAnimation(MapAnimation(bCritical ? FourthCritical : FourthHit));
			}
		}
		SetAttack(!bLast ? 0x477 + static_cast<int32>(Hit) : (bCritical ? 0x47B : 0x47A));
		Drag = 0.0f;
		Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.9f);
		const float Speed = std::fabs(VelocityX);
		std::size_t Slowing = Parameter::BComboSlowSlowing;
		if (Parameters.Float(Parameter::BComboSlowBelow) < Speed)
		{
			switch (Hit)
			{
			case 0:
				Slowing = Speed <= Parameters.Float(Parameter::BComboFirstSlowBelow) ? Parameter::BComboFirstSlowSlowing
					: Parameter::BComboSlowing1;
				break;
			case 1: Slowing = Parameter::BComboSlowing2; break;
			case 2: Slowing = Parameter::BComboSlowing3; break;
			default: Slowing = Parameter::BComboSlowing4; break;
			}
		}
		VelocityX = TowardZero(VelocityX, Parameters.Float(Slowing));
		ObjectFlags[1] |= Object1::Weightless;
		const bool bEnded = bCritical ? CriticalChain(2, MapAnimation(FourthCritical), AttackId, false)
			: AnimationEnded();
		if (bEnded)
		{
			EndAction(0);
			return;
		}
		const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
		if (Launches == 1)
		{
			if (bStruck)
			{
				Launches = 2;
			}
		}
		else if (Launches == 0 && TakeLaunchEvent())
		{
			constexpr std::size_t Speeds[] = {Parameter::BComboSpeed1, Parameter::BComboSpeed2, Parameter::BComboSpeed3,
				Parameter::BComboSpeed4};
			Launch(Parameters.Float(Speeds[Hit]));
			++Launches;
		}
		if (!bCritical)
		{
			ContinueGroundAttack(bLast, bStruck, bStruck);
		}
		else if (bStruck)
		{
			AskCommands(true, 0xFFFFFFFEu, 2);
		}
	}

	void FOswald::AirAttack()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[1] |= Object1::AirAttacking;
		const int32 Repeats = Commands[CommandSlot::AirAttack].Repeats;
		if (Sequence.OnEntry(0, true) && Repeats == 0)
		{
			StruckTarget = nullptr;
			LastStrikeFrames = 0;
			bRideTaken = false;
		}
		const bool bPowered = PoweredUp();
		AirComboGravity(bPowered ? Parameter::BAirComboRideFalling : Parameter::AirComboRideFalling,
			bPowered ? Parameter::BAirComboRideRising : Parameter::AirComboRideRising,
			bPowered ? Parameter::BAirComboRideGravity : Parameter::AirComboRideGravity,
			bPowered ? Parameter::BAirComboFallGravity : Parameter::AirComboFallGravity,
			bPowered ? Parameter::BAirComboRiseGravity : Parameter::AirComboRiseGravity, bRideTaken);
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		ObjectFlags[0] |= Object::Landing;
		const uint32 Hit = static_cast<uint32>(Repeats) & 3u;
		const bool bLast = Hit == 3;
		if (!Sequence.OnEntry(1, true))
		{
			Drag = 0.0f;
			VelocityX = TowardZero(VelocityX, Parameters.Float(PlayerParameter::AirComboSlowing));
		}
		else
		{
			Launches = 0;
			bCritical = false;
			FacingX = HeldDirection(FacingX);
			Body.Motion.ContactFlags &= ~Contact::SkipToMarker;
			if (!bLast)
			{
				SetAnimation(AirComboAnimations[Hit]);
			}
			else
			{
				bCritical = RollCritical();
				if (!bCritical)
				{
					Body.Motion.ContactFlags |= Contact::SkipToMarker;
				}
				SetAnimation(MapAnimation(bCritical ? AirFourthCritical : AirFourth));
			}
		}
		if (!bLast)
		{
			SetAttack(0x45C + static_cast<int32>(Hit));
		}
		else
		{
			const float Switch = Parameters.Float(bCritical ? Parameter::FourthSwitchAirCritical
				: Parameter::FourthSwitchAir);
			const int32 Offset = bCritical ? 2 : 0;
			SetAttack((Sequence.Ages()[1] < static_cast<uint32>(static_cast<int32>(Switch)) ? 0x45F : 0x460) + Offset);
		}
		bool bEnded = AnimationEnded();
		if (bCritical)
		{
			bEnded = CriticalChain(2, MapAnimation(AirFourthCritical), AttackId, false);
		}
		if (Parameters.Float(PlayerParameter::AirComboLandingEnds) != 0.0f
			&& (Body.Motion.ContactFlags & Contact::CancelWindow) != 0 && Grounded())
		{
			bEnded = true;
		}
		if (bEnded)
		{
			EndAction(4);
		}
		else if (Sequence.Steps()[2] == 0 && TakeLaunchEvent())
		{
			Launch(Parameters.Float(bPowered ? Parameter::BAirComboSpeed : Parameter::AirComboSpeed));
			Sequence.SetStep(2, Sequence.Steps()[2] + 1);
		}
		const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
		if (bCritical)
		{
			if (bStruck)
			{
				AskCommands(true, 0xFFFFFFFDu, 2);
			}
			return;
		}
		ContinueAirAttack(bLast, bStruck, bStruck);
	}

	void FOswald::UpAttack()
	{
		ObjectFlags[0] |= Object::Walking;
		VelocityX = Keep(VelocityX, 0.9f);
		const bool bPowered = PoweredUp();
		const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
		switch (Sequence.Steps()[1])
		{
		case 0:
		{
			// The first up attack a slash that lifts him; one in a row after it the kick.
			Body.Motion.ContactFlags &= ~Contact::Struck;
			const int32 Repeats = Commands[CommandSlot::UpAttack].Repeats;
			Sequence.SetStep(1, Repeats == 0 || Repeats == -1 ? 1 : 2);
			return;
		}
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				FacingX = HeldDirection(FacingX);
				SetAnimation(Grounded() ? 0x62 : 0x67);
			}
			ObjectFlags[0] |= Object::OwnMotion;
			if (!Grounded())
			{
				if (Sequence.Steps()[2] == 1)
				{
					if (0.0f <= Body.Ground.VerticalVelocity)
					{
						Gravity = 0.0f;
					}
				}
				else if (Sequence.Steps()[2] == 0)
				{
					Gravity = Parameters.Float(bPowered ? Parameter::BUpperFallGravity : Parameter::UpperFallGravity);
					if (TakeLaunchEvent())
					{
						Body.Ground.VerticalVelocity = Parameters.Float(bPowered ? Parameter::BUpperRise
							: Parameter::UpperRise);
						Sequence.SetStep(2, Sequence.Steps()[2] + 1);
					}
				}
			}
			SetAttack(0x466);
			if (AnimationEnded())
			{
				EndAction(0);
				return;
			}
			if (AskCommands(true, 0x8000000u, 0))
			{
				return;
			}
			if (AskCommands(true, 0x36u, bStruck ? 0 : 2) && bStruck)
			{
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
			}
			return;
		case 2:
			break;
		default:
			return;
		}
		// The kick: up, a fall, and its drift.
		if (Sequence.OnEntry(1, true))
		{
			Commands[CommandSlot::UpAttack].State |= Command::Held;
			FacingX = HeldDirection(FacingX);
		}
		ObjectFlags[0] |= Object::OwnMotion;
		switch (Sequence.Steps()[2])
		{
		case 0:
			if (Sequence.OnEntry(2, true))
			{
				SetAnimation(Grounded() ? 0x64 : 0x69);
			}
			SetAttack(0x467);
			if (!AnimationEnded())
			{
				return;
			}
			VelocityX = ClampMagnitude(VelocityX, 5.0f);
			if (Grounded())
			{
				Body.Ground.VerticalVelocity = Parameters.Float(bPowered ? Parameter::BKickRise : Parameter::KickRise);
			}
			else
			{
				Body.Ground.VerticalVelocity = Parameters.Float(bPowered ? Parameter::BKickRiseAir
					: Parameter::KickRiseAir);
			}
			Sequence.SetStep(2, Sequence.Steps()[2] + 1);
			return;
		case 1:
			if (Sequence.OnEntry(2, true))
			{
				SetAnimation(0x65);
			}
			SetAttack(0x467);
			if (0.0f < Body.Ground.VerticalVelocity)
			{
				Sequence.SetStep(2, Sequence.Steps()[2] + 1);
				return;
			}
			Gravity = Parameters.Float(Parameter::KickRiseGravity);
			HomeOnTarget(-1.0f, false, true);
			if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::UpperDiveWait))) <= Sequence.Ages()[2]
				&& AskCommands(true, 0x40u, 0))
			{
				Body.Motion.ContactFlags |= Contact::SkipToMarker;
				return;
			}
			if (Grounded() && 0.0f <= Body.Ground.VerticalVelocity)
			{
				ObjectFlags[0] &= ~(Object::Floating | Object::OwnMotion);
				EndAction(2);
			}
			return;
		case 2:
			if (Sequence.OnEntry(2, true))
			{
				SetAnimation(0x66);
			}
			if (Sequence.Ages()[2] < 10)
			{
				Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.1f);
				Gravity = 0.0f;
			}
			else
			{
				Gravity = Parameters.Float(bPowered ? Parameter::BKickFallGravity : Parameter::KickFallGravity);
			}
			FacingX = HeldDirection(FacingX);
			VelocityX = Parameters.Float(PlayerParameter::UpperDrift) * HeldDirection(0.0f) + VelocityX;
			if (AnimationEnded() || (Grounded() && 0.0f <= Body.Ground.VerticalVelocity))
			{
				EndAction(4);
			}
			AskCommands(true, 0x9FFFFFFBu, 0);
			return;
		default:
			return;
		}
	}

	void FOswald::Dive()
	{
		Sequence.OnEntry(0, true);
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		Gravity = 0.0f;
		SetAttack(PoweredUp() ? 0x486 : 0x468);
		const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(20046);
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = -20.0f;
			}
			if (TakeLaunchEvent())
			{
				Sequence.SetStep(1, Sequence.Steps()[1] + 1);
			}
			else if ((BodyEvents.Flags & EndEvent) != 0)
			{
				BodyEvents.Flags &= ~EndEvent;
				Sequence.SetStep(1, Sequence.Steps()[1] + 1);
			}
			ObjectFlags[0] |= Object::NearFallStart;
			return;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				FacingX = HeldDirection(FacingX);
			}
			if (Body.Ground.VerticalVelocity < 0.0f)
			{
				ObjectFlags[0] |= Object::NearFallStart;
			}
			HomeOnTarget(1.0f, false, false);
			Body.Ground.VerticalVelocity = 80.0f;
			if (Grounded())
			{
				Body.Ground.VerticalVelocity = 0.0f;
				Sequence.SetStep(1, Sequence.Steps()[1] + 1);
			}
			AskCommands(true, 0x8000020u, 2);
			return;
		case 2:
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
			if (AskCommands(true, 0x18000000u, 2) || AskCommands(true, 0xCu, 0) || AskCommands(true, 0x20000000u, 2))
			{
				return;
			}
			AskCommands(true, bStruck ? 0x8000000u : 0x48000020u, 2);
			return;
		default:
			return;
		}
	}
}
