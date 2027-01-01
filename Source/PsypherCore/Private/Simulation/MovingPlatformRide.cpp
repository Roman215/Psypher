#include "Simulation/MovingPlatformRide.h"

#include <algorithm>

namespace Psypher
{
	void FMovingPlatformRide::Advance(const FStageFloorCollision& Floors, FStagePoint& Position,
		const FActorGroundState& Ground, bool Grounded, float Drag, Simulation::EMultiplyAdd Arithmetic)
	{
		using Simulation::MultiplyAdd;
		constexpr float Epsilon = std::numeric_limits<float>::epsilon();
		if (!Grounded)
		{
			if (MultiplyAdd(Drift[0], Drift[0], Drift[1]*Drift[1], Arithmetic) < Epsilon) { return; }
			Position[0] += Drift[0];
			Position[1] += Drift[1];
			if (DriftTicks && --DriftTicks) { return; }
			Drift[0] -= std::clamp(Drift[0]*Drag,-10.f,10.f);
			if (std::abs(Drift[0]) < Epsilon) { Drift[0] = 0; }
			return;
		}
		Drift = {};
		DriftTicks = 0;
		const auto& Contact = Ground.Contact;
		if (Contact.Owner == -1) { return; }
		for (const auto& Edge : Floors.Segments())
		{
			if (!(Edge.Flags & StageFloorFlags::Moving) || Edge.Owner != Contact.Owner ||
				Edge.Box != Contact.Box || Edge.Edge != Contact.Edge) { continue; }
			FStagePoint Delta;
			for (std::size_t Axis = 0; Axis < 2; ++Axis)
			{
				const float Point = MultiplyAdd(Edge.End[Axis]-Edge.Start[Axis], Contact.EdgeFraction, Edge.Start[Axis], Arithmetic);
				Delta[Axis] = Point - Ground.SampledPosition[Axis];
				Position[Axis] += Delta[Axis];
			}
			if (std::sqrt(MultiplyAdd(Delta[0], Delta[0], Delta[1]*Delta[1], Arithmetic)) <= 35.f)
			{
				Drift[0] = Delta[0];
				DriftTicks = static_cast<uint32>(std::abs(Delta[0])*10.f);
			}
			return;
		}
	}
}
