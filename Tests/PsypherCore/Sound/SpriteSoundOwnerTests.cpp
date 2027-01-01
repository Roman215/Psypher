#include "Sound/SpriteSoundOwner.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;

TEST_CASE("Sprite sound owners map, admit and mute their cues independently", "[Sound][SpriteSounds]")
{
	Tests::FOutcome Out;
	for (auto Kind : {ESpriteSoundOwner::Direct, ESpriteSoundOwner::Sprite, ESpriteSoundOwner::Actor,
		ESpriteSoundOwner::LeavanthanEgg, ESpriteSoundOwner::Mercedes, ESpriteSoundOwner::AttachedSprite})
	{
		for (uint32 Tick = 0; Tick < 12; ++Tick)
		{
			FSpriteSoundOwner Owner{Kind, 2, static_cast<int32>(Tick%5), Tick};
			Owner.EnglishVoices = Tick%2 != 0;
			Owner.EggState = static_cast<int32>(Tick%3);
			Owner.SelectedEntry = Tick%3 != 0 && Tick%4 != 2 ? 47 : -1;
			Owner.AttachmentMuted = Tick%3 == 2;
			for (const int Number : {-1,0,2,53,131,530,1000,130260,412401})
			{
				const int32 Cue = Owner.MapCue(Number);
				Out.U32(Cue);
				Out.U8(Owner.Accepts(Cue));
			}
			Out.U8(Owner.Muted(Tick%4 == 0 ? 0 : 127, Tick%4 == 1 ? -1 : 31));
		}
	}
	CHECK(Out.Digest() == "65edf038070964de");
}
