#pragma once

#include "Formats/RefinedParameters.h"
#include "Presentation/SceneDialoguePage.h"

namespace Psypher { struct FCharacterFields; }

namespace Psypher::Presentation
{
	struct FPlayerConversationEffectPass;
	struct FConversationTarget
	{
		int32 InteractionKind;
		uint16 Action;
		float X, InteractionRange;
	};

	/** Live NPCs in object-manager order. The last qualifying conversation supplies the target. */
	PSYPHERCORE_API float ConversationBackstepDistance(std::span<const FConversationTarget> Targets,
		float PlayerX, float Facing, const FRefinedParameters& Parameters, Simulation::EMultiplyAdd Arithmetic);

	enum class EConversationPlayer { Gwendolyn, Cornelius, Mercedes, Oswald, Velvet, Alice };
	PSYPHERCORE_API std::optional<int32> StagePlayerVariant(EConversationPlayer Character, uint16 PlayerVariType);

	struct FPlayerConversationPoses
	{
		int16 Idle, Rest, Backstep, Opening;
		std::array<int16,5> Incoming, Settled;
		static PSYPHERCORE_API FPlayerConversationPoses Standard(EConversationPlayer Character, bool SkipOpening);
	};

	struct FConversationPlayerAppearance
	{
		EConversationPlayer Character;
		FPlayerConversationPoses Poses;
		int32 Variant;
		/** Select the actor class and conversation poses from the stage's playable character row. */
		static PSYPHERCORE_API std::optional<FConversationPlayerAppearance> For(const FCharacterFields& Definition, bool SkipOpening);
		/** Select the factory variant from the player identity and the map stage's PlayerVariType. */
		static PSYPHERCORE_API std::optional<FConversationPlayerAppearance> ForStage(EConversationPlayer Character,
			uint16 PlayerVariType, bool SkipOpening);
	private:
		static std::optional<FConversationPlayerAppearance> ForVariant(int32 Variant, bool SkipOpening);
	};

	class FPlayerConversationActor : public FSceneDialogueActor
	{
	public:
		/** For stage owners that handle conversation effects themselves. */
		virtual void PrepareConversationEffects() = 0;
		/** Run a pending TALK_START or TALK_END on the actor's logic pass. */
		PSYPHERCORE_API void DispatchTalk(const FConversationPlayerAppearance& Appearance);
	};

	class IPlayerConversationExitStage
	{
	public:
		virtual void ReleaseConversationFocus() = 0;
		virtual void SuppressControllerInput(uint8 Input) = 0;
	protected:
		~IPlayerConversationExitStage() = default;
	};

	struct FPlayerConversationExitInput
	{
		FSceneInteraction& Interaction;
		bool& SkipOpening;
		bool FrogAppearance = false;
	};

	/** Run action 92 from the player's sequence step. The shared exit request can change during a page handoff. */
	PSYPHERCORE_API void StepPlayerConversationExit(FTaskSequence& Sequence, FPlayerConversationActor& Player,
		const FConversationPlayerAppearance& Appearance, FPlayerConversationExitInput Input,
		IPlayerConversationExitStage& Stage);

	struct FPlayerConversationInput
	{
		std::span<const FConversationTarget> Targets;
		EConversationPlayer Character;
		int8 Slot;
		bool SkipOpening;
		Simulation::EMultiplyAdd Arithmetic = Simulation::EMultiplyAdd::Rounded;
		FPlayerConversationEffectPass* Effects = nullptr;
	};

	/** Run during the player's action 91, from the sequence's step callback. Stage motion consumes
	 * the resulting horizontal velocity and the final actor pass advances the sprite clock. */
	class PSYPHERCORE_API FPlayerConversationEntry
	{
	public:
		void Step(FTaskSequence& Sequence, FPlayerConversationActor& Player, FPlayerConversationInput Input,
			const FPlayerConversationPoses& Poses, const FRefinedParameters& Parameters);
		float SpeedLimit = 0;
	};
}
