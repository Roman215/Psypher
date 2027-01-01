#pragma once

#include "Simulation/Objects/ObjectFlags.h"

namespace Psypher::PlayerFlags
{
	using namespace ObjectFlags;

	namespace Command
	{
		constexpr uint32 Triggered = 1u << 0;
		/** Its action was requested and has not been let go since; or, for the stand-up's slot 24, asked for later. */
		constexpr uint32 Requested = 1u << 1;
		/** Refused until its trigger lapses (a jump suppressed by a catch, a slot reading after its release). */
		constexpr uint32 Held = 1u << 2;
		/** Set by hand: its recognizer is not run. */
		constexpr uint32 Manual = 1u << 3;
		/** Its window does not apply. */
		constexpr uint32 Unlimited = 1u << 4;
		/** Its action was last requested in the air. */
		constexpr uint32 Airborne = 1u << 5;
		/** Allowed by the current action this frame. */
		constexpr uint32 Allowed = 1u << 6;
	}

	/** The command slots, and the actions each asks for: slots 0-24 the actions 100-124 (the attacks and skills). */
	namespace CommandSlot
	{
		constexpr int32 GroundAttack = 0, AirAttack = 1, CrouchAttack = 2, ChargedCrouchAttack = 3, UpAttack = 4,
			SideAttack = 5, DiveAttack = 6, Glide = 7, Recovery = 12, Absorb = 22, ItemRing = 24;
		constexpr int32 Skill = 25, Jump = 26, Dash = 27, Guard = 28, Crouch = 29, Walk = 30, Turn = 31;
	}

	/** The shot the glide dive trails along the ground where it lands, every fourth frame. */
	constexpr int32 GlideDiveTrailShot = 0xE7;

	/** The player's action flags (persistent, cleared by the actions themselves). */
	namespace Action
	{
		/** Her camera sample is held where it is this frame. */
		constexpr uint32 HoldsCamera = 1u << 0;
		/** The absorb's pull is held. */
		constexpr uint32 AbsorbHeld = 1u << 1;
		/** The step's dust and sounds are not raised. */
		constexpr uint32 Quiet = 1u << 2;
		/** The next crouch skips its crouching animation. */
		constexpr uint32 CrouchStraight = 1u << 3;
		/** She may not drop through her floor, this frame or the next. */
		constexpr uint32 StaysOnFloor = 1u << 5;
		/** Her POW gauge was full as her action began this frame. */
		constexpr uint32 FullGauge = 1u << 7;
		/** She eats or drinks an item this frame (its action raises it). */
		constexpr uint32 Eating = 1u << 8;
	}
}
