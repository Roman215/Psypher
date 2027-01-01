#pragma once

#include "Formats/SpriteAnimation.h"
#include "Foundation/Types.h"
#include "Simulation/Math/Matrix44.h"
#include "Simulation/Sprites/SpriteTrack.h"

#include <array>
#include <string_view>
#include <vector>

namespace Psypher::Simulation
{
	namespace SpriteFlags
	{
		/** A keyframe of a track ended since the last step began. */
		constexpr uint32 KeyEnded = 0x00000001;
		/** Drawing: the parts blend one by one, as a keyframe that draws its parts straight asks, unless the next bit
		 * keeps the draw's own choice. */
		constexpr uint32 StraightParts = 0x00000002;
		constexpr uint32 KeepPartGrouping = 0x00000004;
		/** The owner's horizontal scale changes sign when exactly one of MirrorX and ReverseX is set. */
		constexpr uint32 MirrorX = 0x00000020;
		constexpr uint32 MirrorY = 0x00000040;
		/** Suppress the sprite's display submission. Its simulation clock can still advance. */
		constexpr uint32 Hidden = 0x00000100;
		constexpr uint32 ReverseX = 0x00000200;
		/** Posed for its boxes and no more: another's sprite shows the same. */
		constexpr uint32 Undrawn = 0x00000400;
		/** Stepped only while set. */
		constexpr uint32 Playing = 0x00000800;
		/** Drawing: the parts blend one by one; the fog colours the adding parts too. */
		constexpr uint32 SeparateParts = 0x00004000;
		constexpr uint32 FogOnAdding = 0x00008000;
		/** A keyframe that marks its sprite ended this step, or since the animation was set. */
		constexpr uint32 MarkedThisStep = 0x00001000;
		constexpr uint32 Marked = 0x00002000;
		/** The last animation set was not playable. */
		constexpr uint32 NotPlayable = 0x00010000;
		/** Collision boxes are kept from the last step, and none are written. */
		constexpr uint32 KeepBoxes = 0x00040000;
		/** Apply the keyframe offset to the layer number or sort key. Otherwise it selects the view. */
		constexpr uint32 OffsetPriority = 0x00080000;
		constexpr uint32 OffsetDepth = 0x00400000;
		/** Collision boxes keep their corners' order when a keyframe mirrors. */
		constexpr uint32 BoxesUnmirrored = 0x00100000;
		/** Use the track's Depth as its signed sorting priority within the layer. */
		constexpr uint32 SortByDepth = 0x00200000;
		/** A track's first keyframe raises its event as the animation is set, not at the next step. */
		constexpr uint32 EventsAtSet = 0x00800000;
		/** Set while an animation's tracks start. */
		constexpr uint32 Starting = 0x01000000;
		/** The frames' extents are not interpolated; with the next bit as well, no bounds are kept. */
		constexpr uint32 KeepFrameBounds = 0x04000000;
		constexpr uint32 NoBounds = 0x06000000;
		/** Drawn this step with a visible first colour. */
		constexpr uint32 Shown = 0x08000000;
		/** Drawing: the parts' textures come from a second file's pictures. */
		constexpr uint32 SecondPicture = 0x10000000;
		/** The matrices keep their depth column. */
		constexpr uint32 KeepDepth = 0x20000000;
		/** Drawing: always through a group buffer; the colour matrix applies. */
		constexpr uint32 ForceGroup = 0x40000000;
		constexpr uint32 ColourMatrix = 0x80000000;
	}

	/** Called with a keyframe's event values when a track enters a keyframe that raises one. */
	class ISpriteEvents
	{
	public:
		virtual void OnSpriteEvent(const FSpriteEventValues& Values) = 0;

	protected:
		~ISpriteEvents() = default;
	};

	/**
	 * A collision box as a track's frame holds it this step: its record, and its shape's corners and edges (each a
	 * normal and a third value) in the track's own space, the track's world matrix placing them.
	 */
	struct FSpriteBoxResult
	{
		uint16 Track = 0;
		FSpriteBox Box;
		std::array<FSpritePoint, 4> Corners{};
		std::array<std::array<float, 3>, 4> Edges{};
	};

	/** A number no sprite has had yet. */
	PSYPHERCORE_API uint32 NextSpriteNumber();

	/**
	 * A sprite: an animation of a set played on tracks (one a sequence), stepped by the simulation and posed each step,
	 * with the colours, layers and matrix its owner gives it. Each step the owner poses it, then steps it (`Update`).
	 */
	struct FSprite
	{
		const FSpriteAnimationSet* Set = nullptr;
		/** Its own, which its copies share: what it draws in one step is known by it in the next. Nothing of play reads it. */
		uint32 Number = NextSpriteNumber();
		int16 Animation = -1;
		int16 PreviousAnimation = -1;
		uint32 Flags = 0;
		/** Thousandths of a step its tracks advance a step: 1000 plays at the authored pace. */
		int32 Speed = 1000;
		/** Its three colours, each fading toward its target over the steps it has left. */
		std::array<FSpriteColour, 3> Colours{FSpriteColour{255, 255, 255, 255}, FSpriteColour{255, 255, 255, 255},
			FSpriteColour{255, 255, 255, 255}};
		std::array<FSpriteColour, 3> ColourTargets{};
		std::array<int16, 3> ColourFades{};
		/** In steps: where the main track's loop returns; the time in the animation (back to the loop's return when it
		 * loops, its length once it ends); the same never looped; the time since the animation was set. */
		float LoopTime = 0.0f;
		float Time = 0.0f;
		float TimeUnlooped = 0.0f;
		float TimeSinceSet = 0.0f;
		FMatrix44 Matrix = FMatrix44::Identity();
		/** The view number, layer number and optional sort key, before the track's keyframe offset. */
		int16 DisplayList = 0;
		int32 Priority = 0;
		int32 Depth = 0;
		/** Added to every frame a track draws: one for all tracks, or (when -1) each track's own (0 past the list). */
		int16 FrameOffset = -1;
		std::vector<int16> TrackFrameOffsets;
		std::vector<FSpriteTrack> Tracks;
		/** The collision boxes the tracks hold this step, the first `BoxesUsed` of them. */
		std::vector<FSpriteBoxResult> Boxes;
		uint16 BoxesUsed = 0;
		/** The extent its tracks covered when last measured (x0, y0, x1, y1), kept for a measure that finds none. */
		std::array<float, 4> Extent{};

		/**
		 * Sets an animation of the set and starts its tracks; with a start time (in steps) above 0, steps that far into it
		 * at once. False when the animation is past the set, negative (which also lets go of the tracks), not playable,
		 * or has no tracks.
		 */
		PSYPHERCORE_API bool SetAnimation(int32 Index, float StartTime, ISpriteEvents* Events);
		PSYPHERCORE_API int32 FindAnimation(std::string_view Name) const;
		PSYPHERCORE_API int32 MainSequenceDuration() const;
		/** The length of an animation of its set: its main sequence's (0 for none). */
		PSYPHERCORE_API int32 SequenceDuration(int32 Index) const;
		/** True on a main-track jump, stop or hold this step, except for a forward jump. */
		PSYPHERCORE_API bool MainTrackTurnedBack() const;
		/** One of its tracks drawn or not (nothing for a track it has not). */
		PSYPHERCORE_API void ShowTrack(int32 Track, bool bShown);
		/** Apply one relative key number to every track and reload the selected keys' durations. */
		PSYPHERCORE_API void RestoreTrackKey(int32 Key);

		/** The colours' fades, then, while playing, every track advanced by the sprite's speed and the times kept. */
		PSYPHERCORE_API void Step(ISpriteEvents* Events);
		/** Move toward a requested animation time with a single clock step. A backwards move wraps once
		 * by the main sequence length. The clock step also processes key events and colour fades. */
		PSYPHERCORE_API void SetTime(float RequestedTime, ISpriteEvents* Events);

		/** Every track that has not stopped posed (its matrices, bounds, colours, layers and collision boxes). */
		PSYPHERCORE_API void Pose();

		/** The step's whole turn: posed, then stepped when asked. */
		PSYPHERCORE_API void Update(bool bStep, ISpriteEvents* Events);

		/**
		 * The extent of every track posed with bounds and not stopped, less the sprite's place: its least x and y, then
		 * its greatest. False when no track has bounds; the last extent measured is given then all the same, unless the
		 * sprite has no tracks, when nothing is written.
		 */
		PSYPHERCORE_API bool MeasureBounds(std::array<float, 4>& Out);
	};
}
