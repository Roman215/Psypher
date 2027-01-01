#include "Simulation/SceneActorPlayback.h"

#include <bit>

namespace Psypher
{
	namespace
	{
		void Play(ISceneActorAnimations& Actor, Simulation::FSprite* Sprite, int32 Animation, float Time,
			ESceneAnimationMethod Method, bool KeepFrame)
		{
			const int16 Key = Sprite && !Sprite->Tracks.empty() ? Sprite->Tracks.front().Key : 0;
			Actor.PlayAnimation(Animation, Time, Method);
			if (KeepFrame && Sprite) { Sprite->RestoreTrackKey(Key); }
		}

		void PlayKey(ISceneActorAnimations& Actor, Simulation::FSprite* Sprite, const FSceneKey& Key)
		{
			if (!Sprite) { return; }
			const int32 Animation = Sprite->FindAnimation(Key.Animation);
			if (Animation < 0) { return; }
			float Time = Key.Options & 0x80 ? Sprite->Time : 0.f;
			if ((Key.Kind == ESceneKeyKind::Animate || Key.Kind == ESceneKeyKind::Place) && Key.Integers[0] > 0)
			{
				Time = static_cast<float>(Key.Integers[0]);
			}
			const auto Method = Key.Options & 2 ? ESceneAnimationMethod::ChangeIfDifferent : ESceneAnimationMethod::Set;
			Play(Actor, Sprite, Animation, Time, Method, (Key.Options & 8) != 0);
		}
	}

	void ApplyDeferredSceneAnimation(ISceneActorAnimations& Animations, int16 Animation, bool KeepFrame)
	{
		Play(Animations, Animations.PrimarySprite(), Animation, 0, ESceneAnimationMethod::Set, KeepFrame);
	}

	FSceneActorKeyResult ApplyRefinedSceneActorKey(const FSceneTrack& Data, FSceneKeyIndex Source,
		FSceneTrackPlayback& Track, FSceneActorMotion& Actor, ISceneActorAnimations& Animations,
		ESceneCommandTable Table, const FSceneCommandContext& Context)
	{
		FSceneActorKeyResult Result;
		if (Source.Key >= Data.Keys.size()) { return Result; }
		const auto& Key = Data.Keys[Source.Key];
		using enum ESceneKeyKind;
		if (Key.Kind == Command)
		{
			const auto CommandResult = DispatchRefinedSceneCommand(Key, Source, Table, Context, Track);
			Result.StoredCommand = CommandResult.Command;
			Result.Layer = CommandResult.Layer;
			if (CommandResult.Action)
			{
				Result.Facing = CommandResult.Action->Facing;
				Result.Action = CommandResult.Action->Action;
			}
			return Result;
		}
		const bool Pose = Key.Kind == Animate || Key.Kind == Place;
		if (!Pose && (Key.Kind < Move || Key.Kind > Drift)) { return Result; }
		auto* Sprite = Animations.PrimarySprite();
		const int32 Next = Sprite ? Sprite->FindAnimation(Key.NextAnimation) : -1;
		if (!Pose && Next >= 0) { Play(Animations, Sprite, Next, 0, ESceneAnimationMethod::Set, (Key.Options & 4) != 0); }
		else { PlayKey(Animations, Sprite, Key); }
		if (Pose)
		{
			Track.NextAnimation = Sprite && !Key.NextAnimation.empty() && Next == -1 ? -2 : static_cast<int16>(Next);
			Track.NextAnimationTicks = std::bit_cast<int16>(Key.Length);
			Track.KeepNextFrame = (Key.Options & 4) != 0;
			if (Key.Kind == Place)
			{
				Track.MoveKey.reset();
				Track.MovePhase = 0;
				Actor.Position = {Key.Values[0], Key.Values[1]};
				Actor.Velocity = {};
			}
			Result.Layer = Context.LayerFor(Key, Track.Layer);
			Result.Facing = Context.FacingFor(Key);
			Result.Action = uint8{0x5a};
		}
		else if (const auto Entry = BeginRefinedSceneMove(Data, Source.Key, Track, Actor, Context))
		{
			Result.Layer = Entry->Layer;
			Result.Facing = Entry->Facing;
			if (Entry->EnterSceneAction) { Result.Action = uint8{0x5a}; }
		}
		return Result;
	}

	void AdvanceRefinedSceneActorMove(const FSceneTrack& Data, FSceneTrackPlayback& Track, FSceneActorMotion& Actor,
		ISceneActorAnimations& Animations, bool AnimationMarked, int16 ActorAnimation, FRefinedView Stage,
		Simulation::EMultiplyAdd Rule)
	{
		if (!Track.MoveKey || *Track.MoveKey >= Data.Keys.size()) { return; }
		const auto& Key = Data.Keys[*Track.MoveKey];
		if (AnimationMarked && (Key.Kind == ESceneKeyKind::Move || Key.Kind == ESceneKeyKind::MoveOn))
		{
			auto* Sprite = Animations.PrimarySprite();
			if (Sprite && Sprite->FindAnimation(Key.NextAnimation) == ActorAnimation) { PlayKey(Animations, Sprite, Key); }
		}
		AdvanceRefinedSceneMove(Data, Track, Actor, Stage, Rule);
	}
}
