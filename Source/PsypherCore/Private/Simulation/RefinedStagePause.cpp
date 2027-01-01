#include "Simulation/RefinedStagePause.h"
#include "Sound/SpriteSounds.h"

namespace Psypher
{
	void FRefinedStagePause::RequestHitStop(int32 Ticks, int32 StageType)
	{
		if (StageType != 1 && Ticks > HitStop) { HitStop = Duration = Ticks; }
	}

	FStagePauseResult FRefinedStagePause::Apply(FTaskTree& Tree, FStagePauseBranches Branches,
		std::optional<FStagePauseScene> Scene, std::optional<FStagePausePlayer> Player,
		const std::function<FSpriteSounds*(FTaskId)>& ChildSounds)
	{
		const bool ObjectTimer = Objects.ApplyRequests();
		const bool HoldCamera = HitStop != 0 || (SlowTicks > 0 && (SlowTicks & 3) != 0);
		if (!ObjectTimer && !HoldCamera) { return {}; }
		if (HoldCamera) { Tree.PauseBranchForFrame(Branches.Camera); }
		if (!Scene || (Scene->Step != 6 && Scene->Selection == -1)) { Tree.PauseBranchForFrame(Branches.Effects); }
		Tree.PauseBranchForFrame(Branches.PooledObjects);

		bool Mute = false;
		if (Tree.BranchPausedForFrame(Branches.Effects) && Player)
		{
			Mute = Player->Action == 123 ? SlowTicks <= 0 : Player->MuteEffects;
		}
		if (Mute && ChildSounds)
		{
			for (auto Child = Tree.FirstChild(Branches.Effects); Child != FTaskId{}; Child = Tree.NextSibling(Child))
			{
				if (auto* Sounds = ChildSounds(Child)) { Sounds->Mute(); }
			}
		}
		return {true, Mute};
	}

	void FRefinedStagePause::Tick()
	{
		if (HitStop > 0) { --HitStop; }
		else { ++UnstoppedTicks; }
		Objects.Tick();
		if (SlowTicks > 0) { --SlowTicks; }
	}

	bool CanPublishPlayerCamera(const FTaskTree& Tree, FTaskId Camera, std::optional<FStagePausePlayer> Player)
	{
		return Player && Tree.EnablesPass(Camera, TaskPass::Logic) &&
			(!Tree.BranchPausedForFrame(Camera) || Player->TrackCameraDuringStop);
	}
}
