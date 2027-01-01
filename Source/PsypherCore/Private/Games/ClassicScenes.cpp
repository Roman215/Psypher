#include "Games/ClassicScenes.h"

#include "Formats/MessageSheet.h"
#include "Games/ClassicArt.h"
#include "Games/RefinedStageSound.h"
#include "Sound/ClassicSound.h"
#include "Games/StaffRollLoad.h"
#include "Presentation/BalloonPlacement.h"
#include "Presentation/Classic/ClassicShow.h"
#include "Presentation/RefinedViews.h"
#include "Presentation/SpriteSubmission.h"
#include "Simulation/Player/LogicalInputs.h"
#include "Simulation/Classic/ClassicCast.h"
#include "Simulation/Classic/ClassicChat.h"
#include "Simulation/Classic/ClassicCook.h"
#include "Simulation/Classic/ClassicFoe.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicSeller.h"
#include "Simulation/Classic/ClassicTalker.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Story/LastBattles.h"

#include <algorithm>
#include <array>
#include <utility>

namespace Psypher
{
	using namespace Presentation;
	using namespace Simulation;

	namespace
	{
		/** What a script names the card that is no scene's: the sign that all is being read. */
		constexpr std::string_view ReadingTitle = "book", PassingTitle = "move";
		constexpr std::string_view EffectAnimations = "EFFECT.MBS", EffectPicture = "EFFECT.FTX";
		constexpr std::string_view SignAnimations = "INTERFACE.MBS", SignPictures = "INTERFACE.FTX";
		constexpr std::string_view LayoutsFile = "EventMsgInfo.bin", SystemSheet = "SYSMSG.TXT";
		constexpr std::array<uint8, 4> Black{0, 0, 0, 255}, Clear{0, 0, 0, 0};
		/** The passes a stage takes to be emptied, and the most a card is waited for. */
		constexpr int32 EmptyingPasses = 4, TitlePasses = 0x259;
		/** The room the books lie in. */
		constexpr int32 RoomArea = 30;
		/** The passes before she who goes by is shown. */
		constexpr int32 PassingPasses = 11;
		/** And those before a music begins. */
		constexpr int32 MusicPasses = 5;
		/** The frames a scene that is ended fades away over. */
		constexpr int32 LeavingTime = 60;
		/** The buttons that end scenes shown to one who has left the title alone. */
		constexpr std::array EndShowing{ELogicalInput::MenuConfirm, ELogicalInput::MenuCancel, ELogicalInput::MenuSquare,
			ELogicalInput::MenuTriangle, ELogicalInput::MenuBack, ELogicalInput::MenuNext};

		/** What is heard fades as a staff roll is left. */
		constexpr int32 RollFades = 200;

		/** The scene's file for a wide screen, and with the voices' timing. */
		std::string SceneFile(const FGameFiles& Files, const std::string& Name, bool bEnglishVoices)
		{
			const std::string Wide = Name.substr(0, Name.rfind('.')) + "_16x9.ODB";
			const std::string English = "US_" + Wide;
			return bEnglishVoices && Files.Has(English) ? English : Wide;
		}

		/** The name whoever is played has in the scenes, whatever body she has. */
		constexpr std::string_view Player = "player";
		/** A scene's command that makes a chat of it: had at its place when she comes by, never waited for. */
		constexpr int32 AsChat = 2;

		/** What the page of a scene gives an actor to begin with (it has none there: null). */
		const FSceneTrack* TrackOf(const FScenePage& Page, std::string_view Actor)
		{
			const auto Found = std::ranges::find(Page.Tracks, Actor, &FSceneTrack::Actor);
			return Found != Page.Tracks.end() ? &*Found : nullptr;
		}
	}

	std::string StoryScript(int32 Book, int32 Event)
	{
		constexpr std::string_view Letters = "ABCDE";
		constexpr int32 LastEvent = 22;
		if (Book == AtticBooks::LastBattles && 0 <= Event && Event <= 2 * FLastBattles::Count)
		{
			return Event == 0 ? "F0_1.SSB" : "F" + std::to_string((Event + 1) / 2) + (Event % 2 == 1 ? "_1.SSB" : "_2.SSB");
		}
		if (Book == AtticBooks::Endings && (Event == 0 || Event == 1))
		{
			return Event == 0 ? "F6_2_A.SSB" : "F6_2_B.SSB";
		}
		if (Book < 0 || static_cast<int32>(Letters.size()) <= Book || Event < 0 || LastEvent < Event) { return {}; }
		std::string Name(1, Letters[static_cast<std::size_t>(Book)]);
		if (Event < 2) { Name += Event == 0 ? "0_2" : "0_6"; }
		else
		{
			constexpr std::array<char, 3> Parts{'2', '4', '6'};
			const int32 Chapter = (Event + 1) / 3;
			Name += static_cast<char>('0' + Chapter);
			Name += '_';
			Name += Parts[static_cast<std::size_t>(Event + 1 - 3 * Chapter)];
		}
		return Name + ".SSB";
	}

	/** An area with its cast, and the scenes played there. */
	struct FClassicScenes::FLocation
	{
		FLocation(FClassicArea&& InArea, std::string_view File, const FClassicAreaArt& Art, const FClassicFlags& Flags, FClassicFade& Screen, IClassicSceneHost& Host)
			: Number(FClassicAreaName::Of(File).Number), Area(std::move(InArea)), Stage(Area, FClassicAreaName::Of(File), Art)
			, Camera(static_cast<FClassicCamera&>(World.Add(std::make_unique<FClassicCamera>(World))))
			, Director(static_cast<FClassicDirector&>(
				World.Add(std::make_unique<FClassicDirector>(World, Flags, Camera, Stage, Screen, Host))))
		{
			World.Floors = FClassicFloors(Area);
			World.Area = Number;
			World.Width = Stage.GroundWidth();
			World.bHasGround = std::ranges::any_of(Area.Lanes, [](const FAreaLane& Lane) { return (Lane.Flags & AreaLaneFlags::Ground) != 0; });
			World.GroundLayer = static_cast<uint8>(Stage.GroundView());
			World.Light = [this](float X, float LastX) -> std::optional<FClassicLight>
			{
				FClassicShade Shade;
				if (!Stage.ActorShade(X, LastX, Shade)) { return std::nullopt; }
				return FClassicLight{Shade.Light, static_cast<uint8>(TruncateToInt32(255.0f - Shade.Clear)), Shade.Colour};
			};
		}

		int32 Number;
		FClassicArea Area;
		FClassicStage Stage;
		FClassicWorld World;
		FClassicCamera& Camera;
		FClassicGlide Glide;
		FClassicDirector& Director;
		/** The one of the cast who shows words (none: null). */
		FClassicActor* Teller = nullptr;
		std::vector<std::unique_ptr<FScene>> Scenes;
		/** The talk of the townsfolk's last begun (none: null), and the chats there are to be had. */
		std::unique_ptr<FScene> Talk;
		std::vector<std::unique_ptr<FChat>> Chats;
	};

	/** A chat of those who stand about in a home. */
	struct FClassicScenes::FChat final : FScene, IClassicChat
	{
		FChat(FClassicScenes& InOf) : Of(InOf) {}

		bool HasHer() const override { return TrackOf(Drama->Page(), Player) != nullptr; }
		uint8 HerMood() const override
		{
			const FSceneTrack* const Hers = TrackOf(Drama->Page(), Player);
			return Hers != nullptr ? static_cast<uint8>(Hers->Slot) : uint8{0};
		}
		bool IsPlaying() const override { return Drama->IsPlaying(); }
		void Begin() override { Of.Begin(*this); }
		void ShowMarks() override
		{
			for (const FSceneTrack& Track : Drama->Page().Tracks)
			{
				FClassicActor* const Actor = Of.Location->World.Find(Track.Actor);
				FClassicCharacter* const Who = Actor != nullptr ? Actor->AsCharacter() : nullptr;
				if (FClassicTalker* const Talker = Who != nullptr ? Who->AsTalker() : nullptr) { Talker->ShowMark(); }
			}
		}

		FClassicScenes& Of;
	};

	FClassicScenes::FClassicScenes(const FStorySceneParts& InParts) : Parts(InParts)
	{
		if (Parts.Sound != nullptr) { Heard = std::make_unique<FClassicSound>(Parts.Sound->Manager()); }
	}
	FClassicScenes::~FClassicScenes() { Go(); }

	const FClassicWorld* FClassicScenes::World() const { return Location != nullptr ? &Location->World : nullptr; }
	FClassicWorld* FClassicScenes::Area() { return Location != nullptr ? &Location->World : nullptr; }
	FClassicCamera* FClassicScenes::Camera() { return Location != nullptr ? &Location->Camera : nullptr; }
	int32 FClassicScenes::AreaNumber() const { return Location != nullptr ? Location->Number : 0; }

	TResult<std::unique_ptr<FClassicScenes>> FClassicScenes::Load(const FGameFiles& Files, std::string_view Name, int32 Book,
		const FStorySceneParts& Parts)
	{
		std::unique_ptr<FClassicScenes> Made(new FClassicScenes(Parts));
		TResult<FGameFiles> Classic = Files.OfMode(EArchiveSet::Classic);
		if (!Classic) { return Classic.Error(); }
		Made->ClassicFiles.emplace(std::move(*Classic));
		Made->Book = Book;
		if (auto Error = Made->ReadScript(Name)) { return *Error; }

		// The Japanese release has none: its balloons stand where their scenes' own keys put them.
		if (Made->ClassicFiles->Has(LayoutsFile))
		{
			auto Bytes = Made->ClassicFiles->Read(LayoutsFile);
			if (!Bytes) { return Bytes.Error(); }
			auto Layouts = ReadBalloonLayouts(*Bytes, Files.Platform());
			if (!Layouts) { return Layouts.Error(); }
			Made->Layouts = std::move(*Layouts);
		}
		if (auto Error = Made->ReadSheet(SystemSheet, Made->System)) { return *Error; }

		SetupRefinedViews(Made->List);
		SetupClassicViews(Made->List);
		FSceneCardView::SetUpView(Made->List);

		Made->Balloons = std::make_unique<FClassicBalloons>(Files.Letters(), Parts.SecondFont);
		Made->Balloons->Theme = Parts.BalloonTheme;
		Made->Narration.emplace(Files.Letters(), Files.Language(), Parts.FirstFont);
		Made->Screen.To(Black, 0);

		if (Parts.Archived)
		{
			Made->Own.SetWord(0, Parts.Archived->Book);
			Made->Own.SetWord(1, Parts.Archived->Part);
		}
		if (auto Error = Made->Empty()) { return *Error; }
		if (const std::optional<FSceneCard> First = Parts.Play == nullptr ? Made->FirstCard() : std::nullopt)
		{
			if (auto Error = Made->ReadTitle(Files, *First)) { return *Error; }
			Made->bTitleGiven = true;
		}
		return Made;
	}

	std::optional<FError> FClassicScenes::ReadScript(std::string_view Name)
	{
		auto Bytes = ClassicFiles->Read(Name);
		if (!Bytes) { return Bytes.Error(); }
		auto Read = ReadClassicStageScript(*Bytes);
		if (!Read) { return MakeError(std::string(Name) + ": " + Read.Error().Message); }
		Script = std::move(*Read);
		Place = 0;
		Passes = 0;
		Pushed = {};
		bRead = bHeldTrue = bTellsStory = bFreesView = false;
		bGoesRound = true;
		return std::nullopt;
	}

	std::optional<FSceneCard> FClassicScenes::FirstCard()
	{
		const FClassicFlags Began = Flags();
		std::optional<FSceneCard> First;
		for (std::size_t Passed = 0; Passed < Script.Commands.size() && Place < Script.Commands.size(); ++Passed)
		{
			const FStageCommand& Command = Script.Commands[Place];
			if (Command.Code == StageCommands::ShowTitle)
			{
				if (Command.Name(0) != ReadingTitle) { First = CardOf(Command); }
				break;
			}
			const std::size_t Was = Place;
			if (Reckons(Command.Code)) { (void)Run(Command); }
			if (Place == Was) { ++Place; }
		}
		// It has yet to run.
		Place = 0;
		Pushed = {};
		bHeldTrue = false;
		Flags() = Began;
		return First;
	}

	bool FClassicScenes::Reckons(uint16 Code)
	{
		switch (Code)
		{
		case StageCommands::Jump:
		case StageCommands::JumpUnless:
		case StageCommands::SetWord:
		case StageCommands::PushWord:
		case StageCommands::PushNumber:
		case StageCommands::SetFlag:
		case StageCommands::ClearFlag:
		case StageCommands::PushFlag:
		case StageCommands::Compare:
		case StageCommands::PushSent:
		case StageCommands::PushRollEnd:
		case StageCommands::PushRightOrder:
		case StageCommands::PushAllSeen: return true;
		default: return false;
		}
	}

	FSceneCard FClassicScenes::CardOf(const FStageCommand& Command) const
	{
		return {Command.Name(0), Book, Command.Whole(1), Command.Whole(2)};
	}

	bool FClassicScenes::Reads(const FStageCommand& Command) const
	{
		switch (Command.Code)
		{
		case StageCommands::LoadArea:
		case StageCommands::LoadActor:
		case StageCommands::PlayScene:
		case StageCommands::ClearStage: return true;
		case StageCommands::ShowTitle: return Command.Name(0) != ReadingTitle;
		case StageCommands::RollStaff: return Parts.Play != nullptr || !bPassedOver;
		case StageCommands::ChooseWho:
		case StageCommands::LetBegin:
		case StageCommands::FightWave:
		case StageCommands::SendWave: return Parts.Play != nullptr;
		default: return false;
		}
	}

	bool FClassicScenes::IsToRead() const
	{
		return !bOver && (!Next.empty() || (!bRead && Place < Script.Commands.size() && Reads(Script.Commands[Place])));
	}

	std::optional<FError> FClassicScenes::GoOn(const FGameFiles& Files)
	{
		if (Failed) { return Failed; }
		if (!IsToRead()) { return std::nullopt; }
		if (!Next.empty()) { return ReadScript(std::exchange(Next, {})); }
		const FStageCommand& Command = Script.Commands[Place];
		std::optional<FError> Error;
		switch (Command.Code)
		{
		case StageCommands::LoadArea:
		{
			const std::string File = Parts.Play != nullptr ? Parts.Play->AreaFor(Command.Name(0), bTellsStory) : Command.Name(0);
			if (!LeavesOut()) { Error = ReadArea(File); }
			break;
		}
		case StageCommands::LoadActor:
			if (!LeavesOut()) { Error = ReadActor(Command.Name(0)); }
			break;
		case StageCommands::PlayScene:
			if (!PassesOver()) { Error = ReadScene(Command); }
			break;
		case StageCommands::ClearStage: Error = Empty(); break;
		case StageCommands::ShowTitle:
			if (Parts.Play == nullptr && !std::exchange(bTitleGiven, false)) { Error = ReadTitle(Files, CardOf(Command)); }
			break;
		case StageCommands::LetBegin:
		case StageCommands::FightWave:
		case StageCommands::SendWave:
			for (const FClassicArtFiles& Art : Parts.Play->ArtsFor(Command)) { (void)ArtOf(Art); }
			Error = Failed;
			break;
		case StageCommands::ChooseWho: Error = Parts.Play->ReadFor(Command, *ClassicFiles); break;
		case StageCommands::RollStaff:
		{
			if (Parts.Play != nullptr)
			{
				// Whatever was passed over before it, what follows is played.
				bLeavesAll = false;
				Error = Parts.Play->ReadFor(Command, *ClassicFiles);
				break;
			}
			auto Made = LoadStaffRoll(Files, Parts.Pictures, Parts.Animations, Parts.Sound, Parts.bWholeRoll, Parts.bRollSeen);
			if (!Made) { return Made.Error(); }
			Roll.emplace(std::move(*Made));
			bRollBegan = true;
			break;
		}
		default: break;
		}
		bRead = true;
		return Error;
	}

	std::optional<FError> FClassicScenes::Keep()
	{
		const auto Animated = [this](std::string_view Path) { return Parts.Animations.Load(*ClassicFiles, Path); };
		for (const std::string_view Path : {EffectAnimations, std::string_view("DRAMAMAN.MBS")})
		{
			if (auto Read = Animated(Path); !Read) { return Read.Error(); }
		}
		for (const std::string_view Path : {EffectPicture, std::string_view("DRAMAMAN.FTX")})
		{
			if (auto Read = Parts.Pictures.Load(*ClassicFiles, Path); !Read) { return Read.Error(); }
		}
		auto Signs = Animated(SignAnimations);
		if (!Signs) { return Signs.Error(); }
		SignArt.Sprites = *Signs;
		auto SignsPicture = Parts.Pictures.Load(*ClassicFiles, SignPictures);
		if (!SignsPicture) { return SignsPicture.Error(); }
		SignArt.Picture = *SignsPicture;
		auto OthersPicture = Parts.Pictures.Load(*ClassicFiles, ClassicOthersFile);
		if (!OthersPicture) { return OthersPicture.Error(); }
		Others = *OthersPicture;
		return std::nullopt;
	}

	std::optional<FError> FClassicScenes::Empty()
	{
		Drama = nullptr;
		Balloons->CloseAll();
		Followed.clear();
		Told.clear();
		Sheets.clear();
		Title.reset();
		Go();
		Parts.Pictures.LeaveStage();
		Parts.Animations.LeaveStage();
		if (auto Error = Keep()) { return Error; }
		Parts.Pictures.DropUnused();
		Parts.Animations.DropUnused([this](const FSpriteAnimationSet& Set)
		{
			if (Parts.Gone) { Parts.Gone(Set); }
		});
		return std::nullopt;
	}

	std::optional<FError> FClassicScenes::ReadArea(const std::string& File)
	{
		auto Bytes = ClassicFiles->Read(File);
		if (!Bytes) { return Bytes.Error(); }
		auto Area = ReadClassicArea(*Bytes);
		if (!Area) { return MakeError(File + ": " + Area.Error().Message); }
		auto Art = LoadClassicAreaArt(*ClassicFiles, *Area, Parts.Pictures, Parts.Animations);
		if (!Art) { return Art.Error(); }
		Come(std::move(*Area), File, *Art);
		return std::nullopt;
	}

	Simulation::FClassicMends ClassicMendsOf(const FPortOptions& Port)
	{
		return {Port.Mends(EPortFix::SteadyShadows), Port.Mends(EPortFix::FullFlashes), Port.Mends(EPortFix::PhozonsToEye), Port.Mends(EPortFix::CooksCoins),
			Port.Mends(EPortFix::TalkHints), Port.Mends(EPortFix::OswaldAura), Port.Mends(EPortBalance::OnyxFists), Port.Mends(EPortBalance::LeavanthanPause),
			Port.Mends(EPortFix::BagBoard), MostTogether(Port.ClassicStacks), Port.Rewards};
	}

	void FClassicScenes::Follow(const FClassicMends& Mends, bool bOnePressALine, uint8 BalloonTheme)
	{
		Parts.Mends = Mends;
		Parts.bOnePressALine = bOnePressALine;
		Balloons->Theme = Parts.BalloonTheme = BalloonTheme;
		if (Location != nullptr) { Location->World.Mends = Mends; }
	}

	void FClassicScenes::Come(FClassicArea&& Area, std::string_view File, const FClassicAreaArt& Art)
	{
		Go();
		Location = std::make_unique<FLocation>(std::move(Area), File, Art, Flags(), Screen, static_cast<IClassicSceneHost&>(*this));
		Location->World.FindArt = [this](const FClassicArtFiles& Files) { return ArtOf(Files); };
		Location->World.Talks = this;
		Location->World.Mends = Parts.Mends;
		Location->World.LetGoRound(bGoesRound);
		Location->Camera.bFree = bFreesView;
		bPanesAway = false;
		Location->Director.Spot.UseArt(ArtOf(FClassicSpot::Art));
		if (Heard != nullptr)
		{
			Heard->Enter(Location->World, Location->World.Random, Location->Number);
			Location->World.Sounds = Heard.get();
		}
		if (Parts.Play == nullptr) { return; }
		Location->World.Bounds = Location->Area.ActorBounds;
		Location->World.OnScreen = [&World = Location->World](const std::array<float, 2>& At)
		{ return std::array{(At[0] - World.View[0]) * World.Zoom, (At[1] - World.View[1]) * World.Zoom}; };
		Location->World.FromScreen = [&World = Location->World](const std::array<float, 2>& At)
		{ return FromView(World.View, World.Zoom, At); };
		Location->World.IsOutOfSight = [&World = Location->World](const std::array<float, 4>& Box)
		{
			constexpr float HalfWidth = 400.0f, HalfHeight = 224.0f;
			const std::array<float, 2> Least = World.OnScreen({Box[0], Box[1]}), Most = World.OnScreen({Box[2], Box[3]});
			return Most[0] < -HalfWidth || HalfWidth < Least[0] || Most[1] < -HalfHeight || HalfHeight < Least[1];
		};
		Location->Camera.Bounds = Location->Area.ViewBounds;
		// Each lane that goes along asked how near the view may show it, as it was laid.
		if (!bTellsStory)
		{
			Location->Camera.SetQuakeClock(static_cast<uint32>(std::ranges::count_if(Location->Area.Lanes,
				[](const FAreaLane& Lane) { return Lane.FactorX != 0.0f; })));
		}
		Parts.Play->Enter(*this);
	}

	void FClassicScenes::Go()
	{
		if (Location == nullptr) { return; }
		if (Parts.Play != nullptr) { Parts.Play->Leave(*this); }
		if (Heard != nullptr) { Heard->Leave(); }
		Drama = nullptr;
		Water.reset();
		Balloons->Unmark();
		Location.reset();
	}

	FClassicPen FClassicScenes::Pen() const { return {ClassicFiles->Letters(), SignArt, Parts.SecondFont, System}; }

	FClassicArt FClassicScenes::ArtOf(const FClassicArtFiles& Art)
	{
		const auto Set = Parts.Animations.Load(*ClassicFiles, ClassicArtFile(Art.Animations));
		const auto Picture = Parts.Pictures.Load(*ClassicFiles, ClassicArtFile(Art.Picture));
		if (!Set || !Picture)
		{
			Failed = !Set ? Set.Error() : Picture.Error();
			return {};
		}
		return {*Set, *Picture};
	}

	std::optional<FError> FClassicScenes::ReadActor(std::string_view Name)
	{
		const std::span<const FClassicArtFiles> Played = Parts.Play != nullptr ? Parts.Play->PlayedArts(Name) : std::span<const FClassicArtFiles>();
		for (const FClassicArtFiles& Art : Played) { (void)ArtOf(Art); }
		if (!Played.empty()) { return Failed; }
		if (const std::optional<uint16> Foe = Parts.Play != nullptr ? FindClassicFoe(Name) : std::nullopt)
		{
			for (const FClassicArtFiles& Art : ClassicFoeArts(*Foe)) { (void)ArtOf(Art); }
			return Failed;
		}
		if (const FClassicTalkerKind* const Talker = FindClassicTalker(Name))
		{
			(void)ArtOf(Talker->Art);
			return Failed;
		}
		if (const FClassicTalkerKind* const Seller = FindClassicSeller(Name))
		{
			(void)ArtOf(Seller->Art);
			return Failed;
		}
		if (const FClassicArtFiles* const Cookery = FindClassicCookeryArt(Name))
		{
			// A cook's dish is made in play.
			(void)ArtOf(*Cookery);
			if (const FClassicArtFiles* const Dish = FindClassicCookeryArt(std::string(Name) + "_dish")) { (void)ArtOf(*Dish); }
			return Failed;
		}
		const FClassicCastEntry* const Entry = FindClassicCast(Name);
		if (Entry == nullptr) { return MakeError(std::string(Name) + " is none of the scenes' cast"); }
		for (const int32 Variant : {0, 1})
		{
			for (const FClassicArtFiles& Art : ClassicCastArts(*Entry, Variant)) { (void)ArtOf(Art); }
		}
		return Failed;
	}

	std::optional<FError> FClassicScenes::ReadSheet(std::string_view Name, std::vector<std::string>& Into) const
	{
		auto Lines = ClassicFiles->ReadMessages(Name);
		if (!Lines) { return Lines.Error(); }
		Into = std::move(*Lines);
		return std::nullopt;
	}

	std::optional<FError> FClassicScenes::ReadScene(const FStageCommand& Command)
	{
		if (Command.Whole(0) != AsChat)
		{
			auto Scene = std::make_unique<FScene>();
			if (auto Error = ReadScene(Command.Name(1), Command.Name(2), *Scene)) { return Error; }
			Drama = Scene->Drama.get();
			Location->Scenes.push_back(std::move(Scene));
			return std::nullopt;
		}
		auto Chat = std::make_unique<FChat>(*this);
		if (auto Error = ReadScene(Command.Name(1), Command.Name(2), *Chat)) { return Error; }
		Chat->Drama->BeChat();
		const auto Faces = static_cast<FClassicChatPlace::EFaces>(std::clamp(Command.Whole(6), 0, 2));
		FClassicActor& At = Location->World.Add(std::make_unique<FClassicChatPlace>(Location->World, *Chat, static_cast<float>(Command.Whole(7)), Faces));
		At.Place = {static_cast<float>(Command.Whole(4)), static_cast<float>(Command.Whole(5))};
		Location->Chats.push_back(std::move(Chat));
		return Failed;
	}

	std::optional<FError> FClassicScenes::ReadScene(const std::string& Name, const std::string& WordsFile, FScene& Into)
	{
		if (Location == nullptr) { return MakeError(Name + ": a scene without an area"); }
		const std::string File = SceneFile(*ClassicFiles, Name, Parts.bEnglishVoices);
		auto Bytes = ClassicFiles->Read(File);
		if (!Bytes) { return Bytes.Error(); }
		auto Read = ReadSceneScript(*Bytes);
		if (!Read) { return MakeError(File + ": " + Read.Error().Message); }
		if (Read->Pages.empty()) { return MakeError(File + ": a scene without a page"); }
		Into.Script = std::move(*Read);
		const FScenePage& Page = Into.Script.Pages.front();

		if (auto Error = ReadSheet(WordsFile, Into.Said.Messages)) { return Error; }
		auto Placed = PrepareSceneBalloonPlacements(Layouts, WordsFile, Page);
		if (!Placed) { return Placed.Error(); }
		Into.Said.Layouts = std::move(*Placed);
		if (Location->Teller != nullptr)
		{
			for (const FSceneTrack& Track : Page.Tracks)
			{
				if (Location->World.Find(Track.Actor) != Location->Teller) { continue; }
				for (const FSceneKey& Key : Track.Keys)
				{
					if (Key.Animation.empty()) { continue; }
					const std::string Sheet = Key.Animation + ".TXT";
					if (auto Error = ReadSheet(Sheet, Sheets[Sheet])) { return Error; }
				}
			}
		}
		Into.Drama = std::make_unique<FClassicDrama>(Page, WordsFile, Location->World, Location->Camera, Location->Director,
			Location->Stage, Screen, static_cast<IClassicSceneHost&>(*this));
		return std::nullopt;
	}

	void FClassicScenes::Begin(FScene& Scene)
	{
		for (const auto& Chat : Location->Chats) { Chat->Drama->End(true); }
		Balloons->Use(Scene.Said);
		Scene.Drama->Start();
	}

	bool FClassicScenes::IsChatting() const { return Location != nullptr && std::ranges::any_of(Location->Chats, [](const auto& Chat) { return Chat->IsPlaying(); }); }

	bool FClassicScenes::Ready(FClassicActor&, std::string_view Scene, std::string_view Words, bool bHoldsHer)
	{
		if (Location == nullptr) { return false; }
		// One begun before is ended first.
		if (Location->Talk != nullptr) { Location->Talk->Drama->End(); }
		auto Made = std::make_unique<FScene>();
		if (std::optional<FError> Error = ReadScene(std::string(Scene), std::string(Words), *Made))
		{
			Failed = std::move(Error);
			return false;
		}
		Location->Talk = std::move(Made);
		if (bHoldsHer) { Location->Talk->Drama->HoldHer(); }
		return true;
	}

	uint8 FClassicScenes::MoodOf(std::string_view Actor) const
	{
		if (Location == nullptr || Location->Talk == nullptr) { return 0; }
		const FSceneTrack* const Track = TrackOf(Location->Talk->Drama->Page(), Actor);
		return Track != nullptr ? static_cast<uint8>(Track->Slot) : uint8{0};
	}

	void FClassicScenes::PlayTalk()
	{
		if (Location != nullptr && Location->Talk != nullptr) { Begin(*Location->Talk); }
	}

	void FClassicScenes::LeaveTalk()
	{
		if (Location != nullptr && Location->Talk != nullptr) { Location->Talk->Drama->End(); }
	}

	std::optional<FError> FClassicScenes::ReadTitle(const FGameFiles& Files, const FSceneCard& Card)
	{
		const auto Art = Parts.Animations.Load(Files, FSceneCardView::AnimationFile);
		if (!Art) { return Art.Error(); }
		const auto Picture = Parts.Pictures.Load(Files, SceneCardPicture(Card));
		if (!Picture) { return Picture.Error(); }
		FSpriteSheet Sheet;
		Sheet.Sprites = *Art;
		Sheet.Picture = *Picture;
		Title = std::make_unique<FSceneCardView>(Card, Sheet, Parts.Interface, Parts.Parameters, Files.Language(), CaptionOf(Files, Card, Parts.FirstFont));
		Act = Card.Figure;
		return std::nullopt;
	}

	bool FClassicScenes::RollStaff()
	{
		if (Passes == 0) { ResumeMusic(); }
		if (std::exchange(bPassedOver, false)) { return true; }
		if (Roll->End() == FStaffRollView::EEnd::None) { return false; }
		RollEnd = Roll->End();
		Roll.reset();
		return true;
	}

	void FClassicScenes::RunScript()
	{
		while (!bOver && Next.empty())
		{
			if (Script.Commands.size() <= Place)
			{
				bOver = true;
				return;
			}
			const FStageCommand& Command = Script.Commands[Place];
			if (Reads(Command) && !bRead) { return; }
			const std::size_t Was = Place;
			if (!Run(Command))
			{
				++Passes;
				return;
			}
			Passes = 0;
			bRead = false;
			if (Place == Was) { ++Place; }
			if (Command.Code == StageCommands::Jump) { return; }
		}
	}

	bool FClassicScenes::Run(const FStageCommand& Command)
	{
		if (Parts.Play != nullptr)
		{
			if (const std::optional<bool> Over = Parts.Play->Run(Command, Passes, *this)) { return *Over; }
		}
		switch (Command.Code)
		{
		case StageCommands::Jump: Place = static_cast<std::size_t>(Command.Whole(0)); return true;
		case StageCommands::JumpUnless:
			if (!bHeldTrue) { Place = static_cast<std::size_t>(Command.Whole(0)); }
			return true;
		case StageCommands::SetWord: Flags().SetWord(Command.Whole(0), Command.Whole(1)); return true;
		case StageCommands::PushWord: Push(static_cast<float>(Flags().Word(Command.Whole(0)))); return true;
		case StageCommands::PushNumber: Push(Command.Number(0)); return true;
		case StageCommands::SetFlag: Flags().SetBit(Command.Whole(0), true); return true;
		case StageCommands::ClearFlag: Flags().SetBit(Command.Whole(0), false); return true;
		case StageCommands::PushFlag: Push(Flags().Bit(Command.Whole(0)) ? 1.0f : 0.0f); return true;
		case StageCommands::Compare: bHeldTrue = Compare(static_cast<EStageComparison>(Command.Whole(0))); return true;

		case StageCommands::LoadArea:
		case StageCommands::LoadActor: return 0 < Passes;
		case StageCommands::MakeActor:
			if (!LeavesOut()) { MakeActor(Command); }
			return true;
		case StageCommands::RemoveActor: RemoveActor(Command.Name(0)); return true;
		case StageCommands::PlaceTalker: PlaceTalker(Command); return true;
		case StageCommands::PlayScene: return Command.Whole(0) == AsChat || PlayScene() || Command.Whole(0) != 0;
		case StageCommands::ClearStage:
			if (Passes == 0 && Command.Whole(0) == 0) { StopMusic(); }
			return EmptyingPasses <= Passes;
		case StageCommands::FollowActor: Followed = Command.Name(0); return true;

		case StageCommands::FadeOut:
			if (Passes == 0) { Screen.To(Black, Command.Whole(0)); }
			return Screen.Over();
		case StageCommands::FadeIn:
			if (Parts.Play != nullptr && !bTellsStory && AreaNumber() != RoomArea) { LayWater(FClassicWater::EWay::Comes); }
			Screen.To(Clear, Command.Whole(0));
			return true;
		case StageCommands::Wait:
		case StageCommands::WaitShown: return PassesOver() || Command.Whole(0) <= Passes;

		case StageCommands::PlayMusic:
			if (Passes < MusicPasses) { return false; }
			if (Passes == MusicPasses)
			{
				const bool bHeldBack = Command.Whole(1) != 0;
				PlayPiece(Parts.Play != nullptr ? Parts.Play->MusicFor(Command.Whole(0)) : FClassicPiece{Command.Whole(0)}, bHeldBack);
				if (bHeldBack) { return false; }
			}
			return Parts.Sound == nullptr || !Parts.Sound->Owner().IsMusicPreparing();
		case StageCommands::StopMusic:
			// What was heard before the scenes goes on until the first is ready.
			if (0 < Shown || Parts.Play != nullptr) { StopMusic(); }
			return true;

		case StageCommands::ShowTitle: return ShowTitle(Command);
		case StageCommands::WaitTitle: return WaitTitle();

		case StageCommands::PushSent: Push(static_cast<float>(Parts.Sent)); return true;
		case StageCommands::RollStaff: return RollStaff();
		case StageCommands::PushRollEnd: Push(static_cast<float>(RollEnd)); return true;
		// The Classic game's last book alone: an event the Refined one asks for begins with nothing behind it.
		case StageCommands::PushRightOrder:
		case StageCommands::PushAllSeen: Push(0.0f); return true;
		case StageCommands::SetBook:
			if (Parts.Play != nullptr) { Book = Command.Whole(0) - 1; }
			return true;
		case StageCommands::Chapter: ToldUpTo = FStoryTold{Command.Whole(0), Command.Whole(1)}; return true;
		case StageCommands::GoRound:
		case StageCommands::EndAtSides:
			bGoesRound = Command.Code == StageCommands::GoRound;
			if (Location != nullptr) { Location->World.LetGoRound(bGoesRound); }
			return true;
		case StageCommands::HoldView:
		case StageCommands::FreeView:
			bFreesView = Command.Code == StageCommands::FreeView;
			if (Location != nullptr) { Location->Camera.bFree = bFreesView; }
			return true;
		case StageCommands::BeginScenes:
			bTellsStory = Parts.Play != nullptr;
			return true;
		case StageCommands::EndScenes:
			bTellsStory = false;
			bOver = Parts.Play == nullptr;
			return true;
		// What is left asks nothing a scene shows: marks, files the scene's own command reads, and the Classic game's save.
		default: return true;
		}
	}

	bool FClassicScenes::Compare(EStageComparison How) const
	{
		const auto [Older, Newer] = Pushed;
		switch (How)
		{
		case EStageComparison::NotZero: return Newer != 0.0f;
		case EStageComparison::Equal: return Older == Newer;
		case EStageComparison::Less: return Older < Newer;
		case EStageComparison::NotGreater: return Older <= Newer;
		case EStageComparison::Greater: return Older > Newer;
		case EStageComparison::NotLess: return Older >= Newer;
		}
		return false;
	}

	bool FClassicScenes::IsPlayed(std::string_view Name) const { return Parts.Play != nullptr && !Parts.Play->PlayedArts(Name).empty(); }

	void FClassicScenes::PlaceTalker(const FStageCommand& Command)
	{
		// The townsfolk who talk, and the sellers with the list of the goods they sell.
		if (Location == nullptr) { return; }
		FClassicWorld& Area = Location->World;
		std::unique_ptr<FClassicTalker> Made;
		if (const FClassicTalkerKind* const Kind = FindClassicTalker(Command.Name(0))) { Made = MakeClassicTalker(Area, Flags(), *Kind); }
		else if (const FClassicTalkerKind* const Sells = FindClassicSeller(Command.Name(0)))
		{
			Made = MakeClassicSeller(Area, Flags(), *Sells, Command.Whole(4));
		}
		if (Made == nullptr) { return; }
		FClassicTalker& Talker = *Made;
		Talker.Name = Command.Name(3);
		const float X = static_cast<float>(Command.Whole(1));
		Talker.Place = {X, Area.Floors.At(Area.Within(X)).value_or(static_cast<float>(Command.Whole(2)))};
		Turn(Talker, Command.Whole(5));
		Talker.Settle(Command.Number(10), Command.Name(7), Command.Name(8));
		Area.Add(std::move(Made));
	}

	void FClassicScenes::Turn(FClassicActor& Actor, int32 Way) const
	{
		const FClassicCharacter* const Her = Location->World.Played;
		const bool bToRight = Way == 1 || (Way != 0 && (Her == nullptr || !(Her->Place[0] < Actor.Place[0])));
		Actor.Face(bToRight ? 1.0f : -1.0f);
	}

	void FClassicScenes::MakeActor(const FStageCommand& Command)
	{
		const bool bPlayed = IsPlayed(Command.Name(0));
		if (bPlayed)
		{
			bLeavesAll = false;
			// Between two chapters she is there without any area.
			if (Location == nullptr) { Come({}, {}, {}); }
		}
		const FClassicCastEntry* const Entry = FindClassicCast(Command.Name(0));
		std::unique_ptr<FClassicActor> Other = bPlayed || Location == nullptr ? nullptr
			: MakeClassicCookery(Location->World, Flags(), Command.Name(0), Command.Whole(4));
		// Of the townsfolk these have no talk of their own, but may have a chat with each other.
		if (const FClassicTalkerKind* const Folk = Other == nullptr && !bPlayed && Entry == nullptr ? FindClassicTalker(Command.Name(0)) : nullptr; Folk != nullptr && Location != nullptr)
		{
			Other = MakeClassicTalker(Location->World, Flags(), *Folk);
		}
		if ((Entry == nullptr && !bPlayed && Other == nullptr) || Location == nullptr)
		{
			Failed = MakeError(Command.Name(0) + (Location != nullptr ? " is none of the scenes' cast" : ": an actor without an area"));
			return;
		}
		FClassicActor& Actor = Location->World.Add(bPlayed ? Parts.Play->MakePlayed(Command.Name(0), Location->World)
			: Other != nullptr ? std::move(Other) : MakeClassicActor(Location->World, *Entry, Command.Whole(4)));
		Actor.Name = Command.Name(3);
		Actor.Place = {static_cast<float>(Command.Whole(1)), static_cast<float>(Command.Whole(2))};
		// So far from whoever is played, unless it is told to stand right there.
		if (const FClassicCharacter* const Her = Location->World.Played; Her != nullptr && !bPlayed && (Command.Whole(6) & 1) == 0)
		{
			for (std::size_t I = 0; I < 2; ++I) { Actor.Place[I] += Her->Place[I]; }
		}
		Turn(Actor, bPlayed ? std::min(Command.Whole(5), 1) : Command.Whole(5));
		if (bPlayed)
		{
			Location->Camera.Leader = &Actor;
			Location->World.Played = Actor.AsCharacter();
		}
		else if (Entry != nullptr && Entry->Part == EClassicPart::Word) { Location->Teller = &Actor; }
	}

	void FClassicScenes::RemoveActor(std::string_view Name)
	{
		FClassicActor* const Actor = Location != nullptr ? Location->World.Find(Name) : nullptr;
		if (Actor == nullptr) { return; }
		if (Actor == Location->Teller) { Location->Teller = nullptr; }
		Actor->bGone = true;
	}

	bool FClassicScenes::PlayScene()
	{
		if (PassesOver())
		{
			Drama = nullptr;
			return true;
		}
		if (Passes == 0)
		{
			bPassedOver = false;
			Begin(*Location->Scenes.back());
		}
		if (Drama->IsPlaying()) { return false; }
		Drama = nullptr;
		return true;
	}

	bool FClassicScenes::ShowTitle(const FStageCommand& Command)
	{
		const std::string& Name = Command.Name(0);
		bCard = Parts.Play == nullptr && Name != ReadingTitle;
		if (Passes == 0) { return PassesOver() && Name != PassingTitle; }
		if (bCard || (Parts.Play != nullptr && Parts.Play->HasOwnSign())) { return true; }
		if (Name == ReadingTitle)
		{
			Covers = std::make_unique<FClassicCard>(Pen());
			return true;
		}
		if (Name == PassingTitle)
		{
			if (Passes < PassingPasses) { return false; }
			StopMusic();
			const FClassicPlayed* const Who = Parts.Play->GoesBy();
			Covers = Who != nullptr ? std::make_unique<FClassicCard>(Pen(), FClassicCard::FGoesBy{ArtOf(Who->Arts[0]), Who->Walks}) : std::make_unique<FClassicCard>(Pen());
			return true;
		}
		const std::string Art = FClassicCard::ArtOf(Name, ClassicFiles->Language()), Animated = Art + ".mbs", Painted = Art + ".ftx";
		const FClassicArt Pictured = ArtOf({Animated, Painted});
		FSpriteSheet Sheet;
		Sheet.Sprites = Pictured.Animations;
		Sheet.Picture = Pictured.Picture;
		Covers = std::make_unique<FClassicCard>(Pen(), FClassicCard::FPlace{Name, Book, Command.Whole(1), Command.Whole(2), Parts.Play->Before(),
			ClassicFiles->Language()}, Sheet, Parts.Play->NamesPlaces());
		return true;
	}

	bool FClassicScenes::WaitTitle()
	{
		if (std::exchange(bUncovered, false))
		{
			Covers.reset();
			return true;
		}
		if (!Uncover()) { return false; }
		if (Parts.Play == nullptr)
		{
			if (Shown++ == 0) { StopMusic(); }
			if (bCard && Title != nullptr)
			{
				if (!Title->HasBeenShown() && Passes < TitlePasses) { return false; }
				Title->Close();
			}
		}
		bUncovered = true;
		return false;
	}

	void FClassicScenes::Darken(int32 Frames)
	{
		bDarkens = true;
		Screen.To(Black, Frames);
	}

	void FClassicScenes::LayWater(FClassicWater::EWay Way)
	{
		if (Location != nullptr) { Water.emplace(Way, Location->World.Luck); }
	}

	void FClassicScenes::Hold(bool bHeld)
	{
		if (Parts.Sound == nullptr) { return; }
		FRefinedSound& Sound = Parts.Sound->Owner();
		Sound.PauseMusic(bHeld);
		if (bHeld) { Sound.PauseVoice(); }
		else { Sound.ResumeVoice(); }
	}

	void FClassicScenes::Pause()
	{
		constexpr float Beside = 50.0f;
		Stand();
		if (Location == nullptr || Location->Camera.Leader == nullptr) { return; }
		Location->Camera.LookAside({Location->Camera.Leader->Place[0] - Beside, Location->Camera.Place[1]});
	}

	void FClassicScenes::LookBack()
	{
		if (Location != nullptr) { Location->Camera.LookBack(); }
	}

	void FClassicScenes::Resume()
	{
		bPaused = false;
		if (Location != nullptr) { Location->Camera.EndAside(); }
	}

	void FClassicScenes::Ask(const FLogicalInputs& Inputs)
	{
		if (Asked == nullptr)
		{
			if (bLeaves || bOver || Drama == nullptr || !Drama->IsPlaying()) { return; }
			if (Parts.bShowsGame && (std::ranges::any_of(EndShowing, [&](ELogicalInput Input) { return Inputs.Pressed(Input); })
				|| (Parts.bPauseEnds && Inputs.Pressed(ELogicalInput::Pause))))
			{
				Skip(true);
				return;
			}
			if (!Parts.bMaySkip || (Parts.Play != nullptr && !Parts.Play->MaySkip()) || !Inputs.Pressed(ELogicalInput::Pause)) { return; }
			using enum FClassicQuestion::EKind;
			Asked = std::make_unique<FClassicQuestion>(ClassicFiles->Letters(), SignArt, Parts.SecondFont, System,
				!Parts.Archived ? Story : Parts.Archived->bToEnd ? ArchivedToEnd : Archived);
			Hold(true);
			return;
		}
		const bool bWasOver = Asked->IsOver();
		const int32 Sound = Asked->Step(Inputs);
		if (Sound != 0 && Parts.Sound != nullptr) { Heard->Play(Sound); }
		if (!bWasOver && Asked->IsOver())
		{
			const FClassicQuestion::EAnswer Answer = Asked->Answer();
			if (Answer == FClassicQuestion::EAnswer::GoesOn) { Hold(false); }
			else { Skip(Answer == FClassicQuestion::EAnswer::EndsAll); }
		}
		if (Asked->IsGone()) { Asked.reset(); }
	}

	void FClassicScenes::Skip(bool bAll)
	{
		if (bLeaves || bOver || (!bAll && Drama == nullptr)) { return; }
		bLeaves = true;
		bLeavesAll = bAll;
		Hold(true);
		Screen.To(Black, LeavingTime);
	}

	void FClassicScenes::Leave()
	{
		bLeaves = false;
		bPassedOver = true;
		if (Drama != nullptr) { Drama->End(); }
		// What the script does not begin anew goes on.
		if (Parts.Sound != nullptr) { Parts.Sound->Owner().PauseMusic(false); }
		if (Parts.Archived) { bOver = true; }
		else if (bLeavesAll && Parts.Play == nullptr) { PassOverRest(); }
	}

	void FClassicScenes::PassOverRest()
	{
		Passes = 0;
		bRead = false;
		bool bStops = false;
		std::optional<int32> Music;
		// No command comes by twice.
		for (std::size_t Passed = 0; Passed < Script.Commands.size() && Place < Script.Commands.size() && !bOver; ++Passed)
		{
			const FStageCommand& Command = Script.Commands[Place];
			if (Command.Code == StageCommands::RollStaff) { break; }
			const std::size_t Was = Place;
			switch (Command.Code)
			{
			case StageCommands::Chapter:
			case StageCommands::EndScenes: (void)Run(Command); break;
			case StageCommands::PlayMusic: Music = Command.Whole(0); break;
			case StageCommands::StopMusic:
			case StageCommands::ClearStage:
				if (Command.Code == StageCommands::StopMusic || Command.Whole(0) == 0)
				{
					bStops = true;
					Music.reset();
				}
				break;
			default:
				if (Reckons(Command.Code)) { (void)Run(Command); }
				break;
			}
			if (Place == Was) { ++Place; }
		}
		bOver = bOver || Script.Commands.size() <= Place;
		if (bStops) { StopMusic(); }
		if (Music && Parts.Sound != nullptr) { Parts.Sound->Owner().PlayClassicMusic(*Music, false); }
		if (!bOver) { Failed = Empty(); }
	}

	void FClassicScenes::StepSounds()
	{
		if (Heard == nullptr) { return; }
		Heard->bEnglish = ClassicFiles->HasEnglishVoices() && (Parts.Play != nullptr ? Flags().Word(ClassicWord::EnglishVoices) == 1 : Parts.bEnglishVoices);
		Heard->bSilent = bTellsStory || bDarkens || Parts.Play == nullptr || (Location != nullptr && Location->World.bCovered);
		Heard->Step();
		if (const bool bHeld = IsHeld(); std::exchange(bLoopsHeld, bHeld) != bHeld) { Parts.Sound->Owner().PauseEffects(bHeld); }
		const bool bTalks = Location != nullptr && Location->Talk != nullptr && Location->Talk->Drama->IsPlaying();
		bVoiced = bVoiced && ((Drama != nullptr && Drama->IsPlaying()) || bTalks || IsChatting());
		if (bVoiced) { Parts.Sound->Owner().LowerMusic(); }
	}

	void FClassicScenes::FitScreen()
	{
		if (List.Screen.Width != ScreenWidth)
		{
			SetupRefinedViews(List, ScreenWidth);
			SetupClassicViews(List);
			FSceneCardView::SetUpView(List);
		}
		constexpr float Opens = 1.0f / 30.0f, Usual = FScreenSpan::Usual;
		// Where a script frees the view it stands in a room painted for the original's picture alone.
		const bool bOpen = Location != nullptr && !bTellsStory && !bFreesView && Covers == nullptr;
		Sides = IsDark() ? (bOpen ? 1.0f : 0.0f) : std::clamp(Sides + (bOpen ? Opens : -Opens), 0.0f, 1.0f);
		List.Screen.Shown = Usual;
		if (Location == nullptr) { return; }
		FLocation& At = *Location;
		At.Stage.Picture.reset();
		At.World.PictureAside = 0.0f;
		// The view takes its place in the first step of an area, while nothing of that has been seen.
		if (!bGlides || Screen.Colour()[3] == 255) { At.Glide.Rest(); }
		// A told scene cuts where it means to, and the pause goes over in steps of its own.
		else { At.Glide.Step(At.World.Camera[0], At.World.bGoesRound ? At.World.Width : 0.0f, At.Camera.Zoom, bOpen && !bPaused); }
		if (!List.Screen.IsWide() && At.Glide.Aside() == 0.0f) { return; }
		const float Eased = Sides * Sides * (3.0f - 2.0f * Sides);
		const FClassicSight Sight = At.Camera.SightOf(FClassicSight::Usual + Eased * (List.Screen.Across(FClassicSight::Usual) - FClassicSight::Usual), At.Glide.Aside());
		At.Stage.Picture = Sight;
		At.World.PictureAside = Sight.X - At.World.View[0];
		List.Screen.Shown = Usual * (Sight.Across / FClassicSight::Usual);
	}

	FDisplayFrame FClassicScenes::Finish()
	{
		FDisplayFrame Frame = List.FinishFrame();
		if (List.Screen.Shown <= FScreenSpan::Usual) { return Frame; }
		Location->Stage.Extend(Frame);
		for (uint32 View = ClassicViews::UnderWords; View < DisplayViewCount; ++View) { Frame.RunOn(View); }
		return Frame;
	}

	FDisplayFrame FClassicScenes::Tick(const FLogicalInputs& Inputs)
	{
		Ask(Inputs);
		const bool bHeld = IsHeld() || (Covers != nullptr && Covers->Holds());
		if (Location != nullptr)
		{
			FLocation& At = *Location;
			At.World.bTellsStory = bTellsStory;
			At.World.bCovered = Parts.Play != nullptr && !bTellsStory && (Water.has_value() || Screen.Colour()[3] != 0);
			At.Stage.Step(bHeld);
			At.World.Step(bHeld);
			At.World.Settle(bHeld);
			if (bPaused) { At.Camera.StepAside(); }
			At.Stage.ViewX = At.World.View[0];
			At.Stage.ViewY = At.World.View[1];
			At.Stage.SetScale(At.Camera.Zoom);
			const FClassicActor* const Held = Followed.empty() ? nullptr : At.World.Find(Followed);
			At.Stage.Held = Held != nullptr ? std::optional(Held->Place) : std::nullopt;
			At.Director.Follow(bHeld);
		}
		FitScreen();
		Screen.Step(IsHeld() && !bLeaves && !bDarkens);
		if (bLeaves && Screen.Over()) { Leave(); }
		if (!IsHeld()) { RunScript(); }
		if (Parts.Play != nullptr) { Parts.Play->StepWindows(*this, bTellsStory); }
		if (Covers != nullptr) { Covers->Step(Parts.Play != nullptr && Inputs.Pressed(ELogicalInput::Pause)); }
		if (Title != nullptr)
		{
			Title->Step();
			if (Title->IsOver()) { Title.reset(); }
		}
		if (Roll && Roll->Step(Inputs.Pressed(ELogicalInput::Pause)) && Parts.Sound != nullptr)
		{
			Parts.Sound->Owner().StopMusic(RollFades);
			Parts.Sound->Owner().StopVoice(RollFades);
		}
		Draw();
		if (Roll) { Roll->Finish(); }
		if (Location != nullptr && !IsHeld() && !Location->World.HoldsOthers())
		{
			for (const auto& Chat : Location->Chats) { Chat->Drama->Step(); }
		}
		if (Drama != nullptr && !IsHeld()) { Drama->Step(); }
		if (Location != nullptr && Location->Talk != nullptr && !IsHeld()) { Location->Talk->Drama->Step(); }
		StepSounds();
		return Finish();
	}

	void FClassicScenes::Draw()
	{
		const bool bHeld = IsHeld() || (Covers != nullptr && Covers->Holds());
		if (Location != nullptr)
		{
			FLocation& At = *Location;
			At.Stage.PlaceViews(List);
			At.Stage.Draw(List, bHeld, Heard.get());
			At.World.Show(bHeld);
			DrawClassicActors(List, At.World, Others);
			At.Director.Spot.Show(bHeld);
			if (const FClassicPicture& Light = At.Director.Spot.Picture; Light.bShown)
			{
				QueueSpriteDraws(List, Light.Sprite, Light.Look, Light.Picture);
			}
			DrawClassicFade(List, ClassicViews::UnderWords, At.Director.Behind.Colour());
			Balloons->Draw(List, At.World, At.Camera, bHeld);
			if (At.Teller != nullptr && !At.Teller->Sheet.empty())
			{
				if (const auto Sheet = Sheets.find(At.Teller->Sheet); Sheet != Sheets.end())
				{
					if (Told != Sheet->first)
					{
						Told = Sheet->first;
						Narration->Tell(Sheet->second);
					}
					Narration->Step();
					Narration->Draw(List);
				}
			}
			if (Water && !bHeld) { Water->Step(At.World.Luck); }
			if (Water && Water->IsOver()) { Water.reset(); }
			if (Water) { Water->Draw(List); }
			DrawClassicKept(List, At.Director);
		}
		DrawClassicFade(List, ClassicViews::OverAll, Screen.Colour());
		if (Covers != nullptr) { Covers->Draw(List); }
		if (Parts.Play != nullptr) { Parts.Play->DrawWindows(List); }
		if (Asked != nullptr) { Asked->Draw(List); }
		if (Title != nullptr) { Title->Draw(List); }
		if (Roll) { Roll->Draw(List); }
	}

	void FClassicScenes::OpenBalloon(FClassicActor& Speaker, const FSceneKey& Key)
	{
		Balloons->Open(Speaker, Key, List, Location->World, Location->Camera);
	}

	void FClassicScenes::PlayVoice(int32 Sound) { PlayVoiceFrom(Sound, 0); }

	void FClassicScenes::PlayVoiceFrom(int32 Sound, uint32 Milliseconds)
	{
		if (Parts.Sound == nullptr) { return; }
		Parts.Sound->Owner().StopPlacingVoices();
		Parts.Sound->Owner().PlayVoice(Sound, true, Milliseconds, Parts.bEnglishVoices);
		bVoiced = true;
	}

	void FClassicScenes::PlaceVoice(float X)
	{
		if (Parts.Sound != nullptr) { Parts.Sound->Owner().PlaceVoicesAt(X); }
	}

	FRefinedView FClassicScenes::HeardFrom() const
	{
		if (Location == nullptr) { return {}; }
		const FClassicWorld& In = Location->World;
		return {In.Camera[0], In.bGoesRound, In.Width, In.Width * 0.5f};
	}

	bool FClassicScenes::VoicePreparing() const { return Parts.Sound != nullptr && Parts.Sound->Owner().IsVoicePreparing(); }

	void FClassicScenes::ResumeVoice()
	{
		if (Parts.Sound != nullptr) { Parts.Sound->Owner().ResumeVoice(); }
	}

	void FClassicScenes::StopVoice()
	{
		if (Parts.Sound != nullptr) { Parts.Sound->Owner().StopVoice(-1); }
	}

	void FClassicScenes::Voice(int32 Number)
	{
		Balloons->CloseAll();
		PlayVoice(Number);
	}

	void FClassicScenes::Says(FClassicActor& Speaker, const std::array<float, 2>& Off, int32 Message)
	{
		ResumeVoice();
		if (Location == nullptr || Message < 0 || System.size() <= static_cast<std::size_t>(Message)) { return; }
		const int32 Steps = Parts.Sound != nullptr ? Parts.Sound->Owner().VoiceSteps() : 0;
		Balloons->Say(Speaker, System[static_cast<std::size_t>(Message)], Off, Steps, List, Location->World, Location->Camera);
	}

	bool FClassicScenes::IsVoiced() const { return Parts.Sound != nullptr && Parts.Sound->Owner().IsVoicePlaying(); }

	void FClassicScenes::Hush()
	{
		StopVoice();
		Balloons->CloseAll();
	}

	void FClassicScenes::Marks(FClassicActor& Whom)
	{
		constexpr float Aside = -30.0f, Over = -250.0f;
		if (Location != nullptr) { Balloons->Mark(Whom, "!", {Aside * Whom.Side, Over}, List, Location->World, Location->Camera); }
	}

	void FClassicScenes::PlayPiece(const FClassicPiece& Piece, bool bHeldBack)
	{
		if (Piece.Number < 0) { StopMusic(); }
		else if (Parts.Sound == nullptr) { return; }
		else if (Piece.Cue != 0) { Parts.Sound->Owner().PlayClassicMusic(Piece.Number, Piece.Cue, bHeldBack); }
		else { Parts.Sound->Owner().PlayClassicMusic(Piece.Number, bHeldBack); }
	}

	void FClassicScenes::ResumeMusic()
	{
		if (Parts.Sound != nullptr) { Parts.Sound->Owner().PauseMusic(false); }
	}

	void FClassicScenes::StopMusic()
	{
		if (Parts.Sound == nullptr) { return; }
		if (FStageMusic* const Music = Parts.Sound->Music()) { Music->Silence(); }
		else
		{
			Parts.Sound->Owner().StopMusic(-1);
			Parts.Sound->Owner().StopAmbience();
		}
	}
}
