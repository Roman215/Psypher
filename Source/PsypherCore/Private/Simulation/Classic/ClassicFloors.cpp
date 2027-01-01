#include "Simulation/Classic/ClassicFloors.h"

#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr std::size_t MostStretches = 9;
		constexpr float NoSpan = 1.1920929e-07f;
	}

	FClassicFloors::FClassicFloors(const FClassicArea& Area)
	{
		for (const FAreaLane& Lane : Area.Lanes)
		{
			if ((Lane.Flags & AreaLaneFlags::Ground) == 0) { continue; }
			Width = Area.Width * Lane.FactorX;
			for (const FAreaFloor& Floor : Lane.Floors)
			{
				const float Right = MinimumOf(Width - 0.01f, Floor.To[0]);
				const auto Put = [&](float Aside)
				{
					Floors.push_back({{Floor.From[0] + Aside, Floor.From[1]}, {Right + Aside, Floor.To[1]}, Floor.Kind});
				};
				if (Floor.From[0] < 0.0f) { Put(Width); }
				if (Width < Right) { Put(-Width); }
				Put(0.0f);
			}
			return;
		}
	}

	std::optional<FClassicFloors::FBeneath> FClassicFloors::Beneath(float X) const
	{
		std::optional<FBeneath> Highest;
		for (const FAreaFloor& Floor : Floors)
		{
			const float Run = Floor.To[0] - Floor.From[0];
			if (Run <= 0.0f || X < Floor.From[0] || Floor.To[0] < X) { continue; }
			const float Height = Floor.From[1] + (Floor.To[1] - Floor.From[1]) * ((X - Floor.From[0]) / Run);
			if (!Highest || Height < Highest->Height) { Highest = FBeneath{Height, Floor.Kind}; }
		}
		return Highest;
	}

	std::optional<std::array<float, 2>> FClassicFloors::Crossed(const std::array<float, 2>& From, std::array<float, 2> To) const
	{
		std::optional<std::array<float, 2>> Found;
		for (const FAreaFloor& Floor : Floors)
		{
			const std::array<float, 2> Run{Floor.To[0] - Floor.From[0], Floor.To[1] - Floor.From[1]};
			const float Length = std::sqrt(Run[1] * Run[1] + Run[0] * Run[0]);
			if (Length < NoSpan) { continue; }
			const float Each = 1.0f / Length;
			// How far down along the floor's plumb line, out of it.
			const std::array<float, 2> Plumb{-(Run[1] * Each), Run[0] * Each};
			const auto Depth = [&](const std::array<float, 2>& Of) { return Of[0] * Plumb[0] + Of[1] * Plumb[1]; };
			const std::array<float, 2> Way{To[0] - From[0], To[1] - From[1]};
			const float Goes = Depth(Way), Over = Depth({Floor.From[0] - From[0], Floor.From[1] - From[1]});
			if (Goes == 0.0f || !(0.0f < Over) || !(Depth({Floor.From[0] - To[0], Floor.From[1] - To[1]}) < 0.0f)) { continue; }
			const float Share = Over / Goes;
			const std::array<float, 2> At{From[0] + Way[0] * Share, From[1] + Way[1] * Share};
			const std::size_t Along = std::fabs(Run[0]) < std::fabs(Run[1]) ? 1 : 0;
			const float Gone = (At[Along] - Floor.From[Along]) / Run[Along];
			if (Gone < 0.0f || 1.0f < Gone) { continue; }
			To = At;
			Found = At;
		}
		return Found;
	}

	std::vector<FClassicFloors::FStretch> FClassicFloors::Between(float Left, float Right,
		const std::function<float(float)>& Around) const
	{
		std::vector<FStretch> Stretches;
		const float Span = Right - Left;
		if (ComparedMagnitude(Span) < NoSpan) { return Stretches; }
		for (const FAreaFloor& Floor : Floors)
		{
			if (Right < Around(Floor.From[0]) || Around(Floor.To[0]) < Left) { continue; }
			std::array<float, 2> From{Around(Floor.From[0]), Floor.From[1]};
			// A floor's end lies over the next one's beginning, but for the area's last.
			std::array<float, 2> To{Around(Floor.To[0] < Width - 0.1f ? Floor.To[0] - 1.0f : Width), Floor.To[1]};
			const float Slope = (To[1] - From[1]) / (To[0] - From[0]);
			const bool bLeftWithin = From[0] <= Left && Left < To[0];
			const bool bRightWithin = From[0] <= Right && Right < To[0];
			std::array<float, 2> Across{(From[0] - Left) / Span, (To[0] - Left) / Span};
			if (bLeftWithin)
			{
				From = {Left, From[1] + (Left - From[0]) * Slope};
				Across[0] = 0.0f;
			}
			else if (bRightWithin)
			{
				To = {Right, From[1] + (Right - From[0]) * Slope};
				Across[1] = 1.0f;
			}
			Stretches.push_back({From, To, Across});
		}
		std::stable_sort(Stretches.begin(), Stretches.end(),
			[](const FStretch& A, const FStretch& B) { return A.From[0] < B.From[0]; });
		if (MostStretches < Stretches.size()) { Stretches.resize(MostStretches); }
		return Stretches;
	}
}
