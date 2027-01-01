#pragma once

#include "Presentation/DisplayList.h"

#include <array>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace Psypher::Presentation
{
	/** A colour that fades toward another over some frames. */
	class FWidgetColour
	{
	public:
		std::array<uint8, 4> Now{0xFF, 0xFF, 0xFF, 0xFF};

		/** Toward another colour over some frames (none: at once). */
		PSYPHERCORE_API void FadeTo(const std::array<uint8, 4>& To, int32 Frames);
		void FadeAlphaTo(uint8 Alpha, int32 Frames) { FadeTo({Now[0], Now[1], Now[2], Alpha}, Frames); }
		/** A frame of the fade. */
		PSYPHERCORE_API void Step();
		bool Fading() const { return FramesLeft != 0; }

	private:
		std::array<uint8, 4> Target{0xFF, 0xFF, 0xFF, 0xFF};
		int32 FramesLeft = 0;
	};

	/**
	 * A part of the in-stage interface: placed, scaled, turned and coloured within the part that carries it, drawn before
	 * the parts it carries. Presentation only: it reads what the simulation shows and never writes to it.
	 */
	class FWidget
	{
	public:
		PSYPHERCORE_API FWidget();
		PSYPHERCORE_API virtual ~FWidget();
		FWidget(const FWidget&) = delete;
		FWidget& operator=(const FWidget&) = delete;

		/** A part made within this one, drawn after those it already carries. */
		template <typename T, typename... TArguments>
		T& Carry(TArguments&&... Arguments)
		{
			auto Made = std::make_unique<T>(std::forward<TArguments>(Arguments)...);
			T& Part = *Made;
			Parts.push_back(std::move(Made));
			return Part;
		}

		/** The view of the part that carries it. */
		static constexpr int32 CarriersView = -1;

		std::array<float, 2> Position{};
		std::array<float, 2> Scale{1.0f, 1.0f};
		/** A turn in radians. */
		float Turn = 0.0f;
		/** The view it is drawn in, and its layer there: never under its carrier's. */
		int32 View = CarriersView;
		int32 Layer = 0;
		FWidgetColour Colour;
		/** Where it stands within its carrier outright, in its place's, its scale's and its turn's stead. */
		std::optional<Simulation::FMatrix44> Outright;
		/** Neither stepped nor drawn, with all it carries. */
		bool bHidden = false;
		/** Not drawn, with all it carries, though it goes on. */
		bool bUnseen = false;
		/** Drawn at its view's origin wherever its carriers stand, their scale and turn still its own: for art drawn
		 * where it stands on the screen. What it carries is placed as ever. */
		bool bAtOrigin = false;

		void SetScale(float Both) { Scale = {Both, Both}; }
		/** Shown to the full over some frames, or let go: each taken once until its fade has ended. */
		PSYPHERCORE_API void FadeIn(int32 Frames);
		PSYPHERCORE_API void FadeOut(int32 Frames);

		/** It and what it carries, drawn within a carrier (none: the view's own space). */
		PSYPHERCORE_API void Draw(FDisplayList& List, const FWidget* Carrier = nullptr);
		/** The frame's last pass: the fades and what its picture plays. */
		PSYPHERCORE_API void Step();

	protected:
		/** Where the part stands this frame, as `Draw` found it: what a part draws itself by. */
		struct FPlaced
		{
			Simulation::FMatrix44 World = Simulation::FMatrix44::Identity();
			std::array<uint8, 4> Colour{0xFF, 0xFF, 0xFF, 0xFF};
			int32 View = 0;
			int32 Layer = 0;
		};
		virtual void DrawOwn(FDisplayList&, const FPlaced&) {}
		virtual void StepOwn() {}

	private:
		FPlaced Placed;
		std::vector<std::unique_ptr<FWidget>> Parts;
		bool bFadingIn = false, bFadingOut = false;
	};

	/** A place's matrix: its scale, its turn, then its position. */
	PSYPHERCORE_API Simulation::FMatrix44 WidgetMatrix(const std::array<float, 2>& Position,
		const std::array<float, 2>& Scale, float Turn);
	/** A colour within another: each byte's share of the other's. */
	PSYPHERCORE_API std::array<uint8, 4> WidgetColourWithin(const std::array<uint8, 4>& Colour,
		const std::array<uint8, 4>& Carrier);
}
