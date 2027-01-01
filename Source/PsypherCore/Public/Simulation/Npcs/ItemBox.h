#pragma once

#include "Simulation/Npcs/RefinedNpc.h"

namespace Psypher
{
	/**
	 * One of the stage's item boxes, of eight looks: spoken to, it opens, her bag is shown beside what her box holds, and it
	 * shuts again once she is done. What it holds is the same at every one.
	 */
	class FItemBox final : public FRefinedNpc
	{
	public:
		/** Its number among the stage's speakers. */
		static constexpr int32 NpcNumber = 34;
		static PSYPHERCORE_API bool Is(const FCharacterFields& Character);

		PSYPHERCORE_API FItemBox(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, const FCharacterFields& Row, const FNpcInteraction& Interaction);

	protected:
		int32 MapAnimation(int32 Request) override;
		void Dispatch(uint16 Number) override;

	private:
		void OpenAction();
		void ExchangeAction();
		void ShutAction();
		/** Of the looks drawn side by side in its file, its own alone. */
		void ShowOwnLook();
	};
}
