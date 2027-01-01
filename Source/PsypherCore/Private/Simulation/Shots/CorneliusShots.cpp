#include "Simulation/Shots/CorneliusShots.h"

#include "Simulation/Objects/ActorQuery.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerMotion.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** The frames the play stops as the whirlwind's finish strikes (CORNELIUS.SKILL_WHIRLWIND_FINISH_HITSTOP). */
		constexpr std::size_t WhirlwindFinishStop = 690;
		/** The whirlwind's attacks about him and in its finish. */
		constexpr int32 WhirlwindAttack = 0x108, WhirlwindFinishAttack = 0x10D;
		/** The plasma spark's light while it flies. */
		constexpr float PlasmaSparkLight = 400.0f;
		/** The thundercloud: its most speed across, and the speed it rises or sinks by toward its band above the floor. */
		constexpr std::size_t CloudTopSpeed = 746, CloudClimb = 747;
		/** Its band above the floor, the height below which it strikes, and how near across an enemy must be. */
		constexpr float CloudLow = 200.0f, CloudHigh = 400.0f, CloudStrikeHeight = 600.0f, CloudStrikeReach = 100.0f;
		/** The bolt's height at its full scale. */
		constexpr float BoltHeight = 400.0f;
	}

	bool FThundercloud::FlightEnds(uint32)
	{
		constexpr float None = 100000.0f;
		SetLookGravity(0.0f);
		FActorQuery Query;
		Query.Source = this;
		Query.Facing = EQueryFacing::Either;
		Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
			| FActorQuery::Attached | FActorQuery::Status3;
		const FRefinedObject* Target = Objects != nullptr ? Objects->Query(Query) : nullptr;
		// The floor under its owner (else the floor it last stood over), and its height above it.
		float Floor = Body.Ground.Contact.Position[1];
		if (const FRefinedObject* Caster = Owner())
		{
			const FStageCameraLayout* Stage = StageLayout();
			Floor = Stage != nullptr && Stage->Floors
				? Stage->Floors->HeightAt(Body.Motion.Position[0], Caster->Body.Motion.Position[1] - 128.0f) : None;
		}
		const float Climb = Parameters.Float(CloudClimb);
		float& Y = Body.Motion.Position[1];
		const float Height = Floor - Y;
		if (Height < CloudLow)
		{
			Y = Y - Climb;
		}
		else if (CloudHigh < Height)
		{
			Y = Climb + Y;
		}
		bool bOverTarget = Height < CloudStrikeHeight && CloudLow < Height;
		if (Target == nullptr)
		{
			VelocityX = PlayerMotion::Keep(VelocityX, 0.01f);
		}
		else
		{
			// It drifts toward the enemy, quicker the farther it is; a wall pushes it back off.
			constexpr float Toward[] = {1.0f, -1.0f};
			const float Gap = Target->Body.Motion.Position[0] - Body.Motion.Position[0];
			const float Distance = std::fabs(Gap);
			float Push = (Body.Motion.ContactFlags & Contact::WallLeft) == 0
				? std::max(1.0f, Distance) * Toward[Gap < 0.0f ? 1 : 0] * 0.005f : 5.0f;
			if ((Body.Motion.ContactFlags & Contact::WallRight) != 0)
			{
				Push = -5.0f;
			}
			VelocityX = Push + VelocityX;
			if (CloudStrikeReach < Distance)
			{
				bOverTarget = false;
			}
		}
		const float Top = Parameters.Float(CloudTopSpeed);
		if (Top < std::fabs(VelocityX))
		{
			VelocityX = VelocityX < 0.0f ? -Top : Top;
		}
		int32 Wait = BoltWait;
		if (bOverTarget && Wait == 0)
		{
			// A bolt beneath it, stretched to the floor.
			if (FRefinedShot* Bolt = LaunchShot(CorneliusShot::Lightning, Body.Motion.Position, {FacingX, 0.0f}))
			{
				Bolt->TieTo(*this, -1, -1, -1, -1, false);
				Bolt->SetScale({Bolt->BodyScale()[0], Height / BoltHeight});
			}
			Wait = BoltPace;
			BoltWait = Wait;
		}
		if (0 < Wait)
		{
			BoltWait = Wait - 1;
		}
		return false;
	}

	void FThundercloud::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind == CorneliusShot::Lightning)
		{
			Look.Animations = &OwnerAnimations();
			Look.Poses[3] = 0x84;
		}
	}

	void FStrikeRayShot::Fly()
	{
		if (Sequence.OnEntry(0, true))
		{
			SetAnimation(Pose(10003));
		}
		StrikeWith(Record().Attack());
		ObjectFlags[0] |= Object::Rising | Object::Floating;
	}

	void FPlasmaSpark::UpdateLight()
	{
		BodyLight.Radius = Action() == ShotAction::Flight ? PlasmaSparkLight : 0.0f;
	}

	void FCorneliusWhirlwind::Finish(std::array<float, 2> Growth, std::array<float, 2> Most, int32 Frames)
	{
		bFinishing = true;
		SetGrowth(Growth, Most);
		SetFramesLeft(Frames);
	}

	void FCorneliusWhirlwind::Fly()
	{
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimation(10003);
		}
		if (Sequence.Steps()[1] == 1)
		{
			if (Sequence.Steps()[2] == 0)
			{
				StrikeWith(WhirlwindFinishAttack);
				if ((Body.Motion.ContactFlags & Contact::Struck) != 0)
				{
					ShakeFor(5);
					if (Objects != nullptr)
					{
						Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 1);
						Objects->RequestHitStop(Parameters.Int(WhirlwindFinishStop));
					}
					Sequence.SetStep(2, 1);
				}
			}
			Grow();
			if (FramesOut())
			{
				Request(ShotAction::Vanish);
			}
		}
		else if (Sequence.Steps()[1] == 0)
		{
			if (!bFinishing)
			{
				StrikeWith(WhirlwindAttack);
			}
			else
			{
				Sequence.SetStep(1, 1);
			}
		}
		ObjectFlags[0] |= Object::Rising | Object::Floating;
	}
}
