#pragma once

#include "Formats/SceneScript.h"

#include <optional>
#include <string_view>

namespace Psypher
{
	struct FSceneActorBinding
	{
		uint32 Actor;
		std::optional<std::string_view> Name;
	};

	/** Resolve against live stage actors in object-manager order. Unclaimed tracks address the player. */
	PSYPHERCORE_API std::optional<uint32> FindRefinedSceneActor(std::span<const FSceneActorBinding> Actors,
		std::string_view Name, std::optional<uint32> Player);

	enum class ESceneCommandTable { None, Npc, Player, Meril };

	/** An index into the immutable scene playing on this actor. */
	struct FSceneKeyIndex
	{
		uint16 Page, Track, Key;
	};

	struct FSceneActorCommand
	{
		FSceneKeyIndex Source;
		float LocalX;
		int32 FirstInteger = 0;
	};

	struct FSceneMoveState
	{
		std::array<float, 2> GoalSpeed{}, Speed{}, DriftDistance{}, Travelled{};
		std::array<float, 2> WalkTarget{}, WalkSpeed{};
		float AccelerationTime = 1, BrakingTime = 1;
		uint8 WalkPhase = 0;
	};

	struct FSceneTrackPlayback
	{
		uint8 Layer = 0;
		int16 NextAnimation = -1, NextAnimationTicks = 0;
		std::optional<uint16> MoveKey;
		uint8 MovePhase = 0;
		FSceneMoveState Motion{};
		uint16 NextKey = 0;
		int16 KeyTicks = 0;
		bool KeepNextFrame = false;
		uint32 LastKeyTick = 0;
	};

	struct FSceneCommandContext
	{
		float OriginX = 0, Direction = 1, ActorFacing = 1;
		std::optional<uint32> PlayerLayer;
		bool PlayerRelativeScene = false, ActorIsPlayer = false;

		PSYPHERCORE_API float SceneDirection() const;
		PSYPHERCORE_API float FacingFor(const FSceneKey& Key) const;
		PSYPHERCORE_API uint32 LayerFor(const FSceneKey& Key, uint8 TrackLayer) const;
	};

	struct FSceneActionRequest
	{
		uint8 Action;
		float Facing;
	};

	struct FSceneCommandResult
	{
		FSceneActorCommand Command;
		uint32 Layer;
		std::optional<FSceneActionRequest> Action;
	};

	/** Retain the key and layer even on a command miss. A matching actor turns before entering the requested action. */
	PSYPHERCORE_API FSceneCommandResult DispatchRefinedSceneCommand(const FSceneKey& Key, FSceneKeyIndex Source,
		ESceneCommandTable Table, const FSceneCommandContext& Context, FSceneTrackPlayback& Track);

	class FStageCameraSequence;
	enum class ESceneSwitchRequest { Wait, StartScene, AdvanceScene };

	/** One scene-switch framing action, from its first actor update until control returns to the switch. */
	class PSYPHERCORE_API FSceneSwitchFocus
	{
	public:
		ESceneSwitchRequest Step(FStageCameraSequence& Camera, float SwitchX, uint32 Player,
			std::array<float, 2> PlayerPosition, uint16 PlayerAction, bool ScenePlaying);

	private:
		bool FirstUpdate = true, Finished = false;
	};
}
