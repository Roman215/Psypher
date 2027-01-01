#include "Games/ClassicChapter.h"

#include "Games/RefinedStageSound.h"
#include "Sound/ClassicSound.h"
#include "Sound/SoundNumbers.h"
#include "Sound/StageMusic.h"
#include "Presentation/Classic/ClassicCockpit.h"
#include "Presentation/Classic/ClassicShow.h"
#include "Presentation/Classic/ClassicStatusBoard.h"
#include "Presentation/Classic/ClassicWindows.h"
#include "Presentation/RefinedViews.h"
#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicTrophies.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <array>
#include <utility>

namespace Psypher
{
	using namespace Presentation;
	using namespace Simulation;

	namespace
	{
		constexpr FClassicArtFiles ThingsArt{"ONMEMORY.MBP", "ONMEMORY.FTP"};
		/** The art the cooks' menus are drawn from. */
		constexpr FClassicArtFiles KitchenArt{"KITCHIN.MBP", "KITCHIN.FTP"};
		constexpr std::string_view WorldMapScript = "WORLDMAP.SSB", VillageScript = "POOKATOWN.SSB";

		/** The steps all goes dark in as she leaves a stage, and as she falls; and those the light comes in. */
		constexpr int32 LeavingTime = 60, FallingTime = 120, LightTime = 60;
		constexpr std::array<uint8, 4> Clear{0, 0, 0, 0};
		/** How long it is calm once the last foe of a wave is gone. */
		constexpr int32 CalmAfterWave = 6;
		/** The map of a chapter is known by a bit of each book's eight, from the second on. */
		constexpr int32 MapOf(int32 Book, int32 Chapter) { return ClassicBit::Maps + ClassicBit::MapsOfBook * (Book + 1) + Chapter - 1; }

		/** What is said as something ails her, by its number, and as it does no more. */
		constexpr std::array<int32, 7> SaysAils{0x746, 0x748, 0x747, 0x74A, 0x753, 0x749, 0x74B}, SaysWell{0x74D, 0x74F, 0x74E, 0x751, 0x754, 0x750, 0x752};

		/** While it is told how a battle went she is seen beside that. */
		constexpr float BesideResults = 150.0f;

		/** What is said where the battle is won already, and for how long. */
		constexpr int32 SaidAgain = 0x1A, AgainTime = 0x78;

		FClassicFoe::EComes HowOf(int32 Told)
		{
			constexpr int32 Ways = static_cast<int32>(FClassicFoe::EComes::FromTheSky);
			return static_cast<FClassicFoe::EComes>(std::clamp(Told, 0, Ways));
		}

		/** The music of a battle, where it is over. */
		int32 CalmMusic(int32 Number)
		{
			constexpr int32 First = 5, FirstOther = 0x52, FirstCalm = 0x24;
			constexpr std::array<int32, 8> Others{0x24, 0x25, 0x26, 0x2B, 0x2A, 0x27, 0x28, 0x29};
			constexpr int32 Count = static_cast<int32>(Others.size());
			if (First <= Number && Number < First + Count) { return Number - First + FirstCalm; }
			if (FirstOther <= Number && Number < FirstOther + Count) { return Others[static_cast<std::size_t>(Number - FirstOther)]; }
			return Number;
		}

		std::optional<FClassicShape> ShapeOf(const FStageCommand& Command)
		{
			using enum FClassicShape::EForm;
			constexpr std::array<std::pair<std::string_view, FClassicShape::EForm>, 3> Forms{{{"Player", Player}, {"LinearRange", Row}, {"AutoCircle", Circle}}};
			const auto Found = std::ranges::find(Forms, Command.Name(0), [](const auto& Form) { return Form.first; });
			if (Found == Forms.end()) { return std::nullopt; }
			return FClassicShape{Found->second, {Command.Number(1), Command.Number(2), Command.Number(3)}, Command.Code == StageCommands::GeneratorSpeeds};
		}
	}

	FClassicChapter::FClassicChapter(const FClassicChapterParts& InParts, int32 InBook)
		: Parts(InParts), Book(InBook), Tips(InParts.Pen, InParts.Language, InParts.Game)
	{
		Parts.Game.Flags.SetWord(ClassicWord::Book, Book);
	}

	FClassicChapter::~FClassicChapter() { BeNowhere(); }

	TResult<std::string> FClassicChapter::Open(const FGameFiles& Files) { return PutBack(Files, EWhen::Last); }

	TResult<std::string> FClassicChapter::GoOn(const FGameFiles& Files)
	{
		const EGoes How = std::exchange(Goes, EGoes::Stays);
		bAtDoor = false;
		switch (How)
		{
		case EGoes::ByDoor:
			Zone->Go(*Through);
			return Begin();
		case EGoes::ToZone:
			bComesToZone = true;
			return ComeTo(Files, std::exchange(Asked, {}), std::nullopt);
		case EGoes::Home:
			bComesToZone = true;
			if (Who != nullptr) { Who->MakeWell(); }
			Keep(EWhen::AtHome);
			return PutBack(Files, EWhen::AtHome);
		default: break;
		}
		return PutBack(Files, EWhen::BeforeBattle);
	}

	void FClassicChapter::Keep(EWhen When)
	{
		if (IsLate())
		{
			Parts.Game.KeptFlags = Parts.Game.Flags;
			return;
		}
		if (bHome && !bVisits) { When = EWhen::AtHome; }
		else if (bVisits && When == EWhen::AtHome) { When = EWhen::Last; }
		FClassicKept& Last = Kept(EWhen::Last);
		if (Who != nullptr)
		{
			Last.Her = Who->Keep();
			Last.Over = Over;
			Kept(When).Her = Last.Her;
			Kept(When).Over = Last.Over;
		}
		const auto TellPlace = [this](FClassicKept& Into)
		{
			Into.At.File = File;
			if (Who != nullptr) { Into.At.Place = Who->Place; }
			Into.Chapter = Parts.Game.Flags.Word(ClassicWord::Chapter);
			Into.Act = Parts.Game.Flags.Word(ClassicWord::Act);
			if (Zone) { Zone->Keep(Into.At); }
		};
		TellPlace(When == EWhen::BeforeBattle ? Kept(When) : Last);
		// Wherever she is kept as at home, only a home is come back to.
		if (bHome && !bVisits) { TellPlace(Kept(EWhen::AtHome)); }
		Parts.Game.KeptFlags = Parts.Game.Flags;
	}

	TResult<std::string> FClassicChapter::PutBack(const FGameFiles& Files, EWhen When)
	{
		if (IsLate()) { return GoOnLate(Files); }
		FClassicKept& From = Kept(When);
		if (!From.Her || From.At.File.empty()) { return When == EWhen::BeforeBattle ? PutBack(Files, EWhen::Last) : TResult<std::string>(StoryScript(Book, 0)); }
		// A book that is opened goes on from what the room has told meanwhile.
		if (World != nullptr) { Parts.Game.Flags.PutBack(Parts.Game.KeptFlags); }
		Parts.Game.Flags.Tell(Book, From.Chapter, From.Act);
		// What was before a battle serves once.
		if (When == EWhen::BeforeBattle) { From.Her.reset(); }
		return ComeTo(Files, std::string(From.At.File), From.At.Stage);
	}

	TResult<std::string> FClassicChapter::ComeTo(const FGameFiles& Files, const std::string& Named, std::optional<int32> Stage)
	{
		auto Bytes = Files.Read(Named);
		if (!Bytes) { return Bytes.Error(); }
		auto Read = ReadClassicZone(*Bytes);
		if (!Read) { return MakeError(Named + ": " + Read.Error().Message); }
		FClassicZonePlace At;
		if (!IsLate()) { At = Kept(EWhen::Last).At; }
		At.Stage = Stage;
		Map.reset();
		Signs.reset();
		Zone.emplace(std::move(*Read), At);
		File = Named;
		Map.emplace(Parts.Pen, *Zone);
		return Begin();
	}

	std::string FClassicChapter::Begin()
	{
		const FZoneStage& Now = Zone->Now();
		Signs.reset();
		bArrived = bLit = false;
		BeNowhere();
		Scored.reset();
		StageArea = Now.Area;
		if (!Now.Script.empty()) { return Now.Script; }
		StageArea.clear();
		return std::string(Now.Way == FZoneStage::EWay::Village ? VillageScript : WorldMapScript);
	}

	std::string FClassicChapter::AreaFor(const std::string& Named, bool bTells)
	{
		const std::string Own = std::exchange(StageArea, {});
		return bTells || !Zone || Own.empty() ? Named : Own;
	}

	void FClassicChapter::Enter(IClassicScript& Script)
	{
		World = Script.Area();
		Camera = Script.Camera();
		if (Numbers)
		{
			World->Random = Numbers->Random;
			World->Luck = Numbers->Luck;
			World->Shared = Numbers->Shared;
			World->Frame = Numbers->Frame;
		}
		constexpr int32 Steep = 5, Below = 6, Highest = 98;
		const int32 ZoneLevel = Zone ? TruncateToInt32(Zone->Zone().Level) : 1;
		World->Level = std::clamp(ZoneLevel * Steep - Below + (Zone ? Zone->Now().Hardness : 1), 0, Highest);
		World->Fight = this;
		World->Shops = this;
		World->Kitchens = this;
		World->Lessons = &Lessons;
		World->Trophies = &Parts.Trophies;
		World->Screen = &Script.Light();
		if (Book < ClassicWord::Books)
		{
			// The plate of the book tells it, saved at home or not.
			for (FClassicFlags* const Each : {&Parts.Game.Flags, &Parts.Game.KeptFlags}) { Each->SetWord(ClassicWord::FirstArea + Book, Script.AreaNumber()); }
		}
		CloseShop();
		DropKitchen();
		Battle.emplace(*World, Parts.Game.Flags);
		Cleared.reset();
		InPlay = std::make_unique<FClassicCockpit>(FClassicCockpit::FParts{Parts.Pen, Parts.Language, Parts.Edges, Parts.Game.Flags,
			[this](int32 Number) { Parts.Plays.Play(Number); }, World->FindArt(ThingsArt), Parts.Windows,
			GaugesWorn()}, Script.AreaNumber(), IsDark());
		Signs.reset();
		if (!Zone) { return; }
		Signs.emplace(Parts.Pen, Parts.Effects, *Zone, Script.AreaNumber());
		// Where the lesson of them is given, each is as it is told.
		constexpr int32 AreaOfLesson = 6, StageOfLesson = 2;
		const FZoneStage& Now = Zone->Now();
		PlaceClassicMandragoras(*World, Parts.Game.Flags, Now.Mandragoras, Script.AreaNumber() == AreaOfLesson && Now.Number == StageOfLesson);
	}

	void FClassicChapter::Leave(IClassicScript&)
	{
		if (World != nullptr) { Numbers = FNumbers{World->Random, World->Luck, World->Shared, World->Frame}; }
		Battle.reset();
		CloseShop();
		DropKitchen();
		InPlay.reset();
		Warning = 0;
		World = nullptr;
		EndLessons();
		Camera = nullptr;
		Who = nullptr;
	}

	std::unique_ptr<FClassicActor> FClassicChapter::MakePlayer(FClassicWorld& In, std::string_view Name)
	{
		const FClassicPlayed* const Body = FindClassicPlayed(Name);
		std::unique_ptr<FClassicPlayer> Made = (Body != nullptr ? Body : FindClassicPlayed(PlaysWhom()))->Make(In, Parts.Pad, Parts.Game.Flags);
		Who = Made.get();
		return Made;
	}

	FClassicCard::EBefore FClassicChapter::Before() const { return bHome ? FClassicCard::EBefore::Home : FClassicCard::EBefore::Battle; }

	void FClassicChapter::Arrive()
	{
		const FClassicKept& Last = Parts.Game.Of(PlaysWhom(), EWhen::Last);
		if (Last.Her)
		{
			Who->PutBack(*Last.Her);
			Over = Last.Over;
		}
		if (const std::optional<float> X = Zone->ComesTo()) { Who->Place = {*X, 0.0f}; }
		World->LetGoRound((Zone->Now().Flags & ZoneStageFlags::GoesRound) != 0);
		if (bHome)
		{
			if (bVisits) { Who->Cure(); }
			else { Who->MakeWell(); }
		}
		Who->SetAilment(EClassicAilment::Frog, 0);
		Zone->Arrive();
		// The zone between is a home of its own, left for the chapter's.
		bBeginsChapter = bHome && !bVisits && File != ZoneBetween && Kept(EWhen::AtHome).At.File == ZoneBetween;
		Keep(EWhen::AtHome);
		if (Zone->IsBeginning() && !IsWon()) { Keep(EWhen::BeforeBattle); }
		bArrived = true;
	}

	void FClassicChapter::BeHome(bool bIt)
	{
		bHome = bIt;
		Parts.Pad.BeAtHome(bIt);
	}

	void FClassicChapter::BeNowhere()
	{
		bVisits = bOpen = bNoPause = false;
		BeHome(false);
	}

	bool FClassicChapter::PutsLineOn() const
	{
		const auto Pressed = [this](EClassicButton Button) { return Parts.Pad.Pressed(Button); };
		const FClassicFlags& Flags = Parts.Game.Flags;
		return IsPeaceful() && Flags.Word(ClassicWord::PutsLinesOn) != 0
			&& (Pressed(EClassicButton::Speak) || (Flags.Word(ClassicWord::TakeSpeaks) != 0 && Pressed(EClassicButton::Take)));
	}

	void FClassicChapter::Follow(IClassicScript& Script, std::string_view Name)
	{
		BeNowhere();
		Script.GoOnWith(std::string(Name));
	}

	bool FClassicChapter::GoByMap(int32 Passes, IClassicScript& Script)
	{
		if (Passes == 0)
		{
			Worlds.emplace(Parts.Pen, Parts.Atlas, Book, Parts.Game.Flags.Word(ClassicWord::Chapter));
			Parts.Sound.Owner().PlayClassicMusic(FClassicWorldMap::Music, false);
			return false;
		}
		if (!Worlds->IsOver()) { return false; }
		const std::string_view Taken = Worlds->Taken();
		Worlds.reset();
		if (!Taken.empty())
		{
			Follow(Script, Taken);
			return true;
		}
		// Left, she is back where its first way leads: home.
		if (Zone && !Zone->Now().Doors.empty() && Zone->Now().Doors.front().To) { Take(*Zone->Now().Doors.front().To); }
		return true;
	}

	void FClassicChapter::Win(bool bBest)
	{
		Battle->StopClock();
		if (!Zone) { return; }
		bWonBattle = bWonBattle || !IsWon();
		Zone->Win(bBest);
		if (bBest && Zone->IsMastered()) { Parts.Trophies.MasterZone(); }
	}

	std::vector<FClassicArtFiles> FClassicChapter::ArtsFor(const FStageCommand& Command)
	{
		std::vector<FClassicArtFiles> Arts;
		if (!Battle) { return Arts; }
		std::span<const FClassicComing> Come;
		if (Command.Code == StageCommands::LetBegin)
		{
			// Where a battle was won, now and then others are there when she comes again.
			Back.clear();
			if (IsWon() && MayBeFoughtIn() && ((World->Random.Next() + World->Frame) & 1) == 0) { Back = ClassicPartyBack(*World, PlaysWhom()); }
			Come = Back;
		}
		else if (!IsWon())
		{
			Battle->Choose(Command.Whole(0));
			Come = Battle->Chosen();
		}
		for (const FClassicComing& Coming : Come)
		{
			for (const FClassicArtFiles& Art : ClassicFoeArts(Coming.Kind)) { Arts.push_back(Art); }
		}
		return Arts;
	}

	std::optional<bool> FClassicChapter::TellGenerator(const FStageCommand& Command)
	{
		if (!Battle) { return std::nullopt; }
		if (Command.Code == StageCommands::BeginGenerator)
		{
			Battle->BeginGenerator(Command.Name(2), static_cast<float>(Command.Whole(0)));
			return true;
		}
		FClassicSending* const Told = Battle->Telling();
		if (Told == nullptr) { return std::nullopt; }
		switch (Command.Code)
		{
		case StageCommands::GeneratorKind: Told->Kind = FindClassicFoe(Command.Name(0)).value_or(0); return true;
		case StageCommands::GeneratorVariants: Told->Variants = {Command.Whole(0), Command.Whole(1)}; return true;
		case StageCommands::GeneratorAll: Told->All = Command.Whole(0); return true;
		case StageCommands::GeneratorFirst: Told->First = Command.Whole(0); return true;
		case StageCommands::GeneratorBetween: Told->Between = Command.Whole(0); return true;
		case StageCommands::GeneratorLot: Told->Lot = Command.Whole(0); return true;
		case StageCommands::GeneratorEach: Told->Each = Command.Whole(0); return true;
		case StageCommands::GeneratorAtOnce: Told->AtOnce = Command.Whole(0); return true;
		case StageCommands::GeneratorFirstWaits: Told->bFirstWaits = true; return true;
		case StageCommands::GeneratorGoes: Told->bGoesWhenDone = true; return true;
		case StageCommands::GeneratorPlaces:
		case StageCommands::GeneratorSpeeds:
			if (const std::optional<FClassicShape> Shape = ShapeOf(Command)) { Told->Shapes.push_back(*Shape); }
			return true;
		case StageCommands::EndGenerator: Battle->EndGenerator(); return true;
		default: return std::nullopt;
		}
	}

	std::optional<bool> FClassicChapter::Run(const FStageCommand& Command, int32 Passes, IClassicScript& Script)
	{
		if (const std::optional<bool> Passed = bSkips ? PassOver(Command, Script) : std::nullopt) { return Passed; }
		if (const std::optional<bool> Taught = RunLesson(Command, Passes)) { return Taught; }
		if (const std::optional<bool> Told = TellGenerator(Command)) { return Told; }
		if (const std::optional<bool> Ends = RunEnd(Command, Passes)) { return Ends; }
		switch (Command.Code)
		{
		case StageCommands::Chapter:
			Parts.Game.Flags.Tell(Book, Command.Whole(0), Command.Whole(1));
			Parts.Trophies.TurnChapter(Book, Command.Whole(0));
			return true;
		case StageCommands::LeadTo:
			Asked = Command.Name(0);
			Goes = EGoes::ToZone;
			// What was won and seen of the zone before it is forgotten with it.
			if (IsLate()) { return true; }
			for (const EWhen When : {EWhen::AtHome, EWhen::Last, EWhen::BeforeBattle}) { Kept(When).At.Won = Kept(When).At.Best = Kept(When).At.Been = 0; }
			return true;
		case StageCommands::LeaveZone: LetZoneGo(); return true;
		case StageCommands::NextFile:
			if (Command.Name(0) == RoomScript)
			{
				bOver = true;
				return false;
			}
			Follow(Script, Command.Name(0));
			return true;
		case StageCommands::GoByMap: return GoByMap(Passes, Script);
		case StageCommands::BeAtHome: BeHome(true); return true;
		case StageCommands::LeaveHome: BeHome(false); return true;
		case StageCommands::BeAtVisit: bVisits = true; return true;
		case StageCommands::OpenDoors: bOpen = true; return true;
		case StageCommands::BarPause: bNoPause = true; return true;
		case StageCommands::LetPause: bNoPause = false; return true;
		case StageCommands::KeepGame: Keep(static_cast<EWhen>(std::clamp(Command.Whole(0), 0, 2))); return true;

		case StageCommands::PushOfKind:
		{
			const std::optional<uint16> Kind = FindClassicFoe(Command.Name(0));
			Script.Push(Kind && World != nullptr ? static_cast<float>(ClassicFoesOf(*World, *Kind)) : 0.0f);
			return true;
		}
		case StageCommands::PushFoes: Script.Push(World != nullptr ? static_cast<float>(ClassicFoesLeft(*World)) : 0.0f); return true;
		case StageCommands::ShowLine:
		{
			// Where the battle is won, or the lessons are passed over, only the line that says so is told, as long as it is.
			const bool bAgain = Command.Whole(0) == SaidAgain, bPassed = IsWon() || bSkips;
			if (bPassed && !bAgain) { return true; }
			Parts.Windows.SayForStage(StageCommands::FirstLine + Command.Whole(0));
			return (bPassed ? AgainTime : Command.Whole(1)) < Passes;
		}
		default: break;
		}
		if (!Battle) { return std::nullopt; }
		switch (Command.Code)
		{
		case StageCommands::BeginWave: Battle->BeginWave(); return true;
		case StageCommands::AddFoes:
			Battle->Add({FindClassicFoe(Command.Name(0)).value_or(0), Command.Whole(1), HowOf(Command.Whole(2)), Command.Whole(3)});
			return true;
		case StageCommands::AddBoss:
		case StageCommands::AddMiddleBoss:
			Battle->Add({FindClassicFoe(Command.Name(0)).value_or(0), 1, HowOf(Command.Whole(1)), Command.Whole(2),
				Command.Code == StageCommands::AddBoss ? FClassicComing::ERank::Boss : FClassicComing::ERank::MiddleBoss});
			return true;
		case StageCommands::LetBegin: return LetBegin(Passes, Script);
		case StageCommands::BeginClock: Battle->BeginClockAgain(!IsWon() && !(bHome && bOpen)); return true;
		case StageCommands::FightWave: return IsWon() || FightWave(Passes);
		case StageCommands::SendWave:
			if (!IsWon() && Passes == 0) { Battle->Send(); }
			return IsWon() || 0 < Passes;
		case StageCommands::WaitFoes: return IsWon() || Battle->Left() == 0;
		case StageCommands::WinStage: Win(); return true;
		case StageCommands::EndBattle: return IsWon() || EndBattle(Passes);
		default: return std::nullopt;
		}
	}

	bool FClassicChapter::EndBattle(int32 Passes)
	{
		if (Passes == 0)
		{
			Battle->StopClock();
			Scored = FClassicScore::Of({Battle->StepsTaken(), Battle->LifeLost(), Who != nullptr ? Who->StrengthLevel() : 0,
				Zone ? Zone->Zone().Level : 1.0f, Zone ? Zone->Now().Time : 0, Over, Parts.Game.Flags.Word(ClassicWord::Difficulty)});
			InPlay->TellResults({Battle->StepsTaken(), Battle->LifeLost(), *Scored});
			return false;
		}
		if (TellsResults()) { return false; }
		Over = Scored->GoesOver;
		constexpr int32 BestRank = 0;
		Win(Scored->Rank == BestRank);
		LeaveRewards();
		return true;
	}

	void FClassicChapter::LeaveRewards()
	{
		if (!Zone || !Scored || World == nullptr || Who == nullptr) { return; }
		Simulation::FClassicChest* Chest = nullptr;
		for (const FZoneStage::FReward& Reward : Zone->Now().Rewards)
		{
			if (!Reward.IsGivenAt(Scored->Rank) || Reward.Item <= 0 || Reward.Count <= 0) { continue; }
			if (Chest == nullptr) { Chest = &Simulation::FClassicChest::Won(*World, Parts.Game.Flags, *Who); }
			Chest->Hold(static_cast<uint16>(Reward.Item), Reward.Count, Reward.Grade);
		}
	}

	bool FClassicChapter::TellsResults() const { return InPlay && InPlay->Results() != nullptr && !InPlay->Results()->IsOver(); }

	bool FClassicChapter::HasRingOpen() const { return Who != nullptr && (!Who->Ring().IsShut() || !Who->SpellRing().IsShut() || !Who->Board().IsGone()); }

	FClassicShop& FClassicChapter::OpenShop(FClassicActor& Seller)
	{
		CloseShop();
		Counter.emplace(Parts.Pen, World->FindArt(ThingsArt), [this](int32 Number) { Parts.Plays.Play(Number); });
		return Dealt.emplace(Seller, &*Counter);
	}

	void FClassicChapter::CloseShop()
	{
		Dealt.reset();
		Counter.reset();
	}

	bool FClassicChapter::TakeAskedBoard()
	{
		return std::exchange(bAsksBoard, false) && IsHere() && Goes == EGoes::Stays && !bAtDoor && !Dealt && !Cookery && !Texts && !Tips.Holds()
			&& !TellsResults() && !Lessons.IsPieceBarred(ClassicPiece::Stats) && !World->AreWindowsShut();
	}

	std::unique_ptr<FClassicStatusBoard> FClassicChapter::MakeBoard() const
	{
		if (Who == nullptr || World == nullptr) { return nullptr; }
		const int32 Whose = PlaysWhom();
		return std::make_unique<FClassicStatusBoard>(Parts.Pen, World->FindArt(ThingsArt),
			FClassicStatusBoard::FWhose{*Who, Whose, Over, IsLate() ? nullptr : &Parts.Game.StepsOf[static_cast<std::size_t>(Whose)]});
	}

	void FClassicChapter::ShowCockpit(bool bShown)
	{
		if (InPlay) { InPlay->PutAway(!bShown); }
	}

	void FClassicChapter::CoverGauges(bool bCovered)
	{
		if (InPlay) { InPlay->Cover(bCovered); }
	}

	FClassicCovered FClassicChapter::Covers() const
	{
		const bool bChooses = Who != nullptr && (!Who->SpellRing().IsShut() || !Who->Board().IsGone());
		constexpr std::array Talks{ClassicDoes::TalkStart, ClassicDoes::TalkEnd, ClassicDoes::Speaks, ClassicDoes::TurnsToGoal, ClassicDoes::TalkIsOver};
		const bool bTalks = Who != nullptr && std::ranges::find(Talks, Who->State()) != Talks.end();
		return {.bAll = Texts.has_value(), .bLesson = bChooses || Holds(), .bMiddle = bChooses || bTalks};
	}

	void FClassicChapter::Hint(int32 Message) { Parts.Windows.Hint(Message); }

	void FClassicChapter::Ask(int32 Message) { Parts.Windows.Ask(Message, FClassicYesNo::EChoice::Yes); }

	IClassicShops::EAnswer FClassicChapter::Answer()
	{
		switch (Parts.Windows.TakeAnswer())
		{
		case FClassicYesNo::EAnswer::None: return EAnswer::None;
		case FClassicYesNo::EAnswer::Yes: return EAnswer::Yes;
		default: return EAnswer::No;
		}
	}

	FClassicKitchen& FClassicChapter::OpenKitchen(EClassicKitchen Of, FClassicKitchenKept& Left)
	{
		CloseKitchen();
		Seen.emplace(World->FindArt(KitchenArt));
		return Cookery.emplace(Of, Left, &*Seen);
	}

	void FClassicChapter::CloseKitchen()
	{
		if (Cookery) { Cookery->Clear(); }
		DropKitchen();
	}

	void FClassicChapter::DropKitchen()
	{
		Cookery.reset();
		Seen.reset();
		bLeavesKitchen = false;
	}

	void FClassicChapter::Say(int32 Message) { Parts.Windows.Say(Message); }

	bool FClassicChapter::TellsGrowth() const { return InPlay && InPlay->TellsGrowth(); }

	bool FClassicChapter::LeaveByFirstWay()
	{
		if (!Zone || Zone->Now().Doors.empty()) { return false; }
		const std::vector<FZoneDoor>& Doors = Zone->Now().Doors;
		const auto First = std::ranges::find(Doors, 0, &FZoneDoor::Number);
		const FZoneDoor& By = First != Doors.end() ? *First : Doors.front();
		if (!By.To) { return false; }
		Take(*By.To);
		bLeavesKitchen = true;
		return true;
	}

	void FClassicChapter::StepKitchen()
	{
		if (!Cookery) { return; }
		Cookery->Step(Parts.Pad, *World, *Who, Parts.Game.Flags);
		if (const int32 Says = Cookery->Says(); Says != 0) { Parts.Windows.Say(Says); }
		if (const std::optional<int32> Named = Cookery->Names(); Named && *Named != 0) { Parts.Windows.Hint(*Named); }
	}

	void FClassicChapter::StepShop()
	{
		if (!Dealt || !Counter) { return; }
		const bool bChose = Dealt->StateOf(EClassicShopWindow::Menu) == FClassicShop::EState::Open;
		Dealt->Step(Parts.Pad, Who->Purse, *World);
		using enum FClassicTips::ETip;
		if (bChose && Dealt->StateOf(EClassicShopWindow::Menu) != FClassicShop::EState::Open && Dealt->Row() == FClassicShop::EMenu::Buys) { Tips.Ask(Shops); }
		if (Dealt->IsUp(EClassicShopWindow::Paid) && !Tips.IsAsked(Pays)) { Tips.Ask(Pays); }
		Counter->Step(*Dealt, *World, *Who);
		// While she chooses among the goods what the one chosen is is told; and that there is no room for more.
		const std::span<const FClassicWare> Goods = Dealt->Goods();
		const auto Chosen = static_cast<std::size_t>(Dealt->Chosen());
		if (Dealt->StateOf(EClassicShopWindow::Goods) == FClassicShop::EState::Open && Chosen < Goods.size())
		{
			if (const FClassicItemRecord* Is = FindClassicItem(Goods[Chosen].Item)) { Parts.Windows.Hint(Is->Tells); }
		}
		if (0 < Dealt->SaysNoRoom()) { Parts.Windows.Say(FClassicShop::NoRoom); }
	}

	bool FClassicChapter::LetBegin(int32 Passes, IClassicScript& Script)
	{
		if (Passes == 0)
		{
			if (std::exchange(bMendsFirst, false) && Who != nullptr) { Who->MakeWell(); }
			bLit = false;
			return false;
		}
		if (!bLit)
		{
			if (!Script.Uncover()) { return false; }
			bLit = true;
			Script.LayWater(FClassicWater::EWay::Comes);
			Script.Light().To(Clear, LightTime);
		}
		if (!Script.Light().Over()) { return false; }
		Battle->BeginClock();
		SendClassicParty(*World, Parts.Game.Flags, std::exchange(Back, {}));
		return true;
	}

	bool FClassicChapter::FightWave(int32 Passes)
	{
		if (Passes == 0)
		{
			Battle->Send();
			Cleared.reset();
		}
		if (!Cleared)
		{
			if (Battle->Left() != 0) { return false; }
			Cleared = 0;
		}
		return CalmAfterWave <= (*Cleared)++;
	}

	FClassicPiece FClassicChapter::MusicFor(int32 Number) const
	{
		constexpr int32 LastChapter = 7;
		FClassicPiece Made{IsWon() ? CalmMusic(Number) : Number};
		if (Parts.bRefinedMusic)
		{
			const int32 Own = SoundNumbers::ClassicMusicOf(Number).Music, Other = RefinedMusicFor(Own, IsWon(), LastChapter <= Parts.Game.Flags.Word(ClassicWord::Chapter));
			if (Other != Own) { Made.Cue = Other; }
		}
		return Made;
	}

	std::optional<FRefinedGaugeParts> FClassicChapter::GaugesWorn() const
	{
		std::optional<FRefinedGaugeParts> Made = Parts.RefinedGauges;
		if (Made) { Made->Character = PlaysWhom(); }
		return Made;
	}

	void FClassicChapter::Wear(const std::optional<FRefinedGaugeParts>& Gauges, bool bRefinedMusic, EHudArea HudArea, bool bTextsSound)
	{
		Parts.RefinedGauges = Gauges;
		Parts.HudArea = HudArea;
		Parts.bRefinedMusic = bRefinedMusic;
		Parts.bTextsSound = bTextsSound;
		if (InPlay) { InPlay->Wear(GaugesWorn()); }
	}

	void FClassicChapter::Go(EGoes How, IClassicScript& Script, int32 Frames)
	{
		Goes = How;
		Script.Darken(Frames);
	}

	void FClassicChapter::GoHome(IClassicScript& Script) { Go(EGoes::Home, Script, LeavingTime); }

	void FClassicChapter::StepDoors(IClassicScript& Script, bool bFree)
	{
		const FClassicZoneWalk::FWalker She{Who->Place[0], Who->Side, Who->Across(), !Who->IsOffGround(), Who->IsInTalk()};
		const FClassicZoneWalk::FAround Around{.bPadFree = bFree, .bHome = bHome, .bOpen = bOpen, .View = World->View[0], .Width = World->Width};
		const FClassicZoneWalk::FTold Told = Zone->Step(She, Parts.Pad, Around);
		bAtDoor = Told.bAtDoor;
		if (Told.Sound) { Parts.Plays.Play(*Told.Sound); }
		if (!Told.Taken) { return; }
		Take(*Told.Taken);
		Script.Darken(LeavingTime);
	}

	void FClassicChapter::Take(const FZoneDoor::FWay& Way)
	{
		Keep(EWhen::Last);
		const FZoneStage* const To = Zone->Zone().Find(Way.Stage);
		if (To != nullptr && !Zone->IsWon(*To)) { Keep(EWhen::BeforeBattle); }
		Through = Way;
		Goes = EGoes::ByDoor;
	}

	void FClassicChapter::Step(IClassicScript& Script, bool bTells, bool bFree)
	{
		bShowsWindows = !bTells;
		bTalksAway = Script.IsTalking() || Script.IsChatting();
		StepTips(Script, bTells || Script.IsTalking());
		RefuseBarred();
		if (Texts)
		{
			if (Texts->IsOver()) { Texts.reset(); }
			else if (const int32 Sound = Texts->Step(Parts.Pad); Parts.bTextsSound && Sound != 0) { Parts.Plays.Play(Sound); }
		}
		if (Worlds)
		{
			if (const int32 Played = Worlds->Step(Parts.Pad, Script.Light()); Played != 0) { Parts.Plays.Play(Played); }
		}
		if (World == nullptr || Who == nullptr) { return; }
		if (Warning != 0) { Parts.Windows.Say(Warning); }
		StepLessons();
		StepShop();
		StepKitchen();
		if (std::exchange(bLeavesKitchen, false)) { Script.Darken(LeavingTime); }
		if (bFree && !Holds())
		{
			if (!World->HoldsOthers()) { Battle->Step(); }
			if (IsHere())
			{
				InPlay->Step({*World, *Who, Parts.Pad, Camera->Zoom, Battle->IsClockTold() && !bTalksAway && !Lessons.IsPieceBarred(ClassicPiece::Lessons) ? std::optional(Battle->StepsTaken()) : std::nullopt,
					bHome || bOpen, Parts.Held.IsHeldBack(ClassicHeld::Radar), Beside});
			}
			if (TellsResults()) { Camera->LookAcrossTo(Who->Place[0] + BesideResults); }
		}
		if (Goes != EGoes::Stays) { return; }
		if (Who->HasFallen())
		{
			if (Battle->IsBossBeaten()) { return; }
			Script.LayWater(FClassicWater::EWay::Goes);
			Go(EGoes::Falls, Script, FallingTime);
			return;
		}
		if (!Zone) { return; }
		if (!bArrived) { Arrive(); }
		if (Tips.Holds()) { return; }
		const bool bLooks = World->HoldsForHer() || Parts.Held.IsHeldBack(ClassicHeld::Doors);
		if (!bLooks && !World->bCovered) { StepDoors(Script, bFree); }
		if (Goes != EGoes::Stays) { return; }
		if (const FClassicDoorSigns::FSign* Sign = Signs && !bLooks && bFree && (IsWon() || bHome || bOpen) ? Signs->At(World->Around(Who->Place[0])) : nullptr)
		{
			Parts.Windows.Say(Sign->Line);
			Parts.Windows.Hint(Sign->Hint);
		}
		HintToSpeak(bFree);
		FClassicZoneMap::FShown Shown;
		Shown.Area = Script.AreaNumber();
		Shown.bKnown = KnowsMap();
		Shown.bFree = bFree && bShowsWindows && !Script.IsTalking() && !TellsResults() && !HasRingOpen() && !Texts;
		Shown.Round = 0.0f < World->Width ? World->Within(Who->Place[0]) / World->Width : 0.0f;
		Shown.Side = Who->Side;
		Shown.Stick = Parts.Pad.RightStick();
		Shown.Beside = Beside;
		Map->Step(Shown);
	}

	void FClassicChapter::HintToSpeak(bool bFree)
	{
		constexpr int32 Speaks = 0x767, SpeaksOrTakes = 0x819;
		if (!bFree || !Who->IsBidToSpeak() || 0 < Who->Ailment(EClassicAilment::Freeze) || World->HoldsOthers() || Who->IsOffGround()) { return; }
		Parts.Windows.Hint(Parts.Game.Flags.Word(ClassicWord::TakeSpeaks) != 0 ? SpeaksOrTakes : Speaks);
	}

	void FClassicChapter::StepTips(IClassicScript& Script, bool bTells)
	{
		using enum FClassicTips::ETip;
		if (Goes == EGoes::Falls && !Tips.IsAsked(Falls) && Script.Light().Over()) { Tips.Ask(Falls); }
		const bool bHeld = World != nullptr && World->HoldsOthers() && (Who == nullptr || Who->Ring().IsShut() || !Who->Board().IsGone());
		const bool bDoor = bAtDoor || Goes == EGoes::ByDoor;
		Tips.Step(Parts.Pad, !bTells && !bHeld && !bDoor && !bLessonsHold && !Lessons.IsPieceBarred(ClassicPiece::Tips));
		// Nobody after it reads the pad.
		if (Tips.Holds()) { Parts.Pad.Withhold(true); }
	}

	void FClassicChapter::Draw(FDisplayList& List, const FClassicWorld* Area)
	{
		Beside = GaugesBeside(List.Screen.Shown, Parts.HudArea);
		Tips.Draw(List);
		if (Worlds) { Worlds->Draw(List); }
		if (Texts) { Texts->Draw(List); }
		if (Area != nullptr && IsDark()) { DrawClassicDark(List, *Area); }
		if (Who == nullptr || Area == nullptr) { return; }
		// The shop's windows wait on their own drawing, whatever else is shown.
		if (Dealt && Counter) { Counter->Draw(List, *Dealt, *Area, *Who); }
		if (Cookery && Seen) { Seen->Draw(List, *Cookery, Parts.Game.Flags); }
		DrawLessons(List);
		if (!bShowsWindows) { return; }
		if (IsHere()) { InPlay->Draw(List, *Area, *Who); }
		if (!Zone) { return; }
		if (Signs && !Parts.Held.IsHeldBack(ClassicHeld::Doors)) { Signs->Draw(List, *Area, IsWon() || bHome || bOpen); }
		if (!bHome && (Zone->Now().Flags & ZoneStageFlags::NoMap) == 0 && !Parts.Held.IsHeldBack(ClassicHeld::ZoneMap)) { Map->Draw(List); }
	}

	void FClassicChapter::Harmed(const FClassicCharacter& Of, int32 Amount)
	{
		if (&Of == Who && Battle) { Battle->Wounded(Amount); }
		if (IsHere()) { InPlay->Harmed(Of, Amount, &Of == Who); }
	}

	void FClassicChapter::Mended(const FClassicCharacter& Of, int32 Amount)
	{
		if (IsHere()) { InPlay->Mended(Of, Amount, &Of == Who); }
	}

	void FClassicChapter::Ailed(const FClassicCharacter& Of, EClassicAilment Which, int32 Now, int32 Before)
	{
		const std::size_t Number = static_cast<std::size_t>(Which);
		if (!IsHere() || (Now == 0 && (Of.IsDead() || bHome))) { return; }
		InPlay->Ailed(Of, Which, Now);
		if (&Of != Who) { return; }
		if (Now == 0) { Said(SaysWell[Number]); }
		if (Now == 0 || Before != 0) { return; }
		// The first time of each it is explained, and only said from then on.
		const FClassicTips::ETip Tip = FClassicTips::Of(Which);
		if (Tips.WasTold(Tip)) { Said(SaysAils[Number]); }
		else { Tips.Ask(Tip); }
	}

	void FClassicChapter::Resisted(const FClassicCharacter& Of, EClassicAilment Which)
	{
		if (IsHere()) { InPlay->Resisted(Of, Which); }
	}

	void FClassicChapter::Grew(const FClassicPlayer& Her, bool bOfLife)
	{
		Parts.Trophies.Grow(PlaysWhom(), static_cast<uint8>(Her.Character()), Her.LifeLevel(), Her.StrengthLevel());
		if (IsHere()) { InPlay->Grew(Her, bOfLife ? Her.LifeLevel() : Her.StrengthLevel(), bOfLife); }
	}

	void FClassicChapter::Met(const FClassicCharacter&)
	{
		if (!IsHere()) { return; }
		InPlay->Met();
		Parts.Trophies.Strike(InPlay->Row().Count());
	}

	void FClassicChapter::WasStruck()
	{
		if (IsHere()) { InPlay->WasStruck(); }
	}

	void FClassicChapter::HeartBeats()
	{
		if (Parts.Game.Flags.Word(ClassicWord::Vibration) != 0) { Parts.Heart.Begin(); }
	}

	void FClassicChapter::ShowLifeOf(const FClassicFoe& Boss, std::optional<std::size_t> Place)
	{
		if (InPlay != nullptr) { InPlay->ShowLifeOf(Boss, Place); }
	}

	void FClassicChapter::ShakeView() { Camera->Jolt(); }
	void FClassicChapter::ShakeView(const FCameraShakeWave& Wave) { Camera->ShakeToo(Wave); }
	void FClassicChapter::SteadyView() { Camera->Steady(); }
	void FClassicChapter::TrembleView(int32 Steps) { Camera->Tremble(Steps); }
	void FClassicChapter::LookTo(const FClassicLook& Look) { Camera->LookTo(Look); }
	void FClassicChapter::HoldViewsHeight() { Camera->HoldHeight(); }
	void FClassicChapter::LetViewBack() { Camera->ComeBack(); }
	void FClassicChapter::LookAside(const std::array<float, 2>& At, float Share) { Camera->LookAside(At, Share); }
	bool FClassicChapter::LooksBack() { return Camera->LooksBack(); }
	void FClassicChapter::Said(int32 Message) { Parts.Windows.Tell(Message); }

	void FClassicChapter::Read(uint16 Item)
	{
		FClassicFlags& Flags = Parts.Game.Flags;
		if (Item == ClassicItem::Map)
		{
			if (!IsLate()) { Flags.SetBit(MapOf(Book, Flags.Word(ClassicWord::FirstChapter + Book)), true); }
			Tips.Ask(FClassicTips::ETip::HasMap);
			return;
		}
		Flags.SetBit(FClassicTexts::BitOf(Item), true);
		Parts.Trophies.FindText();
		OpenText(Item);
	}

	bool FClassicChapter::KnowsMap() const
	{
		const FClassicFlags& Flags = Parts.Game.Flags;
		const int32 Chapter = IsLate() ? 0 : Flags.Word(ClassicWord::FirstChapter + Book);
		return Chapter != 0 && Flags.Bit(MapOf(Book, Chapter));
	}
	void FClassicChapter::ClockBack()
	{
		if (Battle) { Battle->ClockBack(); }
		Camera->SetQuakeClock(0);
	}

	int32 FClassicChapter::Chain() const { return InPlay != nullptr ? InPlay->Row().Count() : 0; }
}
