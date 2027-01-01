#include "Games/RefinedStageScene.h"

#include "Simulation/Objects/Attic.h"

namespace Psypher
{
	namespace
	{
		/** What is told once the game has been played to its end for the first time, and once the last battles were fought in
		 * another order than the prophecy's. */
		constexpr int32 PlayedThrough = 0x91, AnotherOrder = 0xA1;

		/** The flags the Classic game's scripts set for each of the last battles' scenes and of the endings' that is seen. */
		constexpr int32 BattleScenes = 646, BattleScenesCount = 57, EndingScenes = 740;

		/** The events of the last battles' book: what its first tells of, and those before and after a battle (from 1). */
		constexpr int32 BookBegins = 0;
		constexpr int32 Before(int32 Battle) { return 2 * Battle - 1; }
		constexpr int32 After(int32 Battle) { return 2 * Battle; }
		/** The act the book tells once a scene of it is over. */
		constexpr int32 ActAfter = 1;
	}

	std::optional<FError> FRefinedStageScene::OpenLateBook(const FGameFiles& Files, EPlatform Platform, int32 Book, int32 EndingAsked)
	{
		if (StageObjects)
		{
			LeaveStage();
		}
		LeaveAttic();
		if (Book == AtticBooks::Endings)
		{
			Game->LastBattles.Empty();
		}
		Game->LastBook = Book;
		LateBook = Book;
		// The book is Alice's until someone is sent out of it.
		if (auto Failed = BecomeAlice(Files, Platform)) { return Failed; }
		if (Book == AtticBooks::LastBattles && Game->LastBattles.Battle != 0)
		{
			return AskFighter(Files);
		}
		Game->Flags.set(GameFlag::PlateShown + static_cast<std::size_t>(Book));
		return ShowPlate(Files, Platform, Book, [this, Book, EndingAsked](const FGameFiles& In, EPlatform) -> std::optional<FError>
		{
			if (Book == AtticBooks::Endings)
			{
				return PlayEnding(In, EndingAsked, [this](const FGameFiles& Then, EPlatform There) { return EndLateBook(Then, There); });
			}
			return PlayLateEvent(In, Book, BookBegins, [this](const FGameFiles& Then, EPlatform)
			{
				Game->LastBattles.Battle = 1;
				Game->LastBattles.ActShown = ActAfter;
				return AskFighter(Then);
			});
		});
	}

	std::optional<FError> FRefinedStageScene::PlayLateEvent(const FGameFiles& Files, int32 Book, int32 Number, FThen Then)
	{
		FScriptPlay Play;
		Play.Book = Book;
		if (Book == AtticBooks::Endings)
		{
			Play.bWholeRoll = Number == 1;
			Play.bRollSeen = Saves != nullptr && Saves->Record().RollSeen[static_cast<std::size_t>(Number)];
			Play.bMaySkip = Play.bRollSeen;
		}
		else if (Number != BookBegins)
		{
			Play.Sent = Game->LastBattles.Sent[static_cast<std::size_t>((Number - 1) / 2)];
		}
		return PlayScript(Files, StoryScript(Book, Number), Play, std::move(Then));
	}

	void FRefinedStageScene::KeepScenes(const FClassicScenes& Scenes)
	{
		const auto Keep = [this, &Scenes](int32 Scene, std::size_t As)
		{
			if (Scenes.Flag(Scene))
			{
				Game->Flags.set(As);
			}
		};
		for (int32 Scene = 0; Scene < BattleScenesCount; ++Scene)
		{
			Keep(BattleScenes + Scene, GameFlag::LastScenes + static_cast<std::size_t>(Scene));
		}
		for (std::size_t Scene = 0; Scene < GameFlag::EndingScenesCount; ++Scene)
		{
			Keep(EndingScenes + static_cast<int32>(Scene), GameFlag::EndingScenes + Scene);
		}
		// The last part of the story is each ending's own scene.
		if (Game->Flags.test(GameFlag::EndingScenes + 2) && Game->Flags.test(GameFlag::EndingScenes + 3))
		{
			Game->Flags.set(GameFlag::LastPart);
		}
		if (const std::optional<bool> bWhole = Scenes.Rolled())
		{
			if (*bWhole)
			{
				Game->Flags.set(GameFlag::WholeRollSeen);
			}
			if (Saves != nullptr)
			{
				FGamesRecord Record = Saves->Record();
				Record.RollSeen[*bWhole ? 1 : 0] = true;
				// Where it cannot be written it is known until the game is left all the same.
				(void)Saves->KeepRecord(Record);
			}
		}
	}

	std::optional<FError> FRefinedStageScene::AskFighter(const FGameFiles& Files)
	{
		FLastBattles& Battles = Game->LastBattles;
		Battles.Sent[static_cast<std::size_t>(Battles.Battle - 1)] = -1;
		if (FStageMusic* Music = Sound ? Sound->Music() : nullptr)
		{
			Music->Silence();
		}
		ScenePictures.LeaveStage();
		Animations.LeaveStage();
		const auto Sprites = Animations.Load(Files, "character/REHD_Alice.mbs");
		if (!Sprites) { return Sprites.Error(); }
		const auto Picture = ScenePictures.Load(Files, "character/HD_Alice.ftx");
		if (!Picture) { return Picture.Error(); }
		StageObjects->AskFighter(Battles, {*Sprites, *Picture, Heard()});
		Away = EAway::Fighter;
		++EntryCount;
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::GoOnFromFighter(const FGameFiles& Files, EPlatform Platform)
	{
		const std::optional<int32> Answer = StageObjects->Objects().Screens.Fighter->Answered();
		if (!Answer)
		{
			return std::nullopt;
		}
		StageObjects->CloseFighter();
		Away = EAway::No;
		if (*Answer == FFighterScreen::ToAttic)
		{
			// She comes out of the book as it was last saved.
			if (Places)
			{
				Places->PutBack();
			}
			return OpenAttic(Files, Platform, true);
		}
		return Send(Files, *Answer);
	}

	std::optional<FError> FRefinedStageScene::Send(const FGameFiles& Files, int32 Character)
	{
		FLastBattles& Battles = Game->LastBattles;
		const int32 Battle = Battles.Battle;
		Battles.Sent[static_cast<std::size_t>(Battle - 1)] = Character;
		return PlayLateEvent(Files, AtticBooks::LastBattles, Before(Battle), [this, Battle, Character](const FGameFiles& In, EPlatform On)
			-> std::optional<FError>
		{
			Game->LastBattles.ActShown = ActAfter;
			const FPlayerRecord Had = Game->PlayerOf(Character);
			if (auto Failed = ChangeCharacter(In, On, Character, Had)) { return Failed; }
			auto Rounds = ReadStory(In, On, Round);
			if (!Rounds) { return Rounds.Error(); }
			Story = std::move(*Rounds);
			Story.GoToLastBattle(Battle, ActAfter);
			StageObjects->Settings().StageLevel = Story.Chapter();
			RoundMemory = Game->MemoryOf(Character);
			Visit.reset();
			Entered.reset();
			StageObjects->Player()->TakeBack(Had, false);
			BeTakenBack();

			Round.Number = FStory::LastBattles;
			Round.bFlag1 = false;
			if (auto Failed = ReadRound(In, On, RoundFile(Character, Round.Number))) { return Failed; }
			FGoing Going;
			Going.Stage = static_cast<std::size_t>(Battle - 1);
			if (RoundStages->Stages().size() <= *Going.Stage)
			{
				return MakeError(RoundPath + " has no stage for the battle " + std::to_string(Battle));
			}
			Going.bNewRound = Going.bCard = true;
			return ComeTo(In, On, Going);
		});
	}

	std::optional<FError> FRefinedStageScene::WinLastBattle(const FGameFiles& Files)
	{
		Game->KeepFlags(RoundMemory);
		const int32 Fought = Game->LastBattles.Battle;
		return PlayLateEvent(Files, AtticBooks::LastBattles, After(Fought), [this, Fought](const FGameFiles& In, EPlatform On)
			-> std::optional<FError>
		{
			FLastBattles& Battles = Game->LastBattles;
			Battles.ActShown = ActAfter;
			if (Fought < FLastBattles::Count)
			{
				Battles.Battle = Fought + 1;
				return OfferToSave(In, On, [this](const FGameFiles& Then, EPlatform) { return AskFighter(Then); });
			}
			const bool bInRightOrder = Battles.InRightOrder();
			Battles.Empty();
			if (!bInRightOrder)
			{
				StoryAsks.TellLastBattles();
				return Tell(AnotherOrder, [this](const FGameFiles&, EPlatform) -> std::optional<FError>
				{
					// What tells of the right one lies on her shelf.
					constexpr int32 Prophecy = 3;
					StageObjects->Objects().Screens.OpenShelf({.Place = Prophecy, .bToSilence = true});
					AfterTold = [this](const FGameFiles& Then, EPlatform There) { return EndLateBook(Then, There); };
					Away = EAway::Told;
					return std::nullopt;
				});
			}
			Game->Flags.set(GameFlag::BookLies + static_cast<std::size_t>(AtticBooks::Endings));
			return PlayEnding(In, 0, [this](const FGameFiles& Then, EPlatform There) { return EndGame(Then, There); });
		});
	}

	std::optional<FError> FRefinedStageScene::PlayEnding(const FGameFiles& Files, int32 Asked, FThen Then)
	{
		constexpr int32 Second = 2;
		const bool bWhole = Asked == Second || (Asked == 0 && Game->SawLastScenes());
		const int32 Ending = bWhole ? 1 : 0;
		return PlayLateEvent(Files, AtticBooks::Endings, Ending, [this, Ending, Then = std::move(Then)](const FGameFiles& In, EPlatform On)
		{
			StoryAsks.TellEnding(Ending);
			return Then(In, On);
		});
	}

	std::optional<FError> FRefinedStageScene::EndGame(const FGameFiles& Files, EPlatform Platform)
	{
		constexpr std::size_t BattlesPart = GameFlag::FirstPart + static_cast<std::size_t>(AtticBooks::LastBattles);
		if (Game->Flags.test(BattlesPart))
		{
			return EndLateBook(Files, Platform);
		}
		Game->Flags.set(BattlesPart);
		Game->Flags.set(GameFlag::Cleared);
		if (Game->bTough())
		{
			return EndLateBook(Files, Platform);
		}
		Game->Progress.TextFound[FInventoryProgress::Artworks] = 1;
		if (FRefinedPlayer* Sent = StageObjects->Player())
		{
			Sent->Progress.TextFound[FInventoryProgress::Artworks] = 1;
		}
		if (Saves != nullptr)
		{
			FGamesRecord Record = Saves->Record();
			Record.bCleared = true;
			(void)Saves->KeepRecord(Record);
		}
		return Tell(PlayedThrough, [this](const FGameFiles& In, EPlatform On) { return EndLateBook(In, On); });
	}

	std::optional<FError> FRefinedStageScene::EndLateBook(const FGameFiles& Files, EPlatform Platform)
	{
		return OfferToSave(Files, Platform, [this](const FGameFiles& In, EPlatform On) { return OpenAttic(In, On, true); });
	}

	std::optional<FError> FRefinedStageScene::Tell(int32 Message, FThen Then, int32 Item)
	{
		FStageScreens& Screens = StageObjects->Objects().Screens;
		Screens.Fade = {};
		Screens.Message.Show(Message, Item);
		AfterTold = std::move(Then);
		Away = EAway::Told;
		++EntryCount;
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::GoOnFromTold(const FGameFiles& Files, EPlatform Platform)
	{
		const FStageScreens& Screens = StageObjects->Objects().Screens;
		if (!Screens.Message.Gone() || Screens.Shelf != nullptr || Screens.TextPage != nullptr)
		{
			return std::nullopt;
		}
		Away = EAway::No;
		return std::exchange(AfterTold, nullptr)(Files, Platform);
	}
}
