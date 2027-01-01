#pragma once

#include "Presentation/RoundMapConnections.h"
#include "Simulation/MapTreasure.h"

namespace Psypher::Simulation { struct FSprite; }

namespace Psypher::Presentation
{
	struct FRoundStageIcon
	{
		int32 Animation = -1;
		std::array<float,2> Position{};
		float Rotation = 0;
	};

	/** Apply the prepared item's grade before selecting the original item's animation and tint. */
	struct FRoundStageItemRequests
	{
		int32 PreparedItem = 0, Grade = 0, OriginalItem = 0;
		bool DimOriginal = false;
	};

	struct FRoundStageIconContext
	{
		const FStageProgress& Progress;
		const FStageGrades& Grades;
		int32 Player, Round;
		uint32 ClearMask;
		ERoundMaskShift MaskShift;
		Simulation::EMultiplyAdd Arithmetic;
	};

	/** Keep one display record per map stage across refreshes. The second footprint and reward bounds can persist. */
	struct FRoundStageMarker
	{
		/** Footprint, alternate, battle, grade, entrance, pointer, reward frame, difficulty and two drops. */
		std::array<FRoundStageIcon,10> Icons;
		std::array<float,2> ItemPosition{};
		std::array<float,4> RewardBounds{100000,100000,-100000,-100000}, Bounds{};
		bool HasRewards = false, Display = false, Current = false, ItemHidden = true;

		/** Supplying the bound OnMemory sprite applies the animation changes during the refresh. */
		PSYPHERCORE_API FRoundStageItemRequests Refresh(const FRoundRewardMap& Entry, const FRoundStageIconContext& Context,
			FRoundMapStageState Stage, bool IsCurrent, Simulation::FSprite* ItemSprite = nullptr);
	};
}
