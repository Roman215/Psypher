#include "Presentation/RoundMapConnections.h"

#include "Simulation/RoundStages.h"

namespace Psypher::Presentation
{
	FRoundMapConnections::FRoundMapConnections(const FItem& Round, Simulation::EMultiplyAdd Arithmetic)
		: PathArithmetic(Arithmetic)
	{
		if (const auto* Fields = std::get_if<FRoundFields>(&Round.Fields)) { PathTheme = Fields->TexIndex; }
		const FRoundStages Stages(Round);
		MapStages.resize(Stages.Stages().size());
		std::optional<std::size_t> FirstStage;
		for (std::size_t I = 0; I < MapStages.size(); ++I)
		{
			const FRoundStages::FStage& Source = Stages.Stages()[I];
			if (Source.Item == nullptr) { continue; }
			const FMapStageFields& Stage = *Source.Fields;
			if (!FirstStage) { FirstStage = I; }
			if (!Start && Stage.RoundStart) { Start = I; }
			auto& Entry = MapStages[I];
			Entry.Present = true;
			Entry.First = Source.FirstDoor;
			Entry.End = Source.EndDoor;
			Entry.BattleIndex = Source.Battle;
			Entry.Loop = Stage.LoopStage;
			Entry.Shooting = Stage.StageType == 1;
			Entry.Hidden = Stage.Hidden;
			Entry.HomeComponent = Source.bJoinsHome;
			const FRoundMapProjection Layout(Stage,Arithmetic);
			for (std::size_t Door = Source.FirstDoor; Door < Source.EndDoor; ++Door)
			{
				const FMapPortalFields& Portal = *Stages.Doors()[Door].Fields;
				auto& Bound = Portals.emplace_back(FPortal{I,Layout.PlacePortal(Portal,{}).Marker.Position,Portal,Stages.Doors()[Door].Peer});
				if (Portal.KeyLabel.empty()) { continue; }
				for (const auto& Flag : Stage.StateFlags)
				{
					if (Flag.StateFlagLabel != Portal.KeyLabel) { continue; }
					Bound.KeyFlag = Flag.StateFlagIndex;
					Bound.KeyItem = Flag.KeyItem;
					Bound.KeyCount = Flag.KeyCount;
					break;
				}
			}
		}
		if (!Start) { Start = FirstStage; }
	}

	std::optional<std::size_t> FRoundMapConnections::Peer(std::size_t Portal) const
	{
		return Portal < Portals.size() ? Portals[Portal].Peer : std::nullopt;
	}

	std::optional<FRoundMapConnection> FRoundMapConnections::Connection(std::size_t Portal,
		std::span<const FRoundMapStageState> Stages) const
	{
		const auto Other = Peer(Portal);
		if (!Other) { return {}; }
		const auto& A = Portals[Portal];
		const auto& B = Portals[*Other];
		if (A.Stage > B.Stage || A.Stage >= Stages.size() || B.Stage >= Stages.size()) { return {}; }
		const auto Colour = [&](const FPortal& End)
		{
			bool Visible = Stages[End.Stage].Visible && (!MapStages[End.Stage].Hidden || Stages[End.Stage].Marked);
			if (End.Peer)
			{
				const auto& Linked = Portals[*End.Peer];
				if (MapStages[Linked.Stage].Hidden && (Linked.Stage >= Stages.size() || !Stages[Linked.Stage].Marked)) { Visible = false; }
			}
			const uint8 Grey = End.Fields.AppearOnly ? 30 : 255;
			return FItemColour{Grey,Grey,Grey,static_cast<uint8>(Visible ? 255 : 0)};
		};
		return FRoundMapConnection{{A.Position,B.Position},{Colour(A),Colour(B)},A.Fields.ConPts};
	}
}
