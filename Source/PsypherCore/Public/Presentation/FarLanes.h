#pragma once

#include "Presentation/StageScenery.h"

#include <array>
#include <span>
#include <vector>

namespace Psypher
{
	class FStageLayers;
	struct FStageCameraLayout;
}

namespace Psypher::Presentation
{
	class FDisplayFrame;

	/** The corners of a piece of a picture in its lane's units, one after another around it. */
	using FPaintedPiece = std::array<std::array<float, 2>, 4>;

	/** How far across a lane is painted: what lies past an end only a view wider than the original's sees. */
	struct FPaintedSpan
	{
		static constexpr float Endless = 1.0e9f;
		float Left = -Endless, Right = Endless;
		/** It lies at both sides of the original's view and leaves the middle open, as a shade about the picture does. */
		bool bAtSides = false;
	};

	/**
	 * The ends of a lane that does not go round, as the original's view goes as far as it can to each side: the nearest end of a
	 * piece that fills that view across, or of several side by side from its middle on. What fills it nowhere has no end.
	 */
	PSYPHERCORE_API FPaintedSpan PaintedSpan(const FStageCameraLayout& Layout, const FLaneFields& Lane, std::span<const FPaintedPiece> Pieces);

	/** A picture of a lane, as it stands there. */
	struct FPaintedPicture
	{
		const Simulation::FSprite* Sprite = nullptr;
		Simulation::FMatrix44 World;
	};
	/** The ends that hold all through its pictures' animations; only what stands before the stage can shade the picture's sides. */
	PSYPHERCORE_API FPaintedSpan PaintedSpan(const FStageCameraLayout& Layout, const FLaneFields& Lane, std::span<const FPaintedPicture> Pictures,
		bool bBefore);

	/** The lanes far behind a stage and before it, on a picture wider than they are painted for. */
	class FFarLanes
	{
	public:
		/** The scenery as it is this frame: the lanes' ends are found anew where other items of it are in. */
		PSYPHERCORE_API void Follow(const FStageCameraLayout& Layout, const FStageLayers& Layers,
			std::span<const FStageScenerySprite* const> Scenery);
		/** Each lane's view goes on past where the lane ends as a mirror there would show it; what shades the picture's sides from
		 * before the stage goes out with them. */
		PSYPHERCORE_API void Extend(FDisplayFrame& Frame) const;
		const std::vector<FPaintedSpan>& Lanes() const { return Spans; }

	private:
		std::vector<int32> Shown;
		std::vector<FPaintedSpan> Spans;
	};
}
