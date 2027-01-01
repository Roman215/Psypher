#pragma once

#include "Simulation/PlayerCameraTracking.h"
#include "Simulation/RefinedView.h"

namespace Psypher
{
	struct FCameraEnemySurvey
	{
		FPlayerCameraTracking::FCounts Counts{};
		std::array<const FPlayerCameraEnemy*, 2> Priority{};
		uint32 PriorityCount = 0;

		EPlayerCameraSide Side(const FRefinedView& Lap, float Range) const;
	};

	FCameraEnemySurvey SurveyCameraEnemies(const FPlayerCameraMotion& Motion, std::span<const FPlayerCameraEnemy> Enemies,
		const FRefinedView& Lap, float Range);
	void UpdateEnemyZoom(FPlayerCameraTracking& Tracking, const FCameraEnemySurvey& Survey,
		const FPlayerCameraMotion& Motion, const FRefinedView& Lap, float BaseZoom, uint8 Setting);
}
