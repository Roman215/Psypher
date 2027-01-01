#pragma once

#include "Presentation/PlayerConversationEntry.h"
#include "Simulation/RefinedView.h"

namespace Psypher { struct FCharacterFields; }

namespace Psypher::Presentation
{
	struct FInteractionSwitch
	{
		bool HasPlayerTrack = false, Triggered = false, Playing = false, InConversation = false;
	};

	struct FInteractionNpc
	{
		uint32 Actor = 0;
		FConversationTarget Target{};
		float Y = 0, Facing = 1;
		int32 NpcType = 0;
		bool Available = true, TalkDisabled = false, RequiresOppositeFacing = false;
		std::optional<FInteractionSwitch> Switch;
		static PSYPHERCORE_API std::optional<FInteractionNpc> FromCharacter(uint32 Id, const FCharacterFields& Character,
			std::array<float,2> Position, float Facing, uint16 Action);
	};

	struct FPlayerInteractionInput
	{
		std::array<float,2> Position{};
		float Facing = 1;
		uint16 Action = 7;
		EConversationPlayer Character = EConversationPlayer::Gwendolyn;
		bool CanInteract = true, OswaldBlocked = false, TutorialBlocksInteraction = false;
		int32 MercedesSelection = 0;
		uint32 SceneFlags = 0;
		bool Pressed = false;
	};

	class IStageInteractionHost
	{
	public:
		virtual void ShowHint(uint16 Message, uint8 Priority) = 0;
		virtual void HighlightNpc(uint32 Actor) = 0;
		virtual void HighlightSwitchCast(uint32 Actor) = 0;
		virtual void RequestNpcAction(uint32 Actor, uint16 Action) = 0;
		virtual void RequestSwitchPage(uint32 Actor) = 0;
		/** Read the player's slot from the switch's current page at the time of the call. */
		virtual void BindSwitchPlayerSlot(uint32 Actor) = 0;
		virtual void SetPlayerSkipOpening() = 0;
		/** Notify UI screen 21 and request player action 91, in that order. */
		virtual void EnterPlayerConversation() = 0;
	protected:
		~IStageInteractionHost() = default;
	};

	/** Poll the talk input once. The stage supplies the current player and live NPCs in object-manager order. */
	class PSYPHERCORE_API FStageInteraction
	{
	public:
		bool Poll(const FPlayerInteractionInput& Player, std::span<const FInteractionNpc> Npcs,
			const FRefinedView& View, const FRefinedParameters& Parameters, FSceneInteraction& Shared,
			IStageInteractionHost& Host, Simulation::EMultiplyAdd Arithmetic = Simulation::EMultiplyAdd::Rounded);
	private:
		struct FCandidate { std::size_t Index; float Distance; };
		enum EGroup : std::size_t { Vendors, Cooks, Speakers, PlayerSwitches, AutomaticSwitches, GroupCount };
		std::array<std::vector<FCandidate>,GroupCount> Groups;
	};
}
