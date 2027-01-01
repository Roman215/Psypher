#pragma once

#include "Presentation/DisplayList.h"

#include <array>
#include <optional>
#include <vector>

namespace Psypher::Presentation
{
	/**
	 * The picture at any moment between two of the game's steps, for a display that shows more pictures than there are steps: the
	 * one step's frame, carried on toward the next one's. What is in both is moved, turned and posed by so much of its way over the
	 * screen; what only the first has goes along with its view; what only the second has comes with it. Colours and looks change with
	 * the steps, as do drawings the animation itself swaps from one step to the next.
	 */
	class PSYPHERCORE_API FFrameMotion
	{
	public:
		/** A step's frame. The one before it is kept to be shown on the way to it, unless it follows on none. */
		void Take(FDisplayFrame&& Frame);
		/** The next frame follows on none: it is of another stage, say. */
		void Restart() { bFollows = false; }

		/** The last frame taken, as it is. */
		const FDisplayFrame& Newest() const { return After; }
		/** The picture so much of the way (0 to 1) from the frame before to the last. It looks into both, until another is taken. */
		FDisplayFrame At(float Part);

	private:
		void PairItems();

		std::optional<FDisplayFrame> Before;
		FDisplayFrame After;
		bool bFollows = false;
		/** For each item of the frame before, by view, its place in the last one's (-1 it is not there); found when the first picture between
		 * the two is wanted. */
		std::array<std::vector<int32>, DisplayViewCount> Partners;
		bool bPaired = false;
	};
}
