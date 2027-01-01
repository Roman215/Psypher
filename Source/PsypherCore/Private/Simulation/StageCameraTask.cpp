#include "Simulation/StageCameraTask.h"

namespace Psypher
{
	FStageCameraViews ConfineStageCameraViews(const FStageCameraLayout& Layout, FStageCameraSequence& Sequence,
		FStageCameraPose Target, std::array<float, 2> DrawOffset, std::optional<std::array<float, 2>> PlayerPosition,
		bool StageActive, bool HorizontalWall)
	{
		Sequence.Pose = ConstrainStageCamera(Target, Layout, StageActive, HorizontalWall);
		return {Sequence.Pose, DrawOffset, PlayerPosition};
	}

	std::optional<FStageCameraViews> EnterStageCameraSequence(const FStageCameraLayout& Layout,
		FStageCameraSequence& Sequence, FStageCameraPlayer* Player, std::optional<float> AutoScroll, bool StageActive,
		bool HorizontalWall)
	{
		if (!Player)
		{
			return std::nullopt;
		}
		Sequence.Shake.ClearWaves();
		Sequence.BaseZoom = Layout.MinimumZoom;
		Sequence.ScrollSpeed = AutoScroll.value_or(0.0f);
		Sequence.ShootingLapOffset = 0;
		const FStageCameraPose Start{Player->Position[0], Player->Position[1], Layout.MinimumZoom};
		// The entry publishes the shake's last offset: the waves are cleared, not the offset they left.
		const FStageCameraViews Views = ConfineStageCameraViews(Layout, Sequence, Start, Sequence.Shake.Offset(),
			Player->Position, StageActive, HorizontalWall);
		Player->Tracking = FStageCameraPose{Start.X, Start.Y, Sequence.Pose.Zoom};
		Player->TrackingOffset = {};
		Sequence.SetMode(AutoScroll ? EStageCameraMode::Scroll : EStageCameraMode::Follow);
		Sequence.FollowCountdown = 180;
		return Views;
	}

	FStageCameraViews TickStageCameraSequence(const FStageCameraLayout& Layout, FStageCameraSequence& Sequence,
		Simulation::FMersenneTwister& Random, const FStageCameraInputs& Inputs, std::array<float, 2> DrawOffset,
		bool StageActive, bool HorizontalWall)
	{
		Sequence.Advance(Layout, Inputs);
		if (!Inputs.SuspendShake)
		{
			Sequence.Shake.Advance(Random);
		}
		DrawOffset[0] += Sequence.Shake.Offset()[0];
		DrawOffset[1] += Sequence.Shake.Offset()[1];
		const auto Player = Inputs.Player ? std::optional{Inputs.Player->Position} : std::nullopt;
		return ConfineStageCameraViews(Layout, Sequence, Sequence.Pose, DrawOffset, Player, StageActive, HorizontalWall);
	}

	FStageCameraViews TickStageCameraDrawing(const FStageCameraLayout& Layout, FStageCameraSequence& Sequence,
		Simulation::FMersenneTwister& Random, std::optional<std::array<float, 2>> PlayerPosition, bool StageActive,
		bool HorizontalWall)
	{
		Sequence.Shake.Advance(Random);
		return ConfineStageCameraViews(Layout, Sequence, Sequence.Pose, Sequence.Shake.Offset(), PlayerPosition,
			StageActive, HorizontalWall);
	}

	void FStageCameraTask::Enter(FStageCameraPlayer* Player, std::optional<float> AutoScroll)
	{
		if (auto Views = EnterStageCameraSequence(Layout, Sequence, Player, AutoScroll, StageActive, HorizontalWall))
		{
			Published = *Views;
		}
	}

	void FStageCameraTask::Tick(Simulation::FMersenneTwister& Random, const FStageCameraInputs& Inputs)
	{
		Published = TickStageCameraSequence(Layout, Sequence, Random, Inputs, {}, StageActive, HorizontalWall);
	}

	void FStageCameraTask::TickDrawing(Simulation::FMersenneTwister& Random,
		std::optional<std::array<float, 2>> PlayerPosition)
	{
		Published = TickStageCameraDrawing(Layout, Sequence, Random, PlayerPosition, StageActive, HorizontalWall);
	}
}
