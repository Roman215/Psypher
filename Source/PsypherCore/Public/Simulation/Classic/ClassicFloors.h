#pragma once

#include "Formats/ClassicArea.h"

#include <functional>
#include <optional>
#include <vector>

namespace Psypher::Simulation
{
	/** The floors of an area's ground, those that cross its seam put on both its sides. */
	class FClassicFloors
	{
	public:
		/** A floor's stretch beneath something: its two ends, and how far across that thing each lies (0 to 1). */
		struct FStretch
		{
			std::array<float, 2> From{};
			std::array<float, 2> To{};
			std::array<float, 2> Across{};
		};

		FClassicFloors() = default;
		PSYPHERCORE_API explicit FClassicFloors(const FClassicArea& Area);

		/** The highest floor at a place of the area's (from 0 to its width): its height there and its kind. */
		struct FBeneath
		{
			float Height = 0.0f;
			uint32 Kind = 0;
		};
		PSYPHERCORE_API std::optional<FBeneath> Beneath(float X) const;
		std::optional<float> At(float X) const
		{
			const std::optional<FBeneath> Floor = Beneath(X);
			return Floor ? std::optional(Floor->Height) : std::nullopt;
		}
		/** Where the way from one place to another first goes down through a floor (it does not: nothing). */
		PSYPHERCORE_API std::optional<std::array<float, 2>> Crossed(const std::array<float, 2>& From, std::array<float, 2> To) const;
		/** The floors between two places, nine at most, each of their ends brought near by the area's way round. */
		PSYPHERCORE_API std::vector<FStretch> Between(float Left, float Right, const std::function<float(float)>& Around) const;
		const std::vector<FAreaFloor>& All() const { return Floors; }

	private:
		std::vector<FAreaFloor> Floors;
		float Width = 0.0f;
	};
}
