#include "Simulation/Sprites/SpriteSoundWindow.h"

#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Sprites/Sprite.h"

#include <algorithm>

namespace Psypher::Simulation
{
	FSpriteSoundWindow SpriteSoundWindow(const FSprite& Sprite, uint8 Index, float PreviousTime)
	{
		if (!Sprite.Set || static_cast<std::size_t>(Sprite.Animation) >= Sprite.Set->Animations.size()) { return {}; }
		const auto& Animation = Sprite.Set->Animations[Sprite.Animation];
		const std::size_t Sequence = static_cast<std::size_t>(Animation.FirstSequence) + Index;
		if (Index >= Animation.Tracks || Sequence >= Sprite.Set->Sequences.size()) { return {}; }
		const auto& Track = Sprite.Set->Sequences[Sequence];
		const int32 Before = TruncateToInt32(PreviousTime), After = TruncateToInt32(Sprite.TimeSinceSet);
		const int64 Loop = Track.LoopTime;
		if (After < Track.Duration || Loop < 0) { return {Before, After}; }
		if (Index >= Sprite.Tracks.size() || (Sprite.Tracks[Index].Flags & (SpriteTrackFlags::Stopped | SpriteTrackFlags::Held)))
		{
			return {};
		}
		const int64 Length = Track.Duration - Loop;
		int64 First = Before - Loop, End = After - Loop;
		if (Length != 0) { First %= Length; End %= Length; }
		// The wrap path uses the loop start minus one as a relative lower bound.
		if (First > End) { First = Loop - 1; }
		return {std::max(Loop, Loop + First), Loop + End};
	}
}
