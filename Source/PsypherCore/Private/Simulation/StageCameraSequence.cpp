#include "Simulation/StageCameraSequence.h"

#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Math/EasedProgress.h"
#include "Simulation/RefinedView.h"

#include <bit>
#include <cmath>

namespace Psypher
{
	namespace
	{
		float CameraZoom(float Value)
		{
			return Value < 0.3f ? 0.3f : Simulation::MinimumOf(3.f, Value);
		}

		FStageCameraPose PlayerPose(const FStageCameraPose& Current, const std::optional<FStageCameraPlayer>& Player)
		{
			if (!Player) { return Current; }
			if (!Player->Tracking) { return {Player->Position[0], Player->Position[1] - 150.f, Current.Zoom}; }
			auto Pose = *Player->Tracking;
			Pose.X += Player->TrackingOffset[0];
			Pose.Y += Player->TrackingOffset[1];
			return Pose;
		}

		uint32 EndTick(FCameraBlendTime Time)
		{
			return static_cast<uint32>(Time.Delay) + static_cast<uint32>(Time.Duration);
		}

		float Weight(uint32 Tick, FCameraBlendTime Time, bool Symmetric = false)
		{
			const float T = static_cast<float>(Tick);
			const float Start = static_cast<float>(Time.Delay);
			const float End = static_cast<float>(std::bit_cast<int32>(EndTick(Time)));
			const float Out = Symmetric ? std::trunc(static_cast<float>(Time.Duration) * 0.5f) - 4.f
				: static_cast<float>(static_cast<int64>(Time.Duration) - 4);
			const float In = Symmetric ? Out : 2.f;
			return Simulation::EasedProgress(T, Start, End, In, Out);
		}

		float Blend(float From, float To, float T) { return (1.f - T) * From + T * To; }
	}

	void FStageCameraSequence::SetPhase(EStageFocusPhase NewPhase)
	{
		CurrentPhase = NewPhase;
		PhaseTime = 0;
	}

	void FStageCameraSequence::SetMode(EStageCameraMode NewMode)
	{
		CurrentMode = NewMode;
		ModeTime = 0;
		SetPhase(EStageFocusPhase::Enter);
		FirstFocusStep = true;
	}

	void FStageCameraSequence::BeginFocus(const FStageCameraFocus& Request)
	{
		Focus = Request;
		Released = false;
		ReturnMode = EStageCameraMode::Follow;
		if (CurrentMode != EStageCameraMode::Focus)
		{
			ReturnMode = CurrentMode;
			ReturnZoom = Pose.Zoom;
		}
		Destination = {Request.Position[0], Request.Position[1], Request.Zoom};
		SetMode(EStageCameraMode::Focus);
	}

	void FStageCameraSequence::ReleaseFocus() { Released = true; }

	void FStageCameraSequence::ResumePlayerFollow(const std::optional<FStageCameraPlayer>& Player)
	{
		EndFocusTask(TaskSerial);
		Focus = {};
		Released = false;
		SetMode(EStageCameraMode::Follow);
		Pose = PlayerPose(Pose, Player);
		Pose.Zoom = CameraZoom(Pose.Zoom);
	}

	void FStageCameraSequence::ReleaseFocus(int32 ReturnTicks)
	{
		Focus.PositionOut = Focus.ZoomOut = {0, ReturnTicks};
		ReleaseFocus();
	}

	void FStageCameraSequence::FocusStep(const FStageCameraLayout& Stage, const FStageCameraInputs& Input)
	{
		if (FirstFocusStep)
		{
			Entry = Pose;
			FirstFocusStep = false;
		}
		if (!Input.Player)
		{
			SetMode(ReturnMode);
			return;
		}
		auto Base = PlayerPose(Pose, Input.Player);
		if (ReturnMode == EStageCameraMode::Scroll)
		{
			Base.X = Pose.X + ScrollSpeed;
			Base.Y = Input.Player->Position[1];
			if (Input.EndScroll) { SetMode(EStageCameraMode::Follow); }
		}
		const bool Stop = Released || Input.InterruptFocus;
		float PositionWeight = 1, ZoomWeight = 1;
		float FromZoom = Entry.Zoom;
		if (CurrentPhase == EStageFocusPhase::Enter)
		{
			if (Stop)
			{
				Destination = Pose;
				SetPhase(EStageFocusPhase::Leave);
				return;
			}
			if (PhaseTime > EndTick(Focus.PositionIn) && PhaseTime > EndTick(Focus.ZoomIn))
			{
				SetPhase(EStageFocusPhase::Hold);
				return;
			}
			Base = Entry;
			PositionWeight = Weight(PhaseTime, Focus.PositionIn);
			ZoomWeight = Weight(PhaseTime, Focus.ZoomIn, Focus.SymmetricZoomIn);
		}
		else if (CurrentPhase == EStageFocusPhase::Hold)
		{
			Holding = true;
			if (Stop || (Focus.HoldTicks >= 0 && PhaseTime > static_cast<uint32>(Focus.HoldTicks)))
			{
				Holding = false;
				Destination = Pose;
				SetPhase(EStageFocusPhase::Leave);
				return;
			}
		}
		else
		{
			FromZoom = ReturnZoom;
			PositionWeight = 1.f - Weight(PhaseTime, Focus.PositionOut);
			ZoomWeight = 1.f - Weight(PhaseTime, Focus.ZoomOut);
			if (PhaseTime > EndTick(Focus.PositionOut) && PhaseTime > EndTick(Focus.ZoomOut)) { SetMode(ReturnMode); }
		}
		Pose.Zoom = CameraZoom(Blend(FromZoom, Destination.Zoom, ZoomWeight));
		float X = Destination.X, Y = Destination.Y;
		if (CurrentPhase != EStageFocusPhase::Leave && Focus.Subject)
		{
			if (Input.Subject && Input.Subject->Id == *Focus.Subject)
			{
				const auto& At = Focus.UseSubjectAnchor ? Input.Subject->Anchor : Input.Subject->Position;
				const float Scale = Focus.ScaleOffsetByInverseZoom ? 1.f / Pose.Zoom : 1.f;
				X = At[0] + Scale * Focus.Position[0];
				Y = At[1] + Scale * Focus.Position[1];
			}
			else
			{
				Destination.X = X = Pose.X;
				Destination.Y = Y = Pose.Y;
				SetPhase(EStageFocusPhase::Leave);
			}
		}
		const FRefinedView Lap{Input.Player->Position[0], Stage.Loop, Stage.StageWidth, Stage.StageReach};
		Pose.X = Blend(Lap.NearerX(Base.X), Lap.NearerX(X), PositionWeight);
		Pose.Y = Blend(Base.Y, Y, PositionWeight);
	}

	void FStageCameraSequence::Advance(const FStageCameraLayout& Stage, const FStageCameraInputs& Input)
	{
		if (Frozen)
		{
			Frozen = Input.KeepFrozen;
			return;
		}
		// The task dispatches a changed mode or substep again before it advances either clock.
		for (int Dispatch = 0; Dispatch < 51; ++Dispatch)
		{
			const auto ModeBefore = CurrentMode;
			const auto PhaseBefore = CurrentPhase;
			switch (CurrentMode)
			{
			case EStageCameraMode::Follow:
				Pose = PlayerPose(Pose, Input.Player);
				Pose.Zoom = CameraZoom(Pose.Zoom);
				FollowCountdown = FollowCountdown > 0 ? FollowCountdown - 1 : 0;
				break;
			case EStageCameraMode::FollowX:
				Pose.X = PlayerPose(Pose, Input.Player).X;
				break;
			case EStageCameraMode::Scroll:
				if (Input.Player)
				{
					Pose.X += ScrollSpeed;
					Pose.Y = Input.Player->Position[1];
				}
				if (Input.EndScroll) { SetMode(EStageCameraMode::Follow); }
				break;
			case EStageCameraMode::Focus:
				FocusStep(Stage, Input);
				break;
			}
			if (CurrentMode == ModeBefore && CurrentPhase == PhaseBefore) { break; }
		}
		++ModeTime;
		++PhaseTime;
	}
}
