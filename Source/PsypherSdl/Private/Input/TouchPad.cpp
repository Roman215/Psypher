#include "Input/TouchPad.h"

#include "Input/ButtonStyle.h"
#include "Input/PlayersPad.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Psypher::Sdl
{
	namespace
	{
		/** On a phone, in its heights: the stick and the four buttons' middle stand so far in from the sides and up from the bottom. */
		constexpr float ThumbInset = 0.24f, ThumbUp = 0.30f, StickRadius = 0.17f, CrossRadius = 0.2f, FaceSpacing = 0.12f, FaceRadius = 0.075f;
		/** Evading and drawing in phozons are as often wanted as an attack: beside the four, where the same thumb reaches. */
		constexpr float EvadeInset = 0.43f, EvadeUp = 0.125f, EvadeRadius = 0.065f;
		constexpr float CornerInset = 0.10f, CornerDown = 0.10f, SmallRadius = 0.05f, SkillsDown = 0.27f, SkillsRadius = 0.06f;
		/** The triggers stand under them, L2 below L1 and R2 below the options' button. */
		constexpr float LeftTriggerDown = 0.42f, RightTriggerDown = 0.25f;
		/** A finger counts on a button this far past its edge, in its radii; the nearest one's where two are in reach. */
		constexpr float Reach = 1.25f;
		/** The stick comes to a finger that lands in this part of the display's width, below what is written along its top. */
		constexpr float StickSide = 0.45f, StickBelow = 0.35f;
		/** The right stick's radius, and how much of a radius is a whole push. */
		constexpr float LookRadius = 0.2f, WholePush = 0.8f;
		/** In the menus, in its radii: how far the stick is pushed to point a way, how far back it no longer does, and by how many times one
		 * way is farther than another to be taken in its place. */
		constexpr float PointsFrom = 0.5f, PointsUntil = 0.35f, Clearly = 1.5f;
		/** The directional pad, in its radii: how far from its middle a finger holds it; and how far off one way, of how far along it, the next is
		 * held with it, or still is. */
		constexpr float CrossFrom = 0.2f, SlantFrom = 0.55f, SlantUntil = 0.42f;
		/** Android's own unit: 160 of them are an inch. A phone held across is about so high, and the smallest scale. */
		constexpr float PhoneHeight = 430.0f, LeastScale = 0.5f;
	}

	float FTouchPad::ScaleFor(float Height) { return 0.0f < Height ? std::clamp(PhoneHeight / Height, LeastScale, 1.0f) : 1.0f; }

	void FTouchPad::SetCross(bool bIt)
	{
		if (bIt != bCross)
		{
			bCross = bIt;
			Lay();
		}
	}

	void FTouchPad::SetTriggers(bool bLeft, bool bRight)
	{
		if (bLeft != bLeftTrigger || bRight != bRightTrigger)
		{
			bLeftTrigger = bLeft;
			bRightTrigger = bRight;
			Lay();
		}
	}

	void FTouchPad::Follow(float Across, float Scale)
	{
		if (Across != LaidAcross || Scale != LaidScale)
		{
			LaidAcross = Across;
			LaidScale = Scale;
			Lay();
		}
	}

	void FTouchPad::Lay()
	{
		ReleaseAll();
		if (LaidAcross <= 0.0f)
		{
			return;
		}
		const float Across = LaidAcross, Scale = LaidScale;
		const auto Left = [Scale](float In) { return In * Scale; };
		const auto Right = [Scale, Across](float In) { return Across - In * Scale; };
		const auto Up = [Scale](float From) { return 1.0f - From * Scale; };
		Laid = {
			{std::nullopt, Left(ThumbInset), Up(ThumbUp), (bCross ? CrossRadius : StickRadius) * Scale},
			{EPadButton::Triangle, Right(ThumbInset), Up(ThumbUp + FaceSpacing), FaceRadius * Scale},
			{EPadButton::Circle, Right(ThumbInset - FaceSpacing), Up(ThumbUp), FaceRadius * Scale},
			{EPadButton::Cross, Right(ThumbInset), Up(ThumbUp - FaceSpacing), FaceRadius * Scale},
			{EPadButton::Square, Right(ThumbInset + FaceSpacing), Up(ThumbUp), FaceRadius * Scale},
			{EPadButton::R1, Right(EvadeInset), Up(EvadeUp), EvadeRadius * Scale},
			{EPadButton::L1, Left(CornerInset), SkillsDown * Scale, SkillsRadius * Scale},
			{EPadButton::TouchPad, Left(CornerInset), CornerDown * Scale, SmallRadius * Scale},
			{EPadButton::Options, Right(CornerInset), CornerDown * Scale, SmallRadius * Scale},
		};
		if (bLeftTrigger) { Laid.push_back({EPadButton::L2, Left(CornerInset), LeftTriggerDown * Scale, SmallRadius * Scale}); }
		if (bRightTrigger) { Laid.push_back({EPadButton::R2, Right(CornerInset), RightTriggerDown * Scale, SmallRadius * Scale}); }
	}

	const FTouchControl* FTouchPad::Under(float X, float Y) const
	{
		const FTouchControl* Nearest = nullptr;
		float Least = Reach;
		for (const FTouchControl& Control : Laid)
		{
			if (const float Away = std::hypot(X - Control.X, Y - Control.Y) / Control.Radius; Control.Button && Away <= Least)
			{
				Nearest = &Control;
				Least = Away;
			}
		}
		return Nearest;
	}

	bool FTouchPad::Press(uint64 Finger, float X, float Y)
	{
		if (Laid.empty())
		{
			return false;
		}
		Release(Finger);
		FFinger Landed{Finger, EHolds::Buttons, X, Y, X, Y};
		const FTouchControl& Stick = Laid.front();
		const bool bOnButton = Under(X, Y) != nullptr;
		if (!bOnButton && Pushes(EHolds::Stick) == nullptr && X < LaidAcross * StickSide && StickBelow < Y)
		{
			Landed.Holds = EHolds::Stick;
			// A directional pad's ways are where they are drawn, wherever the finger lands.
			if (bCross || std::hypot(X - Stick.X, Y - Stick.Y) <= Stick.Radius * Reach)
			{
				Landed.FromX = Stick.X;
				Landed.FromY = Stick.Y;
			}
		}
		else if (!bOnButton && Pushes(EHolds::RightStick) == nullptr && LaidAcross * StickSide <= X)
		{
			Landed.Holds = EHolds::RightStick;
		}
		Fingers.push_back(Landed);
		Tell();
		return bOnButton || Landed.Holds == EHolds::Stick;
	}

	void FTouchPad::Move(uint64 Finger, float X, float Y)
	{
		if (const auto Found = std::ranges::find(Fingers, Finger, &FFinger::Id); Found != Fingers.end())
		{
			Found->X = X;
			Found->Y = Y;
			Tell();
		}
	}

	void FTouchPad::Release(uint64 Finger)
	{
		if (std::erase_if(Fingers, [Finger](const FFinger& Each) { return Each.Id == Finger; }) != 0)
		{
			Tell();
		}
	}

	void FTouchPad::ReleaseAll()
	{
		if (!Fingers.empty())
		{
			Fingers.clear();
			Tell();
		}
	}

	const FTouchPad::FFinger* FTouchPad::Pushes(EHolds Stick) const
	{
		const auto Found = std::ranges::find(Fingers, Stick, &FFinger::Holds);
		return Found != Fingers.end() ? &*Found : nullptr;
	}

	std::array<float, 2> FTouchPad::PushOf(EHolds Stick) const
	{
		const FFinger* const Finger = Pushes(Stick);
		if (Finger == nullptr)
		{
			return {};
		}
		const float Radius = Stick == EHolds::Stick ? Laid.front().Radius : LookRadius * LaidScale;
		const float X = (Finger->X - Finger->FromX) / Radius, Y = (Finger->Y - Finger->FromY) / Radius;
		const float Far = std::max(std::hypot(X, Y), 1.0f);
		return {X / Far, Y / Far};
	}

	std::array<float, 2> FTouchPad::Push() const { return bCross ? Crossed : PushOf(EHolds::Stick); }

	bool FTouchPad::IsHeld(const FTouchControl& Control) const
	{
		return Control.Button ? Held.test(static_cast<std::size_t>(*Control.Button)) : Pushes(EHolds::Stick) != nullptr;
	}

	std::array<float, 2> FTouchPad::CrossOf(const std::array<float, 2>& From) const
	{
		const float Across = std::abs(From[0]), Down = std::abs(From[1]);
		if (std::hypot(Across, Down) < CrossFrom)
		{
			return {};
		}
		const auto Holds = [](float Along, float Off, float Was) { return Off <= Along || Off * (Was != 0.0f ? SlantUntil : SlantFrom) < Along; };
		return {Holds(Across, Down, Crossed[0]) ? std::copysign(1.0f, From[0]) : 0.0f, Holds(Down, Across, Crossed[1]) ? std::copysign(1.0f, From[1]) : 0.0f};
	}

	std::optional<EPadButton> FTouchPad::WayOf(const std::array<float, 2>& From) const
	{
		if (std::hypot(From[0], From[1]) < (bCross ? CrossFrom : Points ? PointsUntil : PointsFrom))
		{
			return std::nullopt;
		}
		const float Across = std::abs(From[0]), Down = std::abs(From[1]);
		const bool bWasAcross = Points == EPadButton::Left || Points == EPadButton::Right;
		const bool bAcross = !Points ? Down < Across : bWasAcross ? Down <= Across * Clearly : Down * Clearly < Across;
		return bAcross ? (From[0] < 0.0f ? EPadButton::Left : EPadButton::Right) : From[1] < 0.0f ? EPadButton::Up : EPadButton::Down;
	}

	void FTouchPad::Tell()
	{
		// What is drawn are the PlayStation's buttons, and so the game's own pictures of them are.
		constexpr EButtonStyle Drawn = EButtonStyle::PlayStation;
		FButtons Now;
		for (const FFinger& Finger : Fingers)
		{
			if (const FTouchControl* const Control = Finger.Holds == EHolds::Buttons ? Under(Finger.X, Finger.Y) : nullptr)
			{
				Now.set(static_cast<std::size_t>(*Control->Button));
			}
		}
		const std::array<float, 2> Moved = PushOf(EHolds::Stick), Left = bCross ? std::array<float, 2>{} : Moved, Right = PushOf(EHolds::RightStick);
		Crossed = bCross ? CrossOf(Moved) : std::array<float, 2>{};
		for (const auto& [Way, bHeld] : {std::pair{EPadButton::Left, Crossed[0] < 0.0f}, {EPadButton::Right, 0.0f < Crossed[0]}, {EPadButton::Up, Crossed[1] < 0.0f},
			{EPadButton::Down, 0.0f < Crossed[1]}})
		{
			Now.set(static_cast<std::size_t>(Way), bHeld);
		}
		for (std::size_t Each = 0; Each < Now.size(); ++Each)
		{
			if (Now.test(Each) != Held.test(Each))
			{
				const EPadButton Button = static_cast<EPadButton>(Each);
				Now.test(Each) ? Pad.Press(Button, Drawn) : Pad.Release(Button);
			}
		}
		Held = Now;
		for (const auto& [Axis, Value] : {std::pair{EPadAxis::LeftX, Left[0]}, {EPadAxis::LeftY, Left[1]}, {EPadAxis::RightX, Right[0]},
			{EPadAxis::RightY, Right[1]}})
		{
			const float Whole = std::clamp(Value / WholePush, -1.0f, 1.0f);
			if (float& Last = Pushed[static_cast<std::size_t>(Axis)]; Last != Whole)
			{
				Last = Whole;
				Pad.Push(Axis, Whole, Drawn);
			}
		}
		Points = WayOf(Moved);
		Pad.Point(Points);
	}
}
