#include "Simulation/Objects/RefinedObjects.h"

#include "Presentation/StageConversations.h"
#include "Simulation/Npcs/RefinedNpc.h"
#include "Simulation/Objects/Attic.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Simulation/Story/StoryArchive.h"

#include "ObjectFlags.h"
#include "StageSteps.h"

#include <algorithm>
#include <array>
#include <utility>

namespace Psypher
{
	namespace
	{
		using StageStep::Play;
		using StageStep::MenuUp;
		/** The play's own: underway, and a message up over it. */
		constexpr uint16 Underway = 0, MessageUp = 1;
		/** The menu step's own: begun, the stage held, the screen up. */
		constexpr uint16 Begun = 0, Holding = 1, ScreenUp = 3;
		/** The question's screen, by the interface's numbers. */
		constexpr int32 QuestionScreen = 10;
		/** The travelling cook's menu, a merchant's shop, and her bag beside her item box. */
		constexpr int32 CookScreen = 40, ShopScreen = 23, ExchangeScreen = 65;
		/** The pause menu, and the skill menu. */
		constexpr int32 PauseScreen = 12, SkillMenuScreen = 1;
		/** The attic's menu. */
		constexpr int32 AtticMenuScreen = 18;
		/** Her shelf of books, and the page of a text she has found. */
		constexpr int32 ShelfScreen = 47, TextPageScreen = 49;
		/** The archive of the story. */
		constexpr int32 ArchiveScreen = 54;
		/** An item box's number among the stage's speakers. */
		constexpr int32 ItemBoxKind = 34;
	}

	void FRefinedObjects::FramePlayer(std::array<float, 2> Offset)
	{
		const FRefinedObject* Found = Player();
		if (Found == nullptr || Found->Body.Collider.Owner < 0)
		{
			return;
		}
		FocusedBody = static_cast<uint32>(Found->Body.Collider.Owner);
		CameraTask.Sequence.FramePlayerOffset(*FocusedBody, Offset);
	}

	void FRefinedObjects::FrameWithPlayer(std::array<float, 2> Point)
	{
		const FRefinedObject* Found = Player();
		if (Found == nullptr || Found->Body.Collider.Owner < 0)
		{
			return;
		}
		FocusedBody = static_cast<uint32>(Found->Body.Collider.Owner);
		CameraTask.Sequence.FrameScenePoint(*FocusedBody, Found->Body.Motion.Position, Point);
	}

	void FRefinedObjects::FrameCounter(ECounterView View)
	{
		const FRefinedObject* Found = Player();
		if (Found == nullptr || Found->Body.Collider.Owner < 0)
		{
			return;
		}
		FocusedBody = static_cast<uint32>(Found->Body.Collider.Owner);
		CameraTask.Sequence.FrameCounter(View, *FocusedBody, Found->Facing(), Registry);
	}

	bool FRefinedObjects::MayTurnTo(const FRefinedPlayer& StagePlayer) const
	{
		return !StageMenu.bHeld && !StagePlayer.InScene() && StagePlayer.ItemInHand() == nullptr
			&& StagePlayer.HitPoints != 0;
	}

	bool FRefinedObjects::MayPause(const FRefinedPlayer& StagePlayer) const
	{
		const std::array<uint16, 4>& Steps = StageMenu.Sequence.Steps();
		return Steps[0] == Play && Steps[1] != MessageUp && !Screens.Message.HoldsStage() && StageMenu.Screen == -1 && !StageMenu.Asking && !StageMenu.bHeld
			&& !ClosesBattle() && !StagePlayer.HoldsUpReward() && !StagePlayer.HoldsForArt() && !StagePlayer.InScene() && StagePlayer.HitPoints != 0
			&& !Lessons.ShutsScreens() && !Lessons.ShutsPause() && !Screens.Map.OffersCheckPoints();
	}

	bool FRefinedObjects::FoesAbout() const
	{
		return std::ranges::any_of(List, [](const FRefinedObject* Object)
		{
			return Object != nullptr && Object->HitPoints != 0 && Object->TakesPart() && Object->SideStruck() == 0;
		});
	}

	float FRefinedObjects::AcrossView(const FRefinedObject& Object) const
	{
		const FStageCameraPose& Pose = CameraTask.Sequence.Pose;
		return (Object.Body.Motion.Position[0] - Pose.X) * Pose.Zoom;
	}

	FItemMenu* FRefinedObjects::AskedMenu(int32 Screen)
	{
		return Screen == FRefinedPlayer::KeyScreen ? Screens.Keys.get() : &Screens.Menu;
	}

	bool FRefinedObjects::AskScreen(int32 Screen)
	{
		if (MenuInputs == nullptr || StageMenu.Sequence.Steps()[0] != Play || StageMenu.Screen != -1)
		{
			return false;
		}
		StageMenu.Screen = Screen;
		return true;
	}

	bool FRefinedObjects::AskPause(int32 Start)
	{
		if (ClosesBattle() || !AskScreen(PauseScreen))
		{
			return false;
		}
		StageMenu.PauseStart = Start;
		return true;
	}

	bool FRefinedObjects::AskQuestion(int32 Message)
	{
		if (!AskScreen(QuestionScreen))
		{
			return false;
		}
		StageMenu.Message = Message;
		return true;
	}

	bool FRefinedObjects::AskCookMenu(Restaurant::ETable At)
	{
		if (!AskScreen(CookScreen))
		{
			return false;
		}
		StageMenu.Table = At;
		return true;
	}

	bool FRefinedObjects::AskShop()
	{
		if (!AskScreen(ShopScreen))
		{
			return false;
		}
		Screens.MakeShop(*Player()->AsPlayer());
		return true;
	}

	bool FRefinedObjects::AskExchange()
	{
		if (!AskScreen(ExchangeScreen))
		{
			return false;
		}
		Screens.MakeExchange(*Player()->AsPlayer());
		return true;
	}

	bool FRefinedObjects::AskAtticMenu() { return AskScreen(AtticMenuScreen); }

	bool FRefinedObjects::AskShelf() { return AskScreen(ShelfScreen); }

	bool FRefinedObjects::AskArchive(bool bBack)
	{
		if (Archive == nullptr || !AskScreen(ArchiveScreen))
		{
			return false;
		}
		StageMenu.bArchiveBack = bBack;
		return true;
	}

	bool FRefinedObjects::AskTextPage(int32 Entry)
	{
		if (!AskScreen(TextPageScreen))
		{
			return false;
		}
		StageMenu.TextEntry = Entry;
		return true;
	}

	bool FRefinedObjects::AskCheckPoints() { return AskScreen(CheckPointScreen); }

	bool FRefinedObjects::HasItemBox() const
	{
		return std::ranges::any_of(List, [](FRefinedObject* Object)
		{
			const FRefinedNpc* Npc = Object->AsNpc();
			return Npc != nullptr && Npc->Kind() == ItemBoxKind && !Object->Ended();
		});
	}

	bool FRefinedObjects::HoldsUpReward() const
	{
		const FRefinedObject* Found = Player();
		return Found != nullptr && static_cast<const FRefinedPlayer*>(Found)->HoldsUpReward();
	}

	void FRefinedObjects::OpenAskedScreen()
	{
		switch (StageMenu.Screen)
		{
		case QuestionScreen: Screens.Question.Ask(StageMenu.Message); return;
		case CookScreen: Screens.Cook.Ask(StageMenu.Table); return;
		case ShopScreen: Screens.Shop->Open(); return;
		case ExchangeScreen: Screens.Exchange->Open(); return;
		case FRefinedPlayer::KeyScreen: Screens.Keys->Open(); return;
		case MapScreen: Screens.Map.AskExit(Exits->MapStage().Fields->Pos, StageMenu.Asking->Portal->PortalType); return;
		case CheckPointScreen: Screens.CheckPoints.Open(); return;
		case PauseScreen: Screens.Pause.OpenOn(std::exchange(StageMenu.PauseStart, 0)); return;
		case SkillMenuScreen: Screens.SkillMenu.Open(); return;
		case AtticMenuScreen:
			StageMenu.AtticAnswer = FSimpleMenu::NoAnswer;
			Screens.AtticMenu.OpenFor(StageMenu.AtticAnswer);
			return;
		case ShelfScreen: Screens.OpenShelf({}); return;
		case TextPageScreen: Screens.OpenTextPage(StageMenu.TextEntry); return;
		case ArchiveScreen: Screens.OpenArchive(*Archive, FArchiveScreen::EFrom::Attic, StageMenu.bArchiveBack); return;
		default: Screens.Menu.Open(); return;
		}
	}

	bool FRefinedObjects::MenuAsked() const
	{
		return StageMenu.Sequence.Steps()[0] == MenuUp || StageMenu.Screen != -1;
	}

	bool FRefinedObjects::AskedScreenShut() const
	{
		switch (StageMenu.Screen)
		{
		case QuestionScreen: return Screens.Question.Closed();
		case CookScreen: return Screens.Cook.Closed();
		// Shut, or ended by the merchant.
		case ShopScreen: return Screens.Shop == nullptr || Screens.Shop->Closed();
		case ExchangeScreen: return Screens.Exchange == nullptr || Screens.Exchange->Closed();
		// Shut, or gone with the key held up.
		case FRefinedPlayer::KeyScreen: return Screens.Keys == nullptr || Screens.Keys->Closed();
		case MapScreen: return Screens.Map.Closed();
		case CheckPointScreen: return Screens.CheckPoints.Closed();
		case PauseScreen: return Screens.Pause.Closed();
		case SkillMenuScreen: return Screens.SkillMenu.Closed();
		case AtticMenuScreen: return Screens.AtticMenu.Closed();
		case ShelfScreen: return Screens.Shelf == nullptr;
		case TextPageScreen: return Screens.TextPage == nullptr;
		case ArchiveScreen: return Screens.Archive == nullptr;
		default: return Screens.Menu.Closed();
		}
	}

	void FRefinedObjects::HoldForMenu(bool bHold, bool bWhole)
	{
		// What is about as the hold begins stands until it ends: every body but the player (hers too under a question),
		// what each carries, the stage's effects. What is made meanwhile runs.
		StageMenu.bHeld = bHold;
		StageMenu.bWhole = bWhole;
		for (FRefinedObject* Object : List)
		{
			Object->bHeldForMenu = bHold && (bWhole || !Object->IsPlayer());
			Object->HoldEffectsForMenu(bHold);
		}
		StageEffects.HoldForMenu(bHold);
		Screens.HoldForMenu(bHold, StageMenu.Sequence.Steps()[0] == MenuUp && (StageMenu.Screen == SkillMenuScreen || StageMenu.Screen == QuestionScreen));
		if (Heard != nullptr)
		{
			Heard->PauseEffects(bHold);
		}
	}

	bool FRefinedObjects::ScreenOver() const
	{
		const std::array<uint16, 4>& Steps = StageMenu.Sequence.Steps();
		return Steps[0] == MenuUp || Steps[0] == StageStep::Question || (Steps[0] == Play && Steps[1] == MessageUp);
	}

	void FRefinedObjects::DropScreenPresses()
	{
		if (MenuInputs != nullptr && Settings.Options.Port.Mends(EPortFix::MenuPresses))
		{
			MenuInputs->DropPresses(StageMenu.UpFor);
		}
	}

	void FRefinedObjects::StageMenuLogic()
	{
		if (MenuInputs == nullptr)
		{
			return;
		}
		FRefinedObject* Found = Player();
		if (Found == nullptr)
		{
			return;
		}
		auto& StagePlayer = static_cast<FRefinedPlayer&>(*Found);
		StageMenu.UpFor = ScreenOver() ? StageMenu.UpFor + 1 : 0;
		const int32 Up = StageMenu.Screen;
		StageMenu.Sequence.Update([this, &StagePlayer](ESequencePhase Phase)
		{
			return Phase != ESequencePhase::Step || StageMenuStep(StagePlayer);
		});
		// The press that took an item goes on into its use, and the one that ordered a dish into its cooking.
		if (0 < StageMenu.UpFor && !ScreenOver() && Up != FRefinedPlayer::RingScreen && Up != FRefinedPlayer::KeyScreen
			&& Up != CookScreen)
		{
			DropScreenPresses();
		}
		Playing = StageMenu.Sequence.Steps()[0] == Play;
		FellLeftBehind();
		if (Played != nullptr)
		{
			Played->Step(MusicBattle());
		}
	}

	void FRefinedObjects::WinHere()
	{
		bWonHere = true;
		if (FRefinedObject* Winner = Player(); Winner != nullptr && BattleDelayed)
		{
			Winner->ObjectFlags[0] |= ObjectFlags::Object::Twenty;
		}
	}

	void FRefinedObjects::FellLeftBehind()
	{
		if (!bWonHere)
		{
			return;
		}
		// What a fall leaves behind joins the list: only what was there is looked at.
		for (std::size_t Index = 0, Count = List.size(); Index < Count; ++Index)
		{
			FRefinedObject& Body = *List[Index];
			if (Body.bArranged && Body.bAppeared && Body.HitPoints != 0 && (Body.ObjectFlags[0] & ObjectFlags::Object::Twenty) == 0)
			{
				// A foe falls, a shot goes.
				if (Body.AsShot() != nullptr)
				{
					static_cast<FRefinedShot&>(Body).GoUnlessGoing();
				}
				else
				{
					Body.TakeFinalBlow();
				}
			}
		}
	}

	bool FRefinedObjects::StageMenuStep(FRefinedPlayer& StagePlayer)
	{
		FTaskSequence& Sequence = StageMenu.Sequence;
		if (Sequence.Steps()[0] == Play)
		{
			if (!bStageOpened)
			{
				OpenStage();
			}
			// A message up over the play holds the whole stage until it has gone.
			const bool bMessage = Screens.Message.HoldsStage();
			if (bMessage || Sequence.Steps()[1] == MessageUp)
			{
				if (bMessage != StageMenu.bHeld)
				{
					HoldForMenu(bMessage, bMessage);
					Sequence.SetStep(1, bMessage ? MessageUp : Underway);
				}
				return true;
			}
			// While a battle won closes she is let do nothing but move about.
			if (ClosesBattle())
			{
				return true;
			}
			if (StageMenu.Screen != -1)
			{
				// A question or a cook's menu, asked the frame before.
				Sequence.SetStep(0, MenuUp);
				return true;
			}
			// With a find to hold up, or in her finishing art, she opens nothing and speaks to no one.
			if (StagePlayer.HoldsUpReward() || StagePlayer.HoldsForArt())
			{
				return true;
			}
			// Where cross takes, what it takes is no jump too.
			const auto Taken = [this]
			{
				if (Settings.Options.Port.TakesByCross(Settings.OwnWays))
				{
					MenuInputs->Suppress(ELogicalInput::Jump);
				}
				return true;
			};
			if (!StagePlayer.InScene() && StagePlayer.ItemInHand() == nullptr && TakeExit(StagePlayer))
			{
				return Taken();
			}
			if (StageMenu.Asking && StagePlayer.HitPoints != 0)
			{
				Sequence.SetStep(0, StageStep::Question);
				return true;
			}
			if (MayTurnTo(StagePlayer))
			{
				if (Conversations != nullptr && !Lessons.ShutsTalk() && Conversations->Poll(StagePlayer, *MenuInputs))
				{
					return Taken();
				}
				if (StagePlayer.PressSwitch(*MenuInputs))
				{
					return true;
				}
			}
			// The screen her ring action asks for, in a round (the stage manager opens none without one): the item
			// menu's, or the keys'.
			if (Attic != nullptr && Attic->Opened)
			{
				LeaveRound(FStageLeaving::EWay::Book);
				return true;
			}
			const int32 Asked = StagePlayer.AskedScreen();
			if (Settings.Round == 0 || StageMenu.bHeld || Lessons.ShutsScreens())
			{
				return true;
			}
			if (Asked == -1)
			{
				// The pause button opens the pause menu, unless the lesson keeps it shut or the map offers its check points.
				if (MenuInputs->Pressed(ELogicalInput::Pause) && !Lessons.ShutsPause() && !Screens.Map.OffersCheckPoints())
				{
					StageMenu.Screen = PauseScreen;
					Sequence.SetStep(0, MenuUp);
					return true;
				}
				// L1 held brings up the skill menu, while she may use a skill she has learned.
				if (MenuInputs->Held(ELogicalInput::L1Held) && StagePlayer.OffersSkillMenu())
				{
					StageMenu.Screen = SkillMenuScreen;
					Sequence.SetStep(0, MenuUp);
					return true;
				}
				ToggleMap();
				return true;
			}
			if (Asked == FRefinedPlayer::KeyScreen)
			{
				Screens.MakeKeys(Settings.RoundKeys);
			}
			StageMenu.Screen = Asked;
			Sequence.SetStep(0, MenuUp);
			return true;
		}
		switch (Sequence.Steps()[0])
		{
		case StageStep::Question: ExitQuestionStep(); return true;
		case StageStep::RoundChange:
		case StageStep::StageChange: ChangeStep(); return true;
		case MenuUp: break;
		default: return true;
		}
		switch (Sequence.Steps()[1])
		{
		case Begun:
			Sequence.OnEntry(1, true);
			Sequence.NextStep(1);
			break;
		case Holding:
			// The stage held as the item menu holds it: everything but her, the camera and the interface; or whole, under a
			// question or an item box. A cook's menu and a merchant's shop hold none of it.
			Sequence.OnEntry(1, true);
			Screens.bUnderMenu = true;
			if (StageMenu.Screen != CookScreen && StageMenu.Screen != ShopScreen)
			{
				constexpr std::array Whole{QuestionScreen, ExchangeScreen, MapScreen, CheckPointScreen, PauseScreen, SkillMenuScreen,
					AtticMenuScreen, ShelfScreen, TextPageScreen, ArchiveScreen};
				HoldForMenu(true, std::ranges::find(Whole, StageMenu.Screen) != Whole.end());
			}
			Sequence.SetStep(1, ScreenUp);
			break;
		case ScreenUp:
			if (Sequence.OnEntry(1, true))
			{
				OpenAskedScreen();
			}
			if (AskedScreenShut())
			{
				// Shut again: play goes on, or she leaves by the way out she took, for the check point she chose, or as the
				// pause menu was answered.
				Sequence.SetStep(0, Play);
				HoldForMenu(false, false);
				Screens.bUnderMenu = false;
				const bool bLeaves = StageMenu.Screen == MapScreen && Screens.Map.Taken();
				const std::optional<uint16> Chosen = StageMenu.Screen == CheckPointScreen ? Screens.CheckPoints.Chosen()
					: std::nullopt;
				const int32 Answered = StageMenu.Screen == PauseScreen ? Screens.Pause.Answered()
					: StageMenu.Screen == AtticMenuScreen ? StageMenu.AtticAnswer
					: StageMenu.Screen == ArchiveScreen && Archive->bAsked ? FSimpleMenu::ArchivedScene : FSimpleMenu::NoAnswer;
				StageMenu.Screen = -1;
				if (const std::optional<FStageExit> Exit = std::exchange(StageMenu.Asking, std::nullopt); Exit && bLeaves)
				{
					Leave(*Exit);
				}
				else if (Chosen)
				{
					Travel(*Chosen);
				}
				else
				{
					LeaveAsAnswered(Answered);
				}
			}
			break;
		default:
			break;
		}
		return true;
	}
}
