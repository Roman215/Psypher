#include "Simulation/StageFloors.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Psypher
{
	std::optional<std::size_t> FStageFloorCollision::FindContactFloor(const FStageFloorContact& Contact) const
	{
		if (!Contact.LinkedFloor) { return {}; }
		if (*Contact.LinkedFloor < Floors.size())
		{
			const auto& F = Floors[*Contact.LinkedFloor];
			if (F.ItemIndex == Contact.ItemIndex) { return Contact.LinkedFloor; }
		}
		const auto Found = std::find_if(Floors.begin(),Floors.end(),[&](const auto& F) { return F.ItemIndex == Contact.ItemIndex; });
		if (Found == Floors.end()) { return {}; }
		return static_cast<std::size_t>(Found-Floors.begin());
	}

	std::optional<FStageSupportPlane> FStageFloorCollision::SupportPlane(const FStageFloorContact& Contact) const
	{
		const auto Index = FindContactFloor(Contact);
		if (!Index) { return {}; }
		const auto& Floor = Floors[*Index];
		return FStageSupportPlane{Floor.Fields.Point0,Floor.Normal};
	}

	std::optional<float> FStageFloorCollision::CrossedFloor(std::array<float,2> From, std::array<float,2> To, uint32 ExcludeFlags) const
	{
		bool Crossed = false;
		for (int Pass = 0; Pass < 3; ++Pass)
		{
			const FStageFloorSegment* Hit = nullptr;
			for (const auto& S : Segments())
			{
				if ((S.Flags & (ExcludeFlags | StageFloorFlags::NoLinkDistances)) ||
					S.MinX > std::max(From[0],To[0]) || std::min(From[0],To[0]) > S.MaxX ||
					S.MinY > std::max(From[1],To[1]) || std::min(From[1],To[1]) > S.MaxY) { continue; }
				const auto [X,Y] = S.Normal;
				const float End = (To[0]-S.Start[0])*X + (To[1]-S.Start[1])*Y;
				const float Start = (From[0]-S.End[0])*X + (From[1]-S.End[1])*Y;
				if (!(End <= 0.001f && Start >= -0.001f)) { continue; }
				const float Difference = End-Start;
				const float T = std::abs(Difference) >= std::numeric_limits<float>::epsilon() ? End/Difference : 1.f;
				const float PX = To[0]+T*(From[0]-To[0]), PY = To[1]+T*(From[1]-To[1]);
				const float DX = PX-From[0], DY = PY-From[1];
				if (0 <= X*(PY-S.Start[1]) - (PX-S.Start[0])*Y &&
					(PX-S.End[0])*(-Y) + X*(PY-S.End[1]) <= 0 && DX*DX+DY*DY < 1e10f) { Hit = &S; }
			}
			if (!Hit) { break; }
			const float D = To[0]-Hit->Start[0], Width = D-(To[0]-Hit->End[0]);
			To[1] = Hit->Start[1];
			if (Width != 0) { To[1] += (D/Width)*(Hit->End[1]-Hit->Start[1]); }
			To[1] -= 0.01f;
			Crossed = true;
		}
		return Crossed ? std::optional(To[1]) : std::nullopt;
	}
}
