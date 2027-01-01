#include "Simulation/ActorGround.h"

#include <algorithm>

namespace Psypher
{
	void FActorMirrorContact::Update(const FStageCameraLayout& Layout, FActorStageMotion& Actor, float GroundHeight,
		bool IgnoreSurface, bool SkipFloors)
	{
		PreviouslyBelow = (Actor.ContactFlags & 32) != 0;
		Actor.ContactFlags &= ~32u;
		if (IgnoreSurface) { return; }
		Height = 100000;
		bool Below = false;
		if (const auto Hit = Layout.MirrorAt(Actor.Position[0]))
		{
			Height = Hit->Height;
			Item = Hit->ItemIndex;
			Below = Height < GroundHeight && Height < Actor.Position[1];
			if (Below) { Actor.ContactFlags |= 32; }
		}
		if (SpriteAlpha)
		{
			const int Delta = Below && !SkipFloors ? 20 : -20;
			SpriteAlpha = static_cast<uint8>(std::clamp(*SpriteAlpha+Delta,0,255));
		}
	}

	void UpdateActorGround(FStageFloorCollision& Floors, FActorStageMotion& Actor, FActorGroundState& Ground,
		const FActorStageMotionRules& Motion, const FActorGroundRules& Rules)
	{
		Ground.PreviouslyGrounded = (Actor.ContactFlags & 1u) != 0;
		Actor.ContactFlags &= ~1u;
		if (Motion.SkipFloors)
		{
			Ground.Contact = {};
			Ground.AirTicks = 0;
			return;
		}
		FStageFloorProbe Probe;
		Probe.ExcludeFlags = (Motion.IgnoreRideThrough ? StageFloorFlags::RideThrough : 0u) |
			(Motion.IgnoreSolidFloors ? StageFloorFlags::Solid : 0u) |
			(Motion.IgnoreMovingFloors ? StageFloorFlags::Moving : 0u);
		if (!Rules.PointProbe)
		{
			Probe.EdgeMargin = Motion.Player ? 30.f : Motion.SmallCollider ? 5.f :
				Motion.ObjectType == 5 ? 30.f : Motion.ColliderRadius.value_or(80.f)*0.5f;
		}
		Probe.Accept = Rules.Accept;
		Probe.Context = Rules.Context;
		const float Speed = Ground.VerticalVelocity;
		auto& Y = Actor.Position[1];
		const float Height = Floors.HeightAt(Actor.Position[0], Y + Rules.ProbeOffsetY, Probe, &Ground.Contact);
		const bool AtFloor = Y > Height - 1.f;
		const bool Landed = Speed >= 0 && (AtFloor || (!Rules.DisableStepDown && Height - Y <= 32.f));
		if (AtFloor || Landed) { Y = Height; }
		if (Landed) { Ground.VerticalVelocity = 0; }
		Ground.LastProbeY = Y;
		const bool Forced = Rules.SnapToContact && Ground.Contact.Position[1] != 100000.f;
		if (Forced) { Y = Ground.Contact.Position[1]; }
		if (Landed || Forced)
		{
			if (!Rules.GroundedOverride.value_or(Ground.PreviouslyGrounded))
			{
				Ground.LandingSpeed = Speed;
				Ground.FallStartY = -100000;
			}
			Floors.RecordOccupant(Ground.Contact);
			Actor.ContactFlags |= 1;
			Ground.AirTicks = 0;
		}
		else { ++Ground.AirTicks; }
		Ground.SampledPosition = Actor.Position;
	}
}
