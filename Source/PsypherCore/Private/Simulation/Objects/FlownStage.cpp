#include "Simulation/Objects/RefinedObjects.h"

#include "Simulation/Enemies/StageEncounter.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/Objects/StageFixtures.h"
#include "Simulation/RoundStages.h"

#include "StagePlaces.h"

#include <algorithm>
#include <cmath>
#include <string_view>

namespace Psypher
{
	namespace
	{
		/** The layers that show the stage's end, moved to where it runs out. */
		constexpr std::string_view EndLayers[] = {"ST_CLEAR0", "ST_CLEAR1", "ST_CLEAR2"};
		/** The layers its first lap alone shows. */
		constexpr std::string_view FirstLapLayers[] = {"SHOOTING_LOOP0", "SHOOTING_LOOP1", "SHOOTING_LOOP2"};
		/** Its end's ground, from the place it is moved to: where the view is held between, and the room beyond the view
		 * a lap must still have for the end to be moved there. */
		constexpr float EndLeft = 320.0f, EndRight = 1920.0f, EndRoom = 1920.0f + 320.0f;
		/** With the end where it stands, the scroll quickens by this a frame, to at most this; over the end, it slows by
		 * this. */
		constexpr float RunOutQuickening = 0.1f, RunOutTopSpeed = 24.0f, RunOutSlowing = 0.6f;
		/** The stage's age after which a lap leaves its first lap's layers behind. */
		constexpr uint32 FirstLapTicks = 180;
		/** How far behind the camera's left a body is ended. */
		constexpr float BehindTheView = 500.0f;
	}

	bool FRefinedObjects::Flown() const
	{
		return StageType() == MapStageType::Shooting;
	}

	uint32 FRefinedObjects::StageTicks() const
	{
		return Encounter != nullptr ? Encounter->StageTicks() : Frames + 1;
	}

	bool FRefinedObjects::AgainstLastDragon() const
	{
		return Encounter != nullptr && Encounter->State().AgainstLastDragon();
	}

	void FRefinedObjects::BeginRunOut()
	{
		RunOut = {};
		RunOut.bRunning = true;
	}

	void FRefinedObjects::StepRunOut()
	{
		if (!RunOut.bRunning || RunOut.bDone)
		{
			return;
		}
		FStageCameraSequence& Sequence = CameraTask.Sequence;
		if (RunOut.Step == 1)
		{
			Sequence.ScrollSpeed = std::max(Sequence.ScrollSpeed - RunOutSlowing, 0.0f);
			if (Sequence.ScrollSpeed == 0.0f)
			{
				bScrollEnded = RunOut.bDone = true;
			}
			return;
		}
		// The end is moved to just past the view when the stage has been flown round and a lap still has room for it
		// there; else it stays at the stage's start, which the scroll hurries round to.
		const float Width = Layout.StageWidth;
		const float Right = Sequence.ShootingRight(StageTicks());
		if (!RunOut.bEntered)
		{
			RunOut.bEntered = true;
			const float ViewRight = CameraTask.Right();
			RunOut.Target = Width <= Right && ViewRight + EndRoom < Width ? ViewRight : 0.0f;
		}
		if (Width * 0.5f < Right && !RunOut.bMoved)
		{
			MoveEndLayers();
		}
		const float Left = CameraTask.Left();
		if (RunOut.Target != 0.0f)
		{
			if (Left <= RunOut.Target + EndLeft)
			{
				return;
			}
		}
		else
		{
			Sequence.QuickenScroll(RunOutQuickening, RunOutTopSpeed);
			if (Left <= EndLeft || Right <= Width || EndRight <= Left)
			{
				return;
			}
		}
		if (!RunOut.bMoved)
		{
			MoveEndLayers();
		}
		// Over its end's ground: the view held between its sides, which walls now close though the stage loops.
		RunOut.bLanded = true;
		CameraTask.HorizontalWall = true;
		if (Fixtures != nullptr)
		{
			Fixtures->Confine({RunOut.Target + EndLeft, Layout.Bounds.Top, RunOut.Target + EndRight, Layout.Bounds.Bottom});
		}
		RunOut.Step = 1;
	}

	void FRefinedObjects::MoveEndLayers()
	{
		RunOut.bMoved = true;
		if (Fixtures == nullptr)
		{
			return;
		}
		for (const std::string_view Label : EndLayers)
		{
			Fixtures->MoveLayer(Label, {RunOut.Target, 0.0f});
		}
		if (Exits != nullptr)
		{
			Exits->Reposition();
		}
	}

	void FRefinedObjects::FlyOut()
	{
		if (RunOut.bFlownOut || Exits == nullptr)
		{
			return;
		}
		if (const FStageExit* End = Exits->FlightsEnd())
		{
			RunOut.bFlownOut = true;
			Leave(*End);
		}
	}

	void FRefinedObjects::HoldInView(FRefinedObject& Object) const
	{
		const FActorStageMotionRules& Rules = Object.Body.MotionRules;
		if (!Object.IsPlayer() || Rules.SkipMotion || Rules.IgnoreCameraWalls || !Flown() || Encounter == nullptr
			|| !Encounter->State().HoldsDoors())
		{
			return;
		}
		std::array<float, 2>& Position = Object.Body.Motion.Position;
		if (Position[0] < CameraTask.Left())
		{
			Position[0] = CameraTask.Left();
		}
		if (CameraTask.Right() < Position[0])
		{
			Position[0] = CameraTask.Right();
		}
		if (Position[1] < CameraTask.Top())
		{
			Position[1] = CameraTask.Top();
		}
		if (CameraTask.Bottom() < Position[1])
		{
			Position[1] = CameraTask.Bottom();
		}
	}

	void FRefinedObjects::PlayerLapped(float Shift)
	{
		FStageCameraSequence& Sequence = CameraTask.Sequence;
		Sequence.Pose.X += Shift;
		if (Flown() && Layout.Loop && FirstLapTicks < StageTicks())
		{
			Sequence.ShootingLapOffset -= Shift;
			if (Fixtures != nullptr)
			{
				for (const std::string_view Label : FirstLapLayers)
				{
					Fixtures->SelectLayer(Label, 1);
				}
			}
		}
		if (WrapLanes)
		{
			WrapLanes(Shift);
		}
	}

	void FRefinedObject::RideScroll()
	{
		if (Objects != nullptr && Objects->Flown() && (ObjectFlags[1] & ObjectFlags::Object1::Pinned) == 0)
		{
			Body.Motion.Position[0] += Objects->Camera().Sequence.ScrollSpeed;
		}
	}

	void FRefinedObject::EndIfLeftBehind()
	{
		if (Group == 1 || (ObjectFlags[1] & ObjectFlags::Object1::NeverLeftBehind) != 0 || Objects == nullptr)
		{
			return;
		}
		const FStageCameraTask& Camera = Objects->Camera();
		const FStageCameraLayout* Stage = &Objects->Stage();
		const float X = Body.Motion.Position[0];
		if (!bSeenInView)
		{
			bSeenInView = StagePlaces::NearerX(Stage, X, Camera.Left()) < X && X < StagePlaces::NearerX(Stage, X, Camera.Right());
			return;
		}
		const float Left = Camera.Left();
		if (StagePlaces::SideOf(Stage, Left, X) < 0.0f && BehindTheView < std::fabs(Left - StagePlaces::NearerX(Stage, Left, X)))
		{
			EndTask();
		}
	}
}
