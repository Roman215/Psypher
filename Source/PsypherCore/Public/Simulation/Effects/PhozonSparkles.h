#pragma once

#include "Formats/RefinedParameters.h"
#include "Foundation/Types.h"

#include <array>
#include <vector>

namespace Psypher
{
	namespace Simulation
	{
		class FMersenneTwister;
	}

	/**
	 * The stage's sparkles where phozons are taken or given out: a ring that spreads and fades. A sparkle is made only
	 * when the last was made long enough ago and fewer than the most at once are about (EFFECT.PHOZON_DIE_EFFECT_*), and
	 * draws two numbers as it is made: its ring's start and its time. Nothing holds them.
	 */
	class FPhozonSparkles
	{
	public:
		FPhozonSparkles(const FRefinedParameters& StageParameters, Simulation::FMersenneTwister& Random)
			: Parameters(StageParameters), Generator(Random)
		{
		}

		struct FSparkle
		{
			std::array<float, 2> Place{};
			/** How far into its ring it starts, and the frames it lasts. */
			float Start = 0.0f;
			int32 Frames = 0;
			int32 Age = 0;
			bool bEnded = false;
			/** Its ring's radius in the screen's pixels, growing a step a frame; how far out from its centre the
			 * picture behind is shown at each place within it (1: where it is). */
			float Radius = 0.0f, Shift = 1.0f;
		};

		/** The camera's zoom, which a ring's first radius goes by. */
		void SetZoom(float CameraZoom) { Zoom = CameraZoom; }
		/** A sparkle at a place, when one may be made now; false while it may not. */
		PSYPHERCORE_API bool Request(std::array<float, 2> Place);

		/** The first pass: the wait before the next counted down. */
		PSYPHERCORE_API void FirstPass();
		/** The logic pass: each sparkle aged, and one past its time ended. */
		PSYPHERCORE_API void LogicPass();
		/** The frame's end: the ended ones let go, their places in the count given back. */
		PSYPHERCORE_API void Collect();

		const std::vector<FSparkle>& All() const { return Sparkles; }
		/** Frames before the next may be made. */
		int32 Wait() const { return WaitFrames; }

	private:
		const FRefinedParameters& Parameters;
		Simulation::FMersenneTwister& Generator;
		std::vector<FSparkle> Sparkles;
		float Zoom = 1.0f;
		int32 WaitFrames = 0;
	};
}
