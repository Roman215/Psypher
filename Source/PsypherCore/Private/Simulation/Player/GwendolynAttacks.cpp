#include "Simulation/Player/Gwendolyn.h"

#include "Simulation/Combat/CombatTables.h"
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
			constexpr std::size_t AirComboSpeed = 277, AirComboDecay = 278,
				AirComboRiseGravity = 625, AirComboFallGravity = 626, AirComboLandingEnds = 408,
				AirComboRideGravity = 627, AirComboRideRising = 628, AirComboRideFalling = 629,
				AirComboFinishWait = 520;
			/** Her ground combo's hits: each's launch speed and the share of its speed it keeps a frame. */
			constexpr std::size_t GroundComboSpeeds[] = {609, 611, 613, 615}, GroundComboDecays[] = {610, 612, 614, 616};
		}

		/** Her combos' animations and attacks, hit by hit; the fourth's critical form has its own. */
		constexpr int32 GroundComboAnimations[] = {20029, 20030, 20031, 20032}, GroundCritical = 20033;
		constexpr int32 GroundComboAttacks[] = {0x23D, 0x23E, 0x23F, 0x240}, GroundCriticalAttack = 0x241;
		constexpr int32 AirComboAnimations[] = {20036, 20037, 20038, 20039}, AirCritical = 20040;
		constexpr int32 AirComboAttacks[] = {0x242, 0x243, 0x244, 0x245}, AirCriticalAttack = 0x246;
	}

	void FGwendolyn::GroundAttack()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		ObjectFlags[0] |= Object::Landing;
		const int32 Hit = Commands[CommandSlot::GroundAttack].Repeats;
		if (Sequence.OnEntry(1, true))
		{
			Launches = 0;
			bCritical = false;
			FacingX = HeldDirection(FacingX);
			if (Hit >= 0 && Hit < 3)
			{
				SetAnimation(GroundComboAnimations[Hit]);
			}
			else if (Hit == 3)
			{
				bCritical = RollCritical();
				SetAnimation(MapAnimation(bCritical ? GroundCritical : GroundComboAnimations[3]));
			}
		}
		const bool bLast = Hit == 3;
		if (Hit >= 0 && Hit < 3)
		{
			SetAttack(GroundComboAttacks[Hit]);
		}
		else if (bLast)
		{
			SetAttack(bCritical ? GroundCriticalAttack : GroundComboAttacks[3]);
		}
		const bool bEnded = bCritical ? CriticalChain(2, MapAnimation(GroundCritical), GroundCriticalAttack, false)
			: AnimationEnded();
		Drag = 0.0f;
		const std::size_t Index = static_cast<std::size_t>(Hit) & 3u;
		VelocityX = Keep(VelocityX, Parameters.Float(Parameter::GroundComboDecays[Index]));
		Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.9f);
		if (bEnded)
		{
			EndAction(0);
		}
		else if (Launches == 1)
		{
			if ((Body.Motion.ContactFlags & Contact::Struck) != 0)
			{
				Launches = 2;
			}
		}
		else if (Launches == 0 && TakeLaunchEvent())
		{
			Launch(Parameters.Float(Parameter::GroundComboSpeeds[Index]));
		}
		const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
		ContinueGroundAttack(bLast, bStruck, bStruck);
	}

	void FGwendolyn::AirAttack()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[1] |= Object1::AirAttacking;
		const int32 Hit = Commands[CommandSlot::AirAttack].Repeats;
		if (Sequence.OnEntry(0, true) && Hit == 0)
		{
			StruckTarget = nullptr;
			LastStrikeFrames = 0;
			bAirRiderTaken = false;
		}
		AirComboGravity(Parameter::AirComboRideFalling, Parameter::AirComboRideRising, Parameter::AirComboRideGravity,
			Parameter::AirComboFallGravity, Parameter::AirComboRiseGravity, bAirRiderTaken);
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (!Sequence.OnEntry(1, true))
		{
			Drag = 0.0f;
			VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::AirComboDecay));
		}
		else
		{
			Launches = 0;
			bCritical = false;
			FacingX = HeldDirection(FacingX);
			if (Hit >= 0 && Hit < 3)
			{
				SetAnimation(AirComboAnimations[Hit]);
			}
			else if (Hit == 3)
			{
				bCritical = RollCritical();
				SetAnimation(MapAnimation(bCritical ? AirCritical : AirComboAnimations[3]));
			}
		}
		const bool bLast = Hit == 3;
		if (Hit >= 0 && Hit <= 3)
		{
			SetAttack(AirComboAttacks[Hit]);
		}
		bool bEnded = bCritical ? CriticalChain(2, MapAnimation(AirCritical), AirCriticalAttack, false) : AnimationEnded();
		if (Parameters.Float(Parameter::AirComboLandingEnds) != 0.0f
			&& (Body.Motion.ContactFlags & Contact::CancelWindow) != 0)
		{
			bEnded = Grounded() || bEnded;
		}
		if (bEnded)
		{
			EndAction(4);
		}
		else if (Launches == 0 && TakeLaunchEvent())
		{
			Launch(Parameters.Float(Parameter::AirComboSpeed));
		}
		const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
		if (!ContinueAirAttack(bLast, bStruck, bStruck) && bLast
			&& static_cast<uint32>(Parameters.Int(Parameter::AirComboFinishWait)) <= Sequence.Ages()[2]
			&& AskCommands(true, 0x30u, 0))
		{
			Body.Motion.ContactFlags |= Contact::SkipToMarker;
		}
	}
}
