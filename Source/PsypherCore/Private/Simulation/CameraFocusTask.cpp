#include "Simulation/StageCameraSequence.h"

#include <algorithm>
#include <bit>

namespace Psypher
{
	std::optional<uint64> FStageCameraSequence::StartFocusTask(const FCameraFocusTaskRequest& Request,
		EFocusUiState Ui, const FStageCameraInputs& Inputs, FObjectPauseTimer& Pause)
	{
		if (Ui != EFocusUiState::Ready || !Inputs.Player || Inputs.InterruptFocus) { return {}; }
		EndFocusTask(TaskSerial);
		FStageCameraFocus Target;
		Target.Subject = Request.Subject;
		Target.Position = Request.Position;
		Target.Zoom = Request.Zoom < 0 ? Pose.Zoom : Request.Zoom;
		Target.PositionIn = Target.ZoomIn = Target.PositionOut = Target.ZoomOut = {0, Request.MoveTicks};
		BeginFocus(Target);

		ActiveTask = {Request.Subject, Request.MoveTicks, Request.HoldTicks, Request.ExpectedAction, Request.RequestPause};
		if (Request.RequestPause)
		{
			const uint32 Total = static_cast<uint32>(Request.MoveTicks) * 2u + static_cast<uint32>(Request.HoldTicks);
			Pause.Request(Request.Subject ? 1 : std::bit_cast<int32>(Total));
		}
		return ++TaskSerial;
	}

	bool FStageCameraSequence::FocusTaskActive(uint64 Task) const
	{
		return ActiveTask.has_value() && Task == TaskSerial;
	}

	void FStageCameraSequence::SetFocusTaskHold(uint64 Task, int32 HoldTicks)
	{
		if (!FocusTaskActive(Task)) { return; }
		ActiveTask->HoldTicks = HoldTicks;
		ActiveTask->Age = std::min(ActiveTask->Age, static_cast<uint32>(ActiveTask->MoveTicks));
	}

	void FStageCameraSequence::EndFocusTask(uint64 Task)
	{
		if (!FocusTaskActive(Task)) { return; }
		ReleaseFocus(ActiveTask->MoveTicks);
		ActiveTask.reset();
	}

	void FStageCameraSequence::StepFocusTask(const std::optional<FStageCameraSubject>& Subject, FObjectPauseTimer& Pause)
	{
		if (!ActiveTask) { return; }
		auto& Task = *ActiveTask;
		if (Task.RequestPause) { Pause.Request(1); }
		const bool CheckAction = Task.Subject && Task.ExpectedAction >= 0;
		const bool Missing = Task.Subject && (!Subject || Subject->Id != *Task.Subject);
		const uint32 Limit = static_cast<uint32>(Task.MoveTicks) + static_cast<uint32>(Task.HoldTicks);
		if (Missing || (CheckAction && Subject->Action != static_cast<uint16>(Task.ExpectedAction))
			|| (!CheckAction && Task.Age > Limit))
		{
			EndFocusTask(TaskSerial);
			return;
		}
		++Task.Age;
	}
}
