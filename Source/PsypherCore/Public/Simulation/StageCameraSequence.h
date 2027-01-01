#pragma once

#include "Simulation/StageCamera.h"
#include "Simulation/StageCameraShake.h"
#include "Simulation/ObjectPauseTimer.h"

namespace Psypher
{
	struct FRefinedParameters;
	enum class EStageCameraMode : uint16 { Follow, Scroll, Focus, FollowX };
	enum class EStageFocusPhase : uint16 { Enter, Hold, Leave };

	struct FCameraBlendTime
	{
		int32 Delay = 0, Duration = 20;
	};

	struct FStageCameraFocus
	{
		/** For a point focus, world coordinates. For an attached focus, offsets from the subject. */
		std::array<float, 2> Position{};
		float Zoom = 1;
		/** Stable identity of the bound subject for the lifetime of this focus. */
		std::optional<uint32> Subject;
		bool UseSubjectAnchor = false, ScaleOffsetByInverseZoom = false;
		FCameraBlendTime PositionIn, ZoomIn, PositionOut, ZoomOut;
		bool SymmetricZoomIn = false;
		int32 HoldTicks = -1;  // Negative holds until interrupted.
	};

	struct FStageCameraPlayer
	{
		std::array<float, 2> Position{};
		/** Camera pose offered by the player's tracking system, before its XY offset. */
		std::optional<FStageCameraPose> Tracking;
		std::array<float, 2> TrackingOffset{};
	};

	struct FStageCameraSubject
	{
		uint32 Id;
		std::array<float, 2> Position, Anchor;
		uint16 Action = 0;
	};

	enum class EFocusUiState { Unavailable, BlockingScreen, Ready };
	enum class ECounterView { VendorBrowse, VendorSell, VendorClose, CookWide, CookClose };

	struct FCameraFocusTaskRequest
	{
		std::optional<uint32> Subject;
		/** World position for a point, offset from the subject otherwise. Negative zoom keeps current zoom. */
		std::array<float, 2> Position{};
		float Zoom = -1;
		int32 MoveTicks = 0, HoldTicks = 0;
		/** A nonnegative action ties the lifetime to the subject's action instead of elapsed time. */
		int32 ExpectedAction = -1;
		bool RequestPause = false;
	};

	struct FStageCameraInputs
	{
		std::optional<FStageCameraPlayer> Player;
		std::optional<FStageCameraSubject> Subject;
		bool InterruptFocus = false;
		bool EndScroll = false;
		/** The pause condition still holds this tick. A frozen camera resumes on the tick after it clears. */
		bool KeepFrozen = false;
		/** Round state three holds the last drawing offset independently of the camera's freeze. */
		bool SuspendShake = false;
	};

	class PSYPHERCORE_API FStageCameraSequence
	{
	public:
		FStageCameraPose Pose{0, 0, 0.8f};
		float BaseZoom = 0.8f;
		float ScrollSpeed = 0;
		float ShootingLapOffset = 0;
		/** Right edge in unwrapped shooting-stage coordinates once the opening 60 ticks have elapsed. */
		float ShootingRight(uint32 StageTicks) const
		{
			return StageTicks < 60 ? 0.f : 400.f/Pose.Zoom + Pose.X + ShootingLapOffset;
		}
		/** The scroll quickened by a step, to at most a speed. */
		void QuickenScroll(float By, float Most) { ScrollSpeed = ScrollSpeed + By <= Most ? ScrollSpeed + By : Most; }
		/** The scroll quickened by a step (none: a step or a speed below 0): true once past the speed, held at it. */
		bool QuickenScrollTo(float By, float To)
		{
			if (By < 0.0f || To < 0.0f)
			{
				return false;
			}
			ScrollSpeed += By;
			if (ScrollSpeed <= To)
			{
				return false;
			}
			ScrollSpeed = To;
			return true;
		}
		/** The same slowed (none: a step above 0 or a speed below 0): true once under the speed, held at it. */
		bool SlowScrollTo(float By, float To)
		{
			if (0.0f < By || To < 0.0f)
			{
				return false;
			}
			ScrollSpeed += By;
			if (To <= ScrollSpeed)
			{
				return false;
			}
			ScrollSpeed = To;
			return true;
		}
		int32 FollowCountdown = 0;
		bool Frozen = false;
		FStageCameraShake Shake;

		void SetMode(EStageCameraMode NewMode);
		void BeginFocus(const FStageCameraFocus& Request);
		void ReleaseFocus();
		void ReleaseFocus(int32 ReturnTicks);
		/** The caller keeps the returned task identity for hold changes or early cancellation. */
		std::optional<uint64> StartFocusTask(const FCameraFocusTaskRequest& Request, EFocusUiState Ui,
			const FStageCameraInputs& Inputs, FObjectPauseTimer& Pause);
		void SetFocusTaskHold(uint64 Task, int32 HoldTicks);
		void EndFocusTask(uint64 Task);
		bool FocusTaskActive(uint64 Task) const;
		/** The ordinary fourth task pass, after camera publication. The alternate draw skips this callback. */
		void StepFocusTask(const std::optional<FStageCameraSubject>& Subject, FObjectPauseTimer& Pause);

		void FrameStageClear(uint32 Player);
		void FrameCounter(ECounterView View, uint32 Player, float FacingX, const FRefinedParameters& Parameters);
		void FramePlayerOffset(uint32 Player, std::array<float, 2> Offset);
		void FrameScenePoint(uint32 Player, std::array<float, 2> PlayerPosition, std::array<float, 2> Point);
		void ResumePlayerFollow(const std::optional<FStageCameraPlayer>& Player);
		void Advance(const FStageCameraLayout& Stage, const FStageCameraInputs& Input);

		EStageCameraMode Mode() const { return CurrentMode; }
		EStageFocusPhase Phase() const { return CurrentPhase; }
		uint32 ModeTicks() const { return ModeTime; }
		uint32 PhaseTicks() const { return PhaseTime; }
		bool HoldingFocus() const { return Holding; }

	private:
		struct FFocusTask
		{
			std::optional<uint32> Subject;
			int32 MoveTicks, HoldTicks, ExpectedAction;
			bool RequestPause;
			uint32 Age = 0;
		};
		uint64 TaskSerial = 0;
		std::optional<FFocusTask> ActiveTask;
		void SetPhase(EStageFocusPhase Phase);
		void FocusStep(const FStageCameraLayout& Stage, const FStageCameraInputs& Input);
		EStageCameraMode CurrentMode = EStageCameraMode::Follow, ReturnMode = EStageCameraMode::Follow;
		EStageFocusPhase CurrentPhase = EStageFocusPhase::Enter;
		uint32 ModeTime = 0, PhaseTime = 0;
		bool FirstFocusStep = false, Released = false, Holding = false;
		FStageCameraFocus Focus;
		FStageCameraPose Entry{0, 0, 1}, Destination{0, 0, 1};
		float ReturnZoom = 1;
	};
}
