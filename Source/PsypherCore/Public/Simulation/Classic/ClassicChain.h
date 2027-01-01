#pragma once

#include "Foundation/Types.h"

namespace Psypher::Simulation
{
	class FLibraryRand;

	/**
	 * Her blows one after another, for as long as none goes by for too long and nobody strikes her: how many they are, and
	 * how many are told of yet, which runs after that.
	 */
	class FClassicChain
	{
	public:
		/** What comes of a step: nothing new; so few that none are told; more; or a whole ten of them. */
		enum class ETells : uint8 { Nothing, TooFew, More, Ten };

		/** Her blow has met a foe. */
		PSYPHERCORE_API void Add();
		/** She was struck: whether there was any to break. */
		PSYPHERCORE_API bool Break();
		PSYPHERCORE_API ETells Step(FLibraryRand& Random);

		int32 Count() const { return Blows; }
		int32 Told() const { return Shown; }
		/** The steps it lasts yet. */
		int32 Lasting() const { return Left; }
		/** How much of what is told is seen, as its time runs out (1: all). */
		PSYPHERCORE_API float Opacity() const;

	private:
		int32 Blows = 0, Shown = 0;
		/** The steps it lasts yet, and those until more are told. */
		int32 Left = 0, Wait = 0;
	};
}
