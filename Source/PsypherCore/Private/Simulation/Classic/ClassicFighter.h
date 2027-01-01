#pragma once

#include "Simulation/Classic/ClassicActor.h"

namespace Psypher::Simulation
{
	/** How something falls and slows: what its fall gains each step and its most, and what its speed across loses. */
	struct FClassicMotion
	{
		float Gravity;
		float MostFall;
		float Slowing;
	};

	/** An actor that moves as a fighter does: it falls, and slows on the ground and, unless it is thrown, in the air. */
	class FClassicFighter : public FClassicActor
	{
	protected:
		using FClassicActor::FClassicActor;

		void MoveAs(const FClassicMotion& Motion);
		/**
		 * Thrown: a part until its animation is over, one until it falls, one until it is down, and one until its
		 * animation is over (true then). An animation to each part; one without its own keeps the one before.
		 */
		bool Blown(std::span<const int16> Animations);
		void Move() override;

		/** It has come down and not left the ground since. */
		bool bDown = false;
		/** In this step the air does not slow it. */
		bool bThrown = false;
	};
}
