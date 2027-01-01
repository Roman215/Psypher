#include "Simulation/Effects/LightTrail.h"

#include "../Objects/StagePlaces.h"

#include <cmath>

namespace Psypher
{
	namespace
	{
		constexpr std::size_t MostPoints = 32;
		constexpr uint8 NewPointAlpha = 0xB4;
		constexpr float Epsilon = 1.1920929e-07f;

		std::array<float, 2> Normalised(std::array<float, 2> Vector)
		{
			const float Length = std::sqrt(Vector[0] * Vector[0] + Vector[1] * Vector[1]);
			if (Length < Epsilon)
			{
				return {};
			}
			const float Inverse = 1.0f / Length;
			return {Inverse * Vector[0], Inverse * Vector[1]};
		}
	}

	void FLightTrail::Lead(std::array<float, 2> Place, bool bNewPoint, const FStageCameraLayout& Stage, float ViewX)
	{
		if (bNewPoint)
		{
			if (Line.size() == MostPoints)
			{
				Line.erase(Line.begin());
			}
			Line.emplace_back();
			Line.back().Colour = {Colour[0], Colour[1], Colour[2], NewPointAlpha};
		}
		if (Line.empty())
		{
			return;
		}
		Line.front().Place[0] = StagePlaces::NearerX(&Stage, ViewX, Line.front().Place[0]);
		FPoint& Last = Line.back();
		Last.Place = {StagePlaces::NearerX(&Stage, Line.front().Place[0], Place[0]), Place[1]};
		if (Line.size() < 2)
		{
			return;
		}
		// Across its last stretch; where that meets the one before it, halfway between the two.
		FPoint& Before = Line[Line.size() - 2];
		const std::array<float, 2> Way{Last.Place[0] - Before.Place[0], Last.Place[1] - Before.Place[1]};
		Last.Side = Before.Side = Normalised({Way[1], -Way[0]});
		if (2 < Line.size())
		{
			const std::array<float, 2>& Earlier = Line[Line.size() - 3].Side;
			Before.Side = Normalised({Before.Side[0] + Earlier[0], Before.Side[1] + Earlier[1]});
		}
	}

	void FLightTrail::FinalPass(const FStageCameraLayout& Stage)
	{
		bool bLit = false;
		for (FPoint& Point : Line)
		{
			Point.Place[0] = StagePlaces::NearerX(&Stage, Line.front().Place[0], Point.Place[0]);
			Point.Colour[3] = static_cast<uint8>(static_cast<float>(Point.Colour[3]) * Kept);
			bLit |= Point.Colour[3] != 0;
		}
		bEnded |= !bLit;
	}

	std::shared_ptr<FLightTrail> FLightTrails::Make(FLightTrail::FColour Colour, float Kept, bool bHeldByPause)
	{
		return Trails.emplace_back(std::make_shared<FLightTrail>(Colour, Kept), bHeldByPause).Light;
	}

	void FLightTrails::Clear()
	{
		for (const FTrail& Trail : Trails)
		{
			Trail.Light->End();
		}
		Trails.clear();
	}

	FLightTrail& FLedTrail::In(FLightTrails& Trails, bool bHeldByPause)
	{
		if (!Trail || Trail->Ended())
		{
			Trail = Trails.Make(Colour, Kept, bHeldByPause);
		}
		return *Trail;
	}

	void FLightTrails::FinalPass(const FStageCameraLayout& Stage, bool bPaused)
	{
		std::erase_if(Trails, [&Stage, bPaused](const FTrail& Trail)
		{
			if (!Trail.Light->Ended() && !(bPaused && Trail.bHeldByPause))
			{
				Trail.Light->FinalPass(Stage);
			}
			return Trail.Light->Ended();
		});
	}
}
