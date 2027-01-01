#include "Simulation/Objects/StageExits.h"

#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include "StagePlaces.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		/** The way on from a stage flown through, once it is over. */
		constexpr std::string_view FlightsEndLabel = "PORTAL_CLEAR";
		/** A stage's items are numbered from here. */
		constexpr int32 FirstItem = 2;
		/** How far from an exit she may stand: to either side, above it and below. */
		constexpr float Aside = 150.0f, Above = 150.0f, Below = 100.0f;
		/** The contacts with a wall on either side. */
		constexpr uint32 AtWall = (1u << 1) | (1u << 2);
		/** The check points a round may have. */
		constexpr uint16 CheckPoints = 16;

		bool KnowsAny(const FRoundMemory& Memory, int32 Player, int32 Number)
		{
			for (uint16 Index = 0; Index < CheckPoints; ++Index)
			{
				if (Memory.HasCheckPoint(Player, Number, Index))
				{
					return true;
				}
			}
			return false;
		}
	}

	FStageExits::FStageExits(const FRoundStages& InRound, std::size_t InStage, FRoundMemory& InMemory,
		const FStageLayers& InLayers, int32 InPlayer, int32 InNumber)
		: Round(InRound), Stage(InStage), Memory(InMemory), Player(InPlayer), Number(InNumber),
		bKnewCheckPoints(KnowsAny(InMemory, InPlayer, InNumber)), Layers(InLayers)
	{
		for (int32 Item = FirstItem; Item < FirstItem + Layers.ItemCount(); ++Item)
		{
			const FItem* Definition = Layers.Definition(Item);
			const auto* Portal = Definition != nullptr ? std::get_if<FPortalFields>(&Definition->Fields) : nullptr;
			if (Portal != nullptr)
			{
				Exits.push_back({Item, Portal, Round.DoorOf(Stage, Definition->Label)});
			}
		}
	}

	const FRoundStages::FStage* FStageExits::Behind(const FStageExit& Exit) const
	{
		const std::optional<std::size_t> Found = Exit.Door ? Round.StageBehind(*Exit.Door) : std::nullopt;
		return Found ? &Round.Stages()[*Found] : nullptr;
	}

	bool FStageExits::Leads(const FStageExit& Exit) const
	{
		// A battle won before she came closes the ways out of a stage flown through.
		if (MapStage().Fields->StageType == MapStageType::Shooting && bRoundFlag1)
		{
			return false;
		}
		const FMapPortalFields* Map = Door(Exit);
		if (Map == nullptr || Map->AppearOnly)
		{
			return false;
		}
		if (Map->PortalDst == PortalLeads::CheckPoints)
		{
			return Map->CheckPointIndex != 0 || Memory.HasCheckPoint(Player, Number, Map->CheckPointIndex);
		}
		return Map->PortalDst != PortalLeads::Stage || Behind(Exit) != nullptr;
	}

	bool FStageExits::Open(const FStageExit& Exit) const
	{
		const FStageItemState* State = Layers.Item(Exit.Item);
		return State != nullptr && State->Active() && !State->PortalHidden && Leads(Exit);
	}

	bool FStageExits::Told(const FStageExit& Exit) const
	{
		const FRoundStages::FStage* There = Behind(Exit);
		return There == nullptr || !There->Fields->Hidden
			|| Memory.Progress.HasVisited(Player, Number, static_cast<std::size_t>(There - Round.Stages().data()));
	}

	bool FStageExits::Locked(const FStageExit& Exit) const
	{
		const FMapPortalFields* Map = Door(Exit);
		if (Map == nullptr || Map->KeyLabel.empty())
		{
			return false;
		}
		constexpr uint16 NoFlag = 0xFFFF;
		const auto& Flags = MapStage().Fields->StateFlags;
		const auto Found = std::ranges::find(Flags, Map->KeyLabel, &FMapStageState::StateFlagLabel);
		return Found == std::end(Flags) || Found->StateFlagIndex == NoFlag
			|| !Memory.Progress.Flags.test(Found->StateFlagIndex);
	}

	bool FStageExits::Lit(const FStageExit& Exit) const
	{
		const int32 Leads = Door(Exit)->PortalDst;
		return Exit.Portal->DispWarpEffect || Leads == PortalLeads::Town || Leads == PortalLeads::CheckPoints;
	}

	bool FStageExits::Near(const FPortalFields& Portal, const FStageCameraLayout& Stage, std::array<float, 2> Place)
	{
		const std::array<float, 2>& Stands = Portal.CheckPos;
		const float Across = std::fabs(Place[0] - StagePlaces::NearerX(&Stage, Place[0], Stands[0]));
		switch (Portal.PortalType)
		{
		case PortalKind::Door:
		case PortalKind::LeftEdge:
		case PortalKind::RightEdge:
			return Across <= Aside && -Above <= Place[1] - Stands[1] && Place[1] - Stands[1] <= Below;
		case PortalKind::Pit:
			return Stands[1] <= Place[1] && Across <= Portal.Param0;
		default:
			return false;
		}
	}

	const FStageExit* FStageExits::Reached(const FRefinedPlayer& StagePlayer) const
	{
		const FRefinedObjects& Objects = *StagePlayer.Objects;
		for (const FStageExit& Exit : Exits)
		{
			if (!Open(Exit) || !Near(*Exit.Portal, Objects.Stage(), StagePlayer.Body.Motion.Position))
			{
				continue;
			}
			const int32 Kind = Exit.Portal->PortalType;
			if (Kind != PortalKind::LeftEdge && Kind != PortalKind::RightEdge)
			{
				return &Exit;
			}
			const bool bWalksAgainst = (StagePlayer.Body.Motion.ContactFlags & AtWall) != 0
				&& StagePlayer.Action() == PlayerAction::Walk && Objects.MenuInputs != nullptr
				&& Objects.MenuInputs->Held(Kind == PortalKind::LeftEdge ? ELogicalInput::Left : ELogicalInput::Right);
			return bWalksAgainst ? &Exit : nullptr;
		}
		return nullptr;
	}

	bool FStageExits::Register(const FStageExit& Exit)
	{
		const FMapPortalFields* Map = Door(Exit);
		return Map != nullptr && Map->PortalDst == PortalLeads::CheckPoints
			&& Memory.ReachCheckPoint(Player, Number, Map->CheckPointIndex);
	}

	std::optional<std::size_t> FStageExits::CheckPointOn(std::size_t MapStage) const
	{
		const FRoundStages::FStage& Map = Round.Stages()[MapStage];
		for (std::size_t Door = Map.FirstDoor; Door < Map.EndDoor; ++Door)
		{
			if (Round.Doors()[Door].Fields->PortalDst == PortalLeads::CheckPoints)
			{
				return Door;
			}
		}
		return std::nullopt;
	}

	bool FStageExits::KnowsCheckPointOn(std::size_t MapStage) const
	{
		const FRoundStages::FStage& Map = Round.Stages()[MapStage];
		for (std::size_t Door = Map.FirstDoor; Door < Map.EndDoor; ++Door)
		{
			const FMapPortalFields& Fields = *Round.Doors()[Door].Fields;
			if (Fields.PortalDst == PortalLeads::CheckPoints && Memory.HasCheckPoint(Player, Number, Fields.CheckPointIndex))
			{
				return true;
			}
		}
		return false;
	}

	const FStageExit* FStageExits::Of(std::size_t MapDoor) const
	{
		const auto Found = std::ranges::find_if(Exits, [MapDoor](const FStageExit& Exit) { return Exit.Door == MapDoor; });
		return Found != Exits.end() ? &*Found : nullptr;
	}

	void FStageExits::Reposition()
	{
		for (FStageExit& Exit : Exits)
		{
			const FStageItemState* State = Layers.Item(Exit.Item);
			if (State == nullptr || State->Offset == std::array<float, 2>{})
			{
				continue;
			}
			FPortalFields& Placed = Moved.emplace_back(std::get<FPortalFields>(Layers.Definition(Exit.Item)->Fields));
			for (std::size_t Axis = 0; Axis < 2; ++Axis)
			{
				Placed.Pos[Axis] += State->Offset[Axis];
				Placed.CheckPos[Axis] += State->Offset[Axis];
			}
			Exit.Portal = &Placed;
		}
	}

	const FStageExit* FStageExits::FlightsEnd() const
	{
		return MapStage().Fields->StageType == MapStageType::Shooting ? Labelled(FlightsEndLabel) : nullptr;
	}

	const FStageExit* FStageExits::Labelled(std::string_view Label) const
	{
		const std::optional<std::size_t> Door = Round.DoorOf(Stage, Label);
		return Door ? Of(*Door) : nullptr;
	}

	const FStageExit* FStageExits::First() const
	{
		const FStageExit* Found = nullptr;
		for (const FStageExit& Exit : Exits)
		{
			const FMapPortalFields* Map = Door(Exit);
			if (Map == nullptr)
			{
				continue;
			}
			if (Map->StageStartPortal)
			{
				return &Exit;
			}
			if (Found == nullptr && Map->PortalLabel != FlightsEndLabel && Exit.Portal->PortalType != PortalKind::Pit)
			{
				Found = &Exit;
			}
		}
		return Found;
	}
}
