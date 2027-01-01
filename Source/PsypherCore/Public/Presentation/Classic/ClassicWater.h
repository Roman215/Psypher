#pragma once

#include "Foundation/Types.h"

#include <array>
#include <cstddef>

namespace Psypher::Simulation { class FMersenneTwister; }

namespace Psypher::Presentation
{
	class FDisplayList;

	/**
	 * The picture of an area as if water lay over it: disturbed all over as a stage comes to light, it calms and is gone after two
	 * seconds; and as all goes dark after a fall more and more drops go into it.
	 */
	class FClassicWater
	{
	public:
		enum class EWay : uint8 { Comes, Goes };
		static constexpr std::size_t Across = 28, Down = 20;

		/** Where it is disturbed is drawn from the area's luck. */
		PSYPHERCORE_API FClassicWater(EWay InWay, Simulation::FMersenneTwister& Luck);

		/** One step on, before it is drawn. */
		PSYPHERCORE_API void Step(Simulation::FMersenneTwister& Luck);
		bool IsOver() const { return Lasts < Gone; }

		/** How much of the water is seen over the picture, and how dark all is, up to 255. */
		PSYPHERCORE_API int32 Seen() const;
		PSYPHERCORE_API int32 Dark() const;
		/** Where the picture is taken from at one of its points, in pixels of a picture of a size; the points beside those across a usual
		 * picture have the water of those as far within, turned over. */
		PSYPHERCORE_API std::array<float, 2> TakenFrom(int32 Column, int32 Row, float Width, float Height) const;

		PSYPHERCORE_API void Draw(FDisplayList& List) const;

	private:
		static constexpr int32 Lasts = 120;

		struct FPoint
		{
			float Height = 0.0f, Before = 0.0f;
		};

		FPoint& At(std::size_t Column, std::size_t Row) { return Points[Column * Down + Row]; }
		const FPoint& At(std::size_t Column, std::size_t Row) const { return Points[Column * Down + Row]; }
		void LetDropFall(Simulation::FMersenneTwister& Luck);
		void Spread();

		EWay Way;
		/** The steps before this one. */
		int32 Gone = -1;
		std::array<FPoint, Across * Down> Points{};
	};
}
