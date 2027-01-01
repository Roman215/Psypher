#include "Simulation/RefinedScene.h"

#include "Simulation/StageCameraSequence.h"

namespace Psypher
{
	std::optional<uint32> FindRefinedSceneActor(std::span<const FSceneActorBinding> Actors,
		std::string_view Name, std::optional<uint32> Player)
	{
		for (const auto& Binding : Actors)
		{
			if (Binding.Name && *Binding.Name == Name) { return Binding.Actor; }
		}
		return Player;
	}

	namespace
	{
		struct FCommand
		{
			std::string_view Name;
			uint8 Action;
			bool KeepMove;
		};

		std::span<const FCommand> Commands(ESceneCommandTable Table)
		{
			static constexpr FCommand Npc[] = {
				{"TALK_START", 127, true}, {"TALK_END", 128, true},
				{"COIN_ON", 134, false}, {"COIN_OFF", 135, false}
			};
			static constexpr FCommand Player[] = {{"TALK_START", 93, false}, {"TALK_END", 94, false}};
			switch (Table)
			{
			case ESceneCommandTable::Npc: return std::span(Npc).first<2>();
			case ESceneCommandTable::Meril: return Npc;
			case ESceneCommandTable::Player: return Player;
			default: return {};
			}
		}
	}

	uint32 FSceneCommandContext::LayerFor(const FSceneKey& Key, uint8 TrackLayer) const
	{
		if (!PlayerLayer) { return 46; }
		if (Key.Options & 0x10) { return *PlayerLayer - 1; }
		if (Key.Options & 0x20) { return *PlayerLayer + 1; }
		return TrackLayer;
	}

	float FSceneCommandContext::SceneDirection() const
	{
		const float Relative = PlayerRelativeScene && ActorIsPlayer && PlayerLayer ? -ActorFacing : 1.f;
		return Direction * Relative;
	}

	float FSceneCommandContext::FacingFor(const FSceneKey& Key) const
	{
		return Key.Fields & 0x1000 ? SceneDirection() * (Key.Options & 1 ? -1.f : 1.f) : ActorFacing;
	}

	FSceneCommandResult DispatchRefinedSceneCommand(const FSceneKey& Key, FSceneKeyIndex Source,
		ESceneCommandTable Table, const FSceneCommandContext& Context, FSceneTrackPlayback& Track)
	{
		FSceneCommandResult Result{{Source, Key.Values[0] - Context.OriginX, Key.Integers[0]}, Context.LayerFor(Key, Track.Layer), {}};
		Track.NextAnimation = -1;
		Track.NextAnimationTicks = 0;
		for (const auto& Command : Commands(Table))
		{
			if (Key.Command != Command.Name) { continue; }
			Result.Action = FSceneActionRequest{Command.Action, Context.FacingFor(Key)};
			if (Command.KeepMove) { return Result; }
			break;
		}
		Track.MoveKey.reset();
		Track.MovePhase = 0;
		return Result;
	}

	ESceneSwitchRequest FSceneSwitchFocus::Step(FStageCameraSequence& Camera, float SwitchX, uint32 Player,
		std::array<float, 2> PlayerPosition, uint16 PlayerAction, bool ScenePlaying)
	{
		if (FirstUpdate)
		{
			Camera.FrameScenePoint(Player, PlayerPosition, {SwitchX, PlayerPosition[1]});
			FirstUpdate = false;
		}
		if (Finished || PlayerAction != 0x5a || !Camera.HoldingFocus()) { return ESceneSwitchRequest::Wait; }
		Finished = true;
		return ScenePlaying ? ESceneSwitchRequest::AdvanceScene : ESceneSwitchRequest::StartScene;
	}
}
