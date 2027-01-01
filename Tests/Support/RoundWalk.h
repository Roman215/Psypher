#pragma once

#include "Games/RefinedStageScene.h"
#include "Simulation/ArrangementDrops.h"
#include "Simulation/Objects/StageExits.h"
#include "Support/GameFiles.h"
#include "Support/TipsTold.h"

#include <catch_amalgamated.hpp>

#include <functional>

namespace Psypher::Tests
{
	/** A round played from stage to stage, the stages loaded as she comes to them. */
	struct FRoundWalk
	{
		std::unique_ptr<FGameFiles> Files;
		EPlatform Platform;
		std::unique_ptr<FRefinedStageScene> Scene;
		Presentation::FDisplayFrame Frame;
		/** The story's scenes and the cards before stages are played out; else they are passed over between two frames. */
		bool bWatchesScenes = false;

		/** A character's round begun at one of its stages, on the exit named (none: the one it is begun from), heard or
		 * not. */
		static FRoundWalk Begun(const FFoundRelease& Found, int32 Character, int32 Number, std::string_view Label = {},
			std::string_view Portal = {}, uint32 Entry = 0, bool bHeard = false)
		{
			auto Opened = FGameFiles::Open(Found, ELanguage::English);
			REQUIRE(Opened);
			FRoundWalk Walk{std::make_unique<FGameFiles>(std::move(*Opened)), ReleasePlatform(Found.Release), {}, {}, false};
			REQUIRE_FALSE(Walk.Files->BindMode(EArchiveSet::Refined));
			FStageRound Round;
			Round.Character = Character;
			Round.Number = Number;
			Round.Entry = Entry;
			const std::string Path = RoundFile(Character, Number);
			auto Loaded = FRefinedStageScene::LoadMapStage(*Walk.Files, Walk.Platform, Path, Label, Round);
			INFO(Path << " " << Label << (Loaded ? std::string() : ": " + Loaded.Error().Message));
			REQUIRE(Loaded);
			Walk.Scene = std::move(*Loaded);
			if (bHeard)
			{
				Walk.Scene->Hear();
			}
			// What her chapters bring her, learned already.
			FInventoryProgress Save;
			while (const std::optional<int32> Skill = Walk.Scene->StoryNow().BringsSkill(Save.Acquired))
			{
				Save.Acquired.Indexed[static_cast<std::size_t>(EncounterAcquisitionSlot(*Skill))] = 1;
			}
			const auto Failed = Walk.Scene->AddPlayerAt(*Walk.Files, Walk.Platform, Character, Portal, &Save);
			INFO((Failed ? Failed->Message : std::string()));
			REQUIRE_FALSE(Failed);
			TellEveryTip(Walk.Player());
			// Every lesson played: no stage turns her aside to one.
			constexpr std::size_t Lessons = 13;
			for (std::size_t Lesson = 0; Lesson < Lessons; ++Lesson)
			{
				Walk.Player().Progress.TutorialsDone.set(Lesson);
			}
			return Walk;
		}

		FRefinedPlayer& Player() const { return *Scene->Player(); }
		const FRefinedObjects& Objects() const { return Scene->Objects()->Objects(); }
		const FStageScreens& Screens() const { return Objects().Screens; }
		const FRoundStages& Round() const { return *Scene->Stages(); }
		const FStageExits& Exits() const { return *Objects().Exits; }
		const std::string& Label() const { return Round().Stages()[Scene->MapStage()].Item->Label; }

		void Run(int32 Frames, std::initializer_list<ELogicalInput> Inputs = {})
		{
			FLogicalInputs::FHeld Held;
			for (const ELogicalInput Input : Inputs)
			{
				Held.set(static_cast<std::size_t>(Input));
			}
			Play(Frames, Held);
		}
		/** The same by a pad, or by the inputs given. */
		void Play(int32 Frames, const FStageControls& Controls)
		{
			for (int32 Tick = 0; Tick < Frames; ++Tick)
			{
				Frame = Scene->Tick({}, Controls);
				GoOn();
				while (!bWatchesScenes && (Scene->StoryScenes() != nullptr || Scene->ShowsCard()))
				{
					Scene->PassOverScenes();
					(void)Scene->Tick({});
					GoOn();
				}
			}
		}
		void GoOn()
		{
			const auto Failed = Scene->GoOn(*Files, Platform);
			INFO((Failed ? Failed->Message : std::string()));
			REQUIRE_FALSE(Failed);
		}
		/** Inputs held until something has come; false when it does not in the frames given. */
		bool Until(const std::function<bool()>& Come, int32 Most, std::initializer_list<ELogicalInput> Inputs = {})
		{
			for (int32 Tick = 0; Tick < Most && !Come(); ++Tick)
			{
				Run(1, Inputs);
			}
			return Come();
		}

		/** Every battle of the round won beforehand, as far as the round remembers: nothing holds its doors. */
		void WinAll() const
		{
			constexpr int32 MostBattles = 25;
			const FStageRound& Played = Scene->PlayedRound();
			for (int32 Battle = 0; Battle < MostBattles; ++Battle)
			{
				Exits().Memory.Win(Played.Character, Played.Number, Battle, {});
			}
		}
		/** What comes before Alice's attic gone by: the voices left as the first line has them, the game's sign passed over. */
		void ToAttic()
		{
			for (int32 Frames = 1; Frames < 900 && Scene->IsAway(); ++Frames)
			{
				Scene->PassOverScenes();
				if (Frames % 40 == 0)
				{
					Run(1, {ELogicalInput::MenuConfirm});
				}
				else
				{
					Run(1);
				}
			}
			REQUIRE_FALSE(Scene->IsAway());
			REQUIRE(Objects().Attic != nullptr);
		}

		/** The battle of the stage she is on won: each foe falls at the first blow, she put before it now and then and
		 * striking. Something is seen each frame. */
		void Win(const std::function<void()>& EachFrame = {})
		{
			const int32 Battle = Exits().MapStage().Battle;
			REQUIRE(0 <= Battle);
			for (int32 Frames = 0; Frames < 9000 && !Scene->Memory().HasWon(Battle); ++Frames)
			{
				for (const std::unique_ptr<FRefinedObject>& Made : Scene->Objects()->Arrangement()->Issued())
				{
					Made->HitPoints = std::min(Made->HitPoints, 1);
					if (Frames % 60 == 0 && 0 < Made->HitPoints)
					{
						const std::array<float, 2> Place = Made->Body.Motion.Position;
						Player().ComeOut({Place[0] - 60.0f, Place[1]}, 1.0f, false);
					}
				}
				Player().HitPoints = std::max(Player().HitPoints, 100);
				Run(1, Frames % 8 < 2 ? std::initializer_list<ELogicalInput>{ELogicalInput::Square, ELogicalInput::Guard,
					ELogicalInput::Tap} : std::initializer_list<ELogicalInput>{});
				if (EachFrame)
				{
					EachFrame();
				}
			}
			REQUIRE(Scene->Memory().HasWon(Battle));
		}
		/** A battle won: its results come up, are hurried by a press and go; then what it gives is hers, and any word of
		 * that is closed. */
		bool CloseResults()
		{
			const FResultsScreen& Results = Screens().Results;
			if (!Until([&] { return Results.Running(); }, 900))
			{
				return false;
			}
			Run(1, {ELogicalInput::Circle});
			if (!Until([&] { return Results.Closed(); }, 600)
				|| !Until([&] { return !Scene->Objects()->Arrangement()->State().HoldsDoors(); }, 600))
			{
				return false;
			}
			// Each is told as its item's effect ends.
			return CloseMessages(240);
		}
		/** The page of a text that lies over the stage put away, once it has been up as long as it must. */
		bool PutAwayPage()
		{
			for (int32 Frames = 0; Frames < 300 && Screens().TextPage != nullptr; ++Frames)
			{
				Run(1, Frames % 10 == 0 ? std::initializer_list<ELogicalInput>{ELogicalInput::MenuCancel}
					: std::initializer_list<ELogicalInput>{});
			}
			return Screens().TextPage == nullptr;
		}
		/** Each message that comes up within the frames given closed by a press, once it has been up long enough to
		 * read one, and each text's page that follows one put away; no press once it has gone, where another screen
		 * would read it. */
		bool CloseMessages(int32 Within)
		{
			const FMessageDialog& Message = Screens().Message;
			const auto Page = [&] { return Screens().TextPage != nullptr; };
			for (int32 Words = 0; Words < 20 && Until([&] { return Message.Waits() || Page(); }, Within); ++Words)
			{
				if (!PutAwayPage())
				{
					return false;
				}
				for (int32 Presses = 0; Presses < 10 && Message.Waits(); ++Presses)
				{
					Run(30);
					if (Message.Waits())
					{
						Run(1, {ELogicalInput::MenuConfirm});
					}
				}
				if (!Until([&] { return Message.Gone(); }, 60))
				{
					return false;
				}
			}
			return true;
		}

		/** She stands before an exit, put there: a step inside an edge of the stage. */
		void StandAt(const FStageExit& Exit)
		{
			std::array<float, 2> Place = Exit.Portal->CheckPos;
			const int32 Kind = Exit.Portal->PortalType;
			Place[0] += Kind == PortalKind::LeftEdge ? 60.0f : Kind == PortalKind::RightEdge ? -60.0f : 0.0f;
			Player().Body.Motion.Position = Place;
			Player().Body.Motion.Previous = Place;
			// The exit she is at is known from the next frame on.
			Run(2);
		}
		/** The exit of a label on the stage she is on. */
		const FStageExit& Exit(std::string_view Portal) const
		{
			const std::optional<std::size_t> Door = Round().DoorOf(Scene->MapStage(), Portal);
			INFO(Label() << " " << Portal);
			REQUIRE(Door);
			const FStageExit* Found = Exits().Of(*Door);
			REQUIRE(Found);
			return *Found;
		}

		bool AsksByMap() const { return Screens().Map.Use() == FRoundMapScreen::EUse::Exit; }
		bool AsksByQuestion() const { return !Screens().Question.Closed(); }
		/** A question put to her answered, whichever answer it began on. */
		void Answer(FQuestionDialog::EAnswer Wanted)
		{
			Run(40);
			Run(1, {Wanted == FQuestionDialog::EAnswer::Yes ? ELogicalInput::MenuUp : ELogicalInput::MenuDown});
			Run(5);
			Run(1, {ELogicalInput::MenuConfirm});
		}
		/** The shelf of her books left by its question. */
		void CloseShelf()
		{
			Run(40);
			Run(1, {ELogicalInput::MenuCancel});
			REQUIRE(Until([&] { return Screens().Question.Running(); }, 60));
			Answer(FQuestionDialog::EAnswer::Yes);
			REQUIRE(Until([&] { return Screens().Shelf == nullptr; }, 300));
		}
		/** The pause menu opened, the item of its list taken, and the simple menu that opens running. */
		void OpenFromPause(int32 Item, const FSimpleMenu& Menu)
		{
			const FPauseMenu& Pause = Screens().Pause;
			const auto Choosing = [&] { return Pause.Running() && Pause.Sequence.Steps()[1] == 1; };
			Run(1, {ELogicalInput::Pause});
			REQUIRE(Until(Choosing, 300));
			for (int32 Presses = 0; Presses < FPauseMenu::ItemCount && Pause.Choice() != Item; ++Presses)
			{
				Run(1, {ELogicalInput::MenuDown});
				Run(20);
			}
			REQUIRE(Pause.Choice() == Item);
			Run(1, {ELogicalInput::MenuConfirm});
			REQUIRE(Until([&] { return Menu.Running(); }, 300));
		}
		/** An item of a simple menu taken and its question, the one expected, answered yes. */
		void TakeAnswered(const FSimpleMenu& Menu, int32 Item, int32 Message)
		{
			for (int32 Presses = 0; Presses < Menu.ItemsShown() && Menu.Choice() != Item; ++Presses)
			{
				Run(1, {ELogicalInput::MenuDown});
				Run(20);
			}
			REQUIRE(Menu.Choice() == Item);
			Run(1, {ELogicalInput::MenuConfirm});
			REQUIRE(Until([&] { return AsksByQuestion(); }, 60));
			CHECK(Screens().Question.Message() == Message);
			Answer(FQuestionDialog::EAnswer::Yes);
		}
		/** The round left for the world map by the pause menu. */
		void LeaveForWorld()
		{
			constexpr int32 ToWorld = 0x7C;
			OpenFromPause(FPauseMenu::WayBack, Screens().WayBack);
			TakeAnswered(Screens().WayBack, 0, ToWorld);
			REQUIRE(Until([&] { return Scene->WorldMap() != nullptr; }, 900));
		}

		/** The message up read through, a press every other frame; false when it is not gone in the frames given. */
		bool ReadMessage(int32 Most)
		{
			for (int32 Tick = 0; Tick < Most && !Screens().Message.Gone(); ++Tick)
			{
				if (Tick % 2 == 0)
				{
					Run(1, {ELogicalInput::MenuConfirm});
				}
				else
				{
					Run(1);
				}
			}
			return Screens().Message.Gone();
		}
		/** She goes out by an exit, whatever it asks of her first; false when she is on the same stage still. */
		bool GoOut(const FStageExit& Exit)
		{
			const int32 Kind = Exit.Portal->PortalType;
			const FMapPortalFields* Map = Exits().Door(Exit);
			const std::size_t From = Scene->MapStage();
			const int32 FromRound = Scene->PlayedRound().Number;
			const auto Gone = [&]
			{
				return Scene->MapStage() != From || Scene->PlayedRound().Number != FromRound || Scene->IsAway();
			};
			StandAt(Exit);
			if (Kind == PortalKind::Pit)
			{
				return Until(Gone, 200);
			}
			// A door is asked for by pushing up, which is the menus' up as well; an edge by walking on against it.
			const ELogicalInput Way = Kind == PortalKind::LeftEdge ? ELogicalInput::Left
				: Kind == PortalKind::RightEdge ? ELogicalInput::Right : ELogicalInput::Up;
			const ELogicalInput With = Kind == PortalKind::Door ? ELogicalInput::MenuUp : Way;
			if (Kind == PortalKind::Door && !Until([&] { return Player().ExitInReach() != nullptr
				&& Player().Action() == PlayerAction::Idle; }, 200))
			{
				return false;
			}
			const auto Asks = [&] { return Gone() || AsksByQuestion() || AsksByMap(); };
			const bool bTown = Map->PortalDst == PortalLeads::Town;
			if (!(bTown ? Until(Asks, 200, {Way, With, ELogicalInput::Interact}) : Until(Asks, 300, {Way, With})))
			{
				return false;
			}
			if (Gone())
			{
				return true;
			}
			if (AsksByQuestion())
			{
				Answer(FQuestionDialog::EAnswer::Yes);
				return Until(Gone, 200);
			}
			Run(30, {Way, With});
			Run(1, {Way, With, ELogicalInput::Interact});
			return Until(Gone, 200, {Way, With});
		}
	};
}
