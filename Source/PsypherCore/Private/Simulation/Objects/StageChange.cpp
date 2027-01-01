#include "Simulation/Objects/RefinedObjects.h"

#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Items/Restaurant.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Shots/RefinedShot.h"

#include "StageSteps.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace Psypher
{
	namespace
	{
		/** Frames the screen takes to go dark, and to come back, as a round changes. */
		constexpr int32 FadeFrames = 10;
		/** How far up the stick must be pushed at a door. */
		constexpr float PushedUp = -0.85f;
		/** The question's own steps: begun, up; as it begins, the tip before a boss asked. */
		constexpr uint16 Begun = 0, SaveTipAsked = 1;

		constexpr int32 HardestBattle = 4;
		/** A map stage where a round's boss waits. */
		constexpr int32 BossBattle = 2;
		/** The round where the sword is found, whose battles ask nothing. */
		constexpr int32 LastRound = 10;
		/** The rounds of the story, each with a boss of its own. */
		constexpr int32 StoryRounds = 8;

		namespace ExitMessage
		{
			constexpr int32 World = 0x82, Battle = 0x83, Base = 0x84, Town = 0x85, Again = 0x86;
		}

		bool IsCafe(const FRoundStages::FStage* Stage)
		{
			return Stage != nullptr && MapStageType::FirstCafe <= Stage->Fields->StageType
				&& Stage->Fields->StageType <= MapStageType::LastCafe;
		}

		/** Her shots that go with her from stage to stage: the circle's plasmas, the sparks she has stored. */
		bool GoesAlong(const FRefinedObject& Object)
		{
			constexpr std::array<int32, 8> Kinds{0x57, 0x58, 0x7D, 312, 317, 319, 321, 323};
			const FRefinedShot* Shot = Object.AsShot();
			return Shot != nullptr && std::ranges::find(Kinds, Shot->Kind()) != Kinds.end();
		}

		FScreenWipe::EWay WayOut(int32 PortalType)
		{
			using enum FScreenWipe::EWay;
			return PortalType == PortalKind::LeftEdge ? OutByLeft : PortalType == PortalKind::RightEdge ? OutByRight : Out;
		}

		FScreenWipe::EWay WayIn(int32 PortalType)
		{
			using enum FScreenWipe::EWay;
			return PortalType == PortalKind::LeftEdge ? InByLeft : PortalType == PortalKind::RightEdge ? InByRight : In;
		}
	}

	std::optional<FStageLeaving> FRefinedObjects::Left() const
	{
		const auto& Steps = StageMenu.Sequence.Steps();
		const bool bOver = (Steps[0] == StageStep::StageChange || Steps[0] == StageStep::RoundChange) && Steps[1] == StageStep::Dark;
		return bOver ? std::optional(Leaving) : std::nullopt;
	}

	bool FRefinedObjects::LeadsToBase(const FRoundStages::FStage& Behind) const
	{
		return Behind.Fields->StageBattle == BossBattle && 1 <= Exits->Number && Exits->Number <= StoryRounds
			&& Settings.BossRound != Exits->Number;
	}

	void FRefinedObjects::Leave(const FStageExit& Exit)
	{
		const FMapPortalFields* Map = Exits->Door(Exit);
		Leaving = {};
		Leaving.Door = Exit.Door;
		Leaving.PortalType = Map->PortalType;
		uint16 Change = StageStep::RoundChange;
		switch (Map->PortalDst)
		{
		case PortalLeads::Stage:
			if (LeadsToBase(*Exits->Behind(Exit)))
			{
				Leaving.Way = FStageLeaving::EWay::Base;
				break;
			}
			Leaving.Way = FStageLeaving::EWay::Stage;
			Change = StageStep::StageChange;
			break;
		case PortalLeads::Town:
			Leaving.Way = FStageLeaving::EWay::Town;
			break;
		case PortalLeads::RoundAgain:
			Leaving.Way = FStageLeaving::EWay::Again;
			break;
		case PortalLeads::EndOfLesson:
			Leaving.Way = FStageLeaving::EWay::Lesson;
			break;
		default:
			Leaving.Way = Exits->Memory.CameFrom && Exits->Number == FRoundMemory::Town ? FStageLeaving::EWay::Back
				: FStageLeaving::EWay::World;
			break;
		}
		StageMenu.Sequence.SetStep(0, Change);
		if (Exits->Lit(Exit))
		{
			PlaySound(MenuSound::LitExit);
		}
	}

	void FRefinedObjects::Travel(uint16 Index)
	{
		const std::optional<std::size_t> Door = Exits->Round.CheckPoint(Index);
		if (!Door)
		{
			return;
		}
		// The screen closes as it did by the exit she last took.
		Leaving = {.Way = FStageLeaving::EWay::Stage, .PortalType = Leaving.PortalType, .To = Door};
		StageMenu.Sequence.SetStep(0, StageStep::StageChange);
		PlaySound(MenuSound::LitExit);
	}

	bool FRefinedObjects::LeaveLesson() { return LeaveRound(FStageLeaving::EWay::Lesson); }

	bool FRefinedObjects::LeaveRound(FStageLeaving::EWay Way)
	{
		if (StageMenu.Sequence.Steps()[0] != StageStep::Play)
		{
			return false;
		}
		Leaving = {.Way = Way, .PortalType = Leaving.PortalType};
		StageMenu.Sequence.SetStep(0, StageStep::RoundChange);
		return true;
	}

	void FRefinedObjects::LeaveAsAnswered(int32 Answer)
	{
		switch (Answer)
		{
		case FSimpleMenu::StageAgain:
			if (Exits != nullptr)
			{
				Retry(FStageLeaving::EWay::StageAgain, false);
			}
			break;
		case FSimpleMenu::StageBefore:
			// None without a stage before; in the last battles another is sent instead.
			if (Settings.StageMode == AtticBooks::LastBattles)
			{
				LeaveRound(FStageLeaving::EWay::Fighter);
			}
			else if (Exits != nullptr && bStageBefore)
			{
				Retry(FStageLeaving::EWay::StageBefore, false);
			}
			break;
		case FSimpleMenu::WorldMap:
			LeaveRound(FStageLeaving::EWay::World);
			break;
		case FSimpleMenu::Base:
			LeaveRound(FStageLeaving::EWay::Base);
			break;
		case FSimpleMenu::LoadedGame:
			LeaveRound(FStageLeaving::EWay::Loaded);
			break;
		case FSimpleMenu::ToTitle:
			LeaveRound(FStageLeaving::EWay::ToTitle);
			break;
		case FSimpleMenu::ToAttic:
			LeaveRound(FStageLeaving::EWay::ToAttic);
			break;
		case FSimpleMenu::ArchivedScene:
			// The screen is dark already.
			Leaving = {.Way = FStageLeaving::EWay::Archive, .PortalType = Leaving.PortalType};
			StageMenu.Sequence.SetStep(0, StageStep::StageChange);
			StageMenu.Sequence.SetStep(1, StageStep::Dark);
			if (Played != nullptr)
			{
				Played->Leave();
			}
			break;
		default:
			break;
		}
	}

	void FRefinedObjects::Retry(FStageLeaving::EWay Way, bool bFelled)
	{
		if (StageMenu.Sequence.Steps()[0] == StageStep::Play)
		{
			Leaving = {.Way = Way, .PortalType = Leaving.PortalType, .bFelled = bFelled};
			StageMenu.Sequence.SetStep(0, StageStep::StageChange);
		}
	}

	void FRefinedObjects::PlayerDied()
	{
		if (Exits == nullptr)
		{
			return;
		}
		if (const FStageExit* End = Exits->FlightsEnd())
		{
			Leave(*End);
			return;
		}
		Retry(Encounter != nullptr && Encounter->State().HoldsDoors() ? FStageLeaving::EWay::StageBefore
			: FStageLeaving::EWay::StageAgain, true);
	}

	void FRefinedObjects::OpenStage()
	{
		if (Exits == nullptr || !Screens.Wipe.Idle() || (Encounter != nullptr && Encounter->State().BlockActivation))
		{
			return;
		}
		bStageOpened = true;
		constexpr int32 Rest = 3;
		const FMapStageFields& Map = *Exits->MapStage().Fields;
		if (Map.StageBattle == Rest || BattleDelayed)
		{
			Screens.Banner.Show(Map, BattleDelayed);
		}
	}

	std::optional<Restaurant::ETable> FRefinedObjects::TownTable() const { return Restaurant::TableOf(StageType()); }

	void FRefinedObjects::LeaveBy(std::string_view Label)
	{
		if (const FStageExit* Exit = Exits != nullptr ? Exits->Labelled(Label) : nullptr)
		{
			Leave(*Exit);
		}
	}

	bool FRefinedObjects::TakeExit(FRefinedPlayer& StagePlayer)
	{
		const FStageExit* Exit = StagePlayer.ExitInReach();
		const FMapPortalFields* Map = Exit != nullptr ? Exits->Door(*Exit) : nullptr;
		if (Map == nullptr)
		{
			return false;
		}
		const int32 Kind = Exit->Portal->PortalType;
		if (Kind == PortalKind::Pit)
		{
			if (StagePlayer.HitPoints == 0)
			{
				Retry(FStageLeaving::EWay::StageAgain, true);
				return true;
			}
			Leave(*Exit);
			return true;
		}
		const uint16 Action = StagePlayer.Action();
		if (Action != PlayerAction::Idle && Action != PlayerAction::Walk)
		{
			return false;
		}
		const bool bUp = MenuInputs->Pushed()[1] < PushedUp, bPressed = MenuInputs->Pressed(ELogicalInput::Interact);
		if (Kind == PortalKind::Door ? !bUp
			: !MenuInputs->Held(Kind == PortalKind::LeftEdge ? ELogicalInput::Left : ELogicalInput::Right))
		{
			return false;
		}
		const auto Ask = [this, Exit](int32 Message, bool bNoFirst = false)
		{
			StageMenu.Asking = *Exit;
			StageMenu.Message = Message;
			StageMenu.bNoFirst = bNoFirst;
			return true;
		};
		const FRoundStages::FStage* Behind = Exits->Behind(*Exit);
		switch (Map->PortalDst)
		{
		case PortalLeads::CheckPoints:
			// Up with the button brings up the map of the round's check points.
			if (!bUp || !bPressed)
			{
				return false;
			}
			StageMenu.Screen = CheckPointScreen;
			StageMenu.Sequence.SetStep(0, StageStep::MenuUp);
			return true;
		case PortalLeads::World:
			if (Exits->Number != FRoundMemory::Town || !Exits->Memory.CameFrom)
			{
				return Ask(ExitMessage::World, true);
			}
			break;
		case PortalLeads::RoundAgain:
			return Ask(ExitMessage::Again);
		case PortalLeads::Town:
			if (bUp && !bPressed)
			{
				return false;
			}
			if (!Exits->MapStage().bJoinsHome)
			{
				return Ask(ExitMessage::Town);
			}
			break;
		default:
			if (Behind != nullptr && Behind->Fields->StageBattle == BossBattle)
			{
				return Ask(LeadsToBase(*Behind) ? ExitMessage::Base : ExitMessage::Battle);
			}
			if (Behind != nullptr && Behind->IsBattle() && Behind->Fields->Difficulty == HardestBattle
				&& !Exits->Memory.HasWon(Behind->Battle) && Exits->Number != LastRound)
			{
				return Ask(ExitMessage::Battle);
			}
			break;
		}
		if (Kind != PortalKind::Door && Behind != nullptr && !IsCafe(Behind))
		{
			StagePlayer.HoldCommandsBack();
			Leave(*Exit);
			return true;
		}
		// Any other way out is looked at on the round's map first.
		StageMenu.Asking = *Exit;
		StageMenu.Screen = MapScreen;
		StageMenu.Sequence.SetStep(0, StageStep::MenuUp);
		return true;
	}

	void FRefinedObjects::ExitQuestionStep()
	{
		FTaskSequence& Sequence = StageMenu.Sequence;
		if (Sequence.Steps()[1] == Begun)
		{
			// Before the question of going to a boss, the banner over it gone, the tip to save first is told, every other
			// let go; the question waits for it.
			const FRoundStages::FStage* Behind = Exits->Behind(*StageMenu.Asking);
			if (Behind == nullptr || Behind->Fields->StageBattle != BossBattle)
			{
				Sequence.NextStep(1);
				return;
			}
			if (Sequence.Steps()[2] == SaveTipAsked)
			{
				if (Tips.Idle())
				{
					HoldForMenu(false, false);
					Sequence.NextStep(1);
				}
				return;
			}
			if (Sequence.OnEntry(2, true))
			{
				Screens.Banner.Clear();
				Tips.Cancel(*this);
			}
			if (Tips.Ask(*this, Tip::SaveFirst))
			{
				HoldForMenu(true, true);
				Sequence.NextStep(2);
			}
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			HoldForMenu(true, true);
			Screens.Question.Ask(StageMenu.Message, StageMenu.bNoFirst);
		}
		if (!Screens.Question.Closed())
		{
			return;
		}
		HoldForMenu(false, false);
		Sequence.SetStep(0, StageStep::Play);
		const FStageExit Exit = *StageMenu.Asking;
		StageMenu.Asking.reset();
		if (Screens.Question.Answer() == FQuestionDialog::EAnswer::Yes)
		{
			Leave(Exit);
		}
	}

	void FRefinedObjects::ChangeStep()
	{
		// The stage goes on while the screen closes over it, then waits in the dark for whoever keeps the stages.
		FTaskSequence& Sequence = StageMenu.Sequence;
		if (Sequence.Steps()[1] != StageStep::Closing)
		{
			return;
		}
		const bool bWiped = Sequence.Steps()[0] == StageStep::StageChange && !Leaving.bFelled;
		if (Sequence.OnEntry(1, true))
		{
			if (Played != nullptr)
			{
				Played->Leave();
			}
			if (bWiped)
			{
				Screens.Wipe.Ask(WayOut(Leaving.PortalType));
			}
			else
			{
				Screens.Fade.Begin(FScreenFade::EWay::Out, FadeFrames);
			}
		}
		else if (bWiped ? Screens.Wipe.Over() : Screens.Fade.Over(FScreenFade::EWay::Out))
		{
			Sequence.SetStep(1, StageStep::Dark);
		}
	}

	void FRefinedObjects::ToggleMap()
	{
		// None on a lesson's own round, on a stage joined to the round's home, nor in the books that close the stories.
		if (Exits == nullptr || Lessons.OnOwnRound() || Exits->MapStage().bJoinsHome
			|| AtticBooks::LastBattles <= Settings.StageMode)
		{
			return;
		}
		const bool bDown = Screens.Map.Use() == FRoundMapScreen::EUse::None;
		if (MenuInputs->Pressed(ELogicalInput::Map))
		{
			if (bDown)
			{
				Screens.Map.Show(Exits->MapStage().Fields->Pos);
			}
			else
			{
				Screens.Map.Close();
			}
		}
		// The right stick brings it up at a glance, where the options let it.
		if (Settings.Options.bMapByStick && bDown && MenuInputs->Held(ELogicalInput::MapGlance))
		{
			Screens.Map.Glance(Exits->MapStage().Fields->Pos);
		}
	}

	void FRefinedObjects::EmptyStage()
	{
		Screens.bUnderMenu = false;
		HoldForMenu(false, false);
		// What stood over it goes with it, the map too; and whoever had put the cockpit away is cut off.
		Screens.bCockpitAway = false;
		Screens.Map.Close();
		if (!Screens.Message.Closed())
		{
			Screens.Message.Dismiss();
		}
		Screens.LevelUp.Clear();
		Tips.Cancel(*this);
		Hints.LeaveStage();
		StageEffects.Clear();
		HitSparks.Clear();
		PhozonPool.SetInLesson(InLesson());
		PhozonPool.Clear();
		LightTrails.Clear();
		BossGauges.PutAway();
		FRefinedObject* Stays = Player();
		for (FRefinedObject* Object : List)
		{
			if (Object == Stays || ((Leaving.Way == FStageLeaving::EWay::Stage || Leaving.Retries()) && GoesAlong(*Object)))
			{
				Object->LeaveStage();
			}
			else
			{
				Object->EndTask();
			}
		}
		DropEnded();
		Zones.clear();
		FocusedBody.reset();
		StageMenu.Screen = -1;
		StageMenu.Asking.reset();
		// Nothing of the stage is left to stand on.
		Encounter = nullptr;
		Fixtures = nullptr;
		Exits = nullptr;
	}

	void FRefinedObjects::DropPlayer()
	{
		if (FRefinedObject* Stays = Player())
		{
			static_cast<FRefinedPlayer&>(*Stays).GiveWay();
			DropEnded();
		}
	}

	void FRefinedObjects::ForgetBodyAnimations(const FSpriteAnimationSet& Animations)
	{
		const auto IsGone = [&Animations](const auto& Entry) { return Entry.second == &Animations; };
		std::erase_if(TypeBodies, IsGone);
		std::erase_if(VariantBodies, IsGone);
	}

	void FRefinedObjects::BeginStage(std::optional<int32> PortalType, bool bNewRound)
	{
		SetUpGrid();
		BattleDelayed = bStageOpened = false;
		bWonHere = bScrollEnded = CameraTask.HorizontalWall = false;
		RunOut = {};
		Screens.Banner.Clear();
		Screens.Results.Clear();
		StageMenu.Sequence.SetStep(0, StageStep::Play);
		Playing = true;
		if (bNewRound)
		{
			Screens.Fade.Begin(FScreenFade::EWay::In, FadeFrames);
			Screens.Wipe.Clear();
		}
		else
		{
			// The dark a death leaves is gone as the screen opens.
			Screens.Fade = {};
			Screens.Wipe.Ask(WayIn(PortalType.value_or(PortalKind::Door)));
		}
	}
}
