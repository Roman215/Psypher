#pragma once

#include "Simulation/ActorEffectTasks.h"

#include <string_view>

namespace Psypher::Presentation
{
	class FSceneDialogueActor;
	enum class EConversationPlayer;

	/** A form-change effect at the player's position, using the sprite scale after appearance binding. */
	struct FPlayerFormSmoke
	{
		static constexpr std::string_view AnimationAsset = "Onmemory/REHD_Effect.mbs";
		static constexpr std::string_view PictureAsset = "Onmemory/HD_Effect.ftx";
		static constexpr int32 Animation = 480, Layer = 4;
		std::array<float, 2> Position, Direction, Scale;
		uint32 View;
	};

	class IPlayerConversationEffectStage : public ITaskDispatch
	{
	public:
		/** Bind the player's saved regular appearance, including its additional sprites. */
		virtual void BindNormalAppearance() = 0;
		/** Reset the food palette when present. A successful lookup also releases the batch-eating effect. */
		virtual bool ResetFoodPalette() = 0;
		virtual void SpawnFormSmoke(const FPlayerFormSmoke& Smoke) = 0;
		/** Resolve the linked decoy's remaining ticks at the end of cleanup. */
		virtual int32* VelvetDecoyTicks() = 0;
	};

	struct FPlayerFormState
	{
		FActorEffectTasks Effects;
		bool FrogAppearance = false;
		float VerticalFacing = 1;
		std::array<float, 2> SpriteScale{1, 1};
	};

	/** The live owners used while entering a conversation. End callbacks can change the remaining effects. */
	struct FPlayerConversationEffectPass
	{
		FPlayerFormState& Form;
		FTaskTree& Tree;
		IPlayerConversationEffectStage& Stage;
		bool SuppressSmoke = false;
		PSYPHERCORE_API void Prepare(const FSceneDialogueActor& Actor, EConversationPlayer Character) const;
	};
}
