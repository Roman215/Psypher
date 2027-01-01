#include "Sound/SpriteSoundOwner.h"

#include "Sound/SoundNumbers.h"

namespace Psypher
{
	int32 FSpriteSoundOwner::MapCue(int32 Number) const
	{
		if (Kind == ESpriteSoundOwner::Direct) { return Number; }
		if (Kind == ESpriteSoundOwner::Sprite || Kind == ESpriteSoundOwner::AttachedSprite)
		{
			return SoundNumbers::RefinedStepCue(Number, -1, -1, ~uint32{0}, EnglishVoices);
		}
		const int32 Cue = SoundNumbers::RefinedStepCue(Number, Character, Variant, FloorStep, EnglishVoices);
		return Kind == ESpriteSoundOwner::LeavanthanEgg && EggState == 1 && Cue == 412401 ? -1 : Cue;
	}

	bool FSpriteSoundOwner::Accepts(int32 Cue) const
	{
		return Kind != ESpriteSoundOwner::Mercedes || Cue != 130260 || SelectedEntry != 47;
	}

	bool FSpriteSoundOwner::Muted(uint8 SpriteAlpha, int16 Animation) const
	{
		return Kind != ESpriteSoundOwner::Direct && (SpriteAlpha == 0 || Animation < 0 ||
			(Kind == ESpriteSoundOwner::AttachedSprite && AttachmentMuted));
	}
}
