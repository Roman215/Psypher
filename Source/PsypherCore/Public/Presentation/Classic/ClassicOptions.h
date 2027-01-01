#pragma once

#include "Presentation/Classic/ClassicPanels.h"
#include "Presentation/Classic/ClassicPortOptions.h"
#include "Simulation/Classic/ClassicFlags.h"

#include <array>
#include <optional>
#include <string_view>

namespace Psypher { struct FGameOptions; }
namespace Psypher::Simulation { class FClassicPad; }

namespace Psypher::Presentation
{
	class FDisplayList;

	/** The buttons as the options name them, by their own numbers. */
	namespace ClassicButtons
	{
		constexpr int32 Unassigned = 9;
		/** The picture among the words of the button each thing she does is given, by whose book it is (none of its own: the first). */
		PSYPHERCORE_API std::array<uint8, Simulation::ClassicWord::Buttons> Icons(const Simulation::FClassicFlags& Flags, int32 Book);
	}

	/**
	 * The options of the Classic game: its settings (how hard it is, its sound, the timer, the balloons' colour), the buttons, and the
	 * special ones that make it more than it first was; behind them the port's own. What every game shares goes into the port's options,
	 * the rest into the flags of the game that is played: from the title, where none is, it is left out.
	 */
	class FClassicOptions
	{
	public:
		/** The flags and what is shared outlast it; the guard's button is that of whom the book is played with. */
		PSYPHERCORE_API FClassicOptions(const FClassicPen& InPen, Simulation::FClassicFlags& InFlags, FGameOptions& InShared, int32 InBook = 0,
			const FClassicPortParts& InPort = {}, bool bInFromTitle = false);
		FClassicOptions(const FClassicOptions&) = delete;
		FClassicOptions& operator=(const FClassicOptions&) = delete;

		/** The number of the sound to be heard (none: 0). */
		PSYPHERCORE_API int32 Step(const Simulation::FClassicPad& Pad);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		/** They have been left, and nothing of them is up. */
		bool IsOver() const { return Page == EPage::Left; }

		enum class EPage : uint8 { First, Game, Buttons, Special, Port, Difficulty, SaysDifficulty, Sound, Colour, AsksButtons, Left };
		EPage Shown() const { return Page; }
		const FClassicChoice& Choice() const { return Rows.Choice; }
		const FClassicYesNo* Question() const { return Asked && Page == EPage::AsksButtons ? &*Asked : nullptr; }
		/** The port's own, while they are up (else: null). */
		const FClassicPortOptions* OfPort() const { return Ports ? &*Ports : nullptr; }

	private:
		void Open(EPage Next);
		FClassicChoice::FAsked AskedOn(EPage Of) const;
		/** The voices' language, a game's own, is among the sounds. */
		bool HasVoicesRow() const { return Port.bHasEnglishVoices && !bFromTitle; }
		/** A row taken on a page, or `LeftIt`. */
		void Take(int32 Row);
		void StepSound(const Simulation::FClassicPad& Pad);
		int32 StepButtons(const Simulation::FClassicPad& Pad);
		void ShowSound();
		void ShowButtons();
		/** Two things are done by one button. */
		bool IsTwice(std::size_t Action) const;
		int32 ButtonOf(std::size_t Action) const;
		/** The flags' word that keeps an action's button. */
		int32 WordOf(std::size_t Action) const;
		void HearButtons();

		FClassicPen Pen;
		Simulation::FClassicFlags& Flags;
		int32 Book;
		bool bFromTitle;
		FGameOptions& Shared;
		EPage Page = EPage::First;
		/** The rows the first two pages were last left on. */
		int32 FirstRow = 0, GameRow = 0;
		FClassicToldChoice Rows;
		FClassicPortParts Port;
		std::optional<FClassicPortOptions> Ports;
		std::optional<FClassicLine> Says;
		int32 SaysFor = 0;
		std::optional<FClassicYesNo> Asked;
		/** The place of each action's button in its own list, as they are chosen; a ready arrangement that was taken (none: -1). */
		std::array<int32, Simulation::ClassicWord::Buttons> Picked{};
		int32 Ready = -1;
	};
}
