#pragma once

#include "Foundation/Types.h"

namespace Psypher
{
	enum class ESpriteSoundOwner { Direct, Sprite, Actor, LeavanthanEgg, Mercedes, AttachedSprite };

	/** The sprite owner's cue map and the state its play and mute predicates read this frame. */
	struct PSYPHERCORE_API FSpriteSoundOwner
	{
		ESpriteSoundOwner Kind = ESpriteSoundOwner::Sprite;
		int32 Character = -1, Variant = -1;
		uint32 FloorStep = ~uint32{0};
		bool EnglishVoices = false;
		int32 EggState = 0;
		/** Mercedes's selected number after the player verifies it is in her active list. */
		int32 SelectedEntry = -1;
		bool AttachmentMuted = false;

		int32 MapCue(int32 Number) const;
		bool Accepts(int32 Cue) const;
		bool Muted(uint8 SpriteAlpha, int16 Animation) const;
	};
}
