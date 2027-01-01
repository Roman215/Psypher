#include "Simulation/ActorStageMotion.h"

namespace Psypher
{
	namespace
	{
		uint32 SideMask(int32 Side)
		{
			return Side == 0 ? 8u : Side == 1 ? 4u : 0u;
		}
	}

	bool ActorPathBlocked(const FStageCameraLayout& Stage, FStagePoint From, FStagePoint To, int32 Side)
	{
		return Stage.Walls.Resolve({From,To,1,SideMask(Side),false,0,{}},Stage.Floors ? &*Stage.Floors : nullptr).has_value();
	}

	void ResolveActorStageMotion(const FStageCameraLayout& Stage, FActorStageMotion& Actor, const FActorStageMotionRules& Rules)
	{
		if (Rules.SkipMotion) { return; }
		FStageMotionProbe Probe;
		Probe.From = Actor.Previous;
		Probe.To = Actor.Position;
		if (Rules.Player && Rules.LimitPlayerBottom && Stage.Bounds.Bottom < Probe.To[1]) { Probe.To[1] = Stage.Bounds.Bottom; }
		if (Rules.Player) { Probe.Radius = 60; }
		else if (Rules.SmallCollider) { Probe.Radius = 10; }
		else { Probe.Radius = Rules.ObjectType == 5 ? 60.f : Rules.ColliderRadius.value_or(80.f); }
		Probe.Support = Rules.Support;
		Probe.ExcludeWalls = SideMask(Rules.Side);
		if (Rules.SmallCollider) { Probe.ExcludeWalls |= 0xa0; }
		if (Rules.IgnoreCameraWalls) { Probe.ExcludeWalls |= 0x20; }
		if (Rules.IgnorePushingWalls) { Probe.ExcludeWalls |= 0x100; }
		Probe.IgnoreCeilings = Rules.IgnoreCeilings;
		if (!Rules.SkipFloors)
		{
			Probe.ExcludeFloors = (Rules.IgnoreRideThrough ? 1u : 0u) | (Rules.IgnoreSolidFloors ? 2u : 0u) |
				(Rules.IgnoreMovingFloors ? 4u : 0u);
		}
		if (const auto Hit = Stage.Walls.Resolve(Probe,Stage.Floors ? &*Stage.Floors : nullptr))
		{
			Actor.Position = {Hit->Position[0],Hit->Position[1]+0.f};
			Actor.ContactFlags |= Hit->Flags << 1;
		}
		Actor.Previous = Actor.Position;
		if (Rules.Player && !Rules.IgnoreCameraWalls && Rules.PlayerView)
		{
			const auto& View = *Rules.PlayerView;
			const auto [X,Y] = Actor.Position;
			if (X < View.Left) { Actor.Position[0] = View.Left; }
			if (View.Right < X) { Actor.Position[0] = View.Right; }
			if (Y < View.Top) { Actor.Position[1] = View.Top; }
			if (View.Bottom < Y) { Actor.Position[1] = View.Bottom; }
		}
	}
}
