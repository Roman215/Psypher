#pragma once

#include "Presentation/StageCameraViews.h"

namespace Psypher::Tests
{
	/** A pose to confine, its drawing offset and the player's place, for a camera driven by hand. */
	struct FStageCameraUpdate
	{
		FStageCameraPose Target;
		std::array<float, 2> DrawOffset{};
		std::optional<std::array<float, 2>> PlayerPosition;
		bool StageActive = true;
		bool HorizontalWall = false;
	};

	/** Confine the camera to a pose, publish its lane and shared views, and give back the pose before drawing offsets. */
	inline FStageCameraPose ApplyStageCamera(Presentation::FDisplayList& List, const FStageCameraLayout& Layout,
		const FStageCameraUpdate& Update)
	{
		const FStageCameraViews Views{ConstrainStageCamera(Update.Target, Layout, Update.StageActive, Update.HorizontalWall),
			Update.DrawOffset, Update.PlayerPosition};
		Presentation::PublishStageCameraViews(List, Layout, Views);
		return Views.Pose;
	}

	/** The camera task's drawing-only update, published. Its target sequence and clocks stay at the current tick. */
	inline void AdvanceStageCameraDrawing(Presentation::FDisplayList& List, const FStageCameraLayout& Layout,
		FStageCameraSequence& Sequence, Simulation::FMersenneTwister& Random,
		std::optional<std::array<float, 2>> PlayerPosition, bool StageActive = true, bool HorizontalWall = false)
	{
		Presentation::PublishStageCameraViews(List, Layout,
			TickStageCameraDrawing(Layout, Sequence, Random, PlayerPosition, StageActive, HorizontalWall));
	}

	/** The player's camera sample brought up to date, then a camera tick run and published. */
	inline void AdvanceTrackedStageCamera(Presentation::FDisplayList& List, const FStageCameraLayout& Layout,
		FStageCameraSequence& Sequence, Simulation::FMersenneTwister& Random, FPlayerCameraTracking& Tracking,
		const FPlayerCameraStyle& Style, const FPlayerCameraFrame& Frame, FStageCameraInputs Inputs = {},
		std::array<float, 2> DrawOffset = {}, bool StageActive = true, bool HorizontalWall = false)
	{
		Tracking.Advance(Layout, Sequence, Frame.Motion, Frame.Enemies, Frame.FloorHeight, Style, Frame.Options);
		Inputs.Player = {Frame.Motion.Position, Tracking.Pose, Tracking.Offset};
		Presentation::AdvanceStageCamera(List, Layout, Sequence, Random, Inputs, DrawOffset, StageActive, HorizontalWall);
	}

	/** A stage entered at the player's place (a shooting stage with its automatic speed across), published. */
	inline void EnterStageCamera(Presentation::FDisplayList& List, const FStageCameraLayout& Layout,
		FStageCameraSequence& Sequence, FStageCameraPlayer* Player, std::optional<float> AutoScroll = {},
		bool StageActive = true, bool HorizontalWall = false)
	{
		if (const auto Views = EnterStageCameraSequence(Layout, Sequence, Player, AutoScroll, StageActive, HorizontalWall))
		{
			Presentation::PublishStageCameraViews(List, Layout, *Views);
		}
	}
}
