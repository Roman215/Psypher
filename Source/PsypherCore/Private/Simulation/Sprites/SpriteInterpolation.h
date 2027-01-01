#pragma once

#include "Simulation/Sprites/SpriteTrack.h"

namespace Psypher::Simulation
{
	/** A track's interpolation between keyframes, in single precision and the game's order of operations. */
	inline float Linear(float From, float To, float Time)
	{
		const float Span = To - From;
		return From + Span * Time;
	}

	/** Catmull-Rom's weights of the previous, current, next and following keyframes at the track's time. */
	struct FCubicWeights
	{
		float Previous = 0.0f;
		float Current = 0.0f;
		float Next = 0.0f;
		float After = 0.0f;
	};

	inline FCubicWeights CubicWeights(const FSpriteTrack& Track)
	{
		const float Half = Track.Time * 0.5f;
		const float HalfCube = Track.TimeCubed * 0.5f;
		const float CubeAndHalf = Track.TimeCubed * 1.5f;
		const float Square = Track.TimeSquared;
		FCubicWeights Weights;
		Weights.After = HalfCube - Square * 0.5f;
		Weights.Previous = (Square - HalfCube) - Half;
		const float Rising = CubeAndHalf + Square * -2.5f;
		Weights.Current = Rising + 1.0f;
		const float Doubled = (Square + Square) - CubeAndHalf;
		Weights.Next = Half + Doubled;
		return Weights;
	}

	/** The four keyframes' values weighted and summed in their order of storage. */
	inline float Cubic(const FCubicWeights& Weights, float Previous, float Current, float Next, float After)
	{
		float Sum = Weights.Previous * Previous + Weights.Current * Current;
		Sum = Weights.Next * Next + Sum;
		return Weights.After * After + Sum;
	}
}
