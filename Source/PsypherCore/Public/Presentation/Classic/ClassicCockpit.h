#pragma once

#include "Presentation/Classic/ClassicBagBoardView.h"
#include "Presentation/Classic/ClassicGauges.h"
#include "Presentation/Classic/ClassicInRefined.h"
#include "Presentation/Classic/ClassicRadar.h"
#include "Presentation/Classic/ClassicResults.h"
#include "Presentation/Classic/ClassicRingView.h"
#include "Presentation/Classic/ClassicRisings.h"
#include "Presentation/Classic/ClassicSpellRingView.h"

#include <array>
#include <functional>
#include <optional>

namespace Psypher { enum class ELanguage : uint8; }
namespace Psypher::Simulation
{
	enum class EClassicAilment : uint8;
	class FClassicFlags;
}

namespace Psypher::Presentation
{
	/** What is told on the screen while the Classic game is played: how she stands, what comes of a fight, and how it went. */
	class FClassicCockpit
	{
	public:
		struct FParts
		{
			FClassicPen Pen;
			ELanguage Language;
			/** The interface's picture that has the soft edges of its windows. */
			uint32 Edges;
			const Simulation::FClassicFlags& Flags;
			/** Who hears the number of each sound. */
			std::function<void(int32)> Plays;
			/** The art of what she may carry, and the windows that name it. */
			Simulation::FClassicArt Things;
			FClassicWindows& Windows;
			/** Refined's gauges in the place of Classic's, if they are wanted. */
			std::optional<FRefinedGaugeParts> Refined = std::nullopt;
		};
		struct FNow
		{
			Simulation::FClassicWorld& World;
			Simulation::FClassicPlayer& Her;
			const Simulation::FClassicPad& Pad;
			float Zoom = 1.0f;
			/** The battle's clock while it is told. */
			std::optional<int32> Time;
			/** She is at home, or no battle keeps the doors shut: who is about is not shown. */
			bool bCalm = false;
			/** The radar is held back: it shows nothing but that it is there. */
			bool bNoRadar = false;
			/** How much farther out than on the original's picture what stands at its sides does. */
			float Beside = 0.0f;
		};

		/** `InArea`: the number of the one she is in; `bInDark`, whether it is dark. */
		PSYPHERCORE_API FClassicCockpit(const FParts& InParts, int32 InArea, bool bInDark = false);
		FClassicCockpit(const FClassicCockpit&) = delete;
		FClassicCockpit& operator=(const FClassicCockpit&) = delete;

		/** Her blow has met a foe; and she was struck. */
		void Met() { Chain.Add(); }
		void WasStruck() { Chain.Break(); }
		void Harmed(const Simulation::FClassicActor& Of, int32 Amount, bool bHers) { Tell(Of, Amount, false, bHers); }
		void Mended(const Simulation::FClassicActor& Of, int32 Amount, bool bHers) { Tell(Of, Amount, true, bHers); }
		/** One of its ailments has come to a degree, or is over (0). */
		PSYPHERCORE_API void Ailed(const Simulation::FClassicActor& Of, Simulation::EClassicAilment Which, int32 Degree);
		/** One is kept off it. */
		PSYPHERCORE_API void Resisted(const Simulation::FClassicActor& Of, Simulation::EClassicAilment Which);
		/** Her strength has come to a level. */
		void Grew(const Simulation::FClassicActor& Her, int32 Level, bool bOfLife) { Growth.emplace(Parts.Pen, Her, Level, bOfLife); }
		/** That she has grown is still told. */
		bool TellsGrowth() const { return Growth.has_value(); }
		/** What is left of its life is told with the other bosses', in a place of its own there or in the first that is free. */
		void ShowLifeOf(const Simulation::FClassicFoe& Boss, std::optional<std::size_t> Place) { Bosses.Add(Boss, Place); }
		/** How the battle went is told, until it is over. */
		PSYPHERCORE_API void TellResults(const FClassicResults::FOf& Of);
		const FClassicResults* Results() const { return Told ? &*Told : nullptr; }

		PSYPHERCORE_API void Step(const FNow& Now);
		/** Refined's gauges in the place of Classic's from now on, or its own again. */
		PSYPHERCORE_API void Wear(const std::optional<FRefinedGaugeParts>& Refined);
		/** After those in the area have been drawn. */
		PSYPHERCORE_API void Draw(FDisplayList& List, const Simulation::FClassicWorld& World, const Simulation::FClassicPlayer& Her);

		/** How far off its own place a lesson's mark stands, to be about the same part of the gauge that is worn, wherever that is. */
		PSYPHERCORE_API std::array<float, 2> MarksOff(int32 Mark) const;

		/** Her gauge and the radar are put away while she deals with a seller. */
		void PutAway(bool bAway) { bPutAway = bAway; }
		/** The board of how she stands lies over all of it. */
		void Cover(bool bIt) { bCovered = bIt; }
		/** Her gauge is seen: neither is it put away nor does she sort her bags before it. */
		PSYPHERCORE_API bool ShowsGauge(const Simulation::FClassicPlayer& Her) const;

		const FClassicHerGauge& HerGauge() const { return Gauge; }
		const FClassicRisings& Rising() const { return Risings; }
		const FClassicChainLine& Row() const { return Chain; }
		const FClassicSpellRingView& SpellRing() const { return Spells; }
		const FClassicBossGauge& BossGauge() const { return Bosses; }
		const FClassicFigures& BattleClock() const { return Time; }

	private:
		void Tell(const Simulation::FClassicActor& Of, int32 Amount, bool bMended, bool bHers);

		FParts Parts;
		int32 Area;
		/** In the dark the radar sees only by the draught that lights it. */
		bool bDark;
		/** Where what stands at the sides of the picture does. */
		FClassicPlacing AtLeft, AtRight;
		FClassicRadar Radar;
		FClassicHerGauge Gauge;
		FClassicChainLine Chain;
		FClassicAilmentRows Ailments;
		FClassicBossGauge Bosses;
		FClassicRisings Risings;
		FClassicRingView Ring;
		FClassicBagBoardView Board;
		FClassicSpellRingView Spells;
		FClassicFigures Time;
		std::optional<FClassicInRefined> InRefined;
		std::optional<FClassicLevelUp> Growth;
		std::optional<FClassicResults> Told;
		float Zoom = 1.0f;
		bool bCalm = true;
		bool bPutAway = false, bCovered = false;
		bool bNoRadar = false;
	};
}
