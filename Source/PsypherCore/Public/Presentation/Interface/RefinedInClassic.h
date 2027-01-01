#pragma once

#include "Presentation/Classic/ClassicGauges.h"
#include "Simulation/Random/LibraryRandom.h"

#include <list>

namespace Psypher
{
	class FChainCounter;
	class FDamageNumbers;
}

namespace Psypher::Presentation
{
	struct FCockpitFrame;
	struct FInterfaceArtwork;
	class FInterfaceViews;

	/** What Classic's gauges, numbers and bars tell of the Refined game, in the place of its own: how she stands, what ails her, the
	 * bosses' life, her chain, and what bodies lose and regain. */
	class FRefinedInClassic
	{
	public:
		/** The artwork has Classic's interface among it. */
		PSYPHERCORE_API explicit FRefinedInClassic(const FInterfaceArtwork& Artwork);
		FRefinedInClassic(const FRefinedInClassic&) = delete;
		FRefinedInClassic& operator=(const FRefinedInClassic&) = delete;

		/** How the cockpit stands: how much of her gauge is seen, that all of it is away, and how much farther out its sides are. */
		struct FStands
		{
			uint8 HerOpacity = 255;
			bool bAway = false;
			float Beside = 0.0f;
		};
		PSYPHERCORE_API void Follow(const FCockpitFrame& Frame, const FStands& Stands);
		/** The chain and the numbers go on whatever becomes of the cockpit. */
		PSYPHERCORE_API void FollowChain(const FChainCounter& Counter, float Beside);
		PSYPHERCORE_API void FollowNumbers(const FDamageNumbers& Raised, const FInterfaceViews& Views, const std::function<float(float)>& NearerX);
		/** Those numbers there are as a menu comes up stand still under it, unseen, until it is let go. */
		PSYPHERCORE_API void Hold(bool bHold);
		PSYPHERCORE_API void DrawGauges(FDisplayList& List);
		PSYPHERCORE_API void DrawNumbers(FDisplayList& List);
		void DrawChain(FDisplayList& List) { Chain.Draw(List); }

		/** The bad states that Classic has a row for, by their numbers. */
		PSYPHERCORE_API static bool HasRow(int32 State);

		const FClassicHerGauge& HerGauge() const { return Gauge; }
		const FClassicAilmentRows& States() const { return Ailments; }
		const FClassicChainLine& Row() const { return Chain; }
		std::size_t NumbersUp() const { return Numbers.size(); }

	private:
		struct FNumber
		{
			FClassicFigures Figures;
			std::array<float, 2> Place{};
			bool bOnScreen = false, bHeld = false;
			int32 Clock = 0;
		};

		static FClassicPen PenOf(const FInterfaceArtwork& Artwork);

		FClassicPlacing AtLeft, AtMiddle, ChainAt;
		FClassicPen Pen;
		FClassicHerGauge Gauge;
		FClassicAilmentRows Ailments;
		FClassicBossGauge Bosses;
		FClassicBossGauge::FLives Lives{};
		FClassicChainLine Chain;
		std::list<FNumber> Numbers;
		/** Its figures shake by chance, which is none of the game's. */
		Simulation::FLibraryRand Random{Simulation::ELibraryRand::Wide};
		bool bShown = false;
	};
}
