#include "Simulation/Interface/Hints.h"

#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Props/Mandragora.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		/** How near she must be, across. */
		constexpr std::size_t NearEnough = 5875;
		/** It stands this far above its place, its own height. */
		constexpr float OwnHeight = 32.0f;

		/** Its coming, its standing and its going: over a thing, and over her or an exit. */
		namespace Pose
		{
			constexpr int32 ComesOverBody = 849, OverThing = 850, GoesFromBody = 851;
			constexpr int32 Comes = 846, Stands = 847, Goes = 848;
		}
	}

	FHintBubble::FHintBubble(uint32 InSerial, int32 InNumber, const FRefinedObject& Over, float InHeight)
		: Serial(InSerial), Number(InNumber), OverBody(&Over), Height(InHeight), bOnBody(true)
	{
	}

	FHintBubble::FHintBubble(uint32 InSerial, int32 InNumber, const FStageExit& Over, float InHeight)
		: Serial(InSerial), Number(InNumber), OverExit(&Over), Height(InHeight)
	{
	}

	std::optional<std::array<float, 2>> FHintBubble::Place() const
	{
		if (OverBody == nullptr && OverExit == nullptr)
		{
			return std::nullopt;
		}
		const std::array<float, 2> At = OverBody != nullptr ? OverBody->Body.Motion.Position : OverExit->Portal->CheckPos;
		return std::array{At[0], At[1] + Height - OwnHeight};
	}

	void FHintBubble::Forget(const FRefinedObject& Gone)
	{
		if (OverBody == &Gone)
		{
			OverBody = nullptr;
		}
	}

	bool FHintBubble::SheIsNear(const FScreenFrame& Frame) const
	{
		if (OverBody == nullptr && OverExit == nullptr)
		{
			return true;
		}
		const float Place = OverBody != nullptr ? OverBody->Body.Motion.Position[0] : OverExit->Portal->CheckPos[0];
		const float Hers = Frame.Player.Body.Motion.Position[0];
		const float Reach = Frame.Objects.Parameters().Float(NearEnough) * (Frame.Objects.InLesson() ? 2.0f : 1.0f);
		return std::fabs(StagePlaces::NearerX(&Frame.Objects.Stage(), Hers, Place) - Hers) <= Reach;
	}

	bool FHintBubble::Done(const FScreenFrame& Frame) const
	{
		switch (Number)
		{
		case HintNumber::Chest: return OverBody != nullptr && OverBody->Action() == ObjectAction::Death;
		case HintNumber::Mandragora: return OverBody != nullptr && OverBody->IsMandragora()
			&& !static_cast<const FMandragora*>(OverBody)->IsBuried();
		case HintNumber::Fruit: return OverBody != nullptr && OverBody->IsWorldItem()
			&& static_cast<const FWorldItem*>(OverBody)->FruitTaken();
		case HintNumber::WildRose: return std::ranges::any_of(Frame.Objects.Objects(), [](const FRefinedObject* Object)
			{
				return Object->IsPlantedSeed() && !Object->RefusesPhozons();
			});
		case HintNumber::Butterfly: return Frame.Player.Action() == PlayerAction::Absorb && 2 < Frame.Player.Steps().Steps()[1];
		case HintNumber::CheckPoint: return !Frame.Screens.CheckPoints.Closed();
		default: return false;
		}
	}

	void FHintBubble::WhileClosed(FScreenFrame& Frame)
	{
		const bool bShut = OverExit != nullptr && Frame.Objects.Encounter != nullptr && Frame.Objects.Encounter->State().HoldsDoors();
		if (bOnBody && OverBody == nullptr)
		{
			End();
		}
		else if (!bShut && SheIsNear(Frame))
		{
			Open();
		}
	}

	void FHintBubble::WhileOpening(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Restart(OverBody != nullptr ? Pose::ComesOverBody : Pose::Comes, 1.0f);
		}
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FHintBubble::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(OverBody != nullptr && !OverBody->IsPlayer() ? Pose::OverThing : Pose::Stands);
		}
		if ((bOnBody && (OverBody == nullptr || OverBody->HitPoints == 0)) || !SheIsNear(Frame))
		{
			Close();
		}
		// A lesson's hints tell for the lesson alone: nothing is kept of them.
		const bool bLesson = Frame.Objects.InLesson();
		if (bLesson || !FHints::Told(Frame.Player, Number))
		{
			if (!Done(Frame))
			{
				return;
			}
			if (!bLesson)
			{
				Frame.Objects.Hints.MarkTold(Frame.Player, Number);
			}
		}
		OverBody = nullptr;
		OverExit = nullptr;
		bOnBody = false;
		Close();
	}

	void FHintBubble::WhileClosing(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(bOnBody ? Pose::GoesFromBody : Pose::Goes);
		}
		if (!Panel.Marked())
		{
			return;
		}
		// Over a thing that is still there it comes again.
		if (OverBody == nullptr || OverBody->HitPoints == 0 || OverBody->IsPlayer())
		{
			End();
			return;
		}
		Sequence.SetStep(0, ScreenStep::Closed);
	}
}
