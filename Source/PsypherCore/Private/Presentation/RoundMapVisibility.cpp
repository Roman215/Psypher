#include "Presentation/RoundMapConnections.h"
#include "Simulation/StageLayers.h"
#include "Simulation/PlayerInventory.h"

namespace Psypher::Presentation
{
	FRoundMapVisibility FRoundMapConnections::Visibility(const FStageProgress& Progress, const FStageGrades& Grades,
		int32 Player, int32 Round, int32 ScenePlayer, const FInventoryProgress& InventoryProgress) const
	{
		return Visibility(Progress,Grades,Player,Round,ScenePlayer,InventoryProgress.HasAreaMap(Round));
	}

	std::optional<FRoundPortalMarker> FRoundMapConnections::Marker(std::size_t I, const FRoundMapVisibility& Visibility,
		const FStageProgress& Progress, const FPlayerInventory& Inventory) const
	{
		return Marker(I,Visibility,Progress,[&Inventory](int32 Item) { return Inventory.CountItem(Item); });
	}

	FRoundMapVisibility FRoundMapConnections::Visibility(const FStageProgress& Progress, const FStageGrades& Grades,
		int32 Player, int32 Round, int32 ScenePlayer, bool HasRoundMap) const
	{
		FRoundMapVisibility Result;
		Result.Stages.resize(MapStages.size());
		const auto Accessible = [&](std::size_t I) { return !MapStages[I].Hidden || Result.Stages[I].Marked; };
		const bool Reveal = (Round >= 1 && Round <= 8 && HasRoundMap) || ScenePlayer == 5 || Round == 12;
		for (std::size_t I = 0; I < MapStages.size(); ++I)
		{
			if (!MapStages[I].Present) { continue; }
			auto& State = Result.Stages[I];
			State.Marked = !MapStages[I].HomeComponent && Progress.HasVisited(Player,Round,I);
			State.Visible = Reveal && !MapStages[I].HomeComponent && Accessible(I);
		}
		const auto Discover = [&](auto&& Self, std::size_t I) -> void {
			auto& State = Result.Stages[I];
			if (State.Visible) { return; }
			State.Visible = true;
			const auto& Stage = MapStages[I];
			if (Stage.Loop && !(Stage.Shooting && State.Marked) && Grades.Best(Player,Round,Stage.BattleIndex) == -1) { return; }
			for (auto P = Stage.First; P < Stage.End; ++P)
			{
				if (!Portals[P].Peer) { continue; }
				const auto Next = Portals[*Portals[P].Peer].Stage;
				if (Accessible(Next)) { Self(Self,Next); }
			}
		};
		if (!Reveal && Start) { Discover(Discover,*Start); }
		Result.Portals.reserve(Portals.size());
		for (const auto& Portal : Portals)
		{
			const bool LeadsOut = Portal.Peer ? Accessible(Portals[*Portal.Peer].Stage) : Portal.Fields.PortalDst != 0;
			Result.Portals.push_back(LeadsOut && Accessible(Portal.Stage));
		}
		return Result;
	}

	std::optional<FRoundPortalMarker> FRoundMapConnections::Marker(std::size_t I,
		const FRoundMapVisibility& Visibility, const FStageProgress& Progress,
		const std::function<uint32(int32)>& CountItem) const
	{
		if (I >= Portals.size() || I >= Visibility.Portals.size()) { return {}; }
		const auto& Portal = Portals[I];
		if (Portal.Stage >= Visibility.Stages.size()) { return {}; }
		const auto& Stage = Visibility.Stages[Portal.Stage];
		int32 KeyState = -1;
		if (!Portal.Fields.KeyLabel.empty())
		{
			if (Portal.KeyFlag != 0xffff && Progress.Flags.test(Portal.KeyFlag)) { KeyState = 2; }
			else { KeyState = Portal.KeyItem != 0 && CountItem(Portal.KeyItem) >= Portal.KeyCount ? 1 : 0; }
		}
		return MakeRoundPortalMarker(Portal.Fields,{Portal.Position,KeyState,Stage.Visible,Visibility.Portals[I],Stage.Marked});
	}
}
