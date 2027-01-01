#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Sprites/Sprite.h"

namespace Psypher::Simulation
{
	bool FSprite::MeasureBounds(std::array<float, 4>& Out)
	{
		if (Tracks.empty())
		{
			return false;
		}
		bool bFound = false;
		for (const FSpriteTrack& Track : Tracks)
		{
			if ((Track.Flags & (SpriteTrackFlags::Bounded | SpriteTrackFlags::Stopped)) != SpriteTrackFlags::Bounded)
			{
				continue;
			}
			if (!bFound)
			{
				Extent = Track.Bounds;
				bFound = true;
				continue;
			}
			Extent[0] = MinimumOf(Extent[0], Track.Bounds[0]);
			Extent[1] = MinimumOf(Extent[1], Track.Bounds[1]);
			Extent[2] = MaximumOf(Extent[2], Track.Bounds[2]);
			Extent[3] = MaximumOf(Extent[3], Track.Bounds[3]);
		}
		Out = {MinimumOf(Extent[0], Extent[2]), MinimumOf(Extent[1], Extent[3]), MaximumOf(Extent[0], Extent[2]),
			MaximumOf(Extent[1], Extent[3])};
		return bFound;
	}
}
