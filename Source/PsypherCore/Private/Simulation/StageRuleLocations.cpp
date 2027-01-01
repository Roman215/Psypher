#include "Simulation/StageLayers.h"
#include "Simulation/StageCamera.h"

#include <cmath>
#include <limits>

namespace Psypher
{
	void FStageLayers::RefreshInteractionPoints(const FStageCameraLayout& Layout, const FStageSceneryBoundsReader& ReadBounds)
	{
		for (int32 I : Rules)
		{
			auto& N = Nodes[I];
			const int32 Trigger = std::get<FAIFields>(N.Definition->Fields).Trigger;
			if ((Trigger != 7 && Trigger != 8) || N.Runtime.GroupHidden || !N.TriggerTarget) { continue; }
			const auto [Bounds, View] = ReadBounds(N.TriggerTarget);
			if (Bounds == std::array{100000.f,100000.f,-100000.f,-100000.f}) { continue; }
			float X = (Bounds[0] + Bounds[2]) * 0.5f, Y = Bounds[3];
			if (View >= 1 && View <= 36 && !Layout.Lanes.empty())
			{
				const auto LaneIndex = static_cast<size_t>(View-1);
				const auto& Lane = Layout.Lanes[LaneIndex < Layout.Lanes.size() ? LaneIndex : 0];
				if (std::abs(Lane.ScrollX) >= std::numeric_limits<float>::epsilon()) { X /= Lane.ScrollX; }
				if (std::abs(Lane.ScrollY) >= std::numeric_limits<float>::epsilon()) { Y /= Lane.ScrollY; }
			}
			N.Runtime.InteractionPoint = {X, Layout.Floors ? Layout.Floors->HeightAt(X, Y-150.f) : 100000.f};
		}
	}

	int32 FStageLayers::InteractionRule(std::array<float,2> Position, int32 Trigger, const FStageCameraLayout& Layout) const
	{
		for (int32 I : Rules)
		{
			const auto& N = Nodes[I];
			if (!N.Runtime.Active() || N.Runtime.InteractionRequested ||
				(Trigger && std::get<FAIFields>(N.Definition->Fields).Trigger != Trigger)) { continue; }
			auto [X,Y] = N.Runtime.InteractionPoint;
			if (Layout.Loop)
			{
				if (X < Position[0] - Layout.StageReach) { X += Layout.StageWidth; }
				else if (Position[0] + Layout.StageReach < X) { X -= Layout.StageWidth; }
			}
			const float DY = Position[1] - Y;
			if (std::abs(X - Position[0]) <= 150.f && DY >= -150.f && DY <= 100.f) { return I; }
		}
		return 0;
	}

	int32 FStageLayers::PlayerInteractionRule(std::array<float,2> Position, const FStageCameraLayout& Layout) const
	{
		const int32 Key = InteractionRule(Position, 7, Layout);
		return Key ? Key : InteractionRule(Position, 8, Layout);
	}
}
