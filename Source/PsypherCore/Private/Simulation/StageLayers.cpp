#include "Simulation/StageLayers.h"

#include <algorithm>
#include <bit>

namespace Psypher
{
	FStageLayers::FStageLayers(const FItemTree& Stage, const FMapStageFields* Map, uint32 MapSibling)
		: StageTree(&Stage), MapBase((MapSibling + 1) * 10000u), Nodes(1)
	{
		Add(Stage.Root, 0);
		for (int32 I : Rules) { BindRule(I); }
		for (int32 I = 2; I < static_cast<int32>(Nodes.size()); ++I)
		{
			auto& N = Nodes[I];
			if (const auto* Layer = std::get_if<FLayerFields>(&N.Definition->Fields))
			{
				ApplyBranches(I, {});
				if (N.Runtime.State != Layer->OrgStateNo)
				{
					N.Runtime.State = Layer->OrgStateNo;
					ApplyBranches(I, {});
				}
			}
		}
		for (int32 I = 2; I < static_cast<int32>(Nodes.size()); ++I)
		{
			if (Nodes[I].Definition->Kind == EItemKind::Layer) { ApplyBranches(I, {}); }
		}
		for (int32 I = 2; I < static_cast<int32>(Nodes.size()); ++I)
		{
			if (Nodes[I].Definition->Kind == EItemKind::Layer) { Notify(I, EStageLayerEvent::Refresh, {}); }
		}
		SetDisplayGroups(Map ? Map->StageDispFlag : 0xffff);
		if (Map)
		{
			for (const auto& Flag : Map->StateFlags)
			{
				if (Flag.StateFlagIndex == 0xffff) { continue; }
				const int32 I = Find(Flag.StateFlagLabel);
				if (I && (Nodes[I].Definition->Kind == EItemKind::Layer || Nodes[I].Definition->Kind == EItemKind::StageCharacter))
				{
					Nodes[I].Runtime.SaveFlag = Flag.StateFlagIndex;
				}
			}
		}
	}

	void FStageLayers::Add(const FItem& Item, int32 Parent)
	{
		const int32 Index = static_cast<int32>(Nodes.size());
		auto& N = Nodes.emplace_back();
		N.Definition = &Item;
		N.Parent = Parent;
		if (Item.Kind == EItemKind::AI) { Rules.push_back(Index); }
		if (const auto* Sprite = std::get_if<FSpriteFields>(&Item.Fields)) { N.Runtime.Animation = Sprite->Sprite.Anime; }
		if (const auto* Portal = std::get_if<FPortalFields>(&Item.Fields)) { N.Runtime.PortalHidden = Portal->PortalHide; }
		int32 Previous = 0;
		for (const auto& Child : Item.Children)
		{
			if (Child.Kind == EItemKind::Layer) { ++Nodes[Index].BranchCount; }
			const int32 ChildIndex = static_cast<int32>(Nodes.size());
			Add(Child, Index);
			Nodes[ChildIndex].Previous = Previous;
			Previous = ChildIndex;
		}
		Nodes[Index].End = static_cast<int32>(Nodes.size());
	}

	const FStageItemState* FStageLayers::Item(int32 Index) const
	{
		return Index >= 2 && Index < static_cast<int32>(Nodes.size()) ? &Nodes[Index].Runtime : nullptr;
	}

	const FItem* FStageLayers::Definition(int32 Index) const
	{
		return Item(Index) ? Nodes[Index].Definition : nullptr;
	}

	const FAIFields* FStageLayers::Rule(int32 Index) const
	{
		return Item(Index) ? std::get_if<FAIFields>(&Nodes[Index].Definition->Fields) : nullptr;
	}

	int32 FStageLayers::Find(std::string_view Label) const
	{
		if (Label.empty()) { return 0; }
		if (Label.size() >= 2 && Label[1] == '@')
		{
			if (Label[0] != 's') { return 0; }
			Label.remove_prefix(2);
		}
		for (int32 I = 2; I < static_cast<int32>(Nodes.size()); ++I)
		{
			if (Nodes[I].Definition->Label == Label) { return I; }
		}
		return 0;
	}

	int32 FStageLayers::PersistedKey(int32 Index) const
	{
		return Item(Index) ? std::bit_cast<int32>(MapBase + static_cast<uint32>(Index) - 1u) : 0;
	}

	std::optional<std::array<float,2>> FStageLayers::PortalPosition(std::string_view Label) const
	{
		const auto Index = Find(Label);
		if (Index)
		{
			if (const auto* Portal = std::get_if<FPortalFields>(&Nodes[Index].Definition->Fields))
			{
				const auto& Offset = Nodes[Index].Runtime.Offset;
				return std::array{Portal->CheckPos[0] + Offset[0], Portal->CheckPos[1] + Offset[1]};
			}
		}
		return {};
	}

	int32 FStageLayers::Move(int32 Index, std::array<float, 2> By)
	{
		if (!Item(Index)) { return Index; }
		for (int32 I = Index + 1; I < Nodes[Index].End; ++I)
		{
			auto& Runtime = Nodes[I].Runtime;
			switch (Nodes[I].Definition->Kind)
			{
			case EItemKind::Floor:
			case EItemKind::Sprite:
			case EItemKind::Portal:
			case EItemKind::CameraLimit:
			case EItemKind::MirrorFloor:
				Runtime.Offset[0] += By[0];
				Runtime.Offset[1] += By[1];
				break;
			default:
				break;
			}
			Runtime.PlacementDirty = true;
		}
		return Nodes[Index].End;
	}

	void FStageLayers::SetDisplayGroups(uint16 Mask)
	{
		for (int32 I = 2; I < static_cast<int32>(Nodes.size()); ++I)
		{
			auto& N = Nodes[I];
			const int32 Group = N.Definition->Group;
			N.Runtime.GroupHidden = Nodes[N.Parent].Runtime.GroupHidden ||
				(Group > 0 && !(Mask & (1u << ((Group - 1) & 31))));
		}
	}

	void FStageLayers::Propagate(int32 Index, bool Enabled)
	{
		auto& N = Nodes[Index];
		Enabled = Enabled && (N.Runtime.Branch < 0 || N.Runtime.Selected);
		N.Runtime.LayerHidden = !Enabled;
		for (int32 I = Index + 1; I < N.End; I = Nodes[I].End) { Propagate(I, Enabled); }
	}

	void FStageLayers::Notify(int32 Index, EStageLayerEvent Event, const FStageLayerNotify& OnChange)
	{
		const auto& N = Nodes[Index];
		const auto* Layer = std::get_if<FLayerFields>(&N.Definition->Fields);
		if (!Layer)
		{
			if (OnChange) { OnChange({Index, Event, N.Runtime.Animation, N.Runtime.EndPose}); }
			if (N.Definition->Kind == EItemKind::Sprite) { Nodes[Index].Runtime.PlacementDirty = Event == EStageLayerEvent::Refresh; }
			if (N.Definition->Kind == EItemKind::AI && Event == EStageLayerEvent::Rebind)
			{
				Nodes[Index].Runtime.RuleStep = 0;
				Nodes[Index].Runtime.RuleTicks = 0;
				Nodes[Index].Runtime.InteractionRequested = false;
				for (int32 I = Index + 1; I < N.End; I = Nodes[I].End)
				{
					Notify(I, EStageLayerEvent::Rebind, OnChange);
					Notify(I, EStageLayerEvent::Refresh, OnChange);
				}
			}
			return;
		}
		if (Event == EStageLayerEvent::Refresh)
		{
			const int32 Target = Find(Layer->CeLayerLabel);
			Nodes[Index].Runtime.CameraEventLayer = Target && Nodes[Target].Definition->Kind == EItemKind::Layer ? Target : 0;
		}
		for (int32 I = Index + 1; I < N.End; I = Nodes[I].End)
		{
			if (Event == EStageLayerEvent::Rebind) { Notify(I, Event, OnChange); }
			Notify(I, EStageLayerEvent::Refresh, OnChange);
		}
		if (Event == EStageLayerEvent::Refresh) { ApplyBranches(Index, OnChange); }
	}

	void FStageLayers::ApplyBranches(int32 Index, const FStageLayerNotify& OnChange)
	{
		const auto& N = Nodes[Index];
		const bool Numbered = N.Runtime.State >= 0;
		int32 Branch = Numbered ? 0 : -1;
		for (int32 I = Index + 1; I < N.End; I = Nodes[I].End)
		{
			auto& Child = Nodes[I];
			if (Child.Definition->Kind != EItemKind::Layer) { continue; }
			const bool Selected = Numbered && Branch == N.Runtime.State;
			const bool Enabled = !Numbered || Selected;
			const bool Changed = Enabled != Child.Runtime.Selected;
			Child.Runtime.Branch = static_cast<int16>(Branch);
			Child.Runtime.Selected = Enabled;
			if (Child.Runtime.Branch >= 0) { Propagate(I, Enabled); }
			if (Changed)
			{
				for (int32 J = I + 1; J < Child.End; J = Nodes[J].End)
				{
					if (Selected) { Notify(J, EStageLayerEvent::Rebind, OnChange); }
					Notify(J, EStageLayerEvent::Refresh, OnChange);
				}
			}
			if (Numbered) { ++Branch; }
		}
	}

	FStageLayerChange FStageLayers::Select(int32 Index, int32 State, bool Restoring, const FStageLayerNotify& OnChange)
	{
		FStageLayerChange Change;
		if (!Item(Index) || Nodes[Index].Definition->Kind != EItemKind::Layer) { return Change; }
		auto& N = Nodes[Index];
		if (N.Runtime.State != State)
		{
			N.Runtime.State = static_cast<int16>(State);
			ApplyBranches(Index, OnChange);
		}
		Notify(Index, EStageLayerEvent::Refresh, OnChange);
		bool Rebuild = false;
		for (int32 I = Index + 1; I < N.End; ++I)
		{
			const auto Kind = Nodes[I].Definition->Kind;
			if (Restoring && Kind == EItemKind::Sprite) { Nodes[I].Runtime.EndPose = true; }
			Rebuild |= Kind == EItemKind::Floor || Kind == EItemKind::CameraEvent;
		}
		if (Rebuild)
		{
			for (int32 I = 2; I < static_cast<int32>(Nodes.size()); ++I)
			{
				if (Nodes[I].Definition->Kind == EItemKind::Layer) { ApplyBranches(I, OnChange); }
			}
			if (OnChange) { OnChange({Index, EStageLayerEvent::RebuildStage, 0, false}); }
		}
		Change.SaveFlag = N.Runtime.SaveFlag;
		if (!std::get<FLayerFields>(N.Definition->Fields).MemoryOff) { Change.RememberKey = PersistedKey(Index); }
		return Change;
	}

	void FStageLayers::Animate(int32 Index, int32 Animation)
	{
		if (!Item(Index) || Nodes[Index].Definition->Kind != EItemKind::Sprite) { return; }
		Nodes[Index].Runtime.Animation = Animation;
		Nodes[Index].Runtime.PlacementDirty = true;
	}

	FStageLayerChange FStageLayers::Advance(int32 Index, int32 Delta, bool Restoring, const FStageLayerNotify& OnChange)
	{
		if (!Item(Index) || Nodes[Index].Definition->Kind != EItemKind::Layer) { return {}; }
		const auto& N = Nodes[Index];
		const int32 Sum = std::bit_cast<int32>(static_cast<uint32>(N.Runtime.State) + static_cast<uint32>(Delta));
		return Select(Index, std::min(std::max(0, Sum), N.BranchCount - 1), Restoring, OnChange);
	}
}
