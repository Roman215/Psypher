#include "Games/RefinedStageScene.h"

#include "Reading.h"

#include "Games/RefinedSceneResource.h"
#include "Presentation/StageCameraViews.h"

#include <algorithm>
#include <array>

namespace Psypher
{
	namespace
	{
		/** The kind of a round whose boss the story has come to. */
		constexpr uint32 BossHere = static_cast<uint32>(EAreaStands::Story);
		/** The rounds' areas of the world, and the place each has in a character's story (0 none). */
		constexpr std::size_t Characters = 5, Areas = 8;
		constexpr std::array<std::string_view, Areas> AreaNames{"Valentine", "Elrit", "Winterhorn", "Nebulapolis", "Volkenon",
			"Ringford", "Endelphia", "Titania"};
		constexpr std::array<std::string_view, Characters> StoryFolders{"GWE", "COR", "MER", "OSW", "VEL"};
		constexpr int32 StoryPlaces[Characters][Areas]{{1, 2, 3, 4, 5, 6, 7, 0}, {5, 3, 4, 2, 6, 0, 1, 7}, {7, 1, 3, 0, 6, 2, 5, 4},
			{2, 3, 5, 1, 7, 0, 4, 6}, {3, 5, 4, 7, 0, 2, 1, 6}};
	}

	namespace
	{
		/** One that loops, or whose battle is a round's boss's. */
		bool IsBattleground(const FMapStageFields& Map)
		{
			constexpr int32 BossBattle = 2;
			return Map.LoopStage || Map.StageBattle == BossBattle;
		}
	}

	std::string RoundFile(int32 Character, int32 Number)
	{
		if (Character == PlayerCharacter::Alice)
		{
			return "Round/Alice.orb";
		}
		if (Number == FRoundMemory::Town)
		{
			return "Round/PookaTown.orb";
		}
		if (Number == Lesson::Round)
		{
			return "Round/Tutorial.orb";
		}
		if (Number == FStory::Rift)
		{
			return "Round/BossRush.orb";
		}
		if (Number == FStory::LastBattles)
		{
			return "Round/Ragnarok.orb";
		}
		const std::size_t Story = static_cast<std::size_t>(Character), Area = static_cast<std::size_t>(Number) - 1;
		if (Characters <= Story || Areas <= Area || StoryPlaces[Story][Area] == 0)
		{
			return {};
		}
		return "Round/" + std::string(StoryFolders[Story]) + "/" + std::to_string(StoryPlaces[Story][Area]) + "_"
			+ std::string(AreaNames[Area]) + ".orb";
	}

	int32 StageFileNumber(std::string_view StagePath)
	{
		std::string_view Name = StagePath.substr(StagePath.find_last_of('/') + 1);
		if (const std::size_t At = Name.find("Area"); At != std::string_view::npos)
		{
			Name.remove_prefix(At + 4);
		}
		int32 Number = 0;
		for (const char Digit : Name)
		{
			if (Digit < '0' || Digit > '9')
			{
				break;
			}
			Number = Number * 10 + (Digit - '0');
		}
		return Number;
	}

	TResult<FStory> FRefinedStageScene::ReadStory(const FGameFiles& Files, EPlatform Platform, const FStageRound& Round)
	{
		auto Info = Files.Read("Other/RoundInfoList.ril");
		if (!Info) { return Info.Error(); }
		auto Rounds = ReadRoundInfo(*Info, Platform);
		if (!Rounds) { return Rounds.Error(); }
		return FStory(Round.Character, static_cast<int32>(Round.Entry), std::move(*Rounds));
	}

	TResult<std::unique_ptr<FRefinedStageScene>> FRefinedStageScene::LoadRound(const FGameFiles& Files, EPlatform Platform,
		std::string_view Path, const FStageRound& InRound, FStory InStory,
		const std::function<std::optional<std::size_t>(const FRoundStages&)>& Pick)
	{
		std::unique_ptr<FRefinedStageScene> Scene(new FRefinedStageScene());
		Scene->Round = InRound;
		Scene->Story = std::move(InStory);
		if (auto Failed = Scene->ReadRound(Files, Platform, Path)) { return *Failed; }
		const std::optional<std::size_t> Stage = Pick(*Scene->RoundStages);
		if (!Stage)
		{
			return MakeError(std::string(Path) + " has no such map stage");
		}
		if (auto Failed = Scene->BindMapStage(Files, Platform, *Stage)) { return *Failed; }
		return Scene;
	}

	TResult<std::unique_ptr<FRefinedStageScene>> FRefinedStageScene::LoadMapStage(const FGameFiles& Files,
		EPlatform Platform, std::string_view InRoundPath, std::string_view MapLabel, const FStageRound& InRound)
	{
		auto Story = ReadStory(Files, Platform, InRound);
		if (!Story) { return Story.Error(); }
		return LoadRound(Files, Platform, InRoundPath, InRound, std::move(*Story), [MapLabel](const FRoundStages& Stages)
		{
			return MapLabel.empty() ? Stages.Beginning() : Stages.StageOf(MapLabel);
		});
	}

	TResult<std::unique_ptr<FRefinedStageScene>> FRefinedStageScene::LoadBook(const FGameFiles& Files, EPlatform Platform,
		const FStageRound& InRound, const FInventoryProgress* Save)
	{
		auto Story = ReadStory(Files, Platform, InRound);
		if (!Story) { return Story.Error(); }
		FStageRound Round = InRound;
		if (Story->Chapter() == 0)
		{
			const int32 First = Lesson::OfBook(Round.Character);
			if (0 <= First && (Save == nullptr || !Save->TutorialsDone.test(static_cast<std::size_t>(First))))
			{
				Round.Number = Lesson::Round;
				auto Scene = LoadRound(Files, Platform, RoundFile(Round.Character, Round.Number), Round, std::move(*Story),
					[First](const FRoundStages& Stages) { return Stages.StageOf(Lesson::StageOf(First)); });
				if (Scene)
				{
					(*Scene)->Visit = FLessonVisit{First};
				}
				return Scene;
			}
			Story->Run(Story->WonEvent());
		}
		Round.Number = Story->StoryArea();
		return LoadRound(Files, Platform, RoundFile(Round.Character, Round.Number), Round, std::move(*Story),
			[](const FRoundStages& Stages) { return Stages.Home() ? Stages.Home() : Stages.Beginning(); });
	}

	std::optional<FError> FRefinedStageScene::ReadRound(const FGameFiles& Files, EPlatform Platform, std::string_view Path)
	{
		const FReading Reading(Sound ? WhileReading : std::function<void(bool)>());
		auto Bytes = Files.Read(Path);
		if (!Bytes) { return Bytes.Error(); }
		auto Read = ReadItemTree(*Bytes, Platform);
		if (!Read) { return MakeError(std::string(Path) + ": " + Read.Error().Message); }
		// The map drawn is the round's that was.
		if (StageObjects)
		{
			StageObjects->SetRoundMap(nullptr);
		}
		RoundRewards.clear();
		RoundStages.reset();
		RoundTree = std::make_unique<FItemTree>(std::move(*Read));
		RoundPath = Path;
		const FItem* Item = FRoundStages::Find(RoundTree->Root);
		if (Item == nullptr)
		{
			return MakeError(std::string(Path) + " has no map stages");
		}
		RoundStages = std::make_unique<FRoundStages>(*Item);
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::BindMapStage(const FGameFiles& Files, EPlatform Platform, std::size_t Stage)
	{
		const FRoundStages::FStage& Entry = RoundStages->Stages()[Stage];
		StageIndex = Stage;
		Map = Entry.Fields;
		const FMapStageResources Resources = MapStageResources(*RoundTree, *Map);
		if (auto Failed = BindStage(Files, Platform, Resources.Stage, 0xffff)) { return Failed; }
		Portals.clear();
		for (std::size_t Door = Entry.FirstDoor; Door < Entry.EndDoor; ++Door)
		{
			Portals.push_back(*RoundStages->Doors()[Door].Fields);
		}
		ArrangementTree.reset();
		Growth.clear();
		if (!Resources.EnemyArrangement.empty())
		{
			auto Bytes = Files.Read(Resources.EnemyArrangement);
			if (!Bytes) { return Bytes.Error(); }
			auto Arrangement = ReadItemTree(*Bytes, Platform);
			if (!Arrangement)
			{
				return MakeError(std::string(Resources.EnemyArrangement) + ": " + Arrangement.Error().Message);
			}
			ArrangementTree = std::make_unique<FItemTree>(std::move(*Arrangement));
		}
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::ReadLevel()
	{
		if (Round.Number == Lesson::Round || Round.Character == PlayerCharacter::Alice)
		{
			// The lessons' round and the attic have no records of their own: their level is the first, their drops the least.
			Level = {};
			Level.First = 1;
			NextBoss = FStory::NoArea;
			return std::nullopt;
		}
		const FRoundInfoEntry* Entry = Story.Round(Round.Number);
		if (Entry == nullptr)
		{
			return MakeError("No entry at chapter " + std::to_string(Story.Chapter()) + " for round " + std::to_string(Round.Number));
		}
		Level = *Entry;
		NextBoss = Story.StoryArea();
		return std::nullopt;
	}

	void FRefinedStageScene::EnterMusic()
	{
		FStageMusic* Music = Sound ? Sound->Music() : nullptr;
		if (Music == nullptr || Map == nullptr)
		{
			return;
		}
		const FRoundStages::FStage& Stage = RoundStages->Stages()[StageIndex];
		FStageMusicPlace Place;
		Place.Round = Round.Number;
		Place.Stage = static_cast<int32>(StageIndex);
		Place.Character = Round.Character;
		Place.Chapter = Story.Chapter();
		Place.StageType = Map->StageType;
		Place.StageBattle = Map->StageBattle;
		Place.bJoinsHome = Stage.bJoinsHome;
		Place.bBattleground = IsBattleground(*Map);
		Place.bWon = Round.bFlag1 || RoundMemory.HasWon(Stage.Battle);
		Place.bLastBattle = Story.Chapter() == FStory::LastChapter && Level.Kind == BossHere;
		Place.bRightOrder = Game != nullptr && Game->LastBattles.InRightOrder();
		const std::string StageFile(MapStageResources(*RoundTree, *Map).Stage);
		Place.StageNumber = StageFileNumber(StageFile);
		// Its arrangement has yet to come in: no battle is on.
		Music->Enter(StageFile, Place, {});
	}

	std::optional<FError> FRefinedStageScene::PrepareMapStage(const FGameFiles& Files, EPlatform Platform)
	{
		if (Map == nullptr || Exits != nullptr)
		{
			return std::nullopt;
		}
		if (auto Failed = ReadLevel()) { return Failed; }
		if (StageObjects->Settings().bSecondGame)
		{
			// How much stronger the foes of a story played again are.
			constexpr std::size_t SecondGameLevels = 0x1A0B;
			Level.First = static_cast<uint16>(Level.First + StageObjects->Objects().Parameters().Int(SecondGameLevels));
		}
		if (RoundRewards.empty())
		{
			if (auto Failed = PrepareRound(Files, Platform)) { return Failed; }
		}
		Map = &RoundRewards[StageIndex].Map;
		constexpr uint16 HighestTier = 7;
		const FRoundStages::FStage& Stage = RoundStages->Stages()[StageIndex];
		FCombatSettings& Settings = StageObjects->Settings();
		Settings.StageLevel = Story.Chapter();
		Settings.RoundLevel = Level.First;
		Settings.DropTier = std::min(Level.Second, HighestTier);
		Settings.Round = Round.Number;
		Settings.StageMode = LateBook.value_or(Round.Character);
		Settings.StageNumber = StageNumber;
		Settings.StageBattle = Stage.Battle;
		Story.ComeToPlace(Round.Number, StageNumber);
		Settings.Difficulty = Round.Difficulty;
		// The round's flags: the first on a map stage that loops or is a battle's, the second where its battle is won.
		Settings.bRoundFlag0 = IsBattleground(*Map);
		Settings.bRoundFlag1 = Round.bFlag1 || RoundMemory.HasWon(Stage.Battle);
		// A dark map stage keeps a light task, which lights a body that lights itself.
		Settings.bDarkStage = Map->DarkStage;
		Settings.bDustless = Map->SmokeOff;
		Settings.BossRound = NextBoss;
		Settings.bStoryBossHere = Level.Kind == BossHere;
		// Another's book opens only once Gwendolyn's has been read through.
		constexpr int32 Gwendolyn = 0;
		Settings.GwendolynChapter = Round.Character == Gwendolyn ? Story.Reached() : FStory::LastChapter;

		// The round's keys are its own.
		Settings.RoundKeys = {};
		for (const FItem& Item : RoundTree->Root.Children)
		{
			if (const auto* Fields = std::get_if<FRoundFields>(&Item.Fields))
			{
				Settings.RoundKeys = Fields->AiTargets;
			}
		}

		// What grows on it by itself: nothing on a shooting stage, nor on one joined to the round's home.
		if (Map->StageType != MapStageType::Shooting && !Stage.bJoinsHome)
		{
			auto Mandragoras = Files.Read("Other/Mandra.mgt");
			if (!Mandragoras) { return Mandragoras.Error(); }
			auto Draws = ReadMandraTable(*Mandragoras);
			if (!Draws) { return Draws.Error(); }
			Growth = std::move(*Draws);
		}

		FRefinedObjects& Objects = StageObjects->Objects();
		Fixtures->RoundProgress = &RoundMemory.Progress;
		Objects.Fixtures = Fixtures.get();
		Exits = std::make_unique<FStageExits>(*RoundStages, StageIndex, RoundMemory, *Layers, Round.Character, Round.Number);
		Exits->bRoundFlag1 = Objects.Settings.bRoundFlag1;
		Objects.Exits = Exits.get();
		StageObjects->EnterMapStage(StageIndex);
		Radar.bJammed = Map->StageType == MapStageType::Shooting || Map->DarkStage;
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::PrepareRound(const FGameFiles& Files, EPlatform Platform)
	{
		auto Bytes = Files.Read("Other/ExchangeItem.bin");
		if (!Bytes) { return Bytes.Error(); }
		const auto Exchange = ReadExchangeTable(*Bytes, Platform);
		if (!Exchange) { return Exchange.Error(); }
		Bytes = Files.Read("Other/ScoreParam.bin");
		if (!Bytes) { return Bytes.Error(); }
		auto Table = ReadScoreTable(*Bytes, Platform);
		if (!Table) { return Table.Error(); }
		Scores = std::move(*Table);
		const FCombatSettings& Settings = StageObjects->Settings();
		const FRefinedParameters& Parameters = StageObjects->Objects().Parameters();
		const FRefinedPlayer* Player = StageObjects->Player();
		const FMapTreasureRules Rules{*Exchange, Parameters, Settings.SecondGameItems,
			Player != nullptr ? &Player->Progress.Acquired : nullptr,
			Story.Chapter(), Round.Number, -1, Settings.bSecondGame};
		RoundMemory.ForgetBossGrades(Round.Character, Round.Number, *RoundStages);
		auto Rewards = PrepareRoundRewardMaps(*RoundTree, Round.Character, RoundMemory.Grades, Rules, Random);
		if (!Rewards) { return Rewards.Error(); }
		RoundRewards = std::move(*Rewards);

		const FItem& Item = *FRoundStages::Find(RoundTree->Root);
		auto Art = Presentation::FRoundMapArtwork::Load(Files);
		if (!Art) { return Art.Error(); }
		const auto Path = Presentation::FRoundMapArtwork::PicturePath(std::get<FRoundFields>(Item.Fields).TexIndex);
		if (!Path) { return Path.Error(); }
		const auto Picture = ScenePictures.Load(Files, *Path, EKept::ForScene);
		if (!Picture) { return Picture.Error(); }
		StageObjects->SetRoundMap(std::make_unique<Presentation::FRoundMapSource>(std::move(*Art), *Picture, Item, RoundRewards,
			RoundMemory, Round.Character, Round.Number));
		return std::nullopt;
	}
}
