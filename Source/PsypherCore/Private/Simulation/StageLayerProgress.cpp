#include "Simulation/StageLayers.h"

#include <algorithm>
#include <bit>
#include <set>

namespace Psypher
{
	bool FStageProgress::Remembers(int32 Key) const
	{
		if (!Key) { return false; }
		for (int32 Stored : RoundItems)
		{
			if (!Stored) { break; }
			if (Stored == Key) { return true; }
		}
		return false;
	}

	void FStageProgress::Remember(const FStageLayerChange& Change)
	{
		if (Change.SaveFlag != 0xffff) { Flags.set(Change.SaveFlag); }
		if (!Change.RememberKey) { return; }
		for (auto& Stored : RoundItems)
		{
			if (Stored == Change.RememberKey) { return; }
			if (!Stored) { Stored = Change.RememberKey; return; }
		}
	}

	int32 FStageLayers::RuleSibling(int32 Index, bool Forward) const
	{
		const auto& N = Nodes[Index];
		const int32 I = Forward ? N.End : N.Previous;
		return I && I < Nodes[N.Parent].End && Nodes[I].Definition->Kind == EItemKind::AI ? I : 0;
	}

	void FStageLayers::FireRule(int32 Index, bool Restoring, FStageProgress& Progress, const FStageLayerNotify& OnChange)
	{
		auto& N = Nodes[Index];
		const auto& Rule = std::get<FAIFields>(N.Definition->Fields);
		N.Triggered = false;
		const int32 Target = N.ActionTarget;
		if (Rule.Action == 6)
		{
			if (Rule.ActionParamStr0 == "belt-off") { BeltOn = false; }
			if (Rule.ActionParamStr0 == "belt-l") { BeltVelocity = -10; BeltOn = true; }
			if (Rule.ActionParamStr0 == "belt-r") { BeltVelocity = 10; BeltOn = true; }
		}
		else if (Target)
		{
			auto& T = Nodes[Target];
			switch (Rule.Action)
			{
			case 1: case 2:
				if (T.Definition->Kind == EItemKind::Sprite)
				{
					uint32 Base = Rule.Action == 1 ? static_cast<uint32>(T.Runtime.Animation) : 0;
					T.Runtime.Animation = std::bit_cast<int32>(Base + static_cast<uint32>(Rule.ActionParam0));
					T.Runtime.StepOffscreen = true;
					T.Runtime.PlacementDirty = true;
					if (OnChange) { OnChange({Target, EStageLayerEvent::Refresh, T.Runtime.Animation, T.Runtime.EndPose}); }
				}
				break;
			case 3: case 4:
				if (T.Definition->Kind == EItemKind::Layer)
				{
					auto Change = Rule.Action == 3 ? Advance(Target, Rule.ActionParam0, Restoring, OnChange)
						: Select(Target, Rule.ActionParam0, Restoring, OnChange);
					Progress.Remember(Change);
				}
				break;
			case 5:
				if (T.Definition->Kind == EItemKind::Portal)
				{
					T.Runtime.PortalHidden = Rule.ActionParam0 == 0;
				}
				break;
			}
		}
		++N.Runtime.RuleStep;
		const int32 Next = RuleSibling(Index, true);
		if (Next && std::get<FAIFields>(Nodes[Next].Definition->Fields).AndOr) { return; }
		for (int32 I = Index; std::get<FAIFields>(Nodes[I].Definition->Fields).AndOr;)
		{
			I = RuleSibling(I, false);
			if (!I) { break; }
			FireRule(I, false, Progress, OnChange);
		}
	}

	bool FStageLayers::RuleReady(int32 Index) const
	{
		const auto& N = Nodes[Index];
		const auto& Parent = Nodes[N.Parent];
		return N.Runtime.RuleStep == 0 && (Parent.Definition->Kind != EItemKind::AI || Parent.Runtime.RuleStep == 1);
	}

	void FStageLayers::CheckRule(int32 Index, bool Condition, bool Restoring, FStageProgress& Progress,
		const FStageLayerNotify& OnChange)
	{
		auto& N = Nodes[Index];
		N.Triggered = Condition;
		const int32 Next = RuleSibling(Index, true);
		if (Next && std::get<FAIFields>(Nodes[Next].Definition->Fields).AndOr) { return; }

		uint8 Join = std::get<FAIFields>(N.Definition->Fields).AndOr;
		for (int32 I = Index, Count = 0; Join && I && Count <= 10; ++Count)
		{
			const auto& Prior = Nodes[I];
			const uint8 Op = std::get<FAIFields>(Prior.Definition->Fields).AndOr;
			if (Op) { Join = Op; }
			if (Join == 1 && !Prior.Triggered) { return; }
			if (Join == 2 && Prior.Triggered) { Condition = true; break; }
			I = RuleSibling(I, false);
		}
		if (Condition) { FireRule(Index, Restoring, Progress, OnChange); }
	}

	bool FStageLayers::ReplayLayer(int32 Index, FStageProgress& Progress, const FStageLayerNotify& OnChange)
	{
		const auto& Layer = Nodes[Index];
		if (Layer.Runtime.State < 0) { return true; }
		std::set<std::vector<int32>> Seen;
		for (;;)
		{
			const int16 Before = Layer.Runtime.State;
			for (int32 I = Index + 1; I < Layer.End; ++I)
			{
				if (Nodes[I].Definition->Kind == EItemKind::AI && !Nodes[I].Runtime.LayerHidden && RuleReady(I))
				{
					CheckRule(I, true, true, Progress, OnChange);
				}
			}
			if (Before == Layer.Runtime.State) { return true; }
			// Only selections, visibility and rule gates can affect another forced pass.
			std::vector<int32> Gates;
			for (const auto& N : Nodes)
			{
				if (!N.Definition) { continue; }
				if (N.Definition->Kind == EItemKind::Layer)
				{
					Gates.push_back(N.Runtime.State);
					Gates.push_back(static_cast<int32>(N.Runtime.Branch) * 4 +
						static_cast<int32>(N.Runtime.LayerHidden) * 2 + static_cast<int32>(N.Runtime.Selected));
				}
				if (N.Definition->Kind == EItemKind::AI)
				{
					Gates.push_back(static_cast<int32>(std::min(N.Runtime.RuleStep, 2u)) * 4 +
						static_cast<int32>(N.Runtime.LayerHidden) * 2 + static_cast<int32>(N.Triggered));
				}
			}
			if (!Seen.insert(std::move(Gates)).second) { return false; }
		}
	}

	TResult<std::vector<FStageLayerEvent>> FStageLayers::Restore(FStageProgress& Progress)
	{
		auto Restored = *this;
		auto Saved = Progress;
		std::vector<FStageLayerEvent> Events;
		const FStageLayerNotify Collect = [&](FStageLayerEvent E) { Events.push_back(E); };
		for (int32 I = 2; I < static_cast<int32>(Nodes.size()); ++I)
		{
			auto& N = Restored.Nodes[I];
			const auto* Layer = std::get_if<FLayerFields>(&N.Definition->Fields);
			if (Layer && N.Runtime.State != Layer->OrgStateNo)
			{
				N.Runtime.State = Layer->OrgStateNo;
				Restored.ApplyBranches(I, Collect);
			}
		}
		for (int32 I = 2; I < static_cast<int32>(Nodes.size()); ++I)
		{
			auto& N = Restored.Nodes[I];
			const auto Kind = N.Definition->Kind;
			if (Kind != EItemKind::Layer && Kind != EItemKind::StageCharacter) { continue; }
			if ((N.Runtime.SaveFlag == 0xffff || !Saved.Flags.test(N.Runtime.SaveFlag)) && !Saved.Remembers(PersistedKey(I))) { continue; }
			if (Kind == EItemKind::StageCharacter) { N.Runtime.Destroyed = true; }
			else if (!Restored.ReplayLayer(I, Saved, Collect)) { return MakeError("Stage layer cycles while restoring saved state"); }
		}
		*this = std::move(Restored);
		Progress = std::move(Saved);
		return Events;
	}
}
