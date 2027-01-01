#pragma once

#include "Presentation/SceneDialoguePage.h"
#include "Simulation/NpcSpeechAnimations.h"

namespace Psypher::Presentation
{
	class INpcConversationEntryStage
	{
	public:
		/** Attach the player to the speaker and store the player's own track slot. */
		virtual void BindPlayer(int8 PlayerSlot) = 0;
		/** Request the camera midpoint using the speaker's current X and Y. */
		virtual void FrameSpeaker() = 0;
		/** Start the prepared page with actor positioning enabled. */
		virtual void StartPage(float Direction) = 0;
	protected:
		~INpcConversationEntryStage() = default;
	};

	struct FNpcConversationInput
	{
		float PlayerFacing, BrakingFactor;
		uint16 PlayerAction;
		int32 NpcType;
		bool CameraHolding;
	};

	/** One ordinary NPC conversation opener. Run Step from the actor's sequence callback
	 * during action 91. Its PlayAnimation must use the same selector passed to Step. */
	class PSYPHERCORE_API FNpcConversationEntry
	{
	public:
		FNpcConversationEntry(const FScenePage& Page, std::string_view Speaker);
		void Step(FTaskSequence& Sequence, FSceneDialogueActor& Npc, const FNpcSpeechAnimations& Poses,
			FNpcConversationInput Input, INpcConversationEntryStage& Stage);
		int8 ActiveSlot = 0;
		bool TurnPending = false;
		float Direction = 1;

	private:
		int8 RequestedSlot, PlayerSlot;
		bool Started = false;
	};
}
