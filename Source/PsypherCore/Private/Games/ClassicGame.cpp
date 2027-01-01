#include "Games/ClassicGame.h"

#include "Formats/MessageSheet.h"
#include "Games/ClassicArt.h"
#include "Games/GameSaves.h"
#include "Games/RefinedSpriteResource.h"
#include "Reading.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Story/GameSave.h"
#include "Sound/ClassicSoundNumbers.h"
#include "Text/GameTables.h"
#include "Text/PortLines.h"

#include <array>
#include <utility>

namespace Psypher
{
	using namespace Presentation;
	using namespace Simulation;

	namespace
	{
		constexpr std::string_view Alice = "alice", Player = "player";
		constexpr int32 RoomBook = 7;
		/** The steps the room goes dark in as a book is opened. */
		constexpr int32 OpeningTime = 60;
		constexpr int32 AsksToSave = 0x7CD, AsksToGoOn = 0x7FB;
		constexpr std::array<uint8, 4> Black{0, 0, 0, 255}, Clear{0, 0, 0, 0};

		/** The bits of the last battles' scenes and of the endings' that have been seen. */
		constexpr int32 FirstBattleScene = 0x286, FirstEndingScene = 0x2E4;

		constexpr int32 EntersSound = 0x148;
		/** The lines under the saved games, and the button they name for taking them to another machine: the port knows no such place. */
		constexpr std::array SavesLines{0x7CB, 0x7CC};
		constexpr std::string_view ElsewhereButton = "@#(3)";
		constexpr std::array<std::string_view, 6> ShownScripts{"op_drama.ssb", "op_drama_a.ssb", "op_drama_b.ssb", "op_drama_c.ssb",
			"op_drama_d.ssb", "op_drama_e.ssb"};

		/** A line without what it says of a button in brackets at its end. */
		void CutAside(std::string& Line, std::string_view Button)
		{
			const std::size_t Named = Line.find(Button);
			const std::size_t Opens = Named != std::string::npos ? Line.rfind('[', Named) : std::string::npos;
			if (Opens == std::string::npos) { return; }
			Line.erase(Opens);
			while (!Line.empty() && Line.back() == ' ') { Line.pop_back(); }
		}

		/** How hard the game is: the hardest is there for whoever has played one to its end. */
		FClassicChoice::FAsked DifficultyAsked(bool bHardest, int32 StandsOn)
		{
			constexpr int32 FirstLabel = 0x4FD, FirstHint = 0x505, Title = 0x4F9;
			constexpr float WordsX = -50.0f;
			FClassicChoice::FAsked Made;
			for (int32 Row = 0; Row < (bHardest ? 4 : 3); ++Row) { Made.Rows.push_back({FirstLabel + Row, FirstHint + Row}); }
			Made.Title = Title;
			Made.StandsOn = StandsOn;
			Made.WordsFrom = WordsX;
			Made.bMayLeave = false;
			return Made;
		}

		FClassicChoice::FAsked VoicesAsked(int32 StandsOn)
		{
			FClassicChoice::FAsked Made;
			Made.Rows = {{0x81D, 0x81F}, {0x81E, 0x820}};
			Made.Title = 0x821;
			Made.StandsOn = StandsOn;
			Made.bMayLeave = false;
			return Made;
		}
	}

	FClassicGame::FClassicGame(FGameSaves& InSaves) : Saves(InSaves), Settings(InSaves.Options()) { SetupClassicViews(Front); }

	TResult<std::unique_ptr<FClassicGame>> FClassicGame::Load(const FGameFiles& Files, FGameSaves& Saves, bool bHeard)
	{
		std::unique_ptr<FClassicGame> Made(new FClassicGame(Saves));
		if (auto Failed = Made->Read(Files, bHeard)) { return *Failed; }
		return Made;
	}

	std::optional<FError> FClassicGame::Read(const FGameFiles& Files, bool bInHeard)
	{
		bHeard = bInHeard;
		auto Classic = Files.OfMode(EArchiveSet::Classic);
		if (!Classic) { return Classic.Error(); }
		auto Bytes = Files.Read("DbReg/DbReg.drg");
		if (!Bytes) { return Bytes.Error(); }
		auto Tuning = ReadRefinedParameters(*Bytes, Files.Platform());
		if (!Tuning) { return Tuning.Error(); }
		Parameters = std::move(*Tuning);
		PortParts.OwnWays = WaysOf(Files.Copy());
		const bool bCrossTakes = Settings.Port.TakesByCross(PortParts.OwnWays);
		Bindings.emplace(Parameters, DefaultButtons, bCrossTakes);

		auto Lines = Classic->ReadMessages("SYSMSG.TXT");
		if (!Lines) { return Lines.Error(); }
		Messages = std::move(*Lines);
		for (const int32 Line : SavesLines)
		{
			if (static_cast<std::size_t>(Line) < Messages.size()) { CutAside(Messages[static_cast<std::size_t>(Line)], ElsewhereButton); }
		}

		const auto Art = [this](const FGameFiles& In, std::string_view Set, std::string_view Picture, FSpriteSheet& Into)
		{ return ReadArt(In, Set, Picture, EKept::ForScene, Into); };
		FSpriteSheet Interface, TitleArt, Wings, Atlas;
		if (auto Failed = Art(Files, "GUI/REHD_Interface.mbs", "GUI/HD_Interface.ftx", RefinedInterface)) { return Failed; }
		if (auto Failed = Art(*Classic, "INTERFACE.MBS", "INTERFACE.FTX", Interface)) { return Failed; }
		if (auto Failed = Art(*Classic, FClassicSign::AnimationFile, FClassicSign::PictureFile, Sign)) { return Failed; }
		if (auto Failed = Art(*Classic, FClassicTitle::AnimationFile, FClassicTitle::PictureFile, TitleArt)) { return Failed; }
		if (auto Failed = Art(*Classic, "BUTTERFLY.MBS", "BUTTERFLY.FTX", Wings)) { return Failed; }
		if (auto Failed = Art(*Classic, "EFFECT.MBS", "EFFECT.FTX", Effects)) { return Failed; }
		if (auto Failed = Art(*Classic, FClassicWorldMap::AnimationFile, FClassicWorldMap::PictureFile, Atlas)) { return Failed; }
		const auto Soft = ScenePictures.Load(Files, "OnMemory/HD_Other.ftx", EKept::ForScene);
		if (!Soft) { return Soft.Error(); }
		Edges = *Soft;
		bNamesPlaces = NamesCards(Files.Language());
		for (auto [Path, Into] : {std::pair{"HD_font_a.ftx", &FirstFont}, std::pair{"HD_font_b.ftx", &SecondFont}})
		{
			const auto Font = ScenePictures.Load(Files, Path, EKept::ForScene);
			if (!Font) { return Font.Error(); }
			*Into = *Font;
		}

		MarkPictures = ScenePictures.Put("(the port's mark)", FPortMark::Draw());
		RefinedArt.Sprites = RefinedInterface;
		RefinedArt.Edges = Edges;
		RefinedArt.Language = Files.Language();
		RefinedArt.Letters = Files.Letters();
		RefinedArt.Fonts[static_cast<std::size_t>(EGameFont::A)] = {&RefinedArt.Letters.Font(EGameFont::A), FirstFont};

		auto Made = FRefinedStageSound::Load(Files, Parameters, Views, bHeard ? EStageHearing::Whole : EStageHearing::VoicesOnly);
		if (!Made) { return Made.Error(); }
		Sound = std::move(*Made);
		Sound->ReadOptions(Settings);
		WindowSounds = std::make_unique<FClassicSound>(Sound->Manager());

		Device.emplace(Files.Letters(), Interface);
		Device->SetCrossTakes(bCrossTakes);
		PortParts.Languages = Files.Languages();
		PortParts.bHasEnglishVoices = Files.HasEnglishVoices();
		if (auto Listed = Files.ReadTrophies())
		{
			Trophies = TrophiesOfClassic(std::move(*Listed), Files.Language());
			PortParts.TrophyLines = [this] { return LinesOfTrophies(Trophies, Saves.Trophies(EArchiveSet::Classic), RefinedArt.Language); };
			// Let go for as long as the game runs even when the file cannot be written.
			PortParts.ForgetsTrophies = [this] { (void)Saves.KeepTrophies({}, EArchiveSet::Classic); };
		}
		Pen = PenOf(Interface);
		const auto Letters = ScenePictures.Load(Files, "GUI/HD_Skill_Font.ftx", EKept::ForScene);
		if (!Letters) { return Letters.Error(); }
		TitleItems = std::make_unique<FClassicTitleArt>(*TitleArt.Sprites, RefinedArt.Letters.Names(), Files.Language());
		TitlePens = FClassicTitle::FPens{PenOf(TitleArt), PenOf({&TitleItems->Items(), TitleArt.Picture}), PenOf({&TitleItems->Dressed(), TitleArt.Picture}),
			PenOf({&TitleItems->Written(), *Letters})};
		WingsPen = PenOf(Wings);
		AtlasPen = PenOf(Atlas);
		MakeWindows();
		return std::nullopt;
	}

	void FClassicGame::MakeWindows()
	{
		Windows = std::make_unique<FClassicWindows>(*Pen, [this](int32 Number) { (void)Play(Number); });
	}

	std::optional<FError> FClassicGame::ReadArt(const FGameFiles& In, std::string_view Set, std::string_view Picture, EKept Kept, FSpriteSheet& Into)
	{
		const auto Sprites = Animations.Load(In, ClassicArtFile(Set), Kept);
		if (!Sprites) { return Sprites.Error(); }
		const auto Painted = ScenePictures.Load(In, ClassicArtFile(Picture), Kept);
		if (!Painted) { return Painted.Error(); }
		Into.Sprites = *Sprites;
		Into.Picture = *Painted;
		return std::nullopt;
	}

	FClassicPen FClassicGame::PenOf(const FSpriteSheet& Art) const
	{
		FClassicPen Made(RefinedArt.Letters, Art, SecondFont, Messages);
		Made.SetLanguage(RefinedArt.Language);
		Made.SetControlIcons(ControlIcons);
		Made.SetDevice(*Device);
		return Made;
	}

	std::optional<FError> FClassicGame::Begin(const FGameFiles& Files, std::string_view Script, const std::optional<FArchivedScene>& Archived)
	{
		FStorySceneParts Parts{ScenePictures, Animations, Parameters, RefinedInterface, FirstFont, SecondFont, Sound.get(),
			Game.Flags.Word(ClassicWord::EnglishVoices) != 0, Settings.Balloons, ClassicMendsOf(Settings.Port),
			Settings.Port.Mends(EPortFix::OnePressLines)};
		Parts.Archived = Archived;
		Parts.Play = Archived ? nullptr : this;
		if (Scenes != nullptr) { Sound->Manager().Effects().StopAll(); }
		Scenes.reset();
		// Read with the area they were shown in, they go with it.
		Tells.reset();
		Sends.reset();
		Roll.reset();
		{
			const FReading Reading(WhileReading);
			auto Made = FClassicScenes::Load(Files, Script, Archived ? Archived->Book : Chapter ? Chapter->PlaysBook() : RoomBook, Parts);
			if (!Made) { return Made.Error(); }
			Scenes = std::move(*Made);
		}
		++EntryCount;
		return std::nullopt;
	}

	void FClassicGame::PutAway()
	{
		Opening.reset();
		Loads.reset();
		Opened.reset();
		bOpens = bShowsStory = false;
		Scenes.reset();
		Chapter.reset();
	}

	std::optional<FError> FClassicGame::OpenRoom(const FGameFiles& Files, bool bSign)
	{
		PutAway();
		if (bSign) { Windows->ShowSign(Sign); }
		return Begin(Files, FClassicChapter::RoomScript, std::nullopt);
	}

	bool FClassicGame::BeginsAnew(int32 Book) const
	{
		if (Book == AtticBooks::LastBattles) { return Game.Flags.Word(ClassicWord::BattlesWon) == -1; }
		return AtticBooks::LastBattles < Book || Game.Of(Book, FClassicSave::EWhen::Last).At.File.empty();
	}

	std::optional<FError> FClassicGame::TellPrologue(const FGameFiles& Files)
	{
		auto Classic = Files.OfMode(EArchiveSet::Classic);
		if (!Classic) { return Classic.Error(); }
		FSpriteSheet Art;
		if (auto Failed = ReadArt(*Classic, FClassicPrologue::AnimationFile, FClassicPrologue::PictureFile, EKept::ForStage, Art)) { return Failed; }
		Tells.emplace(PenOf(Art), *Opened);
		FRefinedSound& Hears = Sound->Owner();
		Hears.StopMusic(-1);
		Hears.StopAmbience();
		Hears.PlayClassicMusic(FClassicPrologue::Music, true);
		return std::nullopt;
	}

	void FClassicGame::StepPrologue(IClassicScript& Script)
	{
		const bool bBegan = Tells->HasBegun();
		Tells->Step(PadNow, !Sound->Owner().IsMusicPreparing(), Script.Light());
		if (!bBegan && Tells->HasBegun()) { Sound->Owner().PauseMusic(false); }
		bOpens = Tells->IsOver();
	}

	std::optional<FError> FClassicGame::PlayArchived(const FGameFiles& Files)
	{
		const FArchiveCell& Cell = *Story.Chosen();
		bPlaysArchived = true;
		return Begin(Files, FArchivedScene::Script, FArchivedScene{Cell.Book, Cell.Part, Story.bToEnd});
	}

	std::optional<FError> FClassicGame::PlayOn(const FGameFiles& Files, bool bFirst)
	{
		auto Classic = Files.OfMode(EArchiveSet::Classic);
		if (!Classic) { return Classic.Error(); }
		if (bFirst) { Chapter = std::make_unique<FClassicChapter>(FClassicChapterParts{Game, Asks, PadNow, HeldBack, *Pen, *AtlasPen, *Windows, Effects, *Sound, Heart, *WindowSounds, Files.Language(), Edges,
			[this] { return Saves.Classic().HasEnded(); },
			GaugesWanted(), !IsOfClassic(Settings.Port.MusicStyle(), true), Settings.Port.HudArea,
			Settings.Port.Mends(EPortFix::ArchiveSounds)}, *Opened); }
		const TResult<std::string> Script = bFirst ? Chapter->Open(*Classic) : Chapter->GoOn(*Classic);
		if (!Script) { return Script.Error(); }
		return Begin(Files, *Script, std::nullopt);
	}

	void FClassicGame::OpenTitle()
	{
		bShowsStory = bToTitle = bOffersSave = bAsksOn = false;
		Left.reset();
		Tells.reset();
		Sends.reset();
		Roll.reset();
		Keeps.reset();
		Scenes.reset();
		Chapter.reset();
		Loads.reset();
		Sets.reset();
		Opened.reset();
		bOpens = false;
		// What was asked or said last stays behind.
		MakeWindows();
		Opening.emplace(*TitlePens);
		Mark.reset();
		Sound->Manager().ApplySnapshot(SoundNumbers::ClassicSnapshot(-1));
	}

	std::optional<FError> FClassicGame::ShowStory(const FGameFiles& Files)
	{
		const std::string_view Script = ShownScripts[NextShown];
		NextShown = (NextShown + 1) % ShownScripts.size();
		FStorySceneParts Parts{ScenePictures, Animations, Parameters, RefinedInterface, FirstFont, SecondFont, Sound.get(),
			Game.Flags.Word(ClassicWord::EnglishVoices) != 0, Settings.Balloons, ClassicMendsOf(Settings.Port)};
		Parts.bShowsGame = true;
		Parts.bPauseEnds = Settings.Port.Mends(EPortFix::DemosEnd);
		auto Made = FClassicScenes::Load(Files, Script, 0, Parts);
		if (!Made) { return Made.Error(); }
		Scenes = std::move(*Made);
		Opening.reset();
		bShowsStory = true;
		++EntryCount;
		return std::nullopt;
	}

	void FClassicGame::SaveOnItsOwn(std::optional<int32> Book, bool bWon)
	{
		const FReading Writing(WhileReading);
		if (Saves.Classic().SaveOnItsOwn(Game, Book, FGameSaves::Now(), bWon)) { Notices.TellLine(PortLine::AutoSaveFailed); }
	}

	void FClassicGame::SaveOnLeaving()
	{
		if (Chapter->GoesByDoor()) { SaveOnItsOwn(Chapter->PlaysBook(), Chapter->HasWon()); }
		// From the game that is put back, the last one saved stays.
		else if (Chapter->GoesBack()) { Saves.Classic().LastStays(); }
	}

	void FClassicGame::QuickSave()
	{
		if (Pause && Pause->Options() != nullptr) { return; }
		// The last books are not places a game is kept at.
		if (!MayPause() || (Chapter && Chapter->IsLate()))
		{
			Notices.TellLine(PortLine::NoQuickSaveHere);
			return;
		}
		const std::optional<int32> Book = Chapter ? std::optional(Chapter->PlaysBook()) : std::nullopt;
		Notices.TellLine(Saves.Classic().SaveQuick(Game, Book, FGameSaves::Now()) ? PortLine::QuickSaveFailed
			: Book ? PortLine::QuickSavedEntrance : PortLine::QuickSaved);
	}

	bool FClassicGame::MayQuickLoad()
	{
		if (Pause && Pause->Options() != nullptr) { return false; }
		const bool bThere = Saves.Classic().Quick().Game != nullptr;
		if (!bThere) { Notices.TellLine(PortLine::NoQuickSave); }
		return bThere;
	}

	void FClassicGame::TakeTrophies()
	{
		if (const FClassicWorld* const Area = Scenes ? Scenes->World() : nullptr; Area != nullptr && Area->bGivesCoin) { Asks.GiveCoin(); }
		Notices.Tell(Saves.EarnTrophies(Asks.Take(), EArchiveSet::Classic));
	}

	FClassicGame::~FClassicGame()
	{
		if (PortParts.Achievements != nullptr) { PortParts.Achievements->EndGame(); }
		if (PortParts.Typing != nullptr) { PortParts.Typing->Stop(); }
	}

	void FClassicGame::SetGameAchievements(IGameAchievements* Given, IGameTyping* Typing)
	{
		PortParts.Achievements = Given;
		PortParts.Typing = Typing;
		if (Given != nullptr) { Given->BeginGame(Memory); }
	}

	void FClassicGame::FollowAchievements()
	{
		if (PortParts.Achievements == nullptr) { return; }
		FClassicMemory::FNow Now{Game, Chapter.get(), Scenes.get()};
		Now.bStands = Pause || (HerBoard && HerBoard->HoldsAll());
		Now.bArchive = Windows->ShowsArchive();
		Now.bStaffRoll = Roll.has_value();
		Now.bSends = Sends.has_value();
		Memory.Follow(Now);
		PortParts.Achievements->Follow();
	}

	void FClassicGame::TellAchievements()
	{
		if (PortParts.Achievements == nullptr || !Notices.IsFree()) { return; }
		if (!NextTold)
		{
			NextTold = PortParts.Achievements->TakeNotice();
			NextWaits = 0;
		}
		if (!NextTold) { return; }
		constexpr int32 LongestWait = 180;
		const FTexture* const Badge = PortParts.Achievements->Badge(NextTold->Badge);
		if (Badge == nullptr && ++NextWaits < LongestWait) { return; }
		const auto Chime = Notices.PutUpAchievement(NextTold->Title, Badge, ScenePictures, RefinedArt);
		if (Chime != nullptr && bHeard) { Sound->Ring(Chime); }
		NextTold.reset();
	}

	void FClassicGame::TellTrophies()
	{
		if (!Notices.IsDue()) { return; }
		const auto Chime = Notices.PutUp(Trophies, Settings.Port.TrophyStyle, ScenePictures, RefinedArt);
		if (Chime != nullptr && bHeard) { Sound->Ring(Chime); }
	}

	std::optional<FError> FClassicGame::GoOnWith(const FGameFiles& Files, const FClassicSaves::FQuick& Kept)
	{
		Saves.Classic().LastStays();
		Game = *Kept.Game;
		if (!Kept.Book || BeginsAnew(*Kept.Book)) { return OpenRoom(Files, false); }
		PutAway();
		Opened = Kept.Book;
		bOpens = true;
		return PlayOn(Files, true);
	}

	std::optional<FError> FClassicGame::GoOnFromTitle(const FGameFiles& Files)
	{
		using enum FClassicTitle::EItem;
		FClassicSaves& Kept = Saves.Classic();
		if (std::exchange(bToQuickSave, false))
		{
			if (const FClassicSaves::FQuick Quick = Kept.Quick(); Quick.Game != nullptr) { return GoOnWith(Files, Quick); }
		}
		if (Sets && Sets->IsOver())
		{
			Sets.reset();
			Opening->OpenMenu(!Kept.Latest().empty(), Options);
		}
		if (!Left && !Sets && ChangesLanguage()) { Left = ELeftFor::Classic; }
		if (Left) { return std::nullopt; }
		if (Opening->IsLeftAlone()) { return ShowStory(Files); }
		const std::optional<FClassicTitle::EItem> Taken = Opening->Taken();
		if (!Taken || Taken == Options) { return std::nullopt; }
		if (Taken == Continue || Taken == Load)
		{
			if (!Loads || Loads->Answer() == FClassicSavesWindow::EAnswer::None) { return std::nullopt; }
			if (Loads->Answer() == FClassicSavesWindow::EAnswer::GivenUp)
			{
				Loads.reset();
				Opening->OpenMenu(!Kept.Latest().empty(), *Taken);
				return std::nullopt;
			}
			int32 Place = Loads->Place();
			if (Taken == Continue)
			{
				const TSavedGame<FClassicSave> Saved = Loads->ToGoOnWith()[static_cast<std::size_t>(Place)];
				Place = Saved.Number;
				if (Saved.As != ESavedAs::InPlace)
				{
					if (const FClassicSaves::FQuick Aside = Kept.Aside(Place); Aside.Game != nullptr) { return GoOnWith(Files, Aside); }
				}
			}
			Game = *Kept.At(Place);
			Kept.Loaded(Place);
		}
		else if (Taken == NewGame)
		{
			Game = {};
			Game.Flags.SetBit(ClassicBit::Cleared, Kept.HasEnded());
		}
		else
		{
			Sound->Owner().StopMusic(0);
			Sound->Owner().StopVoice(0);
			Left = Taken == Exit ? ELeftFor::Nowhere : ELeftFor::Refined;
			return std::nullopt;
		}
		Kept.LastStays();
		(void)Play(EntersSound);
		return OpenRoom(Files, true);
	}

	std::optional<FRefinedGaugeParts> FClassicGame::GaugesWanted() const
	{
		return IsOfClassic(Settings.Port.InterfaceStyle(), true) ? std::nullopt : std::optional(FRefinedGaugeParts{&RefinedArt, &Parameters});
	}

	void FClassicGame::FollowSettings()
	{
		const FPortOptions& Port = Settings.Port;
		Sound->ReadOptions(Settings);
		if (const bool bCrossTakes = Port.TakesByCross(PortParts.OwnWays); Device->CrossTakes() != bCrossTakes)
		{
			Device->SetCrossTakes(bCrossTakes);
			Bindings.emplace(Parameters, DefaultButtons, bCrossTakes);
		}
		if (Scenes) { Scenes->Follow(ClassicMendsOf(Port), Port.Mends(EPortFix::OnePressLines), Settings.Balloons); }
		if (Chapter) { Chapter->Wear(GaugesWanted(), !IsOfClassic(Port.MusicStyle(), true), Port.HudArea, Port.Mends(EPortFix::ArchiveSounds)); }
	}

	void FClassicGame::KeepOptions()
	{
		// What cannot be written is kept for as long as the game runs.
		if (Settings != Saves.Options()) { (void)Saves.KeepOptions(Settings); }
	}

	std::optional<FError> FClassicGame::GoOnInScenes(const FGameFiles& Files)
	{
		if (!Scenes->IsToRead()) { return Scenes->GoOn(Files); }
		const FReading Reading(WhileReading);
		return Scenes->GoOn(Files);
	}

	std::optional<FError> FClassicGame::GoOn(const FGameFiles& Files)
	{
		if (Settings != Saves.Options())
		{
			FollowSettings();
			if (!Sets && (!Pause || Pause->Options() == nullptr)) { KeepOptions(); }
		}
		TellTrophies();
		TellAchievements();
		if (Opening) { return GoOnFromTitle(Files); }
		if (bShowsStory)
		{
			if (!Scenes->IsOver()) { return GoOnInScenes(Files); }
			OpenTitle();
			return std::nullopt;
		}
		if (std::exchange(Story.bAsked, false)) { return PlayArchived(Files); }
		if (bPlaysArchived && Scenes->IsOver())
		{
			if (Story.bToEnd && !Scenes->AllEnded() && Story.GoOn()) { return PlayArchived(Files); }
			bPlaysArchived = Story.bToEnd = false;
			if (Chapter)
			{
				Chapter->BeginAgain();
				return PlayOn(Files, false);
			}
			bOutOfArchive = true;
			return Begin(Files, FClassicChapter::RoomScript, std::nullopt);
		}
		if (bPlaysArchived) { return GoOnInScenes(Files); }
		if (bToTitle)
		{
			FRefinedSound& Hears = Sound->Owner();
			Hears.StopMusic(0);
			Hears.StopAmbience();
			Hears.StopVoice(0);
			Sound->Manager().Effects().StopAll();
			OpenTitle();
			return std::nullopt;
		}
		if (Chapter && Chapter->IsOver())
		{
			SaveOnItsOwn(std::nullopt, Chapter->HasWon());
			Saves.Classic().LastStays();
			return OpenRoom(Files, false);
		}
		if (Opened && !Chapter && !bOpens && !Tells && BeginsAnew(*Opened)) { return TellPrologue(Files); }
		if (Chapter && Chapter->GoesOn(Scenes->IsDark()))
		{
			SaveOnLeaving();
			return PlayOn(Files, false);
		}
		if (Chapter && Chapter->HasComeToZone())
		{
			SaveOnItsOwn(Chapter->PlaysBook(), Chapter->HasWon());
			if (Chapter->BeginsChapter()) { Saves.Classic().LastStays(); }
		}
		if (bOpens && !Chapter && Scenes->IsDark()) { return PlayOn(Files, true); }
		return GoOnInScenes(Files);
	}

	FDisplayFrame FClassicGame::Step(const FPadState& Held)
	{
		WindowSounds->bEnglish = PortParts.bHasEnglishVoices && Game.Flags.Word(ClassicWord::EnglishVoices) == 1;
		PadNow.TakeButtons(Game.Flags);
		PadNow.Advance(Held, Settings.Port.TakesByCross(PortParts.OwnWays));
		FollowDevice(Held.Device);
		Shaking = Heart.Step();
		Bindings->Advance(Held, Inputs);
		for (std::size_t Control = 0; Control < ControlIcons.size(); ++Control)
		{
			constexpr std::size_t Guard = 2;
			const int32 Word = Control == Guard ? ClassicWord::GuardButton(Chapter ? Chapter->PlaysWhom() : 0) : ClassicWord::FirstButton + static_cast<int32>(Control);
			ControlIcons[Control] = ClassicButtons::IconOf(Game.Flags.Word(Word));
		}
		if (!Opening && !bShowsStory && (!Pause || Pause->Board() != nullptr)) { CountStep(); }
		if (PadNow.Pressed(EClassicButton::Pause) && MayPause()) { OpenPause(); }
		// The room, the title and what is told alone keep to the original's picture.
		if (Scenes)
		{
			const bool bPlays = Chapter && !bPlaysArchived;
			Scenes->SetScreen(bPlays && Settings.Port.bWideView ? WindowWidth : FScreenSpan::Usual);
			Scenes->SmoothCamera(bPlays && Settings.Port.bSmoothCamera);
		}
		FDisplayFrame Drawn = Opening ? TickTitle() : Scenes->Tick(Inputs);
		TakeTrophies();
		FollowAchievements();
		Notices.Show(Drawn, &RefinedArt);
		Sound->Step(Scenes ? Scenes->HeardFrom() : FRefinedView{});
		if (bMixes) { Sound->Mix(); }
		return Drawn;
	}

	void FClassicGame::FollowDevice(EButtonStyle PlayedWith)
	{
		FButtonsShown Now = ButtonsShown.value_or(FButtonsShown());
		Now.Follow(Settings.Port, PlayedWith);
		if (ButtonsShown == Now) { return; }
		ButtonsShown = Now;
		Device->Follow(ButtonPages.Of(Now, *RefinedInterface.Sprites, ScenePictures));
	}

	void FClassicGame::CountStep()
	{
		const FClassicWorld* const Area = Scenes->World();
		if (Chapter && (Area == nullptr || Area->Played == nullptr || HeldBack.IsHeldBack(ClassicHeld::Clock))) { return; }
		++Game.Steps;
		if (Chapter) { Chapter->CountStep(); }
	}

	FDisplayFrame FClassicGame::TickTitle()
	{
		using enum FClassicTitle::EItem;
		const FClassicSaves& Kept = Saves.Classic();
		if (const auto Taken = Opening->Taken(); Taken == Load || Taken == Continue)
		{
			using enum FClassicSavesWindow::EFor;
			if (!Loads) { Loads.emplace(*Pen, *WingsPen, Kept, Taken == Load ? Loading : GoingOn, nullptr); }
			(void)Play(Loads->Step(PadNow));
		}
		else if (Taken == Options)
		{
			if (!Sets) { Sets.emplace(*Pen, Game.Flags, Settings, 0, PortParts, true); }
			(void)Play(Sets->Step(PadNow));
		}
		else
		{
			const FClassicTitle::FHeard Heard = Opening->Step(PadNow, Sound->Owner().IsMusicPlaying(), !Kept.Latest().empty());
			if (Heard.bMusic) { Sound->Owner().PlayClassicMusic(FClassicTitle::Music, false); }
			(void)Play(Heard.Sound);
		}
		FPortMark* const Shown = ShownMark();
		Opening->Draw(Front, Shown);
		if (Shown != nullptr) { Shown->Step(); }
		if (Loads) { Loads->Draw(Front); }
		if (Sets) { Sets->Draw(Front); }
		return Front.FinishFrame();
	}

	FPortMark* FClassicGame::ShownMark()
	{
		if (PortParts.Updates == nullptr || !Opening->ShowsMenu()) { return nullptr; }
		if (!Mark) { Mark.emplace(RefinedArt, MarkPictures, static_cast<int32>(FClassicTitle::View), std::array{800.0f, 448.0f}); }
		Mark->Follow(*PortParts.Updates);
		return &*Mark;
	}

	bool FClassicGame::TellsStory() const
	{
		if (!Scenes || Opening || Pause || HerBoard || Keeps || Sends || Windows->AreAsking() || Scenes->Question() != nullptr) { return false; }
		return bShowsStory || bPlaysArchived || Tells || Roll || Scenes->TellsStory();
	}

	bool FClassicGame::MayPause() const
	{
		if (Opening || bShowsStory || bPlaysArchived || Pause || HerBoard || bOffersSave || Windows->AreAsking() || !MaySkip()) { return false; }
		if (Chapter) { return Chapter->MayPause() && !Scenes->TellsStory() && !Scenes->IsTalking() && Scenes->Cover() == nullptr; }
		return Scenes->IsOver() && !Opened && Windows->Line() == nullptr && Game.Flags.Bit(ClassicBit::Asked);
	}

	void FClassicGame::OpenPause()
	{
		FClassicPause::FWhere Where;
		Where.bRoom = Chapter == nullptr;
		Where.Book = Chapter ? Chapter->PlaysWhom() : 0;
		Where.bNoSave = Chapter && Chapter->IsLate();
		Where.bNoAgain = Where.bRoom || !Chapter->HasBattle();
		Where.bNoBase = Where.bRoom || !Chapter->HasHome();
		Pause.emplace(FClassicPauseParts{*Pen, *WingsPen, Game.Flags, Settings, Story, Saves.Classic(), [this] { TellStory(); },
			[this](int32 Place) { return !Saves.Classic().Save(Place, Game, FGameSaves::Now()); }, [this](int32 Number) { (void)Play(Number); },
			[this] { return Chapter ? Chapter->MakeBoard() : nullptr; }, PortParts}, Where);
		Scenes->Pause();
	}

	void FClassicGame::StepPause(IClassicScript& Script)
	{
		Pause->Step(PadNow);
		if (Pause->Closes()) { Scenes->LookBack(); }
		const FClassicPause::EEnd End = Pause->End();
		if (End == FClassicPause::EEnd::None) { return; }
		Pause.reset();
		Scenes->Resume();
		bToTitle = End == FClassicPause::EEnd::Leaves;
		if (End == FClassicPause::EEnd::Again) { Chapter->BeginAgain(); }
		else if (End == FClassicPause::EEnd::Base) { Chapter->GoHome(Script); }
	}

	bool FClassicGame::StepBoard()
	{
		PadNow.Withhold(false);
		const bool bHeld = HerBoard->HoldsAll();
		HerBoard->Step(PadNow);
		if (HerBoard->IsGone())
		{
			HerBoard.reset();
			Chapter->CoverGauges(false);
			Scenes->Resume();
			return true;
		}
		if (!bHeld && HerBoard->HoldsAll()) { Scenes->Stand(); }
		return HerBoard->HoldsAll();
	}

	void FClassicGame::StepWindows(IClassicScript& Script, bool bTellsStory)
	{
		Windows->BarHints(Chapter && Chapter->GivesLessons());
		if (HerBoard && StepBoard()) { return; }
		if (Pause)
		{
			StepPause(Script);
			return;
		}
		if (Opened && !bOpens && !Chapter)
		{
			if (Tells) { StepPrologue(Script); }
			else if (!BeginsAnew(*Opened))
			{
				bOpens = true;
				Script.Darken(OpeningTime);
			}
		}
		// Held by the lessons, the pad is the windows' alone: all else in the area reads it before them.
		PadNow.Withhold(false);
		if (Chapter) { Chapter->Step(Script, bTellsStory, !Windows->AreAsking() && !bOffersSave); }
		const FClassicCamera* const Camera = Script.Camera();
		Windows->Step(PadNow, Script.Area(), Camera != nullptr ? Camera->Zoom : 1.0f);
		if (Keeps) { (void)Play(Keeps->Step(PadNow)); }
		if (Sends) { (void)Play(Sends->Step(PadNow, Script.Light())); }
		if (Roll) { StepRoll(Script); }
		if (Chapter && Chapter->TakeAskedBoard() && !HerBoard && !bTellsStory && !Script.IsTalking() && !Windows->AreAsking() && !bOffersSave)
		{
			HerBoard = Chapter->MakeBoard();
			Chapter->CoverGauges(true);
		}
		PadNow.Withhold(HerBoard || (Chapter && Chapter->HoldsPad()));
	}

	void FClassicGame::Enter(IClassicScript& Script)
	{
		if (Chapter) { Chapter->Enter(Script); }
	}

	void FClassicGame::Leave(IClassicScript& Script)
	{
		if (Chapter) { Chapter->Leave(Script); }
		// What is left of it goes with the area, whose art its own was read with.
		Roll.reset();
		// The last battles hold the radar back and never let it go.
		while (Settings.Port.Mends(EPortFix::RadarReturns) && HeldBack.IsHeldBack(ClassicHeld::Radar)) { HeldBack.LetGo(ClassicHeld::Radar); }
	}

	std::vector<FClassicArtFiles> FClassicGame::ArtsFor(const FStageCommand& Command)
	{
		return Chapter ? Chapter->ArtsFor(Command) : std::vector<FClassicArtFiles>();
	}

	const FClassicPlayed* FClassicGame::GoesBy() const { return Chapter ? FindClassicPlayed(Chapter->PlaysWhom()) : nullptr; }

	std::optional<FError> FClassicGame::ReadFor(const FStageCommand& Command, const FGameFiles& Classic)
	{
		FSpriteSheet Art, End;
		if (Command.Code == StageCommands::ChooseWho)
		{
			if (auto Failed = ReadArt(Classic, FClassicSendOff::AnimationFile, FClassicSendOff::PictureFile, EKept::ForStage, Art)) { return Failed; }
			std::array<bool, FClassicSendOff::Count> MaySend;
			MaySend.fill(true);
			for (int32 Battle = 0; Battle < ClassicWord::Battles; ++Battle)
			{
				const auto Sent = static_cast<std::size_t>(Game.Flags.Word(ClassicWord::FirstSent + Battle));
				if (Sent < MaySend.size()) { MaySend[Sent] = false; }
			}
			Sends.emplace(*Pen, PenOf(Art), MaySend);
		}
		if (Command.Code == StageCommands::RollStaff)
		{
			const bool bRight = Game.Flags.AreSentInOrder();
			const auto& [EndMoves, EndPicture] = bRight ? FClassicStaffRoll::RightEnd : FClassicStaffRoll::OtherEnd;
			if (auto Failed = ReadArt(Classic, FClassicStaffRoll::AnimationFile, FClassicStaffRoll::PictureFile, EKept::ForStage, Art)) { return Failed; }
			if (auto Failed = ReadArt(Classic, EndMoves, EndPicture, EKept::ForStage, End)) { return Failed; }
			Roll.emplace(PenOf(Art), PenOf(End), bRight);
		}
		return std::nullopt;
	}

	bool FClassicGame::ChooseWho(int32 Passes, IClassicScript& Script)
	{
		if (Passes == 0) { Script.Light().To(Black, 0); }
		const std::optional<int32> Sent = Sends->Sent();
		if (!Sent) { return false; }
		Game.Flags.SetWord(ClassicWord::FirstSent - 1 + Game.Flags.Word(ClassicWord::Chapter), *Sent);
		Game.KeptFlags = Game.Flags;
		Sends.reset();
		return true;
	}

	bool FClassicGame::RollStaff(int32 Passes, IClassicScript& Script)
	{
		if (Passes == 0)
		{
			RollTold = FClassicStaffRoll::ETells::Nothing;
			Sound->Owner().PauseMusic(false);
			Script.Light().To(Black, 0);
		}
		return RollTold != FClassicStaffRoll::ETells::Nothing;
	}

	void FClassicGame::StepRoll(IClassicScript& Script)
	{
		Roll->Step(PadNow, Script.Light());
		RollTold = Roll->Tells();
		if (Roll->IsGone()) { Roll.reset(); }
	}

	std::optional<bool> FClassicGame::Run(const FStageCommand& Command, int32 Passes, IClassicScript& Script)
	{
		switch (Command.Code)
		{
		case StageCommands::OfferSave: return OfferSave(Passes, Script);
		case StageCommands::Hold:
			if (Command.Whole(1) != 0) { HeldBack.HoldBack(Command.Whole(0)); }
			else { HeldBack.LetGo(Command.Whole(0)); }
			return true;
		case StageCommands::ChooseWho: return ChooseWho(Passes, Script);
		case StageCommands::PushSent: Script.Push(static_cast<float>(Chapter ? Chapter->PlaysWhom() : 0)); return true;
		case StageCommands::RollStaff: return RollStaff(Passes, Script);
		case StageCommands::PushRollEnd: Script.Push(static_cast<float>(RollTold)); return true;
		case StageCommands::PushRightOrder: Script.Push(Game.Flags.TellRightOrder() ? 1.0f : 0.0f); return true;
		case StageCommands::PushAllSeen: Script.Push(Game.Flags.TellAllSeen() ? 1.0f : 0.0f); return true;
		case StageCommands::GoToTitle: bToTitle = true; return false;
		default: break;
		}
		if (Chapter) { return Chapter->Run(Command, Passes, Script); }
		switch (Command.Code)
		{
		case StageCommands::ShowLine:
			Windows->SayForStage(StageCommands::FirstLine + Command.Whole(0));
			return Command.Whole(1) < Passes;
		case StageCommands::KeepGame: Game.KeptFlags = Game.Flags; return true;
		default: return std::nullopt;
		}
	}

	bool FClassicGame::OfferSave(int32 Passes, IClassicScript& Script)
	{
		if (Passes == 0)
		{
			if (Chapter) { Chapter->KeepAtHome(); }
			// Each of the last battles is one won, and is gone on from in the room.
			if (Chapter && Chapter->IsLate()) { SaveOnItsOwn(std::nullopt, true); }
			bOffersSave = true;
			Script.Light().To(Clear, 0);
			Windows->Ask(AsksToSave, FClassicYesNo::EChoice::Yes);
			return false;
		}
		if (bAsksOn)
		{
			const FClassicYesNo::EAnswer Answer = Windows->TakeAnswer();
			bToTitle = Answer == FClassicYesNo::EAnswer::No;
			if (bToTitle || Answer == FClassicYesNo::EAnswer::None) { return false; }
			bAsksOn = false;
		}
		else if (!Keeps)
		{
			const FClassicYesNo::EAnswer Answer = Windows->TakeAnswer();
			if (Answer == FClassicYesNo::EAnswer::None) { return false; }
			if (Answer == FClassicYesNo::EAnswer::Yes)
			{
				Keeps.emplace(*Pen, *WingsPen, Saves.Classic(), FClassicSavesWindow::EFor::Saving,
					[this](int32 Place) { return !Saves.Classic().Save(Place, Game, FGameSaves::Now()); });
				return false;
			}
		}
		else if (Keeps->Answer() == FClassicSavesWindow::EAnswer::None) { return false; }
		else if (Chapter && AtticBooks::Endings <= Chapter->PlaysBook())
		{
			Keeps.reset();
			bAsksOn = true;
			Windows->Ask(AsksToGoOn, FClassicYesNo::EChoice::Yes);
			return false;
		}
		Keeps.reset();
		bOffersSave = false;
		Script.Light().To(Black, 0);
		return true;
	}

	void FClassicGame::DrawWindows(FDisplayList& List)
	{
		// What is asked lies over the dark that all else is in.
		if (bOffersSave) { DrawClassicFade(List, ClassicViews::MapPlace, Black); }
		if (Pause) { Pause->Draw(List); }
		else
		{
			if (Chapter) { Chapter->Draw(List, Scenes->World()); }
			if (Tells) { Tells->Draw(List); }
			if (Sends) { Sends->Draw(List); }
			if (Roll) { Roll->Draw(List); }
			FClassicCovered Covered = Chapter ? Chapter->Covers() : FClassicCovered();
			Covered.bAll |= HerBoard != nullptr;
			Windows->Draw(List, Covered);
			if (HerBoard) { HerBoard->Draw(List); }
		}
		if (Keeps) { Keeps->Draw(List); }
	}

	std::span<const FClassicArtFiles> FClassicGame::PlayedArts(std::string_view Name) const
	{
		if (Chapter)
		{
			const FClassicPlayed* const Who = Name == Player ? FindClassicPlayed(Chapter->PlaysWhom()) : FindClassicPlayed(Name);
			return Who != nullptr ? std::span<const FClassicArtFiles>(Who->Arts) : std::span<const FClassicArtFiles>();
		}
		return Name == Alice ? ClassicRoomArts() : std::span<const FClassicArtFiles>();
	}

	std::unique_ptr<FClassicActor> FClassicGame::MakePlayed(std::string_view Name, FClassicWorld& World)
	{
		if (Chapter) { return Chapter->MakePlayer(World, Name); }
		return MakeClassicAlice(World, *this, std::exchange(bOutOfArchive, false));
	}

	FClassicBookStanding FClassicGame::Standing(int32 Book) const
	{
		FClassicBookStanding Made;
		if (Book < FClassicSave::Characters)
		{
			const FClassicFlags& Kept = Game.KeptFlags;
			if (const std::optional<FClassicPlayerKept>& Her = Game.Of(Book, FClassicSave::EWhen::Last).Her; Her)
			{
				Made.Level = Her->LifeLevel + 1;
				Made.PsypherLevel = Her->StrengthLevel + 1;
				Made.Money = Her->Purse.Worth();
			}
			Made.Steps = Game.StepsOf[static_cast<std::size_t>(Book)];
			if (const int32 Act = Kept.Word(ClassicWord::FirstAct + Book); 0 < Act)
			{
				Made.At = {FClassicBookPlate::ActLine(Kept.Word(ClassicWord::FirstChapter + Book), Act),
					FClassicBookPlate::AreaLine(Kept.Word(ClassicWord::FirstArea + Book), Book)};
			}
		}
		if (Book != FClassicBookPlate::LastBattles) { return Made; }
		Made.Steps = static_cast<uint64>(Game.Flags.Word(ClassicWord::BattlesSteps));
		for (std::size_t Battle = 0; Battle < Made.Sent.size(); ++Battle)
		{
			Made.Sent[Battle] = Game.Flags.Word(ClassicWord::FirstSent + static_cast<int32>(Battle));
		}
		return Made;
	}

	void FClassicGame::ShowPlate(std::optional<int32> Book)
	{
		if (Book) { Windows->ShowPlate(*Book, Standing(*Book)); }
		else { Windows->HidePlate(); }
	}

	IClassicRoom::EAnswer FClassicGame::Answer()
	{
		switch (Windows->TakeAnswer())
		{
		case FClassicYesNo::EAnswer::None: return EAnswer::None;
		case FClassicYesNo::EAnswer::Yes: return EAnswer::Yes;
		default: return EAnswer::No;
		}
	}

	void FClassicGame::Choose(EChoice Which, int32 StandsOn)
	{
		Windows->Choose(Which == EChoice::Difficulty ? DifficultyAsked(Game.Flags.Bit(ClassicBit::Cleared), StandsOn) : VoicesAsked(StandsOn));
	}

	int32 FClassicGame::Play(int32 Number) { return Number != 0 ? WindowSounds->Start(Number) : 0; }

	bool FClassicGame::IsHeard(int32 Playing) const
	{
		return Playing != 0 && !Sound->Manager().Effects().IsDone(static_cast<uint32>(Playing));
	}

	void FClassicGame::OpenArchive()
	{
		TellStory();
		Windows->OpenArchive(Story, Settings.Port.Mends(EPortFix::ArchiveSounds));
	}

	void FClassicGame::TellStory()
	{
		// As far as each has ever been told, not as far as it is now.
		const FClassicFlags& Kept = Game.KeptFlags;
		for (int32 Book = 0; Book < FStoryArchive::Columns; ++Book)
		{
			Story.Told[static_cast<std::size_t>(Book)] = {Kept.Word(ClassicWord::FarthestChapter + Book), Kept.Word(ClassicWord::FarthestAct + Book)};
		}
		for (std::size_t Scene = 0; Scene < GameFlag::LastScenesAsked; ++Scene)
		{
			Story.Flags.set(GameFlag::LastScenes + Scene, Kept.Bit(FirstBattleScene + static_cast<int32>(Scene)));
		}
		for (std::size_t Scene = 0; Scene < GameFlag::EndingScenesCount; ++Scene)
		{
			Story.Flags.set(GameFlag::EndingScenes + Scene, Kept.Bit(FirstEndingScene + static_cast<int32>(Scene)));
		}
	}
}
