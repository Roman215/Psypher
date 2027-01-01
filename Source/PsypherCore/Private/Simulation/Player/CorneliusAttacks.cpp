#include "Simulation/Player/Cornelius.h"

#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Simulation/Shots/CorneliusShots.h"

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;

	namespace
	{
		namespace Parameter
		{
			/** The ground combo's launch speed and its slowing (every hit's), the air combo's slowing. */
			constexpr std::size_t GroundComboSpeed = 275, GroundComboSlowing = 276, AirComboSlowing = 278;
			/** The air combo: a landing in its window ends it; its launch speed; the frames before its last hit may
			 * chain into a dash; its gravities rising and falling, and riding a struck body (its gravity, the share of
			 * his speed kept rising and falling). */
			constexpr std::size_t AirComboLandingEnds = 408, AirComboSpeed = 812, AirComboDashWait = 647;
			constexpr std::size_t AirComboRiseGravity = 813, AirComboFallGravity = 814, AirComboRideGravity = 815,
				AirComboRideRising = 816, AirComboRideFalling = 817;
		}

		/** His combos' animations and attacks, hit by hit; the last's critical form has its own. */
		constexpr int32 GroundComboAnimations[] = {20029, 20030, 20031, 20032}, GroundCritical = 20033;
		constexpr int32 GroundComboAttacks[] = {0xD6, 0xD7, 0xD8, 0xD9}, GroundCriticalAttack = 0xDA;
		constexpr int32 AirComboAnimations[] = {20036, 20037, 20038, 20039}, AirCritical = 20040;
		constexpr int32 AirComboAttacks[] = {0xDB, 0xDC, 0xDD, 0xDE}, AirCriticalAttack = 0xDF;
	}

	void FCornelius::GroundAttack()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		ObjectFlags[0] |= Object::Landing;
		const uint32 Hit = static_cast<uint32>(Commands[CommandSlot::GroundAttack].Repeats) & 3u;
		const bool bLast = Hit == 3;
		if (Sequence.OnEntry(1, true))
		{
			Launches = 0;
			bCritical = false;
			FacingX = HeldDirection(FacingX);
			SetAnimation(GroundComboAnimations[Hit]);
			if (bLast)
			{
				bCritical = RollCritical();
				SetAnimation(MapAnimation(bCritical ? GroundCritical : GroundComboAnimations[3]));
			}
		}
		SetAttack(bLast && bCritical ? GroundCriticalAttack : GroundComboAttacks[Hit]);
		bool bEnded = AnimationEnded();
		if (bCritical)
		{
			bEnded = CriticalChain(2, MapAnimation(GroundCritical), GroundCriticalAttack, false);
		}
		Drag = 0.0f;
		VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::GroundComboSlowing));
		Body.Ground.VerticalVelocity = Keep(Body.Ground.VerticalVelocity, 0.9f);
		const bool bStruck = (Body.Motion.ContactFlags & Contact::Struck) != 0;
		if (bEnded)
		{
			EndAction(0);
		}
		else if (Launches == 1)
		{
			if (bStruck)
			{
				Launches = 2;
			}
		}
		else if (Launches == 0)
		{
			// Its second level's entry is asked here and let go.
			Sequence.OnEntry(2, true);
			if (TakeLaunchEvent())
			{
				Launch(Parameters.Float(Parameter::GroundComboSpeed));
				AnimationRate = 1.0f;
			}
		}
		if (!bCritical)
		{
			ContinueGroundAttack(bLast, bStruck, bStruck);
		}
		else if (bStruck)
		{
			AskCommands(true, 0xEFFFFFFEu, 2);
		}
		SparkOnContact();
	}

	void FCornelius::AirAttack()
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
		AirComboGravity(Parameter::AirComboRideFalling, Parameter::AirComboRideRising, Parameter::AirComboRideGravity,
			Parameter::AirComboFallGravity, Parameter::AirComboRiseGravity, bRideTaken);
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
			VelocityX = TowardZero(VelocityX, Parameters.Float(Parameter::AirComboSlowing));
		}
		else
		{
			Launches = 0;
			bCritical = false;
			FacingX = HeldDirection(FacingX);
			if (bLast)
			{
				bCritical = RollCritical();
				SetAnimation(MapAnimation(bCritical ? AirCritical : AirComboAnimations[3]));
			}
			else
			{
				SetAnimation(AirComboAnimations[Hit]);
			}
		}
		SetAttack(AirComboAttacks[Hit]);
		bool bEnded = AnimationEnded();
		if (bCritical)
		{
			bEnded = CriticalChain(2, MapAnimation(AirCritical), AirCriticalAttack, false);
		}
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
		if (bCritical)
		{
			if (bStruck)
			{
				AskCommands(true, 0xFFFFFFFDu, 2);
			}
		}
		else if (!ContinueAirAttack(bLast, bStruck, bStruck) && bLast
			&& static_cast<uint32>(Parameters.Int(Parameter::AirComboDashWait)) <= Sequence.Ages()[2]
			&& AskCommands(true, 0x30u, 0))
		{
			Body.Motion.ContactFlags |= Contact::SkipToMarker;
			return;
		}
		SparkOnContact();
	}

	void FCornelius::SparkOnContact()
	{
		// His lightning saber drawn, each of his slashes looses a spark ball as it first makes contact.
		if (PoweredUp() && ShotPointPosed())
		{
			LooseSparkBall(CorneliusShot::SaberSpark);
		}
	}
}
