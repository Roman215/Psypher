#pragma once

#include "Formats/SpriteAnimation.h"
#include "Simulation/Sprites/SpriteTrack.h"

#include <array>

namespace Psypher::Simulation
{
	/** The four keyframes around a track's own, in storage: whatever the track's path, it moves toward the next. */
	struct FSpriteKeyNeighbours
	{
		const FSpriteKey* Previous = nullptr;
		const FSpriteKey* Current = nullptr;
		const FSpriteKey* Next = nullptr;
		const FSpriteKey* After = nullptr;
	};

	/** The four frames around a track's keyframe: the previous, current, next and following keyframes' frames. */
	struct FSpriteFrameNeighbours
	{
		const FSpriteFrame* Previous = nullptr;
		const FSpriteFrame* Current = nullptr;
		const FSpriteFrame* Next = nullptr;
		const FSpriteFrame* After = nullptr;
	};

	/** The track's time in its keyframe, with its square and cube, brought up to date for its keyframe and time left. */
	void UpdateKeyTime(FSpriteTrack& Track, const FSpriteKey& Key);

	/** The keyframe's transform interpolated toward the next by the keyframe's mode: none, linear or Catmull-Rom. */
	FSpriteTransform InterpolateTransform(const FSpriteAnimationSet& Set, const FSpriteKeyNeighbours& Keys, const FSpriteTrack& Track);

	/** The frame's extent interpolated the same ways by the keyframe's frame mode. */
	std::array<float, 4> InterpolateFrameBounds(const FSpriteFrameNeighbours& Frames, const FSpriteKey& Key, const FSpriteTrack& Track);
}
