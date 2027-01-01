#pragma once

#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Interface/InterfaceScreen.h"

#include <optional>

namespace Psypher
{
	/** The difficulty asked before the first chapter of a game: three of them, and the hardest once a game has been played
	 * to its end. There is no way back out of it. */
	class PSYPHERCORE_API FDifficultyScreen final : public FInterfaceScreen
	{
	public:
		/** The animation it shows, a track of which is each item, its light and its light as it is taken. */
		static constexpr int32 Picture = 5;
		static constexpr int32 TracksOfEach = 3;
		/** The frames it takes to come up. */
		static constexpr int32 ComesIn = 30;
		/** The line that tells of the first; each other's follows. */
		static constexpr int32 FirstHelp = 0x24E;

		FDifficultyScreen(bool bWithHardest, const FSpriteAnimationSet* Sprites);

		int32 Items() const { return Count; }
		int32 Choice() const { return Chosen; }
		bool Taken() const { return bTaken; }
		/** How often its picture has been played from its start. */
		uint32 Plays() const { return PlayCount; }
		/** The one taken, once the screen has gone dark. */
		std::optional<EDifficulty> Answered() const
		{
			return bTaken && Closed() ? std::optional(static_cast<EDifficulty>(Chosen)) : std::nullopt;
		}

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;

	private:
		void Play();

		int32 Count;
		int32 Chosen = 0;
		bool bTaken = false;
		uint32 PlayCount = 0;
	};
}
