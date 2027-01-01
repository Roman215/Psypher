#pragma once

#include "Formats/RefinedParameters.h"
#include "Games/ButtonPages.h"
#include "Games/ClassicChapter.h"
#include "Games/ClassicMemory.h"
#include "Games/ClassicSaves.h"
#include "Games/ClassicScenes.h"
#include "Games/PlayedGame.h"
#include "Games/RefinedStageSound.h"
#include "Games/SceneResources.h"
#include "Games/TrophyNotices.h"
#include "Input/HeartBeat.h"
#include "Presentation/Classic/ClassicOptions.h"
#include "Presentation/Classic/ClassicPause.h"
#include "Presentation/Classic/ClassicPrologue.h"
#include "Presentation/Classic/ClassicSavesWindow.h"
#include "Presentation/Classic/ClassicSendOff.h"
#include "Presentation/Classic/ClassicStaffRoll.h"
#include "Presentation/Classic/ClassicStatusBoard.h"
#include "Presentation/Classic/ClassicTitle.h"
#include "Presentation/Classic/ClassicWindows.h"
#include "Presentation/Interface/PortMark.h"
#include "Presentation/RefinedViews.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicRoom.h"
#include "Simulation/Classic/ClassicSave.h"
#include "Simulation/Classic/ClassicTrophies.h"
#include "Simulation/GameOptions.h"
#include "Simulation/Player/LogicalInputs.h"
#include "Simulation/Player/PadBindings.h"
#include "Sound/ClassicSound.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace Psypher
{
	class FGameSaves;

	/**
	 * The game of the Classic mode as it is played: its title, then Alice's room, where its books lie, with the windows its interface
	 * opens over it. Reading is done between two steps (`GoOn`).
	 */
	class FClassicGame final : public IPlayedGame, private IClassicPlay, private Simulation::IClassicRoom
	{
	public:
		/** `Files` are those of the Refined mode of the same release, whose interface lends the scenes a sign; `Saves`, which outlast
		 * it, keep its games and the options; heard or not. */
		PSYPHERCORE_API static TResult<std::unique_ptr<FClassicGame>> Load(const FGameFiles& Files, FGameSaves& Saves, bool bHeard);
		PSYPHERCORE_API ~FClassicGame() override;
		FClassicGame(const FClassicGame&) = delete;
		FClassicGame& operator=(const FClassicGame&) = delete;

		/** The game in play. */
		const Simulation::FClassicSave& Played() const { return Game; }
		Simulation::FClassicSave& Played() { return Game; }
		/** The title, from its beginning. */
		PSYPHERCORE_API void OpenTitle();
		/** Alice comes into her room, the game's own sign before it or not. */
		PSYPHERCORE_API std::optional<FError> OpenRoom(const FGameFiles& Files, bool bSign);

		/** In her room: a book is opened, to be played from where it was left last. */
		void OpenBook(int32 Book) override { Opened = Book; }

		/** Between two steps: what has come to be read is. */
		PSYPHERCORE_API std::optional<FError> GoOn(const FGameFiles& Files) override;
		/** A step by the pad as it is held, and what it draws. */
		PSYPHERCORE_API Presentation::FDisplayFrame Step(const FPadState& Held) override;

		const FScenePictures& Pictures() const override { return ScenePictures; }
		const FGameOptions& Options() const override { return Settings; }
		PSYPHERCORE_API bool TellsStory() const override;
		PSYPHERCORE_API void KeepOptions() override;
		/** She is saved where the pause menu would open, as she came onto the stage; in Alice's room the game is, as it stands. */
		PSYPHERCORE_API void QuickSave() override;
		PSYPHERCORE_API bool MayQuickLoad() override;
		void GoToQuickSave() override { bToQuickSave = true; }
		/** The port's line that is told over the game now (none: nothing is). */
		std::optional<int32> TellsLine() const { return Notices.LineTold(); }
		/** The notices of its own trophies. */
		const FTrophyNotices& Telling() const { return Notices; }
		void SetWindow(float WidthOverHeight) override { WindowWidth = Presentation::ScreenWidthOf(WidthOverHeight); }
		void SetGameWindow(IGameWindow* Given) override { PortParts.Window = Given; }
		void SetGameUpdates(IGameUpdates* Given) override { PortParts.Updates = Given; }
		PSYPHERCORE_API void SetGameAchievements(IGameAchievements* Given, IGameTyping* Typing) override;
		void DressNotices(std::shared_ptr<const Presentation::FNoticeDress> Dress) override
		{
			PortParts.bTrophyStyles = Dress != nullptr;
			Notices.Dress(std::move(Dress));
		}
		/** Counted up each time another place is come to. */
		uint32 Entries() const override { return EntryCount; }
		/** How strongly the pad's large motor turns now, of 255. */
		uint8 Shakes() const override { return Shaking; }
		/** The step's length of sound, left and right by turns. */
		std::span<const float> Mixed() const override { return Sound->Mixed(); }
		std::span<const float> MixOn() override
		{
			Sound->Mix();
			return Sound->Mixed();
		}
		const FRefinedStageSound& StageSound() const { return *Sound; }

		/** The book that has been opened, to be played from here on (none yet). */
		std::optional<int32> BookOpened() const { return Opened; }
		/** The book in play (none: null). */
		const FClassicChapter* Plays() const { return Chapter.get(); }
		/** On its title it has been left: for the other game, for itself in another language, or altogether. */
		std::optional<ELeftFor> LeftFor() const override { return Left; }

		/** The title, the list a game is loaded from or gone on with, the title's options, the pause menu, while they are up (else: null). */
		const Presentation::FClassicTitle* Title() const { return Opening ? &*Opening : nullptr; }
		const Presentation::FClassicSavesWindow* Loading() const { return Loads ? &*Loads : nullptr; }
		const Presentation::FClassicOptions* OptionsOfTitle() const { return Sets ? &*Sets : nullptr; }
		const Presentation::FClassicPause* Paused() const { return Pause ? &*Pause : nullptr; }
		/** The board she has asked for in play, that tells how she stands (else: null). */
		const Presentation::FClassicStatusBoard* Board() const { return HerBoard.get(); }
		/** The list the story offers to save the game to, while it is up (else: null). */
		const Presentation::FClassicSavesWindow* Offered() const { return Keeps ? &*Keeps : nullptr; }
		/** What a book opens with, who is chosen to be sent to the last battles, and the staff roll, while they are up (else: null). */
		const Presentation::FClassicPrologue* Prologue() const { return Tells ? &*Tells : nullptr; }
		const Presentation::FClassicSendOff* Sending() const { return Sends ? &*Sends : nullptr; }
		const Presentation::FClassicStaffRoll* StaffRoll() const { return Roll ? &*Roll : nullptr; }
		/** What its scripts hold back. */
		const Simulation::FClassicHolds& Holding() const { return HeldBack; }
		/** Its title was left alone, and scenes of the story are shown. */
		bool ShowsStory() const { return bShowsStory; }

		/** What is played of the area, and the windows over it. */
		const FClassicScenes& Stage() const { return *Scenes; }
		const Presentation::FClassicWindows& Interface() const { return *Windows; }
		/** The archive of the story, as it was last left. */
		const FStoryArchive& Archive() const { return Story; }

	private:
		explicit FClassicGame(FGameSaves& InSaves);

		std::optional<FError> Read(const FGameFiles& Files, bool bHeard);
		std::optional<FError> ReadArt(const FGameFiles& In, std::string_view Set, std::string_view Picture, EKept Kept, Presentation::FSpriteSheet& Into);
		Presentation::FClassicPen PenOf(const Presentation::FSpriteSheet& Art) const;
		/** A script of the game's own files run from its beginning: the room's, or a scene of the archive's (told alone). */
		std::optional<FError> Begin(const FGameFiles& Files, std::string_view Script, const std::optional<FArchivedScene>& Archived);
		std::optional<FError> PlayArchived(const FGameFiles& Files);
		/** The script goes on, and what it has come to ask for is read. */
		std::optional<FError> GoOnInScenes(const FGameFiles& Files);
		/** The stage she comes to in the book that is played; or the book that has just been opened. */
		std::optional<FError> PlayOn(const FGameFiles& Files, bool bFirst);
		/** A book that has never been begun, or was told to its end, opens with what it tells of. */
		bool BeginsAnew(int32 Book) const;
		std::optional<FError> TellPrologue(const FGameFiles& Files);
		void StepPrologue(IClassicScript& Script);
		bool ChooseWho(int32 Passes, IClassicScript& Script);
		bool RollStaff(int32 Passes, IClassicScript& Script);
		void StepRoll(IClassicScript& Script);
		std::optional<FError> GoOnFromTitle(const FGameFiles& Files);
		/** A game that lies apart from the places is played on: in its book, or in the room. */
		std::optional<FError> GoOnWith(const FGameFiles& Files, const FClassicSaves::FQuick& Kept);
		/** The game saved on its own as it stands, in a book or in the room, whether a battle was won since the last time; and where the book
		 * that is played goes on somewhere else. */
		void SaveOnItsOwn(std::optional<int32> Book, bool bWon);
		void SaveOnLeaving();
		/** The next of the scenes that show the game to one who has left its title alone. */
		std::optional<FError> ShowStory(const FGameFiles& Files);
		Presentation::FDisplayFrame TickTitle();
		/** The port's mark, told what is new, while the title's menu is there to show it. */
		Presentation::FPortMark* ShownMark();
		/** What is up on the way left for a book or the room: the title, scenes, another book. */
		void PutAway();
		/** The trophies asked for in a step taken up: those not held yet are earned, and to be told of; and the next of those is. */
		void TakeTrophies();
		void TellTrophies();
		/** RetroAchievements looks at the step's end; and the next of those unlocked is told of, once its picture has come or was waited for. */
		void FollowAchievements();
		void TellAchievements();
		bool MayPause() const;
		void OpenPause();
		void StepPause(IClassicScript& Script);
		/** Whether her board has all stand still behind it in this step. */
		bool StepBoard();
		/** The time played goes on by a step, where somebody is played and it is not held back. */
		void CountStep();
		void FollowDevice(EButtonStyle PlayedWith);
		/** All that plays goes by the options as they have just been set. */
		void FollowSettings();
		/** Another language is chosen than its texts are in. */
		bool ChangesLanguage() const { return PortParts.Languages.Changes(Settings.Port.Language); }
		/** Refined's gauges in the place of Classic's, if they are wanted. */
		std::optional<Presentation::FRefinedGaugeParts> GaugesWanted() const;
		bool OfferSave(int32 Passes, IClassicScript& Script);
		/** The archive knows how far each book has been told. */
		void TellStory();
		/** How far a book has been played, for its plate. */
		Presentation::FClassicBookStanding Standing(int32 Book) const;

		Simulation::FClassicFlags& Flags() override { return Game.Flags; }
		std::span<const Simulation::FClassicArtFiles> PlayedArts(std::string_view Name) const override;
		std::unique_ptr<Simulation::FClassicActor> MakePlayed(std::string_view Name, Simulation::FClassicWorld& World) override;
		void Enter(IClassicScript& Script) override;
		void Leave(IClassicScript& Script) override;
		std::string AreaFor(const std::string& Named, bool bTellsStory) override { return Chapter ? Chapter->AreaFor(Named, bTellsStory) : Named; }
		FClassicPiece MusicFor(int32 Number) const override { return Chapter ? Chapter->MusicFor(Number) : FClassicPiece{Number}; }
		std::vector<Simulation::FClassicArtFiles> ArtsFor(const FStageCommand& Command) override;
		std::optional<FError> ReadFor(const FStageCommand& Command, const FGameFiles& Classic) override;
		std::optional<bool> Run(const FStageCommand& Command, int32 Passes, IClassicScript& Script) override;
		bool Holds() const override { return Chapter && Chapter->Holds(); }
		bool HasOwnSign() const override { return Windows->ShowsSign(); }
		const Simulation::FClassicPlayed* GoesBy() const override;
		Presentation::FClassicCard::EBefore Before() const override { return Chapter ? Chapter->Before() : Presentation::FClassicCard::EBefore::Home; }
		bool NamesPlaces() const override { return bNamesPlaces; }
		void StepWindows(IClassicScript& Script, bool bTellsStory) override;
		void DrawWindows(Presentation::FDisplayList& List) override;
		bool IsPeaceful() const override { return Chapter && Chapter->IsPeaceful(); }
		bool PutsLineOn() const override { return Chapter && Chapter->PutsLineOn(); }
		bool MaySkip() const override { return !Roll || !Roll->Holds(); }
		void EndStaffRoll(int32 Steps) override
		{
			if (Roll) { Roll->Go(Steps); }
		}

		const Simulation::FClassicPad& Pad() const override { return PadNow; }
		int32 BooksTold() const override { return Game.BooksTold; }
		bool HasEnglishVoices() const override { return PortParts.bHasEnglishVoices; }
		void Say(int32 Message) override { Windows->Say(Message); }
		void Hint(int32 Message) override { Windows->Hint(Message); }
		void Name(int32 Message, const Simulation::FClassicActor& Of, float Aside) override { Windows->Name(Message, Of, Aside); }
		void ShowPlate(std::optional<int32> Book) override;
		void Ask(int32 Message) override { Windows->Ask(Message, Presentation::FClassicYesNo::EChoice::Yes); }
		EAnswer Answer() override;
		void Choose(EChoice Which, int32 StandsOn) override;
		std::optional<int32> Chosen() override { return Windows->TakeChosen(); }
		int32 Play(int32 Number) override;
		bool IsHeard(int32 Playing) const override;
		bool ShowsSign() const override { return Windows->ShowsSign(); }
		void OpenArchive() override;
		bool ShowsArchive() const override { return Windows->ShowsArchive(); }

		FGameSaves& Saves;
		FGameOptions Settings;
		FScenePictures ScenePictures;
		FSceneAnimations Animations;
		FRefinedParameters Parameters;
		Presentation::FSpriteSheet RefinedInterface, Sign;
		uint32 FirstFont = 0, SecondFont = 0;
		/** The picture that has the soft edges of the interface's windows. */
		uint32 Edges = 0;
		/** The messages of the game's own sheet. */
		std::vector<std::string> Messages;
		/** The views the sounds in an area are placed by. */
		Presentation::FDisplayList Views;
		std::unique_ptr<FRefinedStageSound> Sound;
		/** What its windows sound with. */
		std::unique_ptr<FClassicSound> WindowSounds;

		Simulation::FClassicSave Game;
		Simulation::FClassicTrophyAsks Asks{Game.Flags, Game.Counts};
		/** Its trophies (none: the player's copy has none), and what tells of those earned, heard or not. */
		std::vector<FTrophy> Trophies;
		FTrophyNotices Notices;
		/** The memory of the console the game would have, for RetroAchievements; the one that is to be told of next, and for how many steps. */
		FClassicMemory Memory;
		std::optional<FAchievementNotice> NextTold;
		int32 NextWaits = 0;
		bool bHeard = false;
		Simulation::FClassicPad PadNow;
		FHeartBeat Heart;
		uint8 Shaking = 0;
		std::optional<FPadBindings> Bindings;
		FLogicalInputs Inputs;
		/** The pictures of the buttons its controls have, as the words ask for them. */
		std::array<uint8, Simulation::ClassicWord::Buttons> ControlIcons{};
		/** The device that is played with, and its buttons as they are shown. */
		FButtonPages ButtonPages;
		std::optional<Presentation::FClassicDevice> Device;
		std::optional<FButtonsShown> ButtonsShown;
		/** What the port's own options are set by. */
		Presentation::FClassicPortParts PortParts;
		/** What its windows are drawn with, its title, the butterflies over its saved games, the world map. */
		std::optional<Presentation::FClassicPen> Pen, WingsPen, AtlasPen;
		std::unique_ptr<Presentation::FClassicTitleArt> TitleItems;
		std::optional<Presentation::FClassicTitle::FPens> TitlePens;
		std::unique_ptr<Presentation::FClassicWindows> Windows;
		void MakeWindows();
		std::optional<Presentation::FClassicTitle> Opening;
		/** The port's mark on it, there once its menu is; and its pictures. */
		std::optional<Presentation::FPortMark> Mark;
		uint32 MarkPictures = 0;
		std::optional<Presentation::FClassicSavesWindow> Loads;
		std::optional<Presentation::FClassicOptions> Sets;
		std::optional<Presentation::FClassicPause> Pause;
		std::unique_ptr<Presentation::FClassicStatusBoard> HerBoard;
		/** The list the game is saved to, where that is offered; and that is under way. */
		std::optional<Presentation::FClassicSavesWindow> Keeps;
		bool bOffersSave = false;
		/** After the last book it is asked whether the game goes on. */
		bool bAsksOn = false;
		/** What its scripts hold back: it outlasts the books and the title. */
		Simulation::FClassicHolds HeldBack;
		std::optional<Presentation::FClassicPrologue> Tells;
		std::optional<Presentation::FClassicSendOff> Sends;
		/** What Refined's gauges are drawn from, where they stand in Classic's place, and the lines told over the game. */
		Presentation::FInterfaceArtwork RefinedArt;
		std::optional<Presentation::FClassicStaffRoll> Roll;
		/** How the staff roll went, also once it has gone. */
		Presentation::FClassicStaffRoll::ETells RollTold = Presentation::FClassicStaffRoll::ETells::Nothing;
		/** A script has asked for the title, or the player has left the game for it. */
		bool bToTitle = false;
		/** The title is left at once for the quick save. */
		bool bToQuickSave = false;
		/** What the title is drawn into. */
		Presentation::FDisplayList Front;
		bool bShowsStory = false;
		std::optional<ELeftFor> Left;
		std::size_t NextShown = 0;
		/** The effects' art, with the glow of the gates. */
		Presentation::FSpriteSheet Effects;
		/** The names of places are told in the player's language too. */
		bool bNamesPlaces = false;
		/** It outlasts the scripts that are run for it. */
		std::unique_ptr<FClassicChapter> Chapter;
		std::unique_ptr<FClassicScenes> Scenes;
		FStoryArchive Story{true};
		/** A scene out of the archive is played; she is back in her room out of it, and it opens again. */
		bool bPlaysArchived = false, bOutOfArchive = false;
		/** How far across the window's screen goes. */
		float WindowWidth = Presentation::FScreenSpan::Usual;
		std::optional<int32> Opened;
		/** The room goes dark over it. */
		bool bOpens = false;
		uint32 EntryCount = 0;
	};
}
