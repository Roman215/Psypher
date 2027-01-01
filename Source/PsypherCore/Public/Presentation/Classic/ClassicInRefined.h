#pragma once

#include "Foundation/Types.h"

#include <array>
#include <memory>

namespace Psypher { struct FRefinedParameters; }
namespace Psypher::Simulation
{
	class FClassicActor;
	class FClassicPlayer;
	class FClassicWorld;
}

namespace Psypher::Presentation
{
	class FClassicBossGauge;
	class FClassicChainLine;
	class FDisplayList;
	struct FInterfaceArtwork;

	/** What Refined's gauges are drawn from; both outlast them. */
	struct FRefinedGaugeParts
	{
		const FInterfaceArtwork* Artwork = nullptr;
		const FRefinedParameters* Parameters = nullptr;
		/** Whose colours they have, of Refined's five. */
		int32 Character = 0;
	};

	/** What Refined's gauges, numbers and bars tell of the Classic game, in the place of its own: how she stands, what ails her, the
	 * bosses' life, her chain, what bodies lose and regain, and what each has left. */
	class FClassicInRefined
	{
	public:
		PSYPHERCORE_API explicit FClassicInRefined(const FRefinedGaugeParts& Parts);
		PSYPHERCORE_API ~FClassicInRefined();

		/** A body lost or was given back so much of its life; it is hers. */
		PSYPHERCORE_API void Tell(const Simulation::FClassicActor& Of, int32 Amount, bool bMended, bool bHers);

		struct FNow
		{
			const Simulation::FClassicWorld& World;
			const Simulation::FClassicPlayer& Her;
			const FClassicChainLine& Chain;
			const FClassicBossGauge& Bosses;
			/** Nobody fights: what each has left is not shown. */
			bool bCalm = false;
			/** How much farther out than on the original's picture what stands at its sides does. */
			float Beside = 0.0f;
		};
		PSYPHERCORE_API void Step(const FNow& Now);
		/** From a part of Classic's own gauge that a lesson marks, by the mark's number, to the same of Refined's. */
		PSYPHERCORE_API static std::array<float, 2> MarksOff(int32 Mark);
		/** Which of its parts are seen: hers, the bosses' and the count of her blows. */
		struct FSeen
		{
			bool bGauge = true, bBosses = true, bRow = true;
		};
		/** Its parts, and a step of what they play. */
		PSYPHERCORE_API void Draw(FDisplayList& List, const FSeen& Seen);

	private:
		struct FGauges;
		std::unique_ptr<FGauges> Gauges;
	};
}
