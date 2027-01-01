#include "Simulation/StageLayers.h"
#include "Simulation/StageFloors.h"
#include "Simulation/Sprites/Sprite.h"

#include <algorithm>

namespace Psypher
{
	void FStageLayers::BindRule(int32 Index)
	{
		auto& N = Nodes[Index];
		const auto& Rule = std::get<FAIFields>(N.Definition->Fields);
		N.ActionTarget = Find(Rule.ActionLabel);
		if ((Rule.Action == 3 || Rule.Action == 4) && Rule.ActionLabel.empty())
		{
			for (int32 I = N.Parent; I; I = Nodes[I].Parent)
			{
				if (Nodes[I].Definition->Kind == EItemKind::Layer && Nodes[I].BranchCount)
				{
					N.ActionTarget = I;
					break;
				}
			}
		}
		const int32 Target = Find(Rule.TriggerLabel);
		if (!Target || Rule.Trigger <= 0 || Rule.Trigger > 10) { return; }
		constexpr std::array<int32, 11> Kinds{0,10,8,9,0,11,15,9,9,0,0};
		const int32 Kind = Kinds[Rule.Trigger];
		if (!Kind || static_cast<int32>(Nodes[Target].Definition->Kind) == Kind) { N.TriggerTarget = Target; }
	}

	bool FStageLayers::RuleCondition(int32 Index, const FStageRuleInputs& Inputs) const
	{
		const auto& N = Nodes[Index];
		const auto& Rule = std::get<FAIFields>(N.Definition->Fields);
		const int32 Param = Rule.TriggerParam0;
		switch (Rule.Trigger)
		{
		case 0: return true;
		case 4: return N.Runtime.RuleTicks >= static_cast<uint32>(Param);
		case 9:
		{
			const int32 Last = Param == 354 ? 359 : Param;
			const bool Equipped = std::any_of(Inputs.Equipment.begin(), Inputs.Equipment.end(),
				[&](const auto& Slot) { return Slot && Param <= *Slot && *Slot <= Last; });
			return Equipped == (Rule.TriggerParam1 != 0);
		}
		case 10: return Inputs.PlayerFlag6 == (Param != 0);
		default: break;
		}
		if (!N.TriggerTarget) { return false; }
		if (Rule.Trigger == 7 || Rule.Trigger == 8) { return N.Runtime.InteractionRequested; }
		if (Rule.Trigger == 2 && Inputs.Floors) { return Inputs.Floors->IsOccupied(N.TriggerTarget) == (Param == 0); }
		const auto Target = Inputs.ReadTarget ? Inputs.ReadTarget(N.TriggerTarget) : FStageRuleTarget{};
		switch (Rule.Trigger)
		{
		case 1: return Target.CameraEventEntered;
		case 2: return Target.FloorOccupied == (Param == 0);
		case 3:
		{
			const auto& S = Nodes[N.TriggerTarget].Runtime;
			return !S.PlacementDirty && !Target.SpriteDirty && S.Active() && Target.Sprite &&
				((Target.Sprite->Flags & Simulation::SpriteFlags::Marked) || Target.Sprite->MainTrackTurnedBack());
		}
		case 5: return Target.PortalLinked == (Param != 0);
		case 6: return !Target.CharacterPresent || Target.CharacterLife == 0 || Target.CharacterAction == 100;
		default: return false;
		}
	}

	void FStageLayers::StepRules(const FStageRuleInputs& Inputs, FStageProgress& Progress, const FStageLayerNotify& OnChange)
	{
		for (int32 I : Rules)
		{
			const auto& N = Nodes[I];
			if (N.Runtime.Active() && RuleReady(I))
			{
				CheckRule(I, RuleCondition(I, Inputs), false, Progress, OnChange);
			}
		}
	}

	void FStageLayers::AdvanceRuleTimers()
	{
		for (int32 I : Rules)
		{
			auto& N = Nodes[I];
			if (!N.Runtime.Active()) { continue; }
			const auto& Parent = Nodes[N.Parent];
			if (Parent.Definition->Kind != EItemKind::AI || Parent.Runtime.RuleStep == 1) { ++N.Runtime.RuleTicks; }
		}
	}

	void FStageLayers::RequestInteraction(int32 Index)
	{
		if (!Item(Index)) { return; }
		const auto* Rule = std::get_if<FAIFields>(&Nodes[Index].Definition->Fields);
		if (Rule && (Rule->Trigger == 7 || Rule->Trigger == 8)) { Nodes[Index].Runtime.InteractionRequested = true; }
	}

	void FStageLayers::SceneryPrepared(int32 Index)
	{
		if (Item(Index) && Nodes[Index].Definition->Kind == EItemKind::Sprite) { Nodes[Index].Runtime.PlacementDirty = false; }
	}
}
