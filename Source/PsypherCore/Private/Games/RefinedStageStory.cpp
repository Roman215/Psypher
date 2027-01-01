#include "Games/RefinedStageScene.h"

#include <algorithm>
#include <array>
#include <span>
#include <string_view>

namespace Psypher
{
	namespace
	{
		/** The message that all her item boxes may be looked into from now on. */
		constexpr int32 BoxesShared = 0x199;

		/** A key to a door of a round that might be lost: given again as she comes to the stage before that door, unless the
		 * door is open (a flag of the save), and only once she has had it (a battle's grade, or another flag). */
		constexpr int32 DoorKey = 632;
		struct FKeyGiven
		{
			int32 Character, Round;
			std::string_view Stage;
			std::size_t Opened;
			std::string_view Battle;
			std::size_t Had;
		};
		constexpr FKeyGiven KeysGiven[]{{PlayerCharacter::Gwendolyn, 5, "MAPSTAGE39", 0x4F, "MAPSTAGE38", 0},
			{PlayerCharacter::Mercedes, 8, "MAPSTAGE32", 0x77, {}, 0x10A}};

		/** The texts an event of a book leaves her (0: no second). */
		struct FTextsGiven
		{
			int32 Character, Event;
			std::array<int32, 2> Texts;
		};
		constexpr FTextsGiven TextsGiven[]{{PlayerCharacter::Gwendolyn, 1, {740}}, {PlayerCharacter::Cornelius, 7, {742}},
			{PlayerCharacter::Cornelius, 10, {744}}, {PlayerCharacter::Cornelius, 16, {747}}, {PlayerCharacter::Mercedes, 1, {750}},
			{PlayerCharacter::Mercedes, 10, {751}}, {PlayerCharacter::Oswald, 10, {752}}, {PlayerCharacter::Oswald, 19, {739}},
			{PlayerCharacter::Velvet, 0, {832}}, {PlayerCharacter::Velvet, 3, {833}}, {PlayerCharacter::Velvet, 16, {832, 745}},
			{PlayerCharacter::Velvet, 19, {833}}, {PlayerCharacter::Velvet, 22, {834, 835}}};
		constexpr int32 TextGot = 118, PageGot = 119;

		std::span<const int32> TextsAfter(int32 Character, int32 Event)
		{
			const auto* Given = std::ranges::find_if(TextsGiven, [Character, Event](const FTextsGiven& Each)
			{
				return Each.Character == Character && Each.Event == Event;
			});
			return Given != std::end(TextsGiven) ? std::span(Given->Texts).first(Given->Texts[1] != 0 ? 2 : 1) : std::span<const int32>{};
		}
	}

	std::optional<FError> FRefinedStageScene::PlayStory(const FGameFiles& Files, EPlatform Platform, int32 Number)
	{
		FGoing Again;
		Again.Stage = StageIndex;
		Again.Door = CameBy;
		Again.bNewRound = true;
		LeaveStage();
		return PlayEvent(Files, Platform, Number, [this, Again](const FGameFiles& In, EPlatform On) { return ComeTo(In, On, Again); });
	}

	std::optional<FError> FRefinedStageScene::PlayEvent(const FGameFiles& Files, EPlatform Platform, int32 Number, FThen Then)
	{
		const std::string Script = StoryScript(Round.Character, Number);
		if (Script.empty())
		{
			EndEvent(Number);
			return Then(Files, Platform);
		}
		// A second game has no prologue for Mercedes, whose text is found all the same.
		const bool bNoPrologue = StageObjects->Settings().bSecondGame && Round.Character == PlayerCharacter::Mercedes && Number == 0;
		const std::span<const int32> Texts = TextsAfter(Round.Character, bNoPrologue ? 1 : Number);
		FThen Ends = [this, Number, Then = std::move(Then)](const FGameFiles& In, EPlatform On)
		{
			EndEvent(Number);
			return Then(In, On);
		};
		return PlayScript(Files, Script, {.Book = Round.Character}, [this, Texts, Ends = std::move(Ends)](const FGameFiles& In, EPlatform On)
		{
			return GiveTexts(In, On, Texts, Ends);
		});
	}

	std::optional<FError> FRefinedStageScene::GiveTexts(const FGameFiles& Files, EPlatform Platform, std::span<const int32> Texts, FThen Then)
	{
		if (Texts.empty())
		{
			return Then(Files, Platform);
		}
		const int32 Text = Texts.front();
		const int32 Place = *FInventoryProgress::TextPlace(Text);
		const bool bHasPages = StageObjects->Player()->Progress.TextCopies[static_cast<std::size_t>(Place)] != 0;
		return Tell(bHasPages ? PageGot : TextGot, [this, Texts, Text, Place, Then = std::move(Then)](const FGameFiles&, EPlatform)
			-> std::optional<FError>
		{
			FInventoryProgress& Progress = StageObjects->Player()->Progress;
			Progress.RecordText(Text);
			StoryAsks.FindText(Progress.TextsFound());
			StageObjects->Objects().Screens.OpenTextPage(FBookshelfScreen::EntryOf(Progress, Place));
			AfterTold = [this, Texts, Then](const FGameFiles& In, EPlatform On) { return GiveTexts(In, On, Texts.subspan(1), Then); };
			Away = EAway::Told;
			return std::nullopt;
		}, Text);
	}

	std::optional<FError> FRefinedStageScene::PlayScript(const FGameFiles& Files, std::string_view Script, const FScriptPlay& Play,
		FThen Then)
	{
		const auto Interface = Animations.Load(Files, "GUI/REHD_Interface.mbs", EKept::ForScene);
		if (!Interface) { return Interface.Error(); }
		std::array<uint32, 3> Pictures{};
		constexpr std::array<std::string_view, 3> PictureFiles{"GUI/HD_Interface.ftx", "HD_font_a.ftx", "HD_font_b.ftx"};
		for (std::size_t Index = 0; Index < Pictures.size(); ++Index)
		{
			const auto Picture = ScenePictures.Load(Files, PictureFiles[Index], EKept::ForScene);
			if (!Picture) { return Picture.Error(); }
			Pictures[Index] = *Picture;
		}
		FStorySceneParts Parts{ScenePictures, Animations, StageObjects->Objects().Parameters(), {*Interface, Pictures[0]},
			Pictures[1], Pictures[2], Sound.get(), Round.Options.bEnglishVoices, Round.Options.Balloons,
			ClassicMendsOf(Round.Options.Port), false,
			[this](const FSpriteAnimationSet& Gone) { StageObjects->ForgetAnimations(Gone); }};
		Parts.bShowsGame = Play.bShowsGame;
		Parts.bPauseEnds = Round.Options.Port.Mends(EPortFix::DemosEnd);
		Parts.Sent = Play.Sent;
		Parts.bWholeRoll = Play.bWholeRoll;
		Parts.bRollSeen = Play.bRollSeen;
		Parts.bMaySkip = Play.bMaySkip;
		Parts.Archived = Play.Archived;
		auto Made = FClassicScenes::Load(Files, Script, Play.Book, Parts);
		if (!Made) { return Made.Error(); }
		StoryPlay = std::move(*Made);
		AfterScenes = std::move(Then);
		Away = EAway::Story;
		++EntryCount;
		return std::nullopt;
	}

	void FRefinedStageScene::EndEvent(int32 Number)
	{
		if (Story.Run(Number))
		{
			StageObjects->Player()->Restore();
		}
		StageObjects->Settings().StageLevel = Story.Chapter();
	}

	void FRefinedStageScene::EnterStory()
	{
		Story.EnterStage();
		FRefinedPlayer& Player = *StageObjects->Player();
		const std::array<float, 2> Place = Player.Body.Motion.Position;
		const FItem* Item = RoundStages->Stages()[StageIndex].Item;
		for (const FKeyGiven& Key : KeysGiven)
		{
			if (Key.Character != Round.Character || Key.Round != Round.Number || Item == nullptr || Item->Label != Key.Stage
				|| Player.Inventory.CountItem(DoorKey) != 0 || RoundMemory.Progress.Flags.test(Key.Opened))
			{
				continue;
			}
			const std::optional<std::size_t> Battle = Key.Battle.empty() ? std::nullopt : RoundStages->StageOf(Key.Battle);
			const bool bHad = Key.Battle.empty() ? RoundMemory.Progress.Flags.test(Key.Had)
				: Battle && 0 <= RoundMemory.Grades.Best(Round.Character, Round.Number, RoundStages->Stages()[*Battle].Battle);
			if (bHad)
			{
				Player.ReceiveItem(DoorKey, 0, Place);
			}
		}
		if (const std::optional<int32> Skill = Story.BringsSkill(Player.Progress.Acquired))
		{
			Player.ReceiveItem(*Skill, 0, Place);
		}
	}

	std::optional<FError> FRefinedStageScene::GoToWorld(const FGameFiles& Files)
	{
		if (FStageMusic* Music = Sound ? Sound->Music() : nullptr)
		{
			Music->Silence();
		}
		ScenePictures.LeaveStage();
		Animations.LeaveStage();
		auto Sprites = Animations.Load(Files, "GUI/REHD_worldmap.mbs");
		if (!Sprites) { return Sprites.Error(); }
		const auto Picture = ScenePictures.Load(Files, "GUI/HD_Worldmap.ftx");
		if (!Picture) { return Picture.Error(); }
		ScenePictures.DropUnused();
		Animations.DropUnused([this](const FSpriteAnimationSet& Gone) { StageObjects->ForgetAnimations(Gone); });
		StageObjects->OpenWorldMap(Story, {*Sprites, *Picture, Heard()});
		Away = EAway::World;
		++EntryCount;
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::GoAsAnswered(const FGameFiles& Files, EPlatform Platform, int32 Answer)
	{
		StageObjects->CloseWorldMap();
		Away = EAway::No;
		const int32 Number = Answer + 1;
		if (Answer == FWorldMapScreen::ToBase || (Number == FStory::Town && Story.TownIsBase()))
		{
			return GoToRound(Files, Platform, Story.StoryArea(), EBeginning::HomeFromWorld);
		}
		if (Number == Story.StoryArea() && Story.StandsHere() && Story.Act() < FStory::EAct::InArea)
		{
			return PlayEvent(Files, Platform, Story.AreaEvent(), [this, Number](const FGameFiles& In, EPlatform On)
			{
				return GoToRound(In, On, Number, EBeginning::Story);
			});
		}
		return GoToRound(Files, Platform, Number, EBeginning::Usual, Number == Story.StoryArea());
	}

	std::optional<FError> FRefinedStageScene::WinRound(const FGameFiles& Files, EPlatform Platform)
	{
		if (LateBook)
		{
			return WinLastBattle(Files);
		}
		if (Round.Number == FStory::Rift)
		{
			// Past its last battle is a stage of its own, with what it gives and the way out to the world.
			FGoing Going;
			Going.Stage = RoundStages->StageOf("MAPSTAGE_LAST");
			return ComeTo(Files, Platform, Going);
		}
		// The next chapter's round, whether the story goes on to it or it has been gone to before; the last chapter's end
		// leads out to the world.
		const bool bMovesOn = Story.StandsHere(), bLast = Story.Chapter() == FStory::LastChapter;
		AfterTurn = bLast ? std::nullopt : std::optional(Story.AreaOf(Story.Chapter() + 1));
		if (bLast)
		{
			// A story read through is marked, and the next book lies in the attic.
			auto& Flags = RoundMemory.Progress.PrefixFlags;
			Flags.set(GameFlag::BookLies + static_cast<std::size_t>(Round.Character) + 1);
			Flags.set(GameFlag::FirstPart + static_cast<std::size_t>(Round.Character));
		}
		const int32 Won = Story.WonEvent();
		if (!bMovesOn)
		{
			// What was told once is not told again.
			EndEvent(Won);
			return GoOnFromTurn(Files, Platform);
		}
		return PlayEvent(Files, Platform, Won, [this, bLast](const FGameFiles& In, EPlatform On) -> std::optional<FError>
		{
			// It is told here already; they open once the next book has been seen in the attic.
			bBoxesOpened = bLast && Round.Character == PlayerCharacter::Velvet;
			// The story gone on, what she has found is learned before the next chapter.
			if (!StageObjects->Settings().bSecondGame && StageObjects->OpenSkillsInTurn())
			{
				Away = EAway::Skills;
				++EntryCount;
				return std::nullopt;
			}
			return GoOnFromTurn(In, On);
		});
	}

	std::optional<FError> FRefinedStageScene::GoOnFromTurn(const FGameFiles& Files, EPlatform Platform)
	{
		FStageScreens& Screens = StageObjects->Objects().Screens;
		if ((Away == EAway::Skills && Screens.Skills != nullptr) || (Away == EAway::BoxesTold && !Screens.Message.Gone()))
		{
			return std::nullopt;
		}
		if (bBoxesOpened)
		{
			bBoxesOpened = false;
			Screens.Fade = {};
			Screens.Message.Show(BoxesShared);
			Away = EAway::BoxesTold;
			return std::nullopt;
		}
		Away = EAway::No;
		TurnChapter();
		auto Offered = OfferToSave(Files, Platform, [this](const FGameFiles& In, EPlatform On)
		{
			if (AfterTurn)
			{
				return GoToRound(In, On, *AfterTurn, EBeginning::Home);
			}
			if (Game == nullptr)
			{
				return GoToWorld(In);
			}
			// Its last chapter over, the book is put down and she comes out of it.
			KeepBook();
			return OpenAttic(In, On, true);
		});
		SaveOnItsOwn(AfterTurn.has_value(), true);
		if (Places != nullptr) { Places->LastStays(); }
		return Offered;
	}

	void FRefinedStageScene::TurnChapter()
	{
		StoryAsks.TurnChapter(Round.Character, Story.Chapter(), Story.Act() == FStory::EAct::Over);
	}

	std::optional<FError> FRefinedStageScene::OfferToSave(const FGameFiles& Files, EPlatform Platform, FThen Then)
	{
		if (Places == nullptr)
		{
			return Then(Files, Platform);
		}
		std::unique_ptr<FSavesScreen>& Screen = StageObjects->Objects().Screens.Saves;
		Screen = std::make_unique<FSavesScreen>(FSavesScreen::EKind::Save, false, *Places, true);
		Screen->Open();
		AfterSaves = std::move(Then);
		Away = EAway::Saves;
		++EntryCount;
		return std::nullopt;
	}

	std::optional<FError> FRefinedStageScene::GoOnFromSaves(const FGameFiles& Files, EPlatform Platform)
	{
		std::unique_ptr<FSavesScreen>& Screen = StageObjects->Objects().Screens.Saves;
		if (!Screen->Closed())
		{
			return std::nullopt;
		}
		Screen.reset();
		Away = EAway::No;
		return std::exchange(AfterSaves, nullptr)(Files, Platform);
	}
}
