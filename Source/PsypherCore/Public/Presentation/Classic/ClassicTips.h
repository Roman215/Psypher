#pragma once

#include "Games/GameId.h"
#include "Presentation/Classic/ClassicFigures.h"
#include "Presentation/Classic/ClassicPanels.h"

#include <optional>

namespace Psypher::Simulation
{
	class FClassicPad;
	struct FClassicSave;
	enum class EClassicAilment : uint8;
}

namespace Psypher::Presentation
{
	/** What the Classic game explains the first time it befalls her, each once in a game: all stands still over it until it has been
	 * read. */
	class FClassicTips
	{
	public:
		/** By their numbers; those of the ailments come before. */
		enum class ETip : uint8 { Poisoned, Burns, Frozen, Dizzy, IsFrog, Cursed, Shops = 8, Pays, HasMap, Falls = 12 };
		static ETip Of(Simulation::EClassicAilment Which);

		/** What has been told is kept in the game, which outlasts it. */
		PSYPHERCORE_API FClassicTips(const FClassicPen& InPen, ELanguage InLanguage, Simulation::FClassicSave& InGame);

		/** To be told as soon as may be, unless it has been. */
		PSYPHERCORE_API void Ask(ETip Which);
		PSYPHERCORE_API bool WasTold(ETip Which) const;
		bool IsAsked(ETip Which) const { return Phase != EPhase::Rests && Tip == Which; }
		/** All stands still, and nobody else reads the pad. */
		bool Holds() const { return Phase != EPhase::Rests && Phase != EPhase::Waits; }
		/** Its words, while they are up (none: null). */
		const FClassicLine* Line() const { return Window ? &*Window : nullptr; }

		/** `bFree`: nothing she does keeps it waiting. */
		PSYPHERCORE_API void Step(const Simulation::FClassicPad& Pad, bool bFree);
		PSYPHERCORE_API void Draw(FDisplayList& List);

	private:
		enum class EPhase : uint8 { Rests, Waits, Opens, Stands, Closes };

		void Go(EPhase To, int32 From);
		int32 Message() const;
		void Open();
		void Prompt(const Simulation::FClassicPad& Pad);

		FClassicPen Pen;
		ELanguage Language;
		Simulation::FClassicSave& Game;
		ETip Tip = ETip::Poisoned;
		EPhase Phase = EPhase::Rests;
		int32 Steps = 0;
		std::optional<FClassicLine> Window;
		std::optional<FClassicFigures> Heading, Press;
		Simulation::FSprite Button;
	};
}
