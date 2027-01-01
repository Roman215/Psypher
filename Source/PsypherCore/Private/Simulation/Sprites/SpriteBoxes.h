#pragma once

#include "Formats/SpriteAnimation.h"
#include "Simulation/Sprites/Sprite.h"
#include "Simulation/Sprites/SpriteKeyframes.h"

namespace Psypher::Simulation
{
	/**
	 * The current frame's collision boxes written to the sprite's next free results, each interpolated toward the
	 * same-numbered box of the neighbouring frames by the keyframe's box interpolation where those frames have one, and
	 * reordered as the keyframe mirrors.
	 */
	void WriteSpriteBoxes(FSprite& Sprite, const FSpriteTrack& Track, const FSpriteKey& Key, const FSpriteFrameNeighbours& Frames);
}
