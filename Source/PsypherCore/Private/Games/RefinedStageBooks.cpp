#include "Games/RefinedStageScene.h"

#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Interface/Lessons.h"
#include "Simulation/Objects/Attic.h"

namespace Psypher
{
	namespace
	{
		/** How long the screen takes to come out of the dark once a card before a stage has gone. */
		constexpr int32 LightensIn = 60;
	}

	std::optional<FError> FRefinedStageScene::ChangeCharacter(const FGameFiles& Files, EPlatform Platform, int32 Character,
		const FPlayerRecord& Had)
	{
		// Her stage's objects and the interface over them are hers: all made anew, of what stays loaded.
		Exits.reset();
		Passing.reset();
		Away = EAway::No;
		StageObjects.reset();
		Round.Character = Character;
		if (auto Failed = PrepareObjects(Files, Platform)) { return Failed; }
		// A notice stands over the change.
		if (Notices.Told()) { Notices.MakeAnew(*Trophies, StageObjects->Artwork()); }
		FCombatSettings& Settings = StageObjects->Settings();
		Settings.bSecondGame = Game != nullptr && Game->bTough();
		if (Settings.bSecondGame)
		{
			const auto Bytes = Files.Read("Other/SecondGameItem.bin");
			if (!Bytes) { return Bytes.Error(); }
			auto Items = ReadSecondGameItems(*Bytes, Platform);
			if (!Items) { return Items.Error(); }
			SecondGameItems = std::move(*Items);
			Settings.SecondGameItems = SecondGameItems;
		}
		// In her usual form, until the stage she comes to has her in another.
		if (auto Failed = MakePlayer(Files, Character, 0.0f, 0.0f, 1.0f, &Had.Progress)) { return Failed; }
		return PrepareSkills(Files, Platform, Character);
	}

	std::optional<FError> FRefinedStageScene::OpenBook(const FGameFiles& Files, EPlatform Platform, int32 Book)
	{
		if (AtticBooks::Stories <= Book)
		{
			return OpenLateBook(Files, Platform, Book, Attic != nullptr ? Attic->Ending : 0);
		}
		LateBook.reset();
		if (Game->LastBattles.HasSent(Book))
		{
			// The last battles begin anew once one who has fought there is elsewhere.
			Game->LastBattles.Empty();
		}
		const FGameSave::FBook& Kept = Game->Books[static_cast<std::size_t>(Book)];
		const bool bUnderWay = Kept.bPlayed && (Kept.Story.Played != 0 || Kept.Story.Act != FStory::EAct::Begun);
		if (StageObjects)
		{
			LeaveStage();
		}
		LeaveAttic();
		const FPlayerRecord Had = Game->PlayerOf(Book);
		Round.Difficulty = Game->Difficulty;
		if (auto Failed = ChangeCharacter(Files, Platform, Book, Had)) { return Failed; }
		auto Rounds = ReadStory(Files, Platform, Round);
		if (!Rounds) { return Rounds.Error(); }
		Story = std::move(*Rounds);
		Story.Resume(Kept.Story);
		constexpr std::size_t ToldWhole = GameFlag::FirstPart + static_cast<std::size_t>(AtticBooks::LastBattles);
		Story.OpenRift(Game->Flags.test(ToldWhole));
		StageObjects->Settings().StageLevel = Story.Chapter();
		std::bitset<61>& Eaten = StageObjects->Objects().Trophies.EatenByOthers;
		for (std::size_t Other = 0; Other < Game->Books.size(); ++Other)
		{
			const auto& Dishes = Game->Books[Other].Player.Progress.DishesEaten;
			for (std::size_t Dish = 0; Dish < Dishes.size() && Other != static_cast<std::size_t>(Book); ++Dish)
			{
				Eaten.set(Dish, Eaten.test(Dish) || Dishes[Dish] != 0);
			}
		}
		RoundMemory = Game->MemoryOf(Book);
		Visit.reset();
		Entered.reset();
		if (!bUnderWay)
		{
			StageObjects->Player()->ItemBoxes = Had.ItemBoxes;
			return BeginBook(Files, Platform);
		}

		StageObjects->Player()->TakeBack(Had, false);
		BeTakenBack();
		if (!Kept.Place)
		{
			return GoToRound(Files, Platform, Story.StoryArea(), EBeginning::Home);
		}
		Round.Number = Kept.Place->Round;
		Round.bFlag1 = false;
		if (auto Failed = ReadRound(Files, Platform, RoundFile(Book, Round.Number))) { return Failed; }
		if (RoundStages->Stages().size() <= Kept.Place->Stage || RoundStages->Stages()[Kept.Place->Stage].Fields == nullptr)
		{
			return MakeError("The saved game's stage is none of " + RoundPath);
		}
		FGoing Going;
		Going.Stage = Kept.Place->Stage;
		Going.bNewRound = Going.bGivenBack = true;
		if (Kept.Story.Act != FStory::EAct::Begun)
		{
			Going.At = FGoing::FAt{Kept.Place->Position, Kept.Place->Facing};
		}
		return ComeTo(Files, Platform, Going);
	}

	std::optional<FError> FRefinedStageScene::BeginBook(const FGameFiles& Files, EPlatform Platform)
	{
		return ShowPlate(Files, Platform, Round.Character, [this](const FGameFiles& In, EPlatform On)
		{
			constexpr int32 BookBegins = 0;
			return PlayEvent(In, On, BookBegins, [this](const FGameFiles& Then, EPlatform There)
			{
				// A second game teaches nothing.
				return StageObjects->Settings().bSecondGame ? GoOnFromBooksLesson(Then, There) : BeginBooksLesson(Then, There);
			});
		});
	}

	std::optional<FError> FRefinedStageScene::ShowPlate(const FGameFiles& Files, EPlatform Platform, int32 Book, FThen Then)
	{
		const std::size_t Plate = GameFlag::PlateShown + static_cast<std::size_t>(Book);
		if (RoundMemory.Progress.PrefixFlags.test(Plate))
		{
			return Then(Files, Platform);
		}
		RoundMemory.Progress.PrefixFlags.set(Plate);
		ScenePictures.LeaveStage();
		Animations.LeaveStage();
		const auto Sprites = Animations.Load(Files, "GUI/REHD_Installation.mbs");
		if (!Sprites) { return Sprites.Error(); }
		const auto Picture = ScenePictures.Load(Files, "GUI/HD_Installation.ftx");
		if (!Picture) { return Picture.Error(); }
		if (FStageMusic* Music = Sound ? Sound->Music() : nullptr)
		{
			Music->OpenBook();
		}
		Passing = std::make_unique<Presentation::FPassingPicture>(Presentation::FSpriteSheet{*Sprites, *Picture, Heard()}, Book);
		AfterPassing = std::move(Then);
		Away = EAway::Plate;
		++EntryCount;
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::GoOnFromPlate(const FGameFiles& Files, EPlatform Platform)
	{
		if (!Passing->IsOver() && !StageObjects->Heard().Pressed(ELogicalInput::MenuEquip))
		{
			return std::nullopt;
		}
		Passing.reset();
		Away = EAway::No;
		return std::exchange(AfterPassing, nullptr)(Files, Platform);
	}

	std::optional<FError> FRefinedStageScene::BeginBooksLesson(const FGameFiles& Files, EPlatform Platform)
	{
		const int32 First = Lesson::OfBook(Round.Character);
		Visit = FLessonVisit{First};
		Round.Number = Lesson::Round;
		Round.bFlag1 = false;
		if (auto Failed = ReadRound(Files, Platform, RoundFile(Round.Character, Round.Number))) { return Failed; }
		FGoing Going;
		Going.Stage = RoundStages->StageOf(Lesson::StageOf(First));
		Going.bNewRound = Going.bLessonKept = Going.bCard = true;
		return ComeTo(Files, Platform, Going);
	}

	std::optional<FError> FRefinedStageScene::GoOnFromBooksLesson(const FGameFiles& Files, EPlatform Platform)
	{
		// A game's first book asks how hard it is to be.
		return Game && Round.Character == PlayerCharacter::Gwendolyn ? AskDifficulty(Files) : BeginFirstChapter(Files, Platform);
	}

	std::optional<FError> FRefinedStageScene::BeginFirstChapter(const FGameFiles& Files, EPlatform Platform)
	{
		return PlayEvent(Files, Platform, Story.WonEvent(), [this](const FGameFiles& In, EPlatform On)
		{
			TurnChapter();
			return OfferToSave(In, On, [this](const FGameFiles& Then, EPlatform There)
			{
				return GoToRound(Then, There, Story.StoryArea(), EBeginning::Home);
			});
		});
	}

	std::optional<FError> FRefinedStageScene::AskDifficulty(const FGameFiles& Files)
	{
		ScenePictures.LeaveStage();
		Animations.LeaveStage();
		const auto Sprites = Animations.Load(Files, "GUI/REHD_Mode_Select.mbs");
		if (!Sprites) { return Sprites.Error(); }
		const auto Picture = ScenePictures.Load(Files, "GUI/HD_Mode_Select.ftx");
		if (!Picture) { return Picture.Error(); }
		const bool bCleared = Game->bCleared() || (Saves != nullptr && Saves->HasCleared());
		StageObjects->AskDifficulty(bCleared, {*Sprites, *Picture, Heard()});
		Away = EAway::Difficulty;
		++EntryCount;
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::GoOnFromDifficulty(const FGameFiles& Files, EPlatform Platform)
	{
		const std::optional<EDifficulty> Answer = StageObjects->Objects().Screens.Difficulty->Answered();
		if (!Answer)
		{
			return std::nullopt;
		}
		Round.Difficulty = Game->Difficulty = StageObjects->Settings().Difficulty = *Answer;
		StageObjects->CloseDifficulty();
		Away = EAway::No;
		return BeginFirstChapter(Files, Platform);
	}

	bool FRefinedStageScene::ComesToCafe()
	{
		const int32 Type = Map->StageType;
		if (Type < MapStageType::FirstCafe || MapStageType::LastCafe < Type)
		{
			return false;
		}
		return !std::exchange(CafesShown[static_cast<std::size_t>(Type - MapStageType::FirstCafe)], true);
	}

	std::optional<FError> FRefinedStageScene::ShowCard(const FGameFiles& Files, const FGoing& Going)
	{
		const FStageEncounter* Arranged = StageObjects->Arrangement();
		Presentation::FCardStage Stage;
		Stage.Book = LateBook.value_or(Round.Character);
		Stage.Chapter = Story.Chapter();
		Stage.bHome = RoundStages->Stages()[StageIndex].bJoinsHome;
		Stage.StageType = Map->StageType;
		Stage.Boss = Arranged != nullptr ? Arranged->State().BossType : -1;
		Stage.bLesson = Visit.has_value();
		const std::optional<Presentation::FSceneCard> Card = Presentation::StageCard(Stage);
		if (!Card)
		{
			return std::nullopt;
		}
		Story.ShowAct(Card->Figure);
		if (LateBook)
		{
			Game->LastBattles.ActShown = Card->Figure;
		}
		const auto Art = Animations.Load(Files, Presentation::FSceneCardView::AnimationFile);
		if (!Art) { return Art.Error(); }
		const auto Picture = ScenePictures.Load(Files, Presentation::SceneCardPicture(*Card));
		if (!Picture) { return Picture.Error(); }
		const auto Interface = Animations.Load(Files, "GUI/REHD_Interface.mbs", EKept::ForScene);
		if (!Interface) { return Interface.Error(); }
		const auto InterfacePicture = ScenePictures.Load(Files, "GUI/HD_Interface.ftx", EKept::ForScene);
		if (!InterfacePicture) { return InterfacePicture.Error(); }
		Presentation::FSceneCardView::SetUpView(List);
		PlaceCard = std::make_unique<Presentation::FSceneCardView>(*Card, Presentation::FSpriteSheet{*Art, *Picture},
			Presentation::FSpriteSheet{*Interface, *InterfacePicture}, StageObjects->Objects().Parameters(), Files.Language(),
			CaptionOf(Files, *Card, StageObjects->Artwork().Font(EGameFont::A).Picture.value_or(0)));
		Arriving = Going;
		Away = EAway::Card;
		++EntryCount;
		return std::nullopt;
	}

	void FRefinedStageScene::GoOnFromCard()
	{
		if (!PlaceCard->LetsBegin())
		{
			return;
		}
		Away = EAway::No;
		Arrive(Arriving);
		// A home stage is seen behind the card as that fades; any other comes out of the dark.
		FScreenFade& Fade = StageObjects->Objects().Screens.Fade;
		Fade = {};
		if (PlaceCard->IsOver())
		{
			Fade.Begin(FScreenFade::EWay::In, LightensIn);
			PlaceCard.reset();
		}
	}

	void FRefinedStageScene::DrawCard()
	{
		PlaceCard->Step();
		PlaceCard->Draw(List);
		if (!IsAway() && PlaceCard->IsOver())
		{
			PlaceCard.reset();
		}
	}

	void FRefinedStageScene::CountTime()
	{
		// Alice has no book of her own, nor before her attic is made; the endings' counts nothing.
		std::optional<int32> Book = LateBook;
		if (!LateBook && Round.Character != PlayerCharacter::Alice)
		{
			Book = Round.Character;
		}
		else if (LateBook == AtticBooks::Endings)
		{
			Book.reset();
		}
		if (Game != nullptr && Away != EAway::Story && Away != EAway::Title)
		{
			Game->CountFrame(Book);
		}
		if (StageObjects == nullptr)
		{
			return;
		}
		const FStory::FStanding Stands = Story.Standing();
		FPlayerPanel& Panel = StageObjects->Objects().Screens.PlayerPanel;
		Panel.BookStands.Played = Stands.Played;
		Panel.BookStands.Furthest = Stands.Furthest;
		Panel.BookStands.Act = Stands.ActShown;
		Panel.BookStands.Place = PlaceLine(Stands.PlaceShown);
		if (Game != nullptr && Book)
		{
			Panel.BookStands.Frames = static_cast<uint32>(Book == AtticBooks::LastBattles ? Game->LastBattles.Frames
				: Game->Books[static_cast<std::size_t>(*Book)].Frames);
			Panel.GameFrames = static_cast<uint32>(Game->Frames);
		}
	}

	void FRefinedStageScene::KeepBook(std::optional<FGameSave::FPlace> Place)
	{
		const FRefinedPlayer& Player = *StageObjects->Player();
		const FStageEncounter* Encounter = Exits != nullptr ? StageObjects->Objects().Encounter : nullptr;
		if (!Place && Encounter != nullptr && Encounter->State().HoldsDoors() && Entered)
		{
			// Nothing of a battle that is not won is kept.
			Game->Keep(Round.Character, Entered->Player, Story, Entered->Memory, Entered->Place);
			return;
		}
		FRoundMemory Memory = RoundMemory;
		if (!Place && Exits != nullptr)
		{
			Memory.Keep(StageObjects->Objects(), StageIndex);
			Place = FGameSave::FPlace{Round.Number, StageIndex, StandsInside ? StandsInside->Place : Player.Body.Motion.Position,
				StandsInside ? StandsInside->Way : Player.Facing()};
		}
		Game->Keep(Round.Character, Player.Record(), Story, Memory, Place);
	}
}
