#pragma once

#include "Presentation/RoundMapConnections.h"
#include "Presentation/ShapeDraw.h"

namespace Psypher::Presentation
{
	class FDisplayList;

	/** The vertex range owned by one portal in the round's triangle list. */
	struct FRoundMapPathRange
	{
		std::size_t Portal, First, Count;
		bool BothStagesMarked;
	};

	struct FRoundMapPathSettings
	{
		uint32 View = 0, Frame = 0;
		uint8 Opacity = 255;
		bool Dimmed = false;
		int32 FocusedStage = -1;
		std::optional<FScreenMask> Mask;
	};

	struct FRoundMapPaths
	{
		std::vector<FShapeVertex> Vertices;
		std::vector<FRoundMapPathRange> Ranges;
		std::vector<float> BaseAlpha;
		/** Rebuild colours and their base opacities. The marked-stage filter was captured at binding. */
		PSYPHERCORE_API bool Refresh(const FRoundMapVisibility& Visibility);
		/** Queue the full-map paths. A focused stage has no path pass. */
		PSYPHERCORE_API void Queue(FDisplayList& List, const FRoundMapPathSettings& Settings);

	private:
		friend class FRoundMapConnections;
		const FRoundMapConnections* Owner = nullptr;
		uint16 Theme = 0;
		Simulation::EMultiplyAdd Rule = Simulation::EMultiplyAdd::Rounded;
	};

	PSYPHERCORE_API void AppendRoundMapPath(std::vector<FShapeVertex>& Vertices, const FRoundMapConnection& Path,
		uint16 TexIndex, Simulation::EMultiplyAdd Arithmetic);
}
