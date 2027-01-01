#include "Presentation/Interface/TimedWidget.h"

#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 FadesOutOver = 60;
		/** How long she is at her items before the windows stay up for them. */
		constexpr uint32 KeepsAfter = 20;
		/** The round the lessons have of their own. */
		constexpr int32 LessonsRound = 12;
	}

	FCockpitFrame::FCockpitFrame(const FRefinedPlayer& InPlayer, const FRefinedObjects& InObjects,
		const FStageScreens& InScreens)
		: Player(InPlayer), Objects(InObjects), Screens(InScreens),
		bBattle(std::ranges::any_of(InObjects.Objects(), [](const FRefinedObject* Object) { return Object->TakesPart(); }))
	{
	}

	bool AtHerItems(const FRefinedPlayer& Player)
	{
		return Player.Action() == PlayerAction::ItemAction || Player.Action() == PlayerAction::ItemRing;
	}

	void FTimedWidget::StartAsleep()
	{
		Colour.FadeAlphaTo(0, 0);
		FramesLeft = 0;
	}

	bool FTimedWidget::KeptForItems(const FCockpitFrame& Frame) const
	{
		return bStaysForItems && KeepsAfter <= Frame.Player.Steps().Ages()[0] && AtHerItems(Frame.Player);
	}

	bool FTimedWidget::ShownByPlay(const FCockpitFrame& Frame)
	{
		if (Frame.Objects.Lessons.Running() != nullptr || Frame.Objects.Settings.Round == LessonsRound)
		{
			return true;
		}
		if (!Frame.Screens.Results.Closed() || Frame.Player.InScene())
		{
			return false;
		}
		const uint16 Action = Frame.Player.Action();
		if (KeptForItems(Frame) || Action == PlayerAction::Walk || Action == PlayerAction::GroundAttack)
		{
			Wake();
			return true;
		}
		if (SeenAction != Action)
		{
			SeenAction = Action;
			Wake();
		}
		if (Frame.bBattle)
		{
			Wake();
			return true;
		}
		return Awake();
	}

	void FTimedWidget::Follow(bool bShown, int32 InOver)
	{
		if (bShown)
		{
			FadeIn(InOver);
		}
		else if (!Colour.Fading())
		{
			FadeOut(FadesOutOver);
		}
	}

	void FTimedWidget::StepOwn() { FramesLeft = std::max(FramesLeft - 1, 0); }
}
