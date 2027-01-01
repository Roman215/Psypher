#include "Simulation/RefinedSceneMotion.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		using FPair = std::array<float, 2>;
		using Simulation::EMultiplyAdd;

		float Length(FPair V, EMultiplyAdd Rule)
		{
			return std::sqrt(Simulation::MultiplyAdd(V[0], V[0], V[1] * V[1], Rule));
		}

		void Ease(FPair& Speed, FPair Goal, float Time)
		{
			for (unsigned I = 0; I < 2; ++I) { Speed[I] += (Goal[I] - Speed[I]) / Time; }
		}

		void Walk(FSceneMoveState& M, FSceneActorMotion& Actor, FRefinedView Stage, EMultiplyAdd Rule)
		{
			if (M.WalkPhase == 2) { return; }
			Stage.X = Actor.Position[0];
			const FPair Delta{M.WalkTarget[0] - Actor.Position[0], M.WalkTarget[1] - Actor.Position[1]};
			const float Distance = Length({Stage.NearerX(M.WalkTarget[0]) - Stage.X, Delta[1]}, Rule);
			if (M.WalkPhase == 0 && Length(Actor.Velocity, Rule) * M.BrakingTime <= Distance)
			{
				const float InverseTime = 1.f / M.AccelerationTime;
				for (unsigned I = 0; I < 2; ++I)
				{
					Actor.Velocity[I] += (M.WalkSpeed[I] - Actor.Velocity[I]) * InverseTime;
				}
				M.AccelerationTime = std::max(1.f, M.AccelerationTime * 0.9f);
				return;
			}
			M.WalkPhase = 1;
			const float InverseTime = 1.f / M.BrakingTime;
			Actor.Velocity = {Delta[0] * InverseTime, Delta[1] * InverseTime};
			if (Distance < 0.2f)
			{
				Actor.Position = M.WalkTarget;
				Actor.Velocity = {};
				M.WalkPhase = 2;
			}
		}
	}

	std::optional<FSceneMoveEntry> BeginRefinedSceneMove(const FSceneTrack& Data, uint16 Index,
		FSceneTrackPlayback& Track, FSceneActorMotion& Actor, const FSceneCommandContext& Context)
	{
		if (Index >= Data.Keys.size()) { return {}; }
		const auto& Key = Data.Keys[Index];
		using enum ESceneKeyKind;
		if (Key.Kind < Move || Key.Kind > Drift) { return {}; }
		auto& M = Track.Motion;
		const float Time = static_cast<float>(std::max<uint16>(1, Key.Length));
		if (Key.Kind == Approach)
		{
			// The track carries its horizontal destination. This key replaces only the vertical one.
			M.WalkTarget[1] = Key.Values[1];
			const float Inverse = 1.f / Time;
			for (unsigned I = 0; I < 2; ++I) { M.WalkSpeed[I] = (M.WalkTarget[I] - Actor.Position[I]) * Inverse; }
			M.AccelerationTime = std::max(1.f, static_cast<float>(Key.Integers[0]));
			M.BrakingTime = std::max(1.f, static_cast<float>(Key.Integers[1]));
			M.WalkPhase = 0;
			M.GoalSpeed = M.Speed = {};
		}
		else
		{
			if (Key.Kind == Drift)
			{
				M.DriftDistance = {Key.Values[2], Key.Values[3]};
				M.Travelled = {};
			}
			for (unsigned I = 0; I < 2; ++I)
			{
				const float Distance = Key.Kind == Drift ? M.DriftDistance[I] : Key.Values[I] - Actor.Position[I];
				M.GoalSpeed[I] = Distance / Time;
			}
			if (Key.Kind != MoveOn || !Track.MoveKey) { M.Speed = {}; }
			Actor.Velocity = {};
		}
		Track.MoveKey = Index;
		Track.MovePhase = 0;
		return FSceneMoveEntry{Context.LayerFor(Key, Track.Layer), Context.FacingFor(Key), Key.Kind != Drift};
	}

	void AdvanceRefinedSceneMove(const FSceneTrack& Data, FSceneTrackPlayback& Track,
		FSceneActorMotion& Actor, FRefinedView Stage, EMultiplyAdd Rule)
	{
		if (!Track.MoveKey || *Track.MoveKey >= Data.Keys.size()) { return; }
		const auto& Key = Data.Keys[*Track.MoveKey];
		auto& M = Track.Motion;
		if (Key.Kind == ESceneKeyKind::Approach)
		{
			Walk(M, Actor, Stage, Rule);
			return;
		}
		const bool Drift = Key.Kind == ESceneKeyKind::Drift;
		const float Time = std::max(1.f, static_cast<float>(Key.Integers[0]) + (Drift ? 0.f : 4.f));
		const bool WasBraking = Track.MovePhase == 1;
		if (Track.MovePhase == 0)
		{
			Ease(M.Speed, M.GoalSpeed, Time);
			if (Drift)
			{
				for (unsigned I = 0; I < 2; ++I) { M.Travelled[I] += M.Speed[I]; }
				const FPair Left{M.DriftDistance[0] - M.Travelled[0], M.DriftDistance[1] - M.Travelled[1]};
				if (Length(Left, Rule) <= Length(M.Speed, Rule)) { Track.MovePhase = 1; }
			}
			else
			{
				const bool Approaching = (M.Speed[0] < 0 && Key.Values[0] < Actor.Position[0])
					|| (M.Speed[0] > 0 && Actor.Position[0] < Key.Values[0]);
				if (!Approaching) { Track.MovePhase = 1; }
			}
		}
		if (Track.MovePhase == 1 && (!Drift || WasBraking))
		{
			Ease(M.Speed, {}, Time);
			if (Length(M.Speed, Rule) < Length(M.GoalSpeed, Rule) * 0.03125f)
			{
				M.Speed = {};
				Track.MoveKey.reset();
				Track.MovePhase = 2;
			}
		}
		for (unsigned I = 0; I < 2; ++I) { Actor.Position[I] += M.Speed[I]; }
	}
}
