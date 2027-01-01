#include "Presentation/Classic/ClassicDrama.h"

#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <iterator>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		namespace PageFlags
		{
			constexpr uint8 Places = 1;
			constexpr uint8 Tints = 2;
		}

		namespace TrackFlags
		{
			constexpr uint8 TurnedRound = 0x01;
			constexpr uint8 NoShadow = 0x04;
			constexpr uint8 Floats = 0x08;
			constexpr uint8 Hidden = 0x10;
			constexpr uint8 Unlit = 0x20;
		}

		namespace KeyOptions
		{
			constexpr uint16 TurnedRound = 0x01;
			constexpr uint16 KeepsNextFrame = 0x04;
			constexpr uint16 Foremost = 0x10;
			constexpr uint16 Forward = 0x20;
			constexpr uint16 Floats = 0x40;
		}

		namespace KeyFields
		{
			constexpr uint16 StaysHidden = 0x0002;
			constexpr uint16 Turns = 0x1000;
		}

		namespace EffectFlags
		{
			constexpr uint16 Stays = 1;
			constexpr uint16 EndsAtMark = 2;
		}

		constexpr uint8 ForemostAbove = 6;
		constexpr uint8 ForwardAbove = 2;
		/** A track's layer that stands for a view of its own, before all of the area's. */
		constexpr uint8 TopTrackLayer = 8;
		constexpr uint8 TopLayer = 0x26;
		constexpr int16 NoAnimation = -1;
		constexpr int16 AnimationNotFound = -2;
		constexpr float ByteUnit = 0.003921569f;
		constexpr float DegreesToRadians = 0.017453292f;

		using FPair = std::array<float, 2>;

		float Length(const FPair& Of) { return std::sqrt(Of[0] * Of[0] + Of[1] * Of[1]); }
		float Distance(const FPair& From, const FPair& To) { return Length({From[0] - To[0], From[1] - To[1]}); }
		float AtLeastOne(int32 Number) { return Number < 1 ? 1.0f : static_cast<float>(Number); }
		float TimeOf(const FSceneKey& Key) { return Key.Length == 0 ? 1.0f : static_cast<float>(Key.Length); }

		void Ease(FPair& Speed, const FPair& Goal, float Time)
		{
			for (std::size_t I = 0; I < 2; ++I) { Speed[I] += (Goal[I] - Speed[I]) / Time; }
		}

		float SideOf(const FClassicActor& Actor, const FSceneKey& Key)
		{
			if ((Key.Fields & KeyFields::Turns) == 0) { return Actor.Side; }
			return (Key.Options & KeyOptions::TurnedRound) != 0 ? -1.0f : 1.0f;
		}

		void SetLayer(FClassicActor& Actor, const FSceneKey& Key, uint8 Own)
		{
			if ((Key.Options & KeyOptions::Foremost) != 0) { Actor.SetLayer(ForemostAbove); }
			else if ((Key.Options & KeyOptions::Forward) != 0) { Actor.SetLayer(ForwardAbove); }
			else { Actor.Layer = Own; }
		}

		void SetFloating(FClassicActor& Actor, bool bFloats) { Actor.bFloats = Actor.bNear = bFloats; }

		int16 NextAnimationOf(const FClassicActor& Actor, const FSceneKey& Key)
		{
			if (Actor.Picture.Sprite.Set == nullptr || Key.NextAnimation.empty()) { return NoAnimation; }
			const int32 Found = Actor.FindAnimation(Key.NextAnimation);
			return Found < 0 ? AnimationNotFound : static_cast<int16>(Found);
		}

		void SetAnimation(FClassicActor& Actor, int32 Index, bool bKeepsFrame)
		{
			FSprite& Sprite = Actor.Picture.Sprite;
			const int16 Kept = Sprite.Tracks.empty() ? int16{0} : Sprite.Tracks.front().Key;
			Actor.SetAnimation(Index);
			if (bKeepsFrame) { Sprite.RestoreTrackKey(Kept); }
		}

		float PartOfByte(int32 Value) { return 0 <= Value && Value < 0x100 ? static_cast<float>(Value) * ByteUnit : 1.0f; }
	}

	FClassicDrama::FClassicDrama(const FScenePage& InPage, std::string_view Words, FClassicWorld& InWorld, FClassicCamera& InCamera,
		FClassicDirector& InDirector, FClassicStage& InStage, FClassicFade& InScreen, IClassicSceneHost& InHost)
		: Data(&InPage), Sheet(Words), World(InWorld), Camera(InCamera), Director(InDirector), Stage(InStage), Screen(InScreen),
		  Host(InHost), Player(InPage, false, true)
	{
	}

	FClassicActor& FClassicDrama::ActorOf(uint32 Index) const { return *World.Actors()[Index]; }

	std::optional<uint32> FClassicDrama::FindActor(std::string_view Name)
	{
		const FClassicActor* const Found = World.Find(Name);
		const auto& Cast = World.Actors();
		const auto At = std::ranges::find_if(Cast, [Found](const auto& Actor) { return Actor.get() == Found; });
		return At == Cast.end() ? std::nullopt : std::optional(static_cast<uint32>(At - Cast.begin()));
	}

	FClassicActor* FClassicDrama::TrackActor(int32 Track) const
	{
		if (Track < 0 || Data->Tracks.size() <= static_cast<std::size_t>(Track)) { return nullptr; }
		return World.Find(Data->Tracks[static_cast<std::size_t>(Track)].Actor);
	}

	FClassicPlayer* FClassicDrama::Her() const { return World.Played != nullptr ? World.Played->AsPlayer() : nullptr; }

	void FClassicDrama::PlaceVoice()
	{
		float Sum = 0.0f;
		int32 Many = 0;
		for (const FSceneTrack& Track : Data->Tracks)
		{
			FClassicActor* const Actor = World.Find(Track.Actor);
			if (Actor == nullptr || Actor->AsCharacter() == nullptr) { continue; }
			Sum += Actor->Place[0];
			++Many;
		}
		Host.PlaceVoice(1 < Many ? Sum / static_cast<float>(Many) : Sum);
	}

	void FClassicDrama::Start()
	{
		Host.CloseBalloons();
		if (bChat) { Player = FScenePagePlayback(*Data, false, true); }
		Camera.Rest();
		if ((Data->Flags & PageFlags::Places) != 0) { Camera.Zoom = 0.0f < Data->Zoom ? Data->Zoom : 1.0f; }
		if ((Data->Flags & PageFlags::Tints) != 0)
		{
			const auto& Tint = Data->Tint;
			Screen.To({Tint[0], Tint[1], Tint[2], static_cast<uint8>(Tint[3] * 255 >> 7)}, 0);
		}
		const std::span<FSceneTrackPlayback> Playbacks = Player.TrackStates();
		for (std::size_t Index = 0; Index < Data->Tracks.size(); ++Index)
		{
			const FSceneTrack& Track = Data->Tracks[Index];
			if (FClassicActor* const Actor = World.Find(Track.Actor)) { PlaceActor(*Actor, Track, Playbacks[Index]); }
		}
		if (0 <= Data->Sound)
		{
			Host.PlayVoice(Data->Sound);
			if (bChat) { PlaceVoice(); }
		}
		Wait = 1;
		bPlays = true;
	}

	void FClassicDrama::PlaceActor(FClassicActor& Actor, const FSceneTrack& Track, FSceneTrackPlayback& Playback)
	{
		if (Actor.bBody && Track.Layer != 0)
		{
			if (Track.Layer == TopTrackLayer) { Actor.Layer = TopLayer; }
			else { Actor.SetLayer(Track.Layer); }
		}
		Playback.Layer = Actor.Layer;
		Actor.Story = this;
		Actor.Sheet = Sheet;
		Actor.SetState(FClassicActor::InScene);
		if ((Data->Flags & PageFlags::Places) != 0)
		{
			Actor.Place = {Actor.bKeepsPlace && &Actor != &Camera ? Track.X : World.Around(Track.X), Track.Y};
			Actor.Face((Track.Flags & TrackFlags::TurnedRound) != 0 ? -1.0f : 1.0f);
		}
		SetFloating(Actor, (Track.Flags & TrackFlags::Floats) != 0);
		Actor.bNoShadow = (Track.Flags & TrackFlags::NoShadow) != 0;
		Actor.bHidden = (Track.Flags & TrackFlags::Hidden) != 0;
		Actor.bUnlit = (Track.Flags & TrackFlags::Unlit) != 0;
		FClassicActor::FColour Tint{};
		for (std::size_t I = 0; I < 4; ++I) { Tint[I] = std::min(1.0f, static_cast<float>(Track.Colour[I]) * ByteUnit); }
		Actor.SetTint(Tint, 0);
	}

	void FClassicDrama::Step()
	{
		if (!bPlays) { return; }
		if (const FClassicPlayer* const By = bChat ? Her() : nullptr; By != nullptr && By->Buttons().Pressed(EClassicButton::Cancel)) { return End(); }
		if (0 < Wait)
		{
			--Wait;
			return;
		}
		FScenePageInput Input;
		Input.VoicePreparing = Host.VoicePreparing();
		Input.SkipPressed = Host.PutsLineOn();
		if (!Player.Step(*this, Input)) { End(bChat); }
	}

	void FClassicDrama::End(bool bLeavesSaid)
	{
		if (!std::exchange(bPlays, false)) { return; }
		if (!bLeavesSaid) { Host.CloseBalloons(); }
		if (FClassicPlayer* const By = Her())
		{
			if (bHoldsHer) { By->bTalkHolds = true; }
			if (bChat) { By->HasSpoken(); }
		}
		const std::span<const FSceneTrackPlayback> Playbacks = std::as_const(Player).TrackStates();
		for (std::size_t Index = 0; Index < Data->Tracks.size(); ++Index)
		{
			FClassicActor* const Actor = World.Find(Data->Tracks[Index].Actor);
			if (Actor == nullptr) { continue; }
			Actor->Layer = Playbacks[Index].Layer;
			Actor->SetOpacity(1.0f, 0);
			Actor->Speed = {};
			SetFloating(*Actor, false);
			Actor->SceneEnds();
		}
		for (const auto& Actor : World.Actors())
		{
			if (Actor->Story == this) { Actor->Story = nullptr; }
		}
		std::erase_if(World.Effects, [this](const FClassicEffect& Effect) { return Effect.Story == this; });
		Camera.Rest();
		Camera.StopShaking();
		Director.EndScene();
		if (!bLeavesSaid) { Host.StopVoice(); }
	}

	void FClassicDrama::ResumePageVoice()
	{
		if (!Host.IsPeaceful()) { Stage.Restart(); }
		Host.ResumeVoice();
	}

	void FClassicDrama::CloseBalloonsAndStopVoice()
	{
		Host.CloseBalloons();
		Host.StopVoice();
	}

	void FClassicDrama::SetDeferredAnimation(uint32 Actor, int16 Animation, bool KeepFrame)
	{
		SetAnimation(ActorOf(Actor), Animation, KeepFrame);
	}

	void FClassicDrama::HideActor(uint32 Actor) { ActorOf(Actor).bHidden = true; }

	void FClassicDrama::StepTrack(uint32 Actor, uint16, const FSceneTrack& Track, FSceneTrackPlayback& Playback,
		const FSceneTrackTick& Tick)
	{
		FClassicActor& Of = ActorOf(Actor);
		if (Tick.RestartVoice && 0 <= Data->Sound)
		{
			constexpr float MillisecondsAStep = 16.68335f;
			Host.PlayVoiceFrom(Data->Sound, static_cast<uint32>(TruncateToInt32(static_cast<float>(Tick.Clock) * MillisecondsAStep)));
			if (bChat) { PlaceVoice(); }
			Host.ResumeVoice();
		}
		if (Tick.Key) { Give(Of, Track, *Tick.Key, Playback); }
		if (Playback.MoveKey) { Advance(Of, Track.Keys[*Playback.MoveKey], Playback); }
	}

	void FClassicDrama::Give(FClassicActor& Actor, const FSceneTrack& Track, uint16 Index, FSceneTrackPlayback& Playback)
	{
		const FSceneKey& Key = Track.Keys[Index];
		using enum ESceneKeyKind;
		if (Key.Kind != None && Key.Kind != Hide && (Key.Fields & KeyFields::StaysHidden) == 0) { Actor.bHidden = false; }
		switch (Key.Kind)
		{
		case Animate:
		case Place: Pose(Actor, Key, Playback); break;
		case Move:
		case MoveOn:
		case Approach:
		case Drift: FClassicDrama::Move(Actor, Key, Index, Playback); break;
		case Balloon:
		case UncheckedBalloon: Host.OpenBalloon(Actor, Key); break;
		case Fade:
			if (Actor.bBody) { Actor.SetOpacity(std::clamp(std::bit_cast<float>(Key.Integers[0]), 0.0f, 1.0f), Key.Length); }
			break;
		case Hide: Actor.bHidden = true; break;
		case Effect: MakeEffect(Actor, Key); break;
		case Tint:
			if (Actor.bBody)
			{
				Actor.SetTint({PartOfByte(Key.Integers[0]), PartOfByte(Key.Integers[1]), PartOfByte(Key.Integers[2]),
					PartOfByte(Key.Integers[3])}, Key.Length);
			}
			break;
		case ESceneKeyKind::Command: FClassicDrama::Command(Actor, Key, Playback); break;
		case None: break;
		}
	}

	void FClassicDrama::Pose(FClassicActor& Actor, const FSceneKey& Key, FSceneTrackPlayback& Playback) const
	{
		const float Side = SideOf(Actor, Key);
		const int16 Next = NextAnimationOf(Actor, Key);
		if (Key.Kind == ESceneKeyKind::Place) { SetFloating(Actor, (Key.Options & KeyOptions::Floats) != 0); }
		Actor.TakeAnimation(Key);
		SetLayer(Actor, Key, Playback.Layer);
		Playback.NextAnimation = Next;
		Playback.NextAnimationTicks = std::bit_cast<int16>(Key.Length);
		Playback.KeepNextFrame = (Key.Options & KeyOptions::KeepsNextFrame) != 0;
		Actor.Face(Side);
		if (Key.Kind == ESceneKeyKind::Place)
		{
			Playback.MoveKey.reset();
			Playback.MovePhase = 0;
			Actor.Place = {Key.Values[0], Key.Values[1]};
			Actor.Speed = {};
		}
		Actor.SetState(FClassicActor::InScene);
	}

	void FClassicDrama::Move(FClassicActor& Actor, const FSceneKey& Key, uint16 Index, FSceneTrackPlayback& Playback) const
	{
		const float Side = SideOf(Actor, Key);
		SetFloating(Actor, (Key.Options & KeyOptions::Floats) != 0);
		const int16 Next = NextAnimationOf(Actor, Key);
		if (0 <= Next) { SetAnimation(Actor, Next, (Key.Options & KeyOptions::KeepsNextFrame) != 0); }
		else
		{
			if (Next == AnimationNotFound) { Actor.bHidden = true; }
			Actor.TakeAnimation(Key);
		}
		FSceneMoveState& Motion = Playback.Motion;
		const float Time = TimeOf(Key);
		if (Key.Kind == ESceneKeyKind::Approach)
		{
			const float Share = 1.0f / Time;
			Motion.WalkTarget = {World.Around(Key.Values[0]), Key.Values[1]};
			for (std::size_t I = 0; I < 2; ++I) { Motion.WalkSpeed[I] = (Motion.WalkTarget[I] - Actor.Place[I]) * Share; }
			Motion.AccelerationTime = AtLeastOne(Key.Integers[0]);
			Motion.BrakingTime = AtLeastOne(Key.Integers[1]);
			Motion.WalkPhase = 0;
			Motion.GoalSpeed = Motion.Speed = {};
		}
		else
		{
			if (Key.Kind == ESceneKeyKind::Drift)
			{
				Motion.DriftDistance = {Key.Values[2], Key.Values[3]};
				Motion.Travelled = {};
				Motion.GoalSpeed = {Key.Values[2] / Time, Key.Values[3] / Time};
			}
			else { Motion.GoalSpeed = {(World.Around(Key.Values[0]) - Actor.Place[0]) / Time, (Key.Values[1] - Actor.Place[1]) / Time}; }
			if (Key.Kind != ESceneKeyKind::MoveOn || !Playback.MoveKey) { Motion.Speed = {}; }
			Actor.Speed = {};
		}
		SetLayer(Actor, Key, Playback.Layer);
		Playback.MoveKey = Index;
		Playback.MovePhase = 0;
		Actor.Face(Side);
		Actor.SetState(FClassicActor::InScene);
	}

	void FClassicDrama::Command(FClassicActor& Actor, const FSceneKey& Key, FSceneTrackPlayback& Playback) const
	{
		float Side = SideOf(Actor, Key);
		Actor.Key = Key;
		SetLayer(Actor, Key, Playback.Layer);
		Playback.NextAnimation = NoAnimation;
		Playback.NextAnimationTicks = 0;
		const std::span<const FClassicCommand> Known = Actor.Commands();
		const auto Found = std::ranges::find(Known, std::string_view(Key.Command), &FClassicCommand::Name);
		if (Found == Known.end() || !Found->bKeepsMove)
		{
			Playback.MoveKey.reset();
			Playback.MovePhase = 0;
		}
		if (Found == Known.end()) { return; }
		if (Found->bTurns)
		{
			SetFloating(Actor, (Key.Options & KeyOptions::Floats) != 0);
			Side = (Key.Options & KeyOptions::TurnedRound) != 0 ? -1.0f : 1.0f;
		}
		Actor.Face(Side);
		Actor.SetState(Found->State);
	}

	void FClassicDrama::MakeEffect(const FClassicActor& Actor, const FSceneKey& Key)
	{
		std::optional<FClassicEffect> Effect = World.MakeEffect(Key.Integers[0]);
		if (!Effect) { return; }
		FClassicEffect& Made = *Effect;
		const bool bMirrored = (Key.Options & KeyOptions::TurnedRound) != 0;
		Made.Story = this;
		Made.Picture.Sprite.DisplayList = TopLayer;
		Made.Off = {Key.Values[2], Key.Values[3]};
		Made.TurnedMore = static_cast<float>(Key.Integers[1]) * (bMirrored ? -1.0f : 1.0f) * DegreesToRadians;
		Made.Place = {Made.Off[0] + Actor.Place[0], Made.Off[1] + Actor.Place[1]};
		Made.Turn = Made.TurnedMore + Actor.Turn;
		Made.bMirrored = bMirrored;
		Made.With = (Key.Flags & EffectFlags::Stays) != 0 ? &Actor : nullptr;
		Made.Drawings = Key.Length;
		Made.bEndsAtMark = (Key.Flags & EffectFlags::EndsAtMark) != 0 || Key.Length == 0;
		World.Effects.push_back(std::move(Made));
	}

	void FClassicDrama::Advance(FClassicActor& Actor, const FSceneKey& Key, FSceneTrackPlayback& Playback) const
	{
		constexpr float Stopped = 0.03125f, Arrived = 0.2f, Quickening = 0.9f;
		enum : uint8 { Goes, Slows, IsOver };
		FSceneMoveState& Motion = Playback.Motion;
		if (Key.Kind == ESceneKeyKind::Approach)
		{
			if (Motion.WalkPhase == IsOver) { return; }
			Motion.WalkTarget[0] = World.Around(Motion.WalkTarget[0]);
			const float Left = Distance(Actor.Place, Motion.WalkTarget);
			if (Motion.WalkPhase == Goes && Length(Actor.Speed) * Motion.BrakingTime <= Left)
			{
				const float Share = 1.0f / Motion.AccelerationTime;
				for (std::size_t I = 0; I < 2; ++I) { Actor.Speed[I] += (Motion.WalkSpeed[I] - Actor.Speed[I]) * Share; }
				Motion.AccelerationTime = std::max(1.0f, Motion.AccelerationTime * Quickening);
				return;
			}
			Motion.WalkPhase = Slows;
			const float Share = 1.0f / Motion.BrakingTime;
			for (std::size_t I = 0; I < 2; ++I) { Actor.Speed[I] = (Motion.WalkTarget[I] - Actor.Place[I]) * Share; }
			if (Left < Arrived)
			{
				Actor.Speed = {};
				Actor.Place = Motion.WalkTarget;
				Motion.WalkPhase = IsOver;
			}
			return;
		}
		const bool bDrifts = Key.Kind == ESceneKeyKind::Drift;
		if (!bDrifts && Actor.AnimationOver() && Actor.Picture.Sprite.Set != nullptr
			&& Actor.FindAnimation(Key.NextAnimation) == Actor.Animation())
		{
			Actor.TakeAnimation(Key);
		}
		const float Time = std::max(1.0f, static_cast<float>(Key.Integers[0]) + (bDrifts ? 0.0f : 4.0f));
		bool bSlows = Playback.MovePhase == Slows;
		if (Playback.MovePhase == Goes)
		{
			Ease(Motion.Speed, Motion.GoalSpeed, Time);
			if (bDrifts)
			{
				for (std::size_t I = 0; I < 2; ++I) { Motion.Travelled[I] += Motion.Speed[I]; }
				if (Distance(Motion.DriftDistance, Motion.Travelled) <= Length(Motion.Speed)) { Playback.MovePhase = Slows; }
			}
			else
			{
				const float To = World.Around(Key.Values[0]);
				const float Across = Motion.Speed[0];
				bSlows = !(Across < 0.0f ? To < Actor.Place[0] : 0.0f < Across && Actor.Place[0] < To);
				if (bSlows) { Playback.MovePhase = Slows; }
			}
		}
		if (bSlows)
		{
			Ease(Motion.Speed, {}, Time);
			if (Length(Motion.Speed) < Length(Motion.GoalSpeed) * Stopped)
			{
				Motion.Speed = {};
				Playback.MoveKey.reset();
				Playback.MovePhase = IsOver;
			}
		}
		for (std::size_t I = 0; I < 2; ++I) { Actor.Place[I] = Motion.Speed[I] + Actor.Place[I]; }
	}
}
