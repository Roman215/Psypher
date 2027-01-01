#pragma once

#include "Presentation/PlayerConversationEntry.h"

namespace Psypher { class FRefinedObject; }

namespace Psypher::Presentation
{
	/**
	 * A stage object as a scene's page and a conversation pose it: what they read is taken from the object before each of
	 * their passes (Load) and what they leave is given back after it (Store); a turn, a pose or an action they ask goes
	 * to the object at once.
	 */
	class FStageSceneActor final : public FPlayerConversationActor
	{
	public:
		/** StageView is the view the stage draws its objects in. */
		PSYPHERCORE_API FStageSceneActor(FRefinedObject& InObject, uint32 InStageView);

		PSYPHERCORE_API void Load();
		PSYPHERCORE_API void Store();
		FRefinedObject& Object() const { return *Performer; }

		Simulation::FSprite* PrimarySprite() override;
		void PlayAnimation(int32 Number, float StartTime, ESceneAnimationMethod Method) override;
		void Turn(float NewFacing) override;
		void RequestAction(uint8 Action) override;
		std::array<float, 2> SpeechFallback() const override;
		void PrepareConversationEffects() override;

	private:
		void LoadPose();

		FRefinedObject* Performer;
		uint32 StageView;
	};
}
