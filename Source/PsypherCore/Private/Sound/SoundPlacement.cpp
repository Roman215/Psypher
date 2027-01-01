#include "SoundPlacement.h"

#include "Simulation/Math/SingleFloat.h"
#include "Sound/Cri/AtomExPlayer.h"

namespace Psypher
{
	float PlaceSound(Cri::FAtomExPlayer& Player, float Volume, const FSoundPoint* Point, float Attenuation)
	{
		if (Point)
		{
			float Across = Point->X;
			float Down = Point->Y + Point->Z;
			const float Angle = Simulation::MaximumOf(-1.0f, Across * 0.25f / 320.0f);
			if (0.0f > Across)
			{
				Across = -Across;
			}
			if (0.0f > Down)
			{
				Down = -Down;
			}
			const float AcrossShare = Across * 0.2f / 320.0f;
			const float DownShare = Down * 0.2f / 180.0f;
			const float AcrossGain = Simulation::MaximumOf(0.0f, 1.0f - Attenuation * (AcrossShare * AcrossShare));
			const float DownGain = Simulation::MaximumOf(0.0f, 1.0f - Attenuation * (DownShare * DownShare));
			Player.SetPanAngle(1.0f < Angle ? 30.0f : Angle * 30.0f);
			Volume = Volume * (AcrossGain * DownGain);
		}
		Player.SetVolume(Volume);
		return Volume;
	}
}
