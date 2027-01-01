#pragma once

#include "Simulation/Interface/InterfaceScreen.h"

#include <optional>
#include <vector>

namespace Psypher
{
	/**
	 * Lines of which one is to be chosen, listed over whatever is up (Refined): the help of the one under the cursor is told
	 * at the picture's foot, and they go once one is taken; or with none, where that is allowed.
	 */
	class PSYPHERCORE_API FChoiceDialog final : public FInterfaceScreen
	{
	public:
		/** A line and its help, by their numbers among the game's. */
		struct FLine
		{
			int32 Words = -1, Help = -1;
		};

		/** Opened as it is made. */
		FChoiceDialog(std::vector<FLine> InLines, bool bInMayLeave, const FSpriteAnimationSet* Sprites);

		const std::vector<FLine>& Lines() const { return Listed; }
		/** The line under the cursor. */
		std::size_t Choice() const { return Chosen; }
		/** The line taken; none when it was left without, or while it is up. */
		std::optional<std::size_t> Answer() const { return Closed() ? Taken : std::nullopt; }
		/** The animation a line's plate plays. */
		int32 Plate(std::size_t Index) const { return Plates[Index].Playing(); }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void Carry(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		std::vector<FLine> Listed;
		std::vector<FScreenSprite> Plates;
		bool bMayLeave;
		std::size_t Chosen = 0;
		std::optional<std::size_t> Taken;
	};
}
