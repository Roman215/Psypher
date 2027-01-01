#pragma once

#include "Simulation/StageLayers.h"
#include "Support/Outcome.h"

#include <bit>

namespace Psypher::Tests
{
	inline void RecordStageLayers(FOutcome& Out, const FStageLayers& Layers)
	{
		Out.U32(Layers.ItemCount());
		int32 Index = 1;
		const auto Visit = [&](auto&& Self, const FItem& Parent) -> void {
			for (const FItem& Item : Parent.Children)
			{
				const auto& S = *Layers.Item(++Index);
				Out.U8((S.LayerHidden ? 8 : 0) | (S.GroupHidden ? 16 : 0));
				if (Item.Kind == EItemKind::Layer)
				{
					Out.U16(S.State);
					Out.U16(S.Branch);
					Out.U8(S.Selected);
					Out.U32(S.CameraEventLayer);
				}
				Self(Self, Item);
			}
		};
		Visit(Visit, Layers.Tree().Root);
	}

	inline void RecordStageProgress(FOutcome& Out, const FStageLayers& Layers, const FStageProgress& Progress)
	{
		RecordStageLayers(Out, Layers);
		int32 Index = 1;
		const auto Visit = [&](auto&& Self, const FItem& Parent) -> void {
			for (const FItem& Item : Parent.Children)
			{
				const auto& S = *Layers.Item(++Index);
				Out.U32(Layers.PersistedKey(Index));
				switch (Item.Kind)
				{
				case EItemKind::Layer:
					Out.U16(S.SaveFlag);
					Out.U8(Progress.Flags.test(S.SaveFlag));
					break;
				case EItemKind::StageCharacter: Out.U16(S.SaveFlag); Out.U8(S.Destroyed); break;
				case EItemKind::Sprite: Out.U32(S.Animation); Out.U8(S.EndPose); Out.U8(S.StepOffscreen); break;
				case EItemKind::Portal: Out.U8(S.PortalHidden); break;
				case EItemKind::AI: Out.U32(S.RuleStep); break;
				default: break;
				}
				Self(Self, Item);
			}
		};
		Visit(Visit, Layers.Tree().Root);
		for (int32 Key : Progress.RoundItems) { Out.U32(Key); }
		Out.U32(std::bit_cast<uint32>(Layers.BeltSpeed()));
		Out.U8(Layers.BeltActive());
	}
}
