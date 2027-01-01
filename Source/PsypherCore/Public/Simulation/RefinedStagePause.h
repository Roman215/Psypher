#pragma once

#include "Simulation/ObjectPauseTimer.h"
#include "Simulation/TaskTree.h"

#include <functional>
#include <optional>

namespace Psypher
{
	class FSpriteSounds;
	struct FStagePauseBranches
	{
		FTaskId Camera, Effects, PooledObjects;
	};

	struct FStagePauseScene
	{
		uint16 Step;
		int32 Selection;
	};

	struct FStagePausePlayer
	{
		uint16 Action;
		bool MuteEffects, TrackCameraDuringStop;
	};

	struct FStagePauseResult
	{
		/** The object manager reads its own pause byte during its update. */
		bool ObjectsPaused;
		/** Visit the effects' immediate children and mute the sounds they still own. */
		bool MuteEffectChildren;
	};

	/** Refined's pause manager. Focus requests share the object timer. Hit stop and slow motion also gate the camera. */
	class PSYPHERCORE_API FRefinedStagePause
	{
	public:
		FObjectPauseTimer Objects;
		int32 SlowTicks = 0;
		int32 HitStopTicks() const { return HitStop; }
		int32 LastHitStopDuration() const { return Duration; }
		uint32 TicksOutsideHitStop() const { return UnstoppedTicks; }
		void RequestHitStop(int32 Ticks, int32 StageType);
		/** The root's first pass. The scene manager and current player may be absent. */
		FStagePauseResult Apply(FTaskTree& Tree, FStagePauseBranches Branches,
			std::optional<FStagePauseScene> Scene, std::optional<FStagePausePlayer> Player,
			const std::function<FSpriteSounds*(FTaskId)>& ChildSounds = {});
		/** The pause task's logic pass. */
		void Tick();

	private:
		int32 HitStop = 0, Duration = 0;
		uint32 UnstoppedTicks = 0;
	};

	/** Object-manager pass three checks the camera's logic mask even when its player can override a stop. */
	PSYPHERCORE_API bool CanPublishPlayerCamera(const FTaskTree& Tree, FTaskId Camera,
		std::optional<FStagePausePlayer> Player);
}
