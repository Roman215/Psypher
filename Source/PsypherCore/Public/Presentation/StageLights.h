#pragma once

#include "Presentation/DisplayList.h"
#include "Simulation/Objects/ObjectLight.h"

#include <array>
#include <span>
#include <vector>

namespace Psypher
{
	class FRefinedObjects;
}

namespace Psypher::Presentation
{
	/**
	 * The darkness over a dark stage: a grid of colours laid over the screen that blackens by itself and turns to the
	 * colour of each light near it, clearing as far as the light's alpha says. It is drawn as the lights of the frame
	 * before left it.
	 */
	class FStageLights
	{
	public:
		using FColour = std::array<uint8, 4>;
		static constexpr int32 Columns = 84, Rows = 33;

		FStageLights() { Grid.fill({0, 0, 0, 255}); }

		/** The lights a stage's bodies, effects and phozons cast now, each where it stands on the stage. */
		PSYPHERCORE_API static std::vector<FStageLight> LightsOf(const FRefinedObjects& Objects);
		/** The picture's contrast raised, and the darkness laid over it. */
		PSYPHERCORE_API void Draw(FDisplayList& List, const FRefinedObjects& Objects) const;
		/** A frame of the darkness: it gathers, the lights clear it, and each cell takes the mean of itself and those
		 * beside it. The lights stand in a view of the list's. */
		PSYPHERCORE_API void Step(const FDisplayList& List, uint32 View, const FRefinedObjects& Objects,
			std::span<const FStageLight> Lights);

		const FColour& At(int32 Column, int32 Row) const { return Grid[static_cast<std::size_t>(Row * Columns + Column)]; }

	private:
		void Shine(std::array<float, 2> Place, float Floor, float Radius, const FStageLight& Light);

		std::array<FColour, static_cast<std::size_t>(Columns* Rows)> Grid;
	};
}
