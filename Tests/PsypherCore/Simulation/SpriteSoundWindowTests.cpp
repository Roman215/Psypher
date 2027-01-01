#include "Simulation/Sprites/Sprite.h"
#include "Simulation/Sprites/SpriteSoundWindow.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Simulation;

TEST_CASE("Sprite cue intervals follow each track across a wrap, a hold and a seek", "[Sound][SpriteSounds]")
{
	constexpr float Times[][2] = {{0,0.75f},{0.5f,1},{1,5},{5.75f,8.5f},{7.5f,11.9f},{10,12},{11,13},
		{11,14},{8,20},{13,20},{15,29},{24.5f,25.5f},{29,27},{0,42}};
	FSpriteAnimationSet Set;
	Set.Animations.resize(1);
	Set.Animations[0].Tracks = 1;
	Set.Sequences.resize(1);
	Set.Sequences[0].Duration = 12;
	FSprite Sprite;
	Sprite.Set = &Set;
	Sprite.Animation = 0;
	Tests::FOutcome Out;
	for (int Loop : {-1,0,1,4,12})
	{
		Set.Sequences[0].LoopTime = Loop;
		for (int Flags : {0,2,4,-1})
		{
			Sprite.Tracks.resize(Flags < 0 ? 0 : 1);
			if (!Sprite.Tracks.empty()) { Sprite.Tracks.front().Flags = static_cast<uint16>(Flags); }
			for (const auto& [Before, After] : Times)
			{
				Sprite.TimeSinceSet = After;
				const auto Window = SpriteSoundWindow(Sprite, 0, Before);
				uint32 Mask = 0;
				for (uint16 Key = 0; Key < 16; ++Key)
				{
					if (Window.Contains(Key)) { Mask |= 1u << Key; }
				}
				Out.U16(Mask);
			}
		}
	}
	CHECK(Out.Digest() == "7182008c26c98183");
}
