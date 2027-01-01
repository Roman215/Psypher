#include "Simulation/Shots/SalamanderShots.h"

#include "Simulation/Enemies/Salamander.h"

namespace Psypher
{
	void FSalamanderSpit::OnLanding()
	{
		const int32 Fire = Kind() == SalamanderShot::LargeSpit ? SalamanderShot::LargeFire : SalamanderShot::Fire;
		LaunchShot(Fire, Body.Motion.Position, Way(), 0);
	}

	void FSalamanderSpit::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != SalamanderShot::Fire && Kind != SalamanderShot::LargeFire)
		{
			return;
		}
		// Its fire burns in its own body, one of two looks by a draw, at its scale.
		const int32 Other = Random.Next() % 100u < 50u ? 2 : 0;
		Look = FShotLook{};
		Look.Animations = FRefinedShot::Look().Animations;
		Look.Poses[3] = 0x25 + Other;
		Look.Poses[7] = 0x26 + Other;
		Look.Scale = DrawScale;
	}
}
