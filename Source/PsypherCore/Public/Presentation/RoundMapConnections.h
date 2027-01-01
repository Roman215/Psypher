#pragma once

#include "Presentation/RoundMapProjection.h"
#include "Simulation/StageClearRecord.h"

#include <functional>
#include <optional>

namespace Psypher { struct FStageProgress; struct FInventoryProgress; class FPlayerInventory; }

namespace Psypher::Presentation
{
	struct FRoundMapPaths;
	struct FRoundMapStageState
	{
		bool Visible = false, Marked = false;
	};

	struct FRoundMapConnection
	{
		std::array<std::array<float,2>,2> Ends;
		std::array<FItemColour,2> Colours;
		/** Map-space points between the ends, in drawing order. The round owns their storage. */
		std::span<const std::array<float,2>> Bends;
	};

	struct FRoundMapVisibility
	{
		std::vector<FRoundMapStageState> Stages;
		std::vector<bool> Portals;
	};

	/** Portals are numbered in stage and child order. Stage state is indexed by sibling ordinal. */
	class FRoundMapConnections
	{
	public:
		PSYPHERCORE_API FRoundMapConnections(const FItem& Round, Simulation::EMultiplyAdd Arithmetic);
		std::size_t PortalCount() const { return Portals.size(); }
		std::size_t StageCount() const { return MapStages.size(); }
		/** Whether portals join the stage to the round's home point. */
		bool JoinsHome(std::size_t Stage) const { return MapStages[Stage].HomeComponent; }
		/** Player selects the save bank. ScenePlayer identifies the current scene's player form. */
		PSYPHERCORE_API FRoundMapVisibility Visibility(const FStageProgress& Progress, const FStageGrades& Grades,
			int32 Player, int32 Round, int32 ScenePlayer, bool HasRoundMap) const;
		PSYPHERCORE_API FRoundMapVisibility Visibility(const FStageProgress& Progress, const FStageGrades& Grades,
			int32 Player, int32 Round, int32 ScenePlayer, const FInventoryProgress& InventoryProgress) const;
		/** Read inventory on demand when the portal has a bound key and its save flag is clear. */
		PSYPHERCORE_API std::optional<FRoundPortalMarker> Marker(std::size_t Portal,
			const FRoundMapVisibility& Visibility, const FStageProgress& Progress,
			const std::function<uint32(int32)>& CountItem) const;
		PSYPHERCORE_API std::optional<FRoundPortalMarker> Marker(std::size_t Portal,
			const FRoundMapVisibility& Visibility, const FStageProgress& Progress, const FPlayerInventory& Inventory) const;
		PSYPHERCORE_API std::optional<std::size_t> Peer(std::size_t Portal) const;
		PSYPHERCORE_API std::optional<FRoundMapConnection> Connection(std::size_t Portal,
			std::span<const FRoundMapStageState> Stages) const;
		/** The round owns the portal records and must outlive the path display. */
		PSYPHERCORE_API FRoundMapPaths BuildPaths(const FRoundMapVisibility& Visibility) const &;
		FRoundMapPaths BuildPaths(const FRoundMapVisibility&) const && = delete;

	private:
		struct FStage
		{
			std::size_t First = 0, End = 0;
			int32 BattleIndex = -1;
			bool Present = false, Loop = false, Shooting = false, Hidden = false, HomeComponent = false;
		};
		struct FPortal
		{
			std::size_t Stage;
			std::array<float,2> Position;
			FMapPortalFields Fields;
			std::optional<std::size_t> Peer;
			uint16 KeyFlag = 0xffff, KeyCount = 0;
			int32 KeyItem = 0;
		};
		std::vector<FPortal> Portals;
		std::vector<FStage> MapStages;
		std::optional<std::size_t> Start;
		uint16 PathTheme = 0;
		Simulation::EMultiplyAdd PathArithmetic;
	};
}
