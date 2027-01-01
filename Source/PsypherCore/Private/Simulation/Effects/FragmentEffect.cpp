#include "Simulation/Effects/FragmentEffect.h"

#include "Simulation/StageCamera.h"

#include <cmath>

namespace Psypher
{
	void FFragmentEffect::ClassStep(uint16)
	{
		constexpr float DegreesToRadians = 0.017453292f;
		// Spinning, it flies its own way and falls.
		Turn = Spin * DegreesToRadians + Turn;
		Place[0] = FlightSpeed[0] + Place[0];
		Place[1] = FlightSpeed[1] + Place[1];
		FlightSpeed[1] = FlightSpeed[1] + Fall;
		// Coming down onto a floor (sought from a little above it), it stops there: slowed under 15 it stops spinning, and
		// it bounces up at half its speed, or rests under 5.
		constexpr float FloorProbe = 32.0f, Slow = 15.0f, Rest = 5.0f;
		bool bOnFloor = false;
		const FStageCameraLayout& Stage = Effects.Stage();
		if (0.0f <= FlightSpeed[1] && Stage.Floors)
		{
			const float Floor = Stage.Floors->HeightAt(Place[0], Place[1] - FloorProbe, {});
			if (Floor != 100000.0f && Floor <= Place[1])
			{
				Place[1] = Floor;
				const float Down = FlightSpeed[1];
				if (std::sqrt(FlightSpeed[0] * FlightSpeed[0] + Down * Down) < Slow)
				{
					Spin = 0.0f;
					Turn = 0.0f;
				}
				FlightSpeed[1] = Rest <= std::fabs(Down) ? std::fabs(Down) * -0.5f : 0.0f;
				bOnFloor = true;
			}
		}
		bLanded = bOnFloor;
		// It lasts while it is within the stage's bounds (and a margin), not at rest and not yet 300 frames old.
		constexpr float Margin = 64.0f;
		constexpr uint32 Lifetime = 300;
		const FStageCameraBounds& Bounds = Stage.Bounds;
		if (Bounds.Left - Margin < Place[0] && Place[0] < Bounds.Right + Margin && Sequence.Ages()[1] < Lifetime
			&& (FlightSpeed[1] < 0.0f || !bLanded) && Place[1] < Bounds.Bottom + Margin)
		{
			return;
		}
		End();
	}
}
