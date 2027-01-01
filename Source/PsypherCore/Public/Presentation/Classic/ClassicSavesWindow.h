#pragma once

#include "Presentation/Classic/ClassicFigures.h"
#include "Presentation/Classic/ClassicPanels.h"
#include "Simulation/Story/SavedGame.h"

#include <array>
#include <functional>
#include <optional>
#include <vector>

namespace Psypher { class FClassicSaves; }
namespace Psypher::Simulation
{
	class FClassicPad;
	struct FClassicSave;
}

namespace Psypher::Presentation
{
	class FDisplayList;

	/** The places for saved games one under another, or games to go on with, what is told of each, and a cursor that goes over to the
	 * chosen one. */
	class FClassicSavesList
	{
	public:
		/** What each row tells of (null: a place without a game); it outlasts the list, or is told anew. */
		using FGames = std::vector<const Simulation::FClassicSave*>;
		/** `Wings` has the art of the butterflies that come over it in the end. A game's date is told, or its day and the minute. */
		PSYPHERCORE_API FClassicSavesList(const FClassicPen& InPen, const FClassicPen& InWings, FGames InGames, int32 StandsOn, bool bInToTheMinute);

		/** The rows are told anew. */
		PSYPHERCORE_API void Tell(FGames InGames);
		/** The number of the sound to be heard (none: 0); a place without a game may be taken, or is refused. */
		PSYPHERCORE_API int32 Step(const Simulation::FClassicPad& Pad, bool bMayBeEmpty);
		/** A step in which nothing is chosen from it. */
		void Rest() { Taken.reset(); }
		PSYPHERCORE_API void Draw(FDisplayList& List);

		int32 Chosen() const { return Row; }
		/** The place taken in this step, or `LeftIt` (none: neither). */
		const std::optional<int32>& Answer() const { return Taken; }
		static constexpr int32 LeftIt = -1;

	private:
		static constexpr std::size_t Books = 7;
		/** As many rows are seen at once. */
		static constexpr int32 Seen = 5;
		/** The rows that are seen, about the chosen one. */
		void Lay();

		struct FPlace
		{
			bool bGame = false;
			Simulation::FSprite Frame;
			std::array<Simulation::FSprite, Books> Stars;
			std::vector<FClassicFigures> Figures;
		};

		FClassicPen Pen, WingsPen;
		FGames Games;
		bool bToTheMinute;
		std::vector<FPlace> Places;
		Simulation::FSprite Cursor, Wings;
		std::optional<Simulation::FSprite> Bar;
		float CursorDown = 0.0f;
		/** The row chosen, and the first of those that are seen. */
		int32 Row = 0, First = 0, Steps = 0;
		std::optional<int32> Taken;
	};

	/** Where a game is loaded or saved, or gone on with: the list, the questions before one is written over another, and what came of it. */
	class FClassicSavesWindow
	{
	public:
		enum class EFor : uint8 { Loading, Saving, GoingOn };
		enum class EAnswer : uint8 { None, Done, GivenUp };
		/** The game played is written to a place: whether it could be. */
		using FWrites = std::function<bool(int32)>;

		/** `Saves` outlasts it. */
		PSYPHERCORE_API FClassicSavesWindow(const FClassicPen& InPen, const FClassicPen& InWings, const FClassicSaves& InSaves, EFor InFor, FWrites InWrites);

		/** The number of the sound to be heard (none: 0). */
		PSYPHERCORE_API int32 Step(const Simulation::FClassicPad& Pad);
		PSYPHERCORE_API void Draw(FDisplayList& List);

		EAnswer Answer() const { return Given; }
		/** The place chosen last; or the game that is gone on with, among those there are, the last one first. */
		int32 Place() const { return List.Chosen(); }
		const std::vector<TSavedGame<Simulation::FClassicSave>>& ToGoOnWith() const { return Latest; }
		/** What is asked, and what is said (none: null). */
		const FClassicYesNo* Question() const { return Asked && Phase == EPhase::Asks ? &*Asked : nullptr; }
		const FClassicLine* Line() const { return Says ? &*Says : nullptr; }
		bool CanChoose() const { return Phase == EPhase::Chooses; }

	private:
		enum class EPhase : uint8 { Chooses, Asks, Writes, Wrote, Tells, Told };

		FClassicSavesList::FGames Games() const;
		void Enter(EPhase Next);
		void Ask(int32 Message);
		void Say(int32 Message);
		void Take(int32 Which);
		void Hear(FClassicYesNo::EAnswer Answer);

		FClassicPen Pen;
		const FClassicSaves& Saves;
		EFor For;
		FWrites Writes;
		std::vector<TSavedGame<Simulation::FClassicSave>> Latest;
		FClassicSavesList List;
		std::optional<FClassicHint> Hint;
		std::optional<FClassicYesNo> Asked;
		std::optional<FClassicLine> Says;
		Simulation::FSprite Works;
		int32 WorksShown = 0;
		EPhase Phase = EPhase::Chooses;
		/** The steps it has been in its phase. */
		int32 Steps = 0;
		bool bLeaves = false, bWritten = false;
		EAnswer Given = EAnswer::None;
	};
}
