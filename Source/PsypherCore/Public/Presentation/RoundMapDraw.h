#pragma once

#include "Presentation/RoundMapArtwork.h"
#include "Presentation/RoundMapPaths.h"

namespace Psypher::Presentation
{
	struct FRoundMapStageDraw
	{
		const FRoundStageMarker& Marker;
		Simulation::FSprite* Item = nullptr;
	};

	struct FRoundMapDrawSettings : FRoundMapPathSettings
	{
		int32 SelectedPortal = -1;
		uint32 TextureSet = 0;
		std::array<float,2> ScreenSize{};
		Simulation::FMatrix44 InversePixels = Simulation::FMatrix44::Identity();
		Simulation::EMultiplyAdd Arithmetic = Simulation::EMultiplyAdd::Rounded;
	};

	using FRoundItemDraw = std::function<void(FDisplayList&,Simulation::FSprite&)>;

	/** Draw the stage slots and their item sprites, then the paths and portal slots on the map view. */
	PSYPHERCORE_API void QueueRoundMap(FDisplayList& List, const FRoundMapArtwork& Art,
		std::span<const FRoundMapStageDraw> Stages, std::span<const FRoundPortalMarker> Portals,
		FRoundMapPaths& Paths, const FRoundMapDrawSettings& Settings, const FRoundItemDraw& DrawItem);
}
