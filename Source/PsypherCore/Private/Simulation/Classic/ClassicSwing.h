#pragma once

#include "Simulation/Classic/ClassicActor.h"

#include <optional>

namespace Psypher::Simulation
{
	/**
	 * What one swings by: a drawing of its own where they were, whose main track takes them along as far as it goes itself,
	 * until it marks its end or they show another animation.
	 */
	struct FClassicSwing
	{
		FClassicPicture Picture;
		FClassicActor::FPoint Hook{};
		bool bOn = false;
		/** They are where its track ends itself, across or down, not only taken along by what it moves. */
		bool bHangsAcross = false, bHangsDown = false;

		void Begin(const FClassicActor& Whom, int32 Animation);
		/** After each step of theirs. */
		void Carry(FClassicActor& Whom);
		/** The drawing, to be shown: its first step is taken twice. */
		FClassicPicture& Ready();

	private:
		/** Where the track's end was in the last step. */
		std::optional<FClassicActor::FPoint> Was;
		int16 During = -1;
		bool bJustBegun = false;
		bool bNew = false;
	};
}
