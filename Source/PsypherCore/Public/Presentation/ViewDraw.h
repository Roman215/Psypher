#pragma once

#include "Foundation/Types.h"
#include "Presentation/DrawTypes.h"
#include "Simulation/Math/Matrix44.h"
#include "Simulation/Math/SingleFloat.h"

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace Psypher::Presentation
{
	namespace ViewFlags
	{
		/** The GPU's viewport and scissor set to the view's rectangle before its items. */
		constexpr uint32 Viewport = 0x01;
		/** The projection and the view matrix copied for the items' depth (which the PS4's renderer never reads). */
		constexpr uint32 CopyProjection = 0x02;
		constexpr uint32 CopyView = 0x04;
		/** Clear before drawing this view's items. */
		constexpr uint32 ClearScreen = 0x08;
	}

	/** How a view orders each layer's items: as queued, or by their priority, least first or greatest first. */
	enum class ELayerOrder : uint32
	{
		Queued,
		Ascending,
		Descending,
	};

	inline constexpr std::array<uint8, 4> ScreenClearColour = {0, 0, 0, 0xFF};

	/** A view's settings, as the framework keeps them and copies them into each frame's list set. */
	struct FViewSettings
	{
		Simulation::FMatrix44 Projection = Simulation::FMatrix44::Identity();
		Simulation::FMatrix44 View = Simulation::FMatrix44::Identity();
		/** The clip space to pixels: half the viewport's size, then its centre. */
		Simulation::FMatrix44 Viewport = Simulation::FMatrix44::Identity();
		/** The view matrix times the projection: what the items' vertices take. */
		Simulation::FMatrix44 Clip = Simulation::FMatrix44::Identity();
		/** That times the viewport: a point's pixel. */
		Simulation::FMatrix44 Pixels = Simulation::FMatrix44::Identity();
		/** The viewport in pixels: its corner and size. */
		std::array<float, 4> Rectangle{};
		uint32 Flags = 0;
		/** An `ELayerOrder`; any other value draws as queued. */
		uint32 Order = 0;
		std::array<uint8, 4> ClearColour = ScreenClearColour;
		/** What it shows is not carried on from the step before: until this step is shown, that one's stands as it was. */
		bool bCut = false;
	};

	PSYPHERCORE_API void SetProjection(FViewSettings& Settings, const Simulation::FMatrix44& Projection);
	PSYPHERCORE_API void SetView(FViewSettings& Settings, const Simulation::FMatrix44& View);
	PSYPHERCORE_API void SetViewport(FViewSettings& Settings, float X, float Y, float Width, float Height);

	/** The viewport's matrix for a rectangle of pixels. */
	PSYPHERCORE_API Simulation::FMatrix44 ViewportMatrix(float X, float Y, float Width, float Height);

	/** Carry all four pixel components between the views, without a perspective divide. */
	PSYPHERCORE_API std::array<float, 2> ConvertViewPoint(std::array<float, 2> Point,
		const Simulation::FMatrix44& SourcePixels, const Simulation::FMatrix44& DestinationInversePixels,
		Simulation::EMultiplyAdd Arithmetic);

	/** The view an item is drawn in, on a screen of the given size. */
	PSYPHERCORE_API FDrawView DrawViewOf(const FViewSettings& Settings, float ScreenWidth, float ScreenHeight);

	/** What a view's draw does before its items. */
	struct FViewBegin
	{
		/** The GPU's viewport and scissor as left, top, right, bottom in whole pixels. */
		std::optional<std::array<int32, 4>> Viewport;
		bool ClearScreen = false;
		std::array<uint8, 4> ClearColour = ScreenClearColour;
		bool ClearDepth = false;
	};

	enum class EViewportRule : uint8
	{
		Edges,
		OffsetAndExtent,
	};

	enum class EViewClearRule : uint8
	{
		BlackAndDepth,
		ViewColourOnly,
	};

	PSYPHERCORE_API FViewBegin BeginView(const FViewSettings& Settings, EViewportRule Viewport = EViewportRule::Edges,
		EViewClearRule Clear = EViewClearRule::BlackAndDepth);

	/**
	 * The order a layer's items are drawn in, as indices into their priorities (given in the order they were queued):
	 * as queued, or sorted by priority, the earlier queued first among equals.
	 */
	PSYPHERCORE_API std::vector<uint32> LayerOrder(std::span<const int32> Priorities, uint32 Order);
}
