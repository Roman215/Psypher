#pragma once

#include "Foundation/Types.h"

namespace Psypher
{
	/** A heart's beat in the player's hands, by the large motor of the pad: what Classic gives while the POW gauge comes back from
	 * empty, the only time the original shakes a pad. */
	class FHeartBeat
	{
	public:
		/** The steps from one beat to the next, while the heart beats. */
		static constexpr int32 Every = 50;

		/** It beats once, from the beginning. */
		void Begin() { Next = 0; }
		/** How strongly the motor turns in this step, of 255. */
		PSYPHERCORE_API uint8 Step();

	private:
		static constexpr int32 Still = -1;
		int32 Next = Still;
	};

	/** The same in Refined, where the original shakes nothing: once her POW was nearly spent the heart beats while it comes back,
	 * until the gauge is full. */
	class FPowHeart
	{
	public:
		/** A step of her gauge, by what it holds and the most it may; how strongly the motor turns. */
		PSYPHERCORE_API uint8 Step(float Power, float Most);

	private:
		FHeartBeat Beat;
		float Last = 0.0f;
		bool bSpent = false;
		/** The steps the gauge has come back in since it was. */
		int32 Risen = 0;
	};
}
