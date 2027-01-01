#include "Games/RefinedStageScene.h"

#include "Reading.h"
#include "Simulation/Items/Restaurant.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The rounds the town is left for again: the story's, and the one after the town. */
		constexpr int32 LastReturned = 10;
		/** The battle of a map stage where a round's boss waits. */
		constexpr int32 StoryBoss = 2;

		/** A way out of a stage is out of its round as well, or into it anew; not where a saved game is taken up instead. */
		bool LeavesRound(FStageLeaving::EWay Way)
		{
			using enum FStageLeaving::EWay;
			switch (Way)
			{
			case Town:
			case Back:
			case World:
			case Again:
			case Base:
			case Lesson:
			case Won:
			case Book:
			case Fighter:
				return true;
			default:
				return false;
			}
		}
	}

	std::array<float, 2> FRefinedStageScene::OnFloor(std::array<float, 2> Place) const
	{
		constexpr float FromAbove = 100.0f;
		const float Floor = CameraLayout.Floors ? CameraLayout.Floors->HeightAt(Place[0], Place[1] - FromAbove) : Place[1];
		return {Place[0], Floor < 100000.0f ? Floor : Place[1]};
	}

	FRefinedStageScene::FComing FRefinedStageScene::ComesOutOf(const FStageExit* Exit) const
	{
		const FStageCameraBounds& Bounds = CameraLayout.Bounds;
		if (Exit == nullptr)
		{
			return {OnFloor({(Bounds.Left + Bounds.Right) * 0.5f, 0.0f})};
		}
		FComing Coming;
		Coming.Place = Exit->Portal->CheckPos;
		const int32 Kind = Exit->Portal->PortalType;
		Coming.bFalls = Kind == PortalKind::Point;
		if (Map->StageType == MapStageType::Shooting)
		{
			Coming.Place[1] = (Bounds.Top + Bounds.Bottom) * 0.5f;
			return Coming;
		}
		const FMapPortalFields* Door = Exits->Door(*Exit);
		if (Kind == PortalKind::LeftEdge || Kind == PortalKind::RightEdge)
		{
			constexpr float In = 50.0f;
			Coming.Way = Kind == PortalKind::LeftEdge ? 1.0f : -1.0f;
			Coming.Place[0] = Coming.Way * In + Coming.Place[0];
		}
		else if (Door != nullptr && Door->AppearLeftDir)
		{
			Coming.Way = -1.0f;
		}
		if (Coming.bFalls)
		{
			return Coming;
		}
		Coming.Place = OnFloor(Coming.Place);
		if (Kind == PortalKind::Pit && Coming.Way > 0.0f && CameraLayout.Floors)
		{
			Coming.Place = CameraLayout.Floors->NearestFloorPlace(Coming.Place[0], Coming.Place[1], Bounds.Bottom);
		}
		return Coming;
	}

	std::optional<FError> FRefinedStageScene::AddPlayerAt(const FGameFiles& Files, EPlatform Platform, int32 Character,
		std::string_view Portal, const FInventoryProgress* Save)
	{
		if (Map == nullptr)
		{
			return MakeError("A stage without a map has no portal to enter by");
		}
		if (auto Failed = PrepareObjects(Files, Platform)) { return Failed; }
		if (auto Failed = PrepareMapStage(Files, Platform)) { return Failed; }
		const std::optional<std::size_t> Door = Portal.empty() ? std::nullopt : RoundStages->DoorOf(StageIndex, Portal);
		if (!Portal.empty() && !Door)
		{
			return MakeError("The map stage has no portal " + std::string(Portal));
		}
		CameBy = Door;
		const FComing Coming = ComesOutOf(Door ? Exits->Of(*Door) : Exits->First());
		if (auto Failed = AddPlayer(Files, Platform, Character, Coming.Place[0], Coming.Place[1], Coming.Way, Save)) { return Failed; }
		// Entered, she falls onto the stage, flies in, or comes in to a town's table.
		FRefinedPlayer& Player = *StageObjects->Player();
		if (Coming.bFalls || Map->StageType == MapStageType::Shooting || Restaurant::TableOf(Map->StageType))
		{
			Player.ComeOut(Coming.Place, Coming.Way, Coming.bFalls);
		}
		else
		{
			Player.EnteredStage();
		}
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::ReadStage(const FGameFiles& Files, EPlatform Platform)
	{
		ScenePictures.LeaveStage();
		Animations.LeaveStage();
		if (auto Failed = BindMapStage(Files, Platform, StageIndex)) { return Failed; }
		if (auto Failed = PrepareMapStage(Files, Platform)) { return Failed; }
		if (auto Failed = PrepareArrangement(Files)) { return Failed; }
		if (auto Failed = PrepareLessonFoes(Files)) { return Failed; }
		ScenePictures.DropUnused();
		Animations.DropUnused([this](const FSpriteAnimationSet& Gone) { StageObjects->ForgetAnimations(Gone); });
		return std::nullopt;
	}

	void FRefinedStageScene::LeaveStage()
	{
		StageObjects->EmptyStage();
		Exits.reset();
		// What is read next sounds nowhere: the scenery left falls silent before.
		if (Fixtures != nullptr)
		{
			Fixtures->Scenery.clear();
		}
	}

	std::optional<FError> FRefinedStageScene::GoToRound(const FGameFiles& Files, EPlatform Platform, int32 Number,
		EBeginning From, bool bCard)
	{
		Round.Number = Number;
		Round.bFlag1 = false;
		if (auto Failed = ReadRound(Files, Platform, RoundFile(Round.Character, Number))) { return Failed; }
		FGoing Going;
		Going.bNewRound = true;
		Going.bCard = bCard || From != EBeginning::Usual;
		if (From == EBeginning::Story)
		{
			// The stage it is usually begun on counts as gone to all the same.
			Going.Stage = RoundStages->FirstBeginning();
			if (Going.Stage)
			{
				RoundMemory.Progress.VisitStage(Round.Character, Number, *RoundStages->Beginning());
			}
		}
		else if (From != EBeginning::Usual)
		{
			Going.Stage = RoundStages->Home();
		}
		if (From == EBeginning::HomeFromWorld && Going.Stage)
		{
			const FRoundStages::FStage& Home = RoundStages->Stages()[*Going.Stage];
			for (std::size_t Way = Home.FirstDoor; !Going.Door && Way < Home.EndDoor; ++Way)
			{
				if (RoundStages->Doors()[Way].Fields->PortalDst == PortalLeads::World)
				{
					Going.Door = Way;
				}
			}
		}
		return ComeTo(Files, Platform, Going);
	}

	void FRefinedStageScene::KeepOptions()
	{
		if (Saves != nullptr && Round.Options != Saves->Options())
		{
			// Where they cannot be written the game goes on by them all the same.
			(void)Saves->KeepOptions(Round.Options);
		}
	}

	std::optional<FError> FRefinedStageScene::GoOn(const FGameFiles& Files, EPlatform Platform)
	{
		if (StageObjects && !StageObjects->Objects().Screens.SetsOptions())
		{
			KeepOptions();
		}
		TellTrophies(Files);
		FollowOutfit(Files);
		if (auto Failed = ReadManual(Files)) { return Failed; }
		if (auto Failed = ReadShelf(Files)) { return Failed; }
		if (auto Failed = ReadArchivesRoll(Files)) { return Failed; }
		if (Away == EAway::World)
		{
			const std::optional<int32> Answer = WorldMap()->Answered();
			return Answer ? GoAsAnswered(Files, Platform, *Answer) : std::nullopt;
		}
		if (Away == EAway::Story)
		{
			return GoOnInStory(Files, Platform);
		}
		if (Away == EAway::Plate)
		{
			return GoOnFromPlate(Files, Platform);
		}
		if (Away == EAway::Difficulty)
		{
			return GoOnFromDifficulty(Files, Platform);
		}
		if (Away == EAway::Saves)
		{
			return GoOnFromSaves(Files, Platform);
		}
		if (Away == EAway::Card)
		{
			GoOnFromCard();
			return std::nullopt;
		}
		if (Away == EAway::Title)
		{
			return GoOnFromTitle(Files, Platform);
		}
		if (Away == EAway::Voices)
		{
			return GoOnFromVoices(Files, Platform);
		}
		if (Away == EAway::Sign)
		{
			GoOnFromSign();
			return std::nullopt;
		}
		if (Away == EAway::Fighter)
		{
			return GoOnFromFighter(Files, Platform);
		}
		if (Away == EAway::Told)
		{
			return GoOnFromTold(Files, Platform);
		}
		if (IsAway())
		{
			return GoOnFromTurn(Files, Platform);
		}
		const std::optional<FStageLeaving> Left = StageObjects ? StageObjects->Objects().Left() : std::nullopt;
		if (!Left)
		{
			return std::nullopt;
		}
		using enum FStageLeaving::EWay;
		FRefinedObjects& Objects = StageObjects->Objects();
		SaveOnLeaving(*Left);
		if (Left->Way == Stage)
		{
			RoundMemory.Keep(Objects, StageIndex);
		}
		const bool bAsideForLesson = Left->Way == Lesson && Visit && Visit->Back;
		if (LeavesRound(Left->Way) && !bAsideForLesson)
		{
			StageObjects->Player()->LeaveRound(Round.Number, RoundStages->Stages()[StageIndex].bJoinsHome);
		}
		LeaveStage();
		if (Left->Way != StageAgain && Left->Way != FStageLeaving::EWay::Archive)
		{
			Round.bFlag1 = false;
		}

		// Where she goes: through the door, to the round's first stage, to the base of the round the story has come to,
		// back to the door she left a round by, or after her death in by the same door again, or out by it; or on to the
		// next chapter's round, or out to the world.
		FGoing Going;
		switch (Left->Way)
		{
		case World:
			return GoToWorld(Files);
		case Won:
			return WinRound(Files, Platform);
		case Book:
			return OpenBook(Files, Platform, *Attic->Opened);
		case Loaded:
			return OpenAttic(Files, Platform, false);
		case ToTitle:
			return OpenTitle(Files, Platform);
		case ToAttic:
			// She comes out of the book as it was last saved.
			if (Places)
			{
				Places->PutBack();
			}
			return OpenAttic(Files, Platform, true);
		case Fighter:
			return AskFighter(Files);
		case FStageLeaving::EWay::Archive:
			return PlayArchived(Files);
		case Base:
			return GoToRound(Files, Platform, Story.StoryArea(), EBeginning::HomeFromWorld);
		case Town:
			if (1 <= Round.Number && Round.Number <= LastReturned)
			{
				RoundMemory.CameFrom = {Round.Number, StageIndex, *Left->Door};
			}
			return GoToRound(Files, Platform, FRoundMemory::Town, EBeginning::Usual);
		case StageAgain:
		case StageBefore:
			RoundMemory = Entered->Memory;
			Going.bRetry = true;
			Going.bFelled = Left->bFelled;
			Going.Door = Left->Way == StageBefore && WentBy ? WentBy : CameBy;
			Going.Stage = Going.Door ? RoundStages->Doors()[*Going.Door].Stage : StageIndex;
			if (Left->Way == StageAgain)
			{
				Going.Before = WentBy;
			}
			break;
		case Stage:
		{
			// Through the door to the one beyond it, or to the check point she travelled to.
			Going.Door = Left->To ? Left->To : RoundStages->Doors()[*Left->Door].Peer;
			Going.Stage = Left->To ? std::optional(RoundStages->Doors()[*Left->To].Stage)
				: RoundStages->StageBehind(*Left->Door);
			const FRoundStages::FDoor& In = RoundStages->Doors()[*Going.Door];
			Going.Before = In.Fields->PortalType == PortalKind::Point ? Left->Door : In.Peer;
			Going.bCard = RoundStages->Stages()[*Going.Stage].Fields->StageBattle == StoryBoss && Round.Number == Story.StoryArea();
			if (Going.bCard && Story.StandsHere() && Story.Act() < FStory::EAct::AtBoss)
			{
				return PlayEvent(Files, Platform, Story.BossEvent(), [this, Going](const FGameFiles& In, EPlatform On)
				{
					return ComeThrough(In, On, Going);
				});
			}
			return ComeThrough(Files, Platform, Going);
		}
		case Back:
		{
			const FRoundLeft From = *RoundMemory.CameFrom;
			RoundMemory.CameFrom.reset();
			Round.Number = From.Round;
			if (auto Failed = ReadRound(Files, Platform, RoundFile(Round.Character, Round.Number))) { return Failed; }
			Going = {From.Stage, From.Door};
			Going.bNewRound = true;
			break;
		}
		case Lesson:
		{
			Objects.Lessons.Stop();
			std::optional<FLessonVisit::FBack> From = Visit ? std::move(Visit->Back) : std::nullopt;
			const bool bBook = Visit && !From;
			Visit.reset();
			if (bBook)
			{
				return GoOnFromBooksLesson(Files, Platform);
			}
			if (!From)
			{
				return GoToWorld(Files);
			}
			// The story's round as it was at the stage the lesson turned her aside from.
			Round.Number = From->Round;
			if (auto Failed = ReadRound(Files, Platform, RoundFile(Round.Character, Round.Number))) { return Failed; }
			RoundMemory.GiveBack(std::move(From->Memory));
			Going = {From->Stage, From->Door, From->Before};
			Going.bNewRound = Going.bGivenBack = Going.bLessonKept = true;
			break;
		}
		case Again:
			Going.bNewRound = true;
			break;
		}
		return ComeTo(Files, Platform, Going);
	}

	std::optional<FError> FRefinedStageScene::GoOnInStory(const FGameFiles& Files, EPlatform Platform)
	{
		if (!StoryPlay->IsOver())
		{
			if (!StoryPlay->IsToRead()) { return StoryPlay->GoOn(Files); }
			const FReading Reading(Sound ? WhileReading : std::function<void(bool)>());
			++EntryCount;
			return StoryPlay->GoOn(Files);
		}
		if (const std::optional<int32> Act = StoryPlay->ActShown())
		{
			Story.ShowAct(*Act);
		}
		if (Archive.bAsked)
		{
			// Nothing of the story follows a scene out of the archive.
			Archive.bToEnd = Archive.bToEnd && !StoryPlay->AllEnded();
		}
		else if (LateBook)
		{
			KeepScenes(*StoryPlay);
		}
		else if (const std::optional<FStoryTold>& Told = StoryPlay->Tells())
		{
			Story.Tell(*Told);
		}
		StoryPlay.reset();
		Away = EAway::No;
		return std::exchange(AfterScenes, nullptr)(Files, Platform);
	}

	std::optional<FError> FRefinedStageScene::ComeThrough(const FGameFiles& Files, EPlatform Platform, FGoing Going)
	{
		if (const std::optional<int32> Aside = LessonBefore(*Going.Stage))
		{
			// A lesson the stage asks for first, on the lessons' round; the story's is put by until it is over.
			Visit = FLessonVisit{*Aside, false, FLessonVisit::FBack{Round.Number, *Going.Stage, Going.Door, Going.Before,
				RoundMemory}};
			Round.Number = Lesson::Round;
			if (auto Failed = ReadRound(Files, Platform, RoundFile(Round.Character, Round.Number))) { return Failed; }
			Going = {RoundStages->StageOf(Lesson::StageOf(*Aside))};
			// Its change leaves the chapter's aim told.
			Going.bNewRound = Going.bLessonKept = true;
		}
		return ComeTo(Files, Platform, Going);
	}

	std::optional<FError> FRefinedStageScene::ComeTo(const FGameFiles& Files, EPlatform Platform, FGoing Going)
	{
		FRefinedObjects& Objects = StageObjects->Objects();
		CameBy = Going.Door;
		WentBy = Going.Before;
		if (Going.bNewRound)
		{
			CafesShown = {};
			if (!Going.bGivenBack)
			{
				RoundMemory.Begin();
			}
		}
		if (!Going.Stage)
		{
			Going.Stage = RoundStages->Beginning();
			if (!Going.Stage)
			{
				return MakeError(RoundPath + " has no stage to begin on");
			}
		}
		// After her death the tip of a knockout is asked, and were it refused, the tip of a stage worth fighting over on one
		// that loops; either waits for play.
		if (Going.bFelled && !Objects.Tips.Ask(Objects, Tip::Knockouts)
			&& RoundStages->Stages()[*Going.Stage].Fields->LoopStage)
		{
			Objects.Tips.Ask(Objects, Tip::StageInformation);
		}

		// Her music gives way to the next stage's as that is read.
		StageIndex = *Going.Stage;
		Map = RoundStages->Stages()[StageIndex].Fields;
		if (auto Failed = ReadLevel()) { return Failed; }
		FStageMusic* Music = Sound ? Sound->Music() : nullptr;
		if (Going.bNewRound && Music != nullptr)
		{
			Music->BeginRound();
		}
		EnterMusic();
		{
			const FReading Reading(Sound ? WhileReading : std::function<void(bool)>());
			if (auto Failed = ReadStage(Files, Platform)) { return Failed; }
			if (auto Failed = TakeForm(Files)) { return Failed; }
		}
		// What the last card stood over is gone.
		PlaceCard.reset();
		if (ComesToCafe() || Going.bCard)
		{
			if (auto Failed = ShowCard(Files, Going)) { return Failed; }
		}
		if (Away != EAway::Card)
		{
			Arrive(Going);
		}
		return Attic != nullptr && !bSignShown ? ShowSign(Files) : std::nullopt;
	}

	void FRefinedStageScene::BeTakenBack()
	{
		if (!StageObjects->Settings().bSecondGame)
		{
			return;
		}
		// The tenth round's treasure may be had again until it has been come across.
		constexpr int32 Treasure = 0x16A;
		FRefinedPlayer& Player = *StageObjects->Player();
		if (!Player.Progress.HasFoundEquipment(Treasure))
		{
			RoundMemory.Progress.Flags.reset(FStageProgress::OwnFlag);
		}
		if (Story.Chapter() == 1 && Story.Act() == FStory::EAct::Begun)
		{
			Player.Restore();
		}
	}

	void FRefinedStageScene::Arrive(const FGoing& Going)
	{
		FRefinedObjects& Objects = StageObjects->Objects();
		const FStageExit* Exit = Going.Door ? Exits->Of(*Going.Door) : Exits->First();
		const FMapPortalFields* MapDoor = Exit != nullptr ? Exits->Door(*Exit) : nullptr;
		Objects.BeginStage(MapDoor != nullptr ? std::optional<int32>(MapDoor->PortalType) : std::nullopt, Going.bNewRound);
		Objects.bStageBefore = WentBy.has_value();
		if (Going.bNewRound)
		{
			Objects.Tips.BeginRound(Objects, !Going.bLessonKept);
		}
		const FComing Coming = Going.At ? FComing{OnFloor(Going.At->Place), Going.At->Way} : ComesOutOf(Exit);
		FRefinedPlayer& Player = *StageObjects->Player();
		if (Going.bRetry)
		{
			Player.TakeBack(Entered->Player, Going.bFelled);
			BeTakenBack();
		}
		Player.ComeOut(Coming.Place, Coming.Way, Coming.bFalls);
		if (Going.bNewRound && !Going.bLessonKept)
		{
			Player.ComeToRound(Round.Number, RoundStages->Stages()[StageIndex].bJoinsHome);
		}
		Player.EnterCamera(Objects.Camera());
		Objects.CameraMoved();
		EnterStage(!Going.bRetry);
		TellLesson();
		++EntryCount;
	}
}
