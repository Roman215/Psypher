#pragma once

#include "Simulation/RefinedSceneMotion.h"
#include "Simulation/Sprites/Sprite.h"

namespace Psypher
{
	enum class ESceneAnimationMethod { Set, ChangeIfDifferent };

	/** The actor receives animation changes. Its primary sprite supplies names, the clock and track keys. */
	class ISceneActorAnimations
	{
	public:
		virtual Simulation::FSprite* PrimarySprite() = 0;
		virtual void PlayAnimation(int32 Animation, float StartTime, ESceneAnimationMethod Method) = 0;

	protected:
		~ISceneActorAnimations() = default;
	};

	struct FSceneActorKeyResult
	{
		std::optional<uint32> Layer;
		std::optional<float> Facing;
		std::optional<uint8> Action;
		std::optional<FSceneActorCommand> StoredCommand;
	};

	/** Apply the actor part of a track key. Balloon presentation belongs to the page's UI and voice owner. */
	PSYPHERCORE_API FSceneActorKeyResult ApplyRefinedSceneActorKey(const FSceneTrack& Data, FSceneKeyIndex Source,
		FSceneTrackPlayback& Track, FSceneActorMotion& Actor, ISceneActorAnimations& Animations,
		ESceneCommandTable Table, const FSceneCommandContext& Context);
	PSYPHERCORE_API void ApplyDeferredSceneAnimation(ISceneActorAnimations& Animations, int16 Animation, bool KeepFrame);

	/** Run a move after the key, including the transition back from its secondary animation. */
	PSYPHERCORE_API void AdvanceRefinedSceneActorMove(const FSceneTrack& Data, FSceneTrackPlayback& Track,
		FSceneActorMotion& Actor, ISceneActorAnimations& Animations, bool AnimationMarked, int16 ActorAnimation,
		FRefinedView Stage, Simulation::EMultiplyAdd Rule);
}
