#pragma once

#include "Foundation/Types.h"
#include "Simulation/Player/PadState.h"

#include <array>
#include <bitset>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace Psypher
{
	class FPlayersPad;
}

namespace Psypher::Sdl
{
	/** A control of the touch pad where it is drawn: in heights of the display from its top left corner. */
	struct FTouchControl
	{
		/** The stick has no button. */
		std::optional<EPadButton> Button;
		float X = 0.0f, Y = 0.0f, Radius = 0.0f;
	};

	/**
	 * The game's pad on a touch screen: a stick at the left, which comes to the finger that lands beside it, the buttons at the right and in
	 * the corners. A finger holds the button under it, and slides from one to the next. One that lands on no control at the right pushes the
	 * right stick, by how far it goes from there. A directional pad may stand in the left stick's place. In the game's menus either has one way
	 * at a time.
	 */
	class FTouchPad
	{
	public:
		/** The pad outlasts it. */
		explicit FTouchPad(FPlayersPad& InPad) : Pad(InPad) {}

		/** Laid out for a display so many of its heights across, its controls Scale times as large as on a phone; its fingers are lifted where
		 * that changes. */
		void Follow(float Across, float Scale);
		/** A directional pad stands in the left stick's place, or the stick again; its fingers are lifted where that changes. */
		void SetCross(bool bIt);
		bool HasCross() const { return bCross; }
		/** L2 and R2 are among the buttons, each where the game has something for it; its fingers are lifted where that changes. */
		void SetTriggers(bool bLeft, bool bRight);
		/** The scale for a display so many density-independent pixels high: a tablet's hands are no larger than a phone's. */
		static float ScaleFor(float Height);

		float Across() const { return LaidAcross; }

		/** A finger put down; whether that was on a control. */
		bool Press(uint64 Finger, float X, float Y);
		void Move(uint64 Finger, float X, float Y);
		void Release(uint64 Finger);
		void ReleaseAll();
		bool HasFingers() const { return !Fingers.empty(); }

		/** The stick first. */
		std::span<const FTouchControl> Controls() const { return Laid; }
		bool IsHeld(const FTouchControl& Control) const;
		/** How far the stick is pushed, of its radius, or which ways the directional pad is, -1 or 1 each (not held: none). */
		std::array<float, 2> Push() const;

	private:
		enum class EHolds : uint8 { Buttons, Stick, RightStick };
		struct FFinger
		{
			uint64 Id = 0;
			EHolds Holds = EHolds::Buttons;
			/** Where it is now, and where the stick it pushes stands still. */
			float X = 0.0f, Y = 0.0f, FromX = 0.0f, FromY = 0.0f;
		};
		using FButtons = std::bitset<static_cast<std::size_t>(EPadButton::Count)>;

		void Lay();
		const FTouchControl* Under(float X, float Y) const;
		const FFinger* Pushes(EHolds Stick) const;
		std::array<float, 2> PushOf(EHolds Stick) const;
		/** What the fingers hold now is told to the pad. */
		void Tell();
		/** The way a finger so far from the middle points in the menus (none: none). */
		std::optional<EPadButton> WayOf(const std::array<float, 2>& From) const;
		/** The directional pad's ways under a finger so far from its middle: one, or the two of a slant. */
		std::array<float, 2> CrossOf(const std::array<float, 2>& From) const;

		FPlayersPad& Pad;
		float LaidAcross = 0.0f, LaidScale = 0.0f;
		bool bCross = false, bLeftTrigger = false, bRightTrigger = false;
		std::vector<FTouchControl> Laid;
		std::vector<FFinger> Fingers;
		FButtons Held;
		std::array<float, static_cast<std::size_t>(EPadAxis::Count)> Pushed{};
		/** The directional pad's ways that are held. */
		std::array<float, 2> Crossed{};
		/** The way that was last pointed in the menus. */
		std::optional<EPadButton> Points;
	};
}
