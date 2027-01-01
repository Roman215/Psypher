#pragma once

#include "Foundation/Types.h"

namespace Psypher::ObjectFlags
{
	/** The actor's contact word, beside the grounded bit the stage's passes keep. */
	namespace Contact
	{
		constexpr uint32 Grounded = 1u << 0;
		/** The stage's walls stopped the body on its left, on its right. */
		constexpr uint32 WallLeft = 1u << 1, WallRight = 1u << 2;
		/** The push met another body this frame; it was moving toward that body. */
		constexpr uint32 Pushed = 1u << 6, PushedToward = 1u << 7;
		/** The body's keyframes have opened the window in which a command may cut the animation short. */
		constexpr uint32 CancelWindow = 1u << 8;
		constexpr uint32 SecondWindow = 1u << 9;
		/** The body's pose carries a box of kind 14 (kept with the next bit as the last frame's). */
		constexpr uint32 Ten = 1u << 10;
		constexpr uint32 Eleven = 1u << 11;
		/** Its animation's extent lay wholly left or right of the stage's character lane, above or below it, as its last
		 * draw pass measured (never on a stage without a lane). */
		constexpr uint32 LeftOfView = 1u << 12, RightOfView = 1u << 13, AboveView = 1u << 14, BelowView = 1u << 15;
		constexpr uint32 OutOfView = LeftOfView | RightOfView | AboveView | BelowView;
		/** The animation has a cancel event: commands asked with mode 2 wait for it. */
		constexpr uint32 Restricted = 1u << 16;
		/** The next animation set starts at its marker event: a command taken in its window skips the wind-up. */
		constexpr uint32 SkipToMarker = 1u << 17;
		/** A move's point lies away from the object it watches: it steps back. It runs. */
		constexpr uint32 MovingAway = 1u << 18, Running = 1u << 19;
		/** Its class steps its guarded move by its pose's own motion rather than by its speeds (raised as it is made,
		 * kept). */
		constexpr uint32 MovesByPose = 1u << 20;
		/** Its motion's dust: a dash's raised, it has run fast, it is braking (each until its next action). */
		constexpr uint32 Dashing = 1u << 27, Hurtling = 1u << 28, Braking = 1u << 29;
		/** An attack of the action struck: the combo's commands no longer wait for the window. */
		constexpr uint32 Struck = 1u << 22;
		/** The strike's attack record marks it (its flag 0x20). */
		constexpr uint32 StruckMarked = 1u << 23;
		/** The strike put its target into the target's action 12. */
		constexpr uint32 StruckDown = 1u << 24;
		constexpr uint32 LoopEvent = 1u << 26;
		/** The body keeps its own gravity through a down. */
		constexpr uint32 OwnGravity = 1u << 31;
	}

	/**
	 * The object's flags for the frame, three words the logic pass clears after keeping them as the last frame's. The
	 * first word's.
	 */
	namespace Object
	{
		/** It floats: its before-step raises this for a floating class every frame. */
		constexpr uint32 Floating = 1u << 0;
		/** Rising in a jump's or an attack's flight, floating, or a shot: the ground walk does not step it down onto a
		 * floor below. */
		constexpr uint32 Rising = 1u << 1;
		/** It passes through every floor: it neither lands nor crosses one (a shot whose kind says so). */
		constexpr uint32 PassesFloors = 1u << 2;
		/** It stands on the floor it found: the ground walk sets it there (a shot running along the floor). */
		constexpr uint32 KeepsToFloor = 1u << 3;
		/** It passes through ceilings (the wall path takes none). */
		constexpr uint32 PassesCeilings = 1u << 4;
		/** The stage's walls and ceilings stop nothing of it. */
		constexpr uint32 PassesWalls = 1u << 5;
		/** Walls and ceilings that push bodies (a pose's own, as Odette's) stop nothing of it: raised for the player while
		 * she is knocked down. */
		constexpr uint32 PassesPushingWalls = 1u << 6;
		/** Within 64 of the height a fall began at: ride-through floors are not landed on. */
		constexpr uint32 NearFallStart = 1u << 7;
		/** Moving floors are neither landed on nor crossed. */
		constexpr uint32 PassesMovingFloors = 1u << 8;
		/** Bodies do not push it. */
		constexpr uint32 NoPush = 1u << 9;
		constexpr uint32 Walking = 1u << 10;
		constexpr uint32 Evading = 1u << 11;
		constexpr uint32 Sixteen = 1u << 16;
		constexpr uint32 Seventeen = 1u << 17;
		/** Its strike meets no shots. */
		constexpr uint32 PassesShots = 1u << 18;
		constexpr uint32 DashGrace = 1u << 19;
		/** Spared: a blow leaves it one hit point, and it takes no final blow. */
		constexpr uint32 Twenty = 1u << 20;
		/** Out of the enemies' sight: a query that passes hidden bodies by does not find it. */
		constexpr uint32 OutOfSight = 1u << 21;
		/** Commands asked with mode 2 wait for the animation's cancel window (a landing's touchdown, an attack). */
		constexpr uint32 Landing = 1u << 22;
		/** The action moves the body itself this frame: a flight, an attack, a guard; its end then stands rather than
		 * falls. */
		constexpr uint32 OwnMotion = 1u << 23;
		constexpr uint32 TwentyFour = 1u << 24;
		constexpr uint32 Guarding = 1u << 25;
		/** It stands ready to guard: a strike it faces may be guarded. */
		constexpr uint32 GuardStance = 1u << 27;
		/** A shot it guards is turned back. */
		constexpr uint32 TurnsShots = 1u << 28;
		/** A guard turns its strike back on it: guarded, it is repelled (a rolling body's charge). */
		constexpr uint32 Repellable = 1u << 30;
		/** It has landed from a down and lies there: a strike does not flinch it. */
		constexpr uint32 Lying = 1u << 31;
	}

	/** The third word's. */
	namespace Object2
	{
		/** What it holds keeps its own place, not one at its hand; and does not flinch as it is struck. */
		constexpr uint32 HoldsAtPlace = 1u << 0;
		constexpr uint32 HoldsStill = 1u << 1;
		/** It is not drawn this frame (a blink's dark frames, a teleport's flight). */
		constexpr uint32 Hidden = 1u << 3;
		/** What it holds is not seen this frame, nor on the stage's radar; nor is it itself on it; it fades off it. */
		constexpr uint32 HoldsUnseen = 1u << 4;
		constexpr uint32 OffRadar = 1u << 6;
		constexpr uint32 FadesOffRadar = 1u << 7;
		/** Its shadow is not drawn this frame. */
		constexpr uint32 Shadowless = 1u << 10;
		/** Its shadow fades out; it has none on a floor that would have it round. */
		constexpr uint32 ShadowFades = 1u << 11;
		constexpr uint32 NoRoundShadow = 1u << 12;
		/** The water does not ripple about its feet this frame. */
		constexpr uint32 Rippleless = 1u << 14;
		/** It is darkened this frame as a fallen body is. */
		constexpr uint32 Darkened = 1u << 15;
		/** Its small gauge is not drawn this frame. */
		constexpr uint32 Gaugeless = 1u << 16;
		/** It is away between two places this frame (Oswald's warp): its attached effects stand still. */
		constexpr uint32 Away = 1u << 18;
	}

	/** The second word's. */
	namespace Object1
	{
		/** It weighs nothing this frame (its weight class reads 0): raised while an enemy draws a shot or a body pushes
		 * a shot, by a readied drop and a landing chest. */
		constexpr uint32 Weightless = 1u << 1;
		/** Nothing seizes it this frame. */
		constexpr uint32 NeverSeized = 1u << 0;
		/** Its flashes do not change how it is drawn this frame. */
		constexpr uint32 Unshaded = 1u << 10;
		/** No numbers rise from it this frame. */
		constexpr uint32 Numberless = 1u << 11;
		/** A strike does not flinch it this frame, whatever its gauges hold; does not knock it down. */
		constexpr uint32 RefusesStagger = 1u << 2;
		constexpr uint32 RefusesDown = 1u << 3;
		/** A strike flinches it, or knocks it down, whatever its gauges hold. */
		constexpr uint32 AlwaysFlinches = 1u << 4, AlwaysDown = 1u << 5;
		constexpr uint32 AirAttacking = 1u << 20;
		/** A knockback leaves its facing alone (the player's, raised every frame); so does a down. */
		constexpr uint32 KeepsFacing = 1u << 22, KeepsFacingDown = 1u << 23;
		/** The force zones leave it where it is this frame (a held body; a player in a heavy accessory). */
		constexpr uint32 Anchored = 1u << 14;
		/** Its pose's platforms are not the stage's this frame. */
		constexpr uint32 PlatformsUnposed = 1u << 24;
		/** Its body's animation plays without its sounds this frame. */
		constexpr uint32 BodySilent = 1u << 27;
		/** A strike does not shake it as it is drawn this frame. */
		constexpr uint32 Unshaken = 1u << 8;
		/** A strike does not stop it for its frames this frame. */
		constexpr uint32 Unstoppable = 1u << 9;
		/** The camera's walls do not hold it. */
		constexpr uint32 PassesViewWalls = 1u << 19;
		/** On a stage flown through, the scroll does not carry it along. */
		constexpr uint32 Pinned = 1u << 15;
		/** On a stage flown through, it is never ended for being left behind the view. */
		constexpr uint32 NeverLeftBehind = 1u << 16;
		/** Nor for having fallen below the stage. */
		constexpr uint32 NeverFallenAway = 1u << 17;
	}
}
