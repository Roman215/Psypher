#include "Simulation/PlayerCameraTracking.h"

#include "Formats/RefinedParameters.h"
#include "Simulation/Math/EasedProgress.h"
#include "Simulation/PlayerCameraEnemies.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Psypher
{
	namespace
	{
		constexpr float Epsilon = std::numeric_limits<float>::epsilon();

		bool UpdateFraming(FPlayerCameraTracking& T, const FCameraEnemySurvey& Enemies, const FPlayerCameraMotion& M,
			const FRefinedView& Lap, float Range)
		{
			const auto& C = Enemies.Counts;
			T.Counts = C;
			T.NearbyEnemy = C.NearLeft || C.NearRight;
			switch (T.Framing)
			{
			case EPlayerCameraFraming::Initial:
				T.Framing = EPlayerCameraFraming::Facing;
				return true;
			case EPlayerCameraFraming::Facing:
				if (T.NearbyEnemy || (C.FarLeft && M.Velocity[0] < 0) || (C.FarRight && M.Velocity[0] > 0))
				{
					T.Framing = EPlayerCameraFraming::Enemies;
					return true;
				}
				return M.Facing[0] * T.PreviousFacing[0] < 0;
			case EPlayerCameraFraming::Enemies:
				if (!(T.NearbyEnemy || C.FarLeft || C.FarRight))
				{
					T.Framing = EPlayerCameraFraming::Facing;
					return true;
				}
				const auto Old = T.Side;
				T.Side = Enemies.Side(Lap, Range);
				return T.Side != Old;
			}
			return false;
		}

		int32 PredictLanding(const FPlayerCameraMotion& M, const FCameraFloorHeight& FloorHeight, const FStageFloorCollision* Floors)
		{
			if (!FloorHeight && !Floors) { return -1; }
			auto [X, Y] = M.Position;
			auto [Vx, Vy] = M.Velocity;
			if ((Vx > 0 && M.BlockRight) || (Vx < 0 && M.BlockLeft)) { Vx = 0; }
			Vy = std::max(0.f, Vy);
			for (int32 Tick = 0; Tick < 38; ++Tick)
			{
				Vy += 0.7f;
				const float Height = FloorHeight ? FloorHeight(X, Y) : Floors->HeightAt(X, Y);
				if (std::abs(Vy) > std::abs(Y - Height)) { return Tick; }
				X += Vx;
				Y += Vy;
			}
			return -1;
		}

		void UpdateHeight(FPlayerCameraTracking& T, const FPlayerCameraMotion& M, const FCameraFloorHeight& FloorHeight,
			const FStageFloorCollision* Floors)
		{
			if (M.Grounded)
			{
				T.LandingTicks = T.LandingDelay = 0;
			}
			else
			{
				const int32 Ticks = PredictLanding(M, FloorHeight, Floors);
				if (T.LandingDelay < 180 && (Ticks == -1 || (M.Velocity[1] > 0 && Ticks > T.LandingTicks))) { ++T.LandingDelay; }
				else
				{
					T.LandingTicks = Ticks;
					T.LandingDelay = 0;
				}
			}
			const float Goal = T.LandingTicks < 0 ? 1.f : static_cast<float>(T.LandingTicks) / 38.f;
			const float Difference = Goal - T.LandingFraction;
			if (std::abs(Difference) >= Epsilon && std::abs(Difference * 0.99f) >= Epsilon)
			{
				const float MaxStep = T.WasGrounded ? 0.005f : 0.2f;
				const float Step = std::clamp(Difference * 0.99f, -MaxStep, MaxStep);
				T.LandingFraction += Step;
				if ((Step > 0 && T.LandingFraction > Goal) || (Step <= 0 && T.LandingFraction < Goal)) { T.LandingFraction = Goal; }
			}
			const float Z = std::clamp(T.Pose.Zoom, 0.7f, 1.f);
			const float Air = ((Z - 0.7f) / -0.3f + 1.f) * 30.f - 30.f;
			T.Lead[1] = T.LandingFraction * Air + (1.f - T.LandingFraction) * -150.f;
		}

		float HorizontalStep(float Delta, float Moved, float Front, const FPlayerCameraMotion& M)
		{
			const float Distance = std::abs(Moved);
			float Step = Delta * 0.045f;
			if (Moved * Delta > 0 && Distance >= Epsilon)
			{
				const float T = Distance / 20.f;
				if (Distance < 1) { Step = Delta * 0.1f; }
				else if (Distance > 20) { Step = Delta; }
				else { Step = Delta * (T + (1.f - T) * 0.1f); }
			}
			if (std::abs(Delta) > 60) { Step = Moved * Delta >= 0 || std::abs(Delta) <= Front ? Delta * 0.1f : 0; }
			if (M.Action == 7 && (M.Character == 0 || M.Character == 2 || M.Character == 3)) { Step = Delta * 0.1f; }
			return Step;
		}

		float VerticalStep(float Delta, float Speed)
		{
			float Step;
			if (std::abs(Speed) < Epsilon || Speed * Delta <= 0) { Step = Delta * (Speed > 0 ? 0.1f : 0.045f); }
			else if (Speed < 0) { Step = Delta * 0.15f; }
			else if (Speed > 8) { Step = Delta * 0.4f; }
			else
			{
				const float T = Speed * 0.125f;
				// The low-speed descent mixes the second coefficient in double precision.
				Step = static_cast<float>(Delta * (static_cast<double>(T * 0.4f) + (1.f - T) * 0.15));
			}
			const float MinStep = std::abs(Delta) < 0.45f ? Delta : std::copysign(0.45f, Delta);
			return std::abs(Step) < std::abs(MinStep) ? MinStep : Step;
		}

		float StopAt(float Next, float Step, float Target)
		{
			return (Step > 0 && Next > Target) || (Step < 0 && Next < Target) ? Target : Next;
		}

		void ApplyPoint(FPlayerCameraTracking& T, const FRefinedView& Lap)
		{
			if (std::abs(T.PointWeight) < Epsilon) { return; }
			const float Weight = T.PointWeight, Other = 1.f - Weight;
			T.Pose.X = Other * Lap.NearerX(T.Pose.X) + Weight * Lap.NearerX(T.Point[0]);
			T.Pose.Y = Other * T.Pose.Y + Weight * T.Point[1];
			if (T.PointDuration != 0)
			{
				const float Left = std::clamp(1.f - static_cast<float>(T.PointTime) / static_cast<float>(T.PointDuration), 0.f, 1.f);
				const float Blend = 1.f - Left * Left;
				T.PointWeight = (1.f - Blend) * T.PointWeightStart + Blend * T.PointWeightEnd;
				if (T.PointTime >= T.PointDuration) { T.PointDuration = 0; }
				T.PointTime = static_cast<int32>(static_cast<uint32>(T.PointTime) + 1);
			}
		}
	}

	FPlayerCameraStyle FPlayerCameraStyle::FromParameters(const FRefinedParameters& P)
	{
		return {P.Float(334), {P.Float(335), P.Float(337), P.Float(338), P.Float(339)},
			{P.Float(336), P.Float(340), P.Float(341), P.Float(342)}, P.Float(343)};
	}

	void FPlayerCameraTracking::Reset(const FStageCameraPlayer& Player)
	{
		const auto LastSide = Side;
		const auto LastCounts = Counts;
		const bool Near = NearbyEnemy;
		*this = {};
		Side = LastSide;
		Counts = LastCounts;
		NearbyEnemy = Near;
		Pose = Player.Tracking.value_or(FStageCameraPose{Player.Position[0], Player.Position[1], 1});
		Target = Player.Position;
		TargetZoom = Pose.Zoom;
	}

	void FPlayerCameraTracking::Advance(const FStageCameraLayout& Stage, const FStageCameraSequence& Camera,
		const FPlayerCameraMotion& M, std::span<const FPlayerCameraEnemy> Enemies, const FCameraFloorHeight& FloorHeight,
		const FPlayerCameraStyle& Style, FPlayerCameraOptions Options)
	{
		if (M.SkipTracking) { return; }
		if (!SnapHorizontal)
		{
			for (float& V : Offset) { V -= V * 0.1f; }
		}
		const FRefinedView Lap{M.Position[0], Stage.Loop, Stage.StageWidth, Stage.StageReach};
		const auto Survey = SurveyCameraEnemies(M, Enemies, Lap, Style.EnemyRange);
		const bool Ranged = M.Character == 2;
		const auto& Movement = Ranged ? Style.Ranged : Style.Melee;
		const float Front = (Ranged && !M.UseMeleeLead ? Style.Ranged.Front : Style.Melee.Front) /
			(std::abs(Camera.Pose.Zoom) < Epsilon ? 1.f : Camera.Pose.Zoom);
		if (UpdateFraming(*this, Survey, M, Lap, Style.EnemyRange))
		{
			LeadTime = 0;
			LeadSpeed = 1;
			StartLeadX = Lead[0];
			const float Direction = Framing == EPlayerCameraFraming::Facing ? M.Facing[0] : static_cast<int32>(Side) - 1.f;
			TargetLeadX = Front * Direction;
		}
		PreviousFacing = M.Facing;
		const float T = Simulation::EasedProgress(LeadTime, 0.f, Movement.Time, Movement.Acceleration, Movement.Deceleration);
		if (Options.DisableLead) { TargetLeadX = 0; }
		Lead[0] = T * TargetLeadX + (1.f - T) * StartLeadX;
		UpdateHeight(*this, M, FloorHeight, Stage.Floors ? &*Stage.Floors : nullptr);
		const float Moved = M.Position[0] - Lap.NearerX(M.PreviousX);
		LeadSpeed += std::abs(Moved) * 0.01f;
		if (std::abs(LeadTime) >= Epsilon || (Moved * M.Facing[0] > 0 && std::abs(Moved) >= Style.StartDistance) ||
			M.StartLead || StartLead) { LeadTime += LeadSpeed + 1.f; }
		LeadSpeed *= 0.98f;
		Target = {M.Position[0] + Lead[0], M.Position[1] + Lead[1]};
		const float Dx = Lap.NearerX(Target[0]) - Lap.NearerX(Pose.X);
		const float StepX = SnapHorizontal ? Dx : HorizontalStep(Dx, Moved, Front, M);
		Pose.X = StopAt(Lap.NearerX(Pose.X + StepX), StepX, Target[0]);
		const float StepY = VerticalStep(Target[1] - Pose.Y, M.Velocity[1]);
		if (WasGrounded || StepY * M.Velocity[1] >= 0) { Pose.Y = StopAt(Pose.Y + StepY, StepY, Target[1]); }
		else { Pose.Y += 0.f; }
		ApplyPoint(*this, Lap);
		if (Camera.Mode() != EStageCameraMode::Focus && Camera.FollowCountdown < 1)
		{
			UpdateEnemyZoom(*this, Survey, M, Lap, Camera.BaseZoom, Options.ZoomSetting);
		}
		WasGrounded = M.Grounded;
		StartLead = SnapHorizontal = false;
	}
}
