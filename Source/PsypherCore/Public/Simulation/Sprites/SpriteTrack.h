#pragma once

#include "Formats/SpriteAnimation.h"
#include "Foundation/Types.h"
#include "Simulation/Math/Matrix44.h"

#include <array>

namespace Psypher::Simulation
{
	namespace SpriteTrackFlags
	{
		/** Its path turned at a keyframe's end this step: a jump, a stop or a hold. */
		constexpr uint16 Turned = 0x0001;
		/** Its path ended: neither drawn nor advanced. */
		constexpr uint16 Stopped = 0x0002;
		/** It keeps its last pose: drawn, not advanced. */
		constexpr uint16 Held = 0x0004;
		/** Not drawn, by its owner's choice. */
		constexpr uint16 Hidden = 0x0008;
		/** It entered a keyframe whose event is still to be raised. */
		constexpr uint16 Entered = 0x0010;
		/** Posed at least once. */
		constexpr uint16 Posed = 0x0020;
		/** Its bounds hold its frame's extent. */
		constexpr uint16 Bounded = 0x0040;
		/** Its last jump went forward; a loop's goes back. */
		constexpr uint16 JumpedForward = 0x0100;
		/** Its path has turned since it started. */
		constexpr uint16 HasTurned = 0x0200;
		/** Not advanced, by its owner's choice. */
		constexpr uint16 Paused = 0x0400;
	}

	/**
	 * One track of a sprite's animation: the sequence of keyframes it follows and how far along it is (its clock, the
	 * simulation's), and the pose it was last drawn in.
	 */
	struct FSpriteTrack
	{
		/** Its place among its sprite's tracks, which names its frame offset. */
		uint16 Index = 0;
		/** The sequence it follows, in the animation set. */
		uint16 Sequence = 0;
		/** The sequence's start keyframe, the base of its keyframes' numbers. */
		int8 Start = 0;
		/** Its keyframe, counted from the start keyframe. */
		int16 Key = 0;
		/** Thousandths of a step left in its keyframe. */
		int32 Remaining = 0;
		/** Its keyframe's length in steps. */
		uint16 Duration = 0;
		uint16 Flags = 0;

		/** Its keyframe's transform as a matrix, then that times the sprite's matrix. */
		FMatrix44 Local = FMatrix44::Identity();
		FMatrix44 World = FMatrix44::Identity();
		/** Its frame's extent as interpolated (x0, y0, x1, y1), and that placed by the world matrix less the sprite's place. */
		std::array<float, 4> FrameBounds{};
		std::array<float, 4> Bounds{};
		/** Its keyframe's colour, and that times the sprite's three colours. */
		FSpriteColour KeyColour{0, 0, 0, 255};
		FSpriteColour Colour{0, 0, 0, 255};
		/** Layer number, optional sort key and view number, including the keyframe's offset. */
		int32 Priority = 0;
		int32 Depth = 0;
		int16 DisplayList = 0;
		int8 LayerOffset = 0;

		/** What its last pose draws: the frames of the keyframe before, its own, the next and the one after; how they
		 * blend (the keyframe's frame interpolation), and how its transform does; the keyframe's blend and flags. No frames
		 * until it is posed. */
		std::array<const FSpriteFrame*, 4> Frames{};
		uint8 FrameMode = 0;
		uint8 MoveMode = 0;
		uint8 KeyBlend = 0;
		uint32 KeyFlags = 0;

		/** How far into its keyframe it was last drawn, cached by the keyframe's step, length and the time left. */
		int32 TimeStep = -1;
		int32 TimeDuration = -1;
		int32 TimeRemaining = -1;
		float Time = -1.0f;
		float TimeSquared = 0.0f;
		float TimeCubed = 0.0f;
	};
}
