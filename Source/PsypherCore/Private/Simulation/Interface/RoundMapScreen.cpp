#include "Simulation/Interface/RoundMapScreen.h"

#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <limits>

namespace Psypher
{
	namespace
	{
		/** A glance fades once she has moved so many frames, by so much a frame. */
		constexpr int32 GlanceFrames = 26;
		constexpr float GlanceFade = 0.075f;
		/** The right stick moves the map by so much of its push a frame. */
		constexpr float StickPace = -1.5f, StickScale = 6.0f;
	}

	void FRoundMapScreen::AskExit(std::array<float, 2> InMiddle, int32 InKind)
	{
		Kind = InKind;
		bTaken = false;
		Ask(EUse::Exit, InMiddle);
	}

	void FRoundMapScreen::Show(std::array<float, 2> InMiddle) { Ask(EUse::Shown, InMiddle); }

	void FRoundMapScreen::Glance(std::array<float, 2> InMiddle) { Ask(EUse::Glanced, InMiddle); }

	void FRoundMapScreen::Ask(EUse InUse, std::array<float, 2> InMiddle)
	{
		At = InMiddle;
		Asked = InUse;
		// Up already, it goes on as what it is asked for now.
		if (Used != EUse::None)
		{
			Begin();
			return;
		}
		Open();
	}

	void FRoundMapScreen::Begin()
	{
		bWent = bOffers = false;
		Alpha = 1.0f;
		Waited = 0;
		Used = Asked;
	}

	void FRoundMapScreen::WhileOpening(FScreenFrame&)
	{
		Begin();
		Sequence.SetStep(0, ScreenStep::Running);
	}

	void FRoundMapScreen::WhileRunning(FScreenFrame& Frame)
	{
		RunUse(Frame);
		// The right stick moves it about; she standing, or the stick pushed, keeps a glance up.
		const std::array<float, 2>& Stick = Frame.Inputs.RightPushed();
		const std::array<float, 2> Move{Stick[0] * StickPace, Stick[1] * StickPace};
		if (std::numeric_limits<float>::epsilon() <= Move[0] * Move[0] + Move[1] * Move[1]
			|| Frame.Player.Action() == PlayerAction::Idle)
		{
			At = {At[0] - Move[0] * StickScale, At[1] - Move[1] * StickScale};
			if (Used == EUse::Glanced)
			{
				Alpha = 1.0f;
				Waited = 0;
			}
		}
	}

	void FRoundMapScreen::RunUse(FScreenFrame& Frame)
	{
		if (Used != EUse::Exit)
		{
			const FRefinedObjects& Objects = Frame.Objects;
			bOffers = Objects.Exits != nullptr && Objects.Exits->bKnewCheckPoints && !Objects.Lessons.OnOwnRound()
				&& (Objects.Encounter == nullptr || !Objects.Encounter->State().HoldsDoors());
			if (bOffers && Frame.Pressed(ELogicalInput::MenuEquip))
			{
				bWent = true;
				Close();
				Frame.Objects.AskCheckPoints();
				return;
			}
			// A glance faded away, a find to hold up, a scene or her finishing art sends it away.
			const bool bFaded = Used == EUse::Glanced && GlanceFrames <= ++Waited && (Alpha -= GlanceFade) < 0.0f;
			if (bFaded || Frame.Player.HoldsUpReward() || Frame.Player.InScene() || Frame.Player.InFinishingArt())
			{
				Close();
			}
			return;
		}
		if (!Frame.Held(ELogicalInput::MenuUp) && !Frame.Held(ELogicalInput::Right) && !Frame.Held(ELogicalInput::Left))
		{
			Close();
		}
		else if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			bTaken = true;
			Close();
		}
	}

	void FRoundMapScreen::WhileClosing(FScreenFrame&)
	{
		Used = EUse::None;
		Sequence.SetStep(0, ScreenStep::Closed);
	}
}
