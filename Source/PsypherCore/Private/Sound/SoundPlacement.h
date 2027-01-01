#pragma once

#include "Sound/SoundEffects.h"

namespace Psypher
{
	/**
	 * A player's sound placed: panned by Point across the screen (at most 30 degrees either side) and Volume lowered by
	 * its distance from the centre, Attenuation the strength of that; without a point, Volume alone. The volume given
	 * the player.
	 */
	float PlaceSound(Cri::FAtomExPlayer& Player, float Volume, const FSoundPoint* Point, float Attenuation);
}
