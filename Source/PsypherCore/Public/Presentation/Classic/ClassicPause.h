#pragma once

#include "Presentation/Classic/ClassicArchive.h"
#include "Presentation/Classic/ClassicOptions.h"
#include "Presentation/Classic/ClassicPanels.h"
#include "Presentation/Classic/ClassicSavesWindow.h"
#include "Presentation/Classic/ClassicStatusBoard.h"
#include "Presentation/Classic/ClassicTexts.h"
#include "Simulation/Classic/ClassicFade.h"

#include <array>
#include <functional>
#include <memory>
#include <optional>

namespace Psypher { class FClassicSaves; class FStoryArchive; struct FGameOptions; }
namespace Psypher::Simulation { class FClassicPad; class FClassicFlags; }

namespace Psypher::Presentation
{
	class FDisplayList;

	/** What the pause menu works on, all of it the running game's. */
	struct FClassicPauseParts
	{
		FClassicPen Pen;
		/** One with the art of the butterflies over the saved games. */
		FClassicPen Wings;
		Simulation::FClassicFlags& Flags;
		FGameOptions& Options;
		FStoryArchive& Story;
		const FClassicSaves& Saves;
		/** The story is told to the archive, before it opens. */
		std::function<void()> TellsStory;
		/** The game is written to a place: whether it could be. */
		FClassicSavesWindow::FWrites Writes;
		/** Hears the number of each sound. */
		std::function<void(int32)> Plays;
		/** The board of how she stands who is played (nobody is: null). */
		std::function<std::unique_ptr<FClassicStatusBoard>()> MakesBoard;
		FClassicPortParts Port;
	};

	/** The menu the game is paused with: the stage again, back to the base, the texts, the story's scenes, saving, the options. */
	class FClassicPause
	{
	public:
		enum class ERow : uint8 { Again, Base, Texts, Archive, Save, Options };
		static constexpr std::size_t RowCount = 6;
		/** How it ended: the game goes on, the stage is begun again with what she had or with what she has, a scene of the archive is
		 * asked for, or the game is left. */
		enum class EEnd : uint8 { None, GoesOn, Again, Base, PlaysScene, Leaves };
		/** The rows that cannot be chosen where she is, and whether that is the room where nothing is lost by saving. */
		struct FWhere
		{
			bool bNoAgain = false, bNoBase = false, bNoArchive = false, bNoSave = false;
			bool bRoom = false;
			/** The book in play, whose character's guard the options tell of. */
			int32 Book = 0;
		};

		PSYPHERCORE_API FClassicPause(const FClassicPauseParts& InParts, const FWhere& InWhere);

		PSYPHERCORE_API void Step(const Simulation::FClassicPad& Pad);
		PSYPHERCORE_API void Draw(FDisplayList& List);

		EEnd End() const { return Phase == EPhase::Over ? Given : EEnd::None; }
		/** It closes, and the view goes back. */
		bool Closes() const { return Phase == EPhase::Closes || Phase == EPhase::Over; }

		bool CanChoose() const { return Phase == EPhase::Chooses; }
		ERow Chosen() const { return static_cast<ERow>(Row); }
		/** What it has open over it (none: null). */
		const FClassicYesNo* Question() const { return Asked && (Phase == EPhase::Asks || Phase == EPhase::AsksOn) ? &*Asked : nullptr; }
		const FClassicOptions* Options() const { return Sets ? &*Sets : nullptr; }
		const FClassicTexts* Texts() const { return Reads ? &*Reads : nullptr; }
		const FClassicArchive* Archive() const { return Table ? &*Table : nullptr; }
		const FClassicStatusBoard* Board() const { return Tells.get(); }
		const FClassicSavesWindow* Saving() const { return Saves ? &*Saves : nullptr; }

	private:
		enum class EPhase : uint8 { Opens, Chooses, Asks, Options, Texts, Darkens, Archive, Clears, Saves, AsksOn, Board, Closes, Over };

		/** A row's sprite, which comes, stands, is the one chosen or taken, and goes. */
		class FRow
		{
		public:
			FRow(const FClassicPen& Pen, std::size_t InNumber, bool bInShut);

			void Step();
			void Leave();
			bool IsGone() const { return Phase == EPhase::Gone; }

			Simulation::FSprite Sprite;
			bool bShut = false, bChosen = false, bTaken = false;

		private:
			enum class EPhase : uint8 { Comes, ShowsShut, Rests, Turns, Stands, Taken, TurnsBack, Waits, Goes, Gone };

			/** It plays one of its animations; whether that has come to its mark. */
			bool Plays(char Which);

			std::size_t Number;
			EPhase Phase = EPhase::Comes;
			int32 Waited = 0;
		};

		void Enter(EPhase Next) { Phase = Next; }
		void StandOn(int32 Which);
		void Choose(const Simulation::FClassicPad& Pad);
		void Take();
		void Ask(int32 Message, EPhase Next);
		void Hear(FClassicYesNo::EAnswer Answer);
		void Close(EEnd How);
		void Play(int32 Sound) const;
		int32 Says() const;

		FClassicPauseParts Parts;
		FWhere Where;
		EPhase Phase = EPhase::Opens;
		EEnd Given = EEnd::GoesOn;
		Simulation::FSprite Frame;
		std::array<FRow, RowCount> Rows;
		int32 Row = 0;
		FClassicChoiceHint Hint;
		std::optional<FClassicYesNo> Asked;
		std::optional<FClassicOptions> Sets;
		std::optional<FClassicTexts> Reads;
		std::optional<FClassicArchive> Table;
		std::optional<FClassicSavesWindow> Saves;
		std::unique_ptr<FClassicStatusBoard> Tells;
		Simulation::FClassicFade Dark;
	};
}
