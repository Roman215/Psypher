#pragma once

#include "Formats/ItemTree.h"

#include <array>
#include <functional>
#include <optional>
#include <set>
#include <span>
#include <vector>

namespace Psypher
{
	class FStageLayers;
	struct FStageCameraLayout;

	/** What a stage's colouring areas give a place. */
	struct FStageTint
	{
		/** Where a scenery item stands in its animation, as a share of its length. */
		float Rate = 0.0f;
		FItemColour Colour{255, 255, 255, 255}, Fog{255, 255, 255, 0};
		/** The place lies in an area; else it has the colours of the edge nearest it. */
		bool bInside = false;

		bool operator==(const FStageTint&) const = default;
	};

	/** What a colouring area has to give: scenery keeps its own of the rest. */
	struct FTintUse
	{
		bool bRate = false, bColours = false, bFogs = false;
	};

	/** A colouring area of a stage, made ready. */
	class FTintArea
	{
	public:
		/** The loop is the width its lane repeats after. */
		PSYPHERCORE_API FTintArea(const FCameraEventFields& Event, float InLoop);

		/** What areas give a place: the first that holds it, else the corner it is past of the one whose middle is nearest;
		 * none without any. */
		PSYPHERCORE_API static std::optional<FStageTint> At(std::span<const FTintArea> Areas, std::array<float, 2> Place);

	private:
		/** A place, as near the area as the lane's loop brings it. */
		std::array<float, 2> Near(std::array<float, 2> Place) const;
		/** What it gives a place in it, brought near; none outside it. */
		std::optional<FStageTint> Within(std::array<float, 2> Place) const;
		/** Its corners' mixed by their shares, each channel of each cut to a whole number. */
		FStageTint Mixed(std::span<const std::size_t> Corners, std::span<const float> Shares) const;

		std::array<FCameraEventCorner, 4> Corners;
		float Left, Top, Right, Bottom, Loop;
		std::array<float, 2> Middle;
		/** Its colours change only along it, or only up it. */
		bool bAlong, bUp;
		/** Its corners' colours, or fogs, are all as opaque. */
		bool bOneOpacity, bOneFog;
	};

	/**
	 * The areas that colour what stands in a stage: the bodies by where each stands, and the scenery of the layers they hang
	 * in by where the camera looks.
	 */
	class FStageTints
	{
	public:
		/** Gives a scenery item, by its number, what its layer's areas have for it. */
		using FGive = std::function<void(int32 ItemIndex, const FStageTint& Tint, const FTintUse& Use)>;
		/** The camera's middle as a view has it. */
		using FMiddle = std::function<std::array<float, 2>(int32 View)>;
		/** The view the bodies are drawn in, which areas not of their lane's are measured in. */
		static constexpr int32 StageView = 46;

		/** The areas of the stage as its layers stand; its scenery is given theirs anew at the next step. */
		PSYPHERCORE_API void Rebuild(const FStageLayers& Layers, const FStageCameraLayout& Layout);
		/** What the stage's areas for bodies give one; none without any. */
		std::optional<FStageTint> ForBody(std::array<float, 2> Place) const { return FTintArea::At(Bodies, Place); }
		/** Each layer's areas asked for the camera's middle, its scenery given what has changed. */
		PSYPHERCORE_API void Step(const FMiddle& Middle, const FGive& Give);
		/** An area holds the camera's middle: told by the first of its layer for all of them. */
		PSYPHERCORE_API bool Holds(int32 ItemIndex) const;
		/** Its areas say where a scenery item stands in its animation: it does not play by itself. */
		bool Drives(int32 ItemIndex) const { return Driven.contains(ItemIndex); }

	private:
		struct FLayer
		{
			int32 FirstArea = 0, View = StageView;
			FTintUse Use;
			std::vector<FTintArea> Areas;
			std::vector<int32> Scenery;
			FStageTint Given;
			bool bHolds = false;
		};
		std::vector<FTintArea> Bodies;
		std::vector<FLayer> Layers;
		std::set<int32> Driven;
	};
}
