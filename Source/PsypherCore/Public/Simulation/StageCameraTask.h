#pragma once

#include "Simulation/StageCameraSequence.h"

#include <array>
#include <optional>

namespace Psypher
{
	/** What the stage's views are published with: the confined pose, the drawing offset (the shake's), and the player's
	 * place, which lanes attached to her follow. */
	struct FStageCameraViews
	{
		FStageCameraPose Pose{0.0f, 0.0f, 0.8f};
		std::array<float, 2> DrawOffset{};
		std::optional<std::array<float, 2>> PlayerPosition;
	};

	/** The camera confined by the stage: the confined pose is kept as the next tick's start, and returned with what the
	 * views take. Gameplay reads only the pose; the offset moves the drawing alone. */
	PSYPHERCORE_API FStageCameraViews ConfineStageCameraViews(const FStageCameraLayout& Layout,
		FStageCameraSequence& Sequence, FStageCameraPose Target, std::array<float, 2> DrawOffset,
		std::optional<std::array<float, 2>> PlayerPosition, bool StageActive, bool HorizontalWall);

	/** A stage entered at the player's place, at the stage's least zoom, her tracking sample seeded with the confined
	 * zoom; a shooting stage takes its automatic speed. Nothing without a player. */
	PSYPHERCORE_API std::optional<FStageCameraViews> EnterStageCameraSequence(const FStageCameraLayout& Layout,
		FStageCameraSequence& Sequence, FStageCameraPlayer* Player, std::optional<float> AutoScroll,
		bool StageActive, bool HorizontalWall);

	/** One tick of the camera: its sequence (held while it is frozen), its shake (unless suspended), then confined with
	 * the shake's offset added to any given. */
	PSYPHERCORE_API FStageCameraViews TickStageCameraSequence(const FStageCameraLayout& Layout,
		FStageCameraSequence& Sequence, Simulation::FMersenneTwister& Random, const FStageCameraInputs& Inputs,
		std::array<float, 2> DrawOffset, bool StageActive, bool HorizontalWall);

	/** The camera's drawing-only tick: its shake, and the pose confined again, its sequence and clocks where they are. */
	PSYPHERCORE_API FStageCameraViews TickStageCameraDrawing(const FStageCameraLayout& Layout,
		FStageCameraSequence& Sequence, Simulation::FMersenneTwister& Random,
		std::optional<std::array<float, 2>> PlayerPosition, bool StageActive, bool HorizontalWall);

	/**
	 * The stage's camera task: its sequence and shake, ticked by the object manager's third pass with the player's
	 * camera target (or, while hit stop holds the camera's branch, only its shake, in its own draw pass), its pose
	 * confined by the stage and kept with what the stage's views are published with.
	 */
	class FStageCameraTask
	{
	public:
		explicit FStageCameraTask(const FStageCameraLayout& Stage) : Layout(Stage) {}

		FStageCameraSequence Sequence;
		/** The stage confines the camera only while it is active; a horizontal wall confines a looping stage across. */
		bool StageActive = true, HorizontalWall = false;
		/** The confined pose gameplay reads. */
		const FStageCameraPose& Pose() const { return Sequence.Pose; }
		/** The views as last published. */
		const FStageCameraViews& Views() const { return Published; }
		/** Its edges across: the centre less and plus half the 800-wide view at its zoom. */
		float Left() const { return -400.0f / Sequence.Pose.Zoom + Sequence.Pose.X; }
		float Right() const { return 400.0f / Sequence.Pose.Zoom + Sequence.Pose.X; }
		/** Its top and bottom edges: the centre less and plus half the 448-high view at its zoom. */
		float Top() const { return -224.0f / Sequence.Pose.Zoom + Sequence.Pose.Y; }
		float Bottom() const { return 224.0f / Sequence.Pose.Zoom + Sequence.Pose.Y; }

		/** Enters the stage at the player's place (none without her); see EnterStageCameraSequence. */
		PSYPHERCORE_API void Enter(FStageCameraPlayer* Player, std::optional<float> AutoScroll = {});
		/** One tick; see TickStageCameraSequence. */
		PSYPHERCORE_API void Tick(Simulation::FMersenneTwister& Random, const FStageCameraInputs& Inputs);
		/** The drawing-only tick; see TickStageCameraDrawing. */
		PSYPHERCORE_API void TickDrawing(Simulation::FMersenneTwister& Random,
			std::optional<std::array<float, 2>> PlayerPosition);

	private:
		const FStageCameraLayout& Layout;
		FStageCameraViews Published;
	};
}
