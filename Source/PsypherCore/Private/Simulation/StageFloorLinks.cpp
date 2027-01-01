#include "Simulation/StageFloors.h"
#include "Simulation/StageLines.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		void Join(FLinkedStageFloor& Floor, FLinkedStageFloor& Peer, bool Left, std::size_t Index,
			std::size_t PeerIndex, bool Loop, float Width, float Period)
		{
			auto& Link = Left ? Floor.Previous : Floor.Next;
			auto& PeerLink = Left ? Peer.Next : Peer.Previous;
			if (Link || PeerLink) { return; }
			auto& End = Left ? Floor.Fields.Point0 : Floor.Fields.Point1;
			auto& PeerEnd = Left ? Peer.Fields.Point1 : Peer.Fields.Point0;
			const auto& Other = Left ? Floor.Fields.Point1 : Floor.Fields.Point0;
			const auto& PeerOther = Left ? Peer.Fields.Point0 : Peer.Fields.Point1;
			float Probe = End[0];
			bool AcrossSeam = false;
			if (Loop && std::abs(Probe - Width) < 12) { Probe -= Width; AcrossSeam = true; }
			else if (Loop && Probe < 12) { Probe += Width; AcrossSeam = true; }
			const float DX = Probe - PeerEnd[0], DY = End[1] - PeerEnd[1];
			if (!(std::sqrt(DX * DX + DY * DY) < 16)) { return; }
			if (!AcrossSeam && std::abs(Other[0] - PeerOther[0]) < 1 && std::abs(Other[1] - PeerOther[1]) < 1) { return; }
			Link = PeerIndex;
			PeerLink = Index;
			End = PeerEnd;
			if (Loop && std::abs(PeerEnd[0] - Period) < 12) { PeerEnd[0] = Period; End[0] = 0; }
			else if (Loop && PeerEnd[0] < 12) { PeerEnd[0] = 0; End[0] = Period; }
		}

		void LinkGroup(std::span<FLinkedStageFloor> Group, std::span<const FStageFloorItem> Source,
			std::size_t Base, bool Loop, float Width, float Period)
		{
			for (std::size_t I = 0; I < Group.size(); ++I)
			{
				auto& F = Group[I];
				if (!Source[F.SourceIndex].UnderLane) { continue; }
				for (std::size_t J = 0; J < Group.size(); ++J)
				{
					if ((F.Fields.Flags ^ Group[J].Fields.Flags) & 2) { continue; }
					if (Loop ? !(F.Fields.Point0[0] < Width && F.Fields.Point1[0] > 0) : I == J) { continue; }
					Join(F, Group[J], true, Base + I, Base + J, Loop, Width, Period);
					Join(F, Group[J], false, Base + I, Base + J, Loop, Width, Period);
				}
			}
		}
	}

	std::vector<FLinkedStageFloor> LinkStageFloors(std::span<const FStageFloorItem> Floors, bool Loop,
		std::optional<float> CharacterLaneWidth, float FloorPeriod)
	{
		std::vector<FLinkedStageFloor> Result;
		Result.reserve(Floors.size());
		for (std::size_t I = 0; I < Floors.size(); ++I)
		{
			if ((Floors[I].Fields.Flags & 3) == 0) { Result.push_back({Floors[I].Fields, I, {}, {}, Floors[I].View}); }
		}
		std::stable_sort(Result.begin(), Result.end(), [](const auto& A, const auto& B) {
			const float X = A.Fields.Point0[0], Y = B.Fields.Point0[0];
			return X < Y || (!std::isnan(X) && std::isnan(Y));
		});
		const auto Walkable = Result.size();
		for (std::size_t I = 0; I < Floors.size(); ++I)
		{
			if (Floors[I].Fields.Flags & 1) { Result.push_back({Floors[I].Fields, I, {}, {}, Floors[I].View}); }
		}
		if (CharacterLaneWidth)
		{
			auto All = std::span(Result);
			LinkGroup(All.first(Walkable), Floors, 0, Loop, *CharacterLaneWidth, FloorPeriod);
			LinkGroup(All.subspan(Walkable), Floors, Walkable, Loop, *CharacterLaneWidth, FloorPeriod);
		}
		for (auto& F : Result)
		{
			const auto& Original = Floors[F.SourceIndex].Fields;
			F.ItemIndex = Floors[F.SourceIndex].ItemIndex;
			F.Normal = StageLineNormal(Original.Point0, Original.Point1);
		}
		return Result;
	}

	std::vector<FLinkedStageFloor> LinkStageWallItems(std::span<const FStageFloorItem> Floors, bool Loop,
		std::optional<float> LaneWidth, float Period)
	{
		std::vector<FLinkedStageFloor> Sides, Ceilings;
		for (size_t I = 0; I < Floors.size(); ++I)
		{
			const auto& F = Floors[I].Fields;
			if ((F.Flags & 3) != 2) { continue; }
			const auto Normal = StageLineNormal(F.Point0, F.Point1);
			auto& Group = Normal[1] > 0.706f ? Ceilings : Sides;
			Group.push_back({F,I,{},{},Floors[I].View,Normal});
		}
		std::stable_sort(Sides.begin(), Sides.end(), [](const auto& A, const auto& B) {
			return A.Fields.Point0[1] > B.Fields.Point0[1];
		});
		if (LaneWidth)
		{
			LinkGroup(Sides, Floors, Ceilings.size(), Loop, *LaneWidth, Period);
			LinkGroup(Ceilings, Floors, 0, Loop, *LaneWidth, Period);
		}
		Ceilings.insert(Ceilings.end(), Sides.begin(), Sides.end());
		return Ceilings;
	}
}
