#pragma once

#include "Formats/SoundTimeline.h"
#include "Simulation/Sprites/Sprite.h"
#include "Sound/SoundEffects.h"
#include "Sound/SpriteSoundOwner.h"

#include <optional>
#include <span>

namespace Psypher
{
	/** Inputs shared by a sprite's sound cues for this step. The clip matrix belongs to its display view. */
	struct FSpriteSoundFrame
	{
		const Simulation::FMatrix44* Clip = nullptr;
		FSpriteSoundOwner Owner;
		bool PlaceSounds = false, DisableStarts = false, Undamped = false;
		bool SkipTimeline = false;
	};

	struct FSpriteSound
	{
		uint32 Handle;
		int32 Cue;
		int16 Animation;
		bool Loop, EndsWithAnimation, Unplaced, FollowsSpeed;
		int16 OffsetX, OffsetY;
	};

	/** A Refined sprite's sound timeline and the effect handles it still follows.
	 * The manager outlives the player. Its bank and timeline resources are supplied by the stage. */
	class PSYPHERCORE_API FSpriteSounds
	{
	public:
		explicit FSpriteSounds(FSoundManager& InManager) : Manager(InManager) {}
		~FSpriteSounds();
		FSpriteSounds(const FSpriteSounds&) = delete;
		FSpriteSounds& operator=(const FSpriteSounds&) = delete;

		/** The ordinary sprite step, with the timeline clock sampled on either side of it. */
		void Step(Simulation::FSprite& Sprite, Simulation::ISpriteEvents* Events, const FSoundTimeline* Timeline,
			const FSpriteSoundFrame& Frame);
		/** Used separately when the owner seeks the sprite instead of advancing it one step. */
		void BeforeStep(const Simulation::FSprite& Sprite);
		void AfterStep(const Simulation::FSprite& Sprite, const FSoundTimeline* Timeline, const FSpriteSoundFrame& Frame);
		/** A sound its owner plays on it by number, where the sprite stands, kept with its timeline's. */
		void Play(const Simulation::FSprite& Sprite, int32 Number, uint8 Level, const FSpriteSoundFrame& Frame);
		void Mute();
		void AllowHiddenSoundOnce() { AllowHidden = true; }
		std::span<const FSpriteSound> Sounds() const { return Active; }

	private:
		void StopBoundSounds();
		void StopFirst(int32 Cue);
		void Start(const FSoundCue& Key, int32 Cue, const Simulation::FSprite& Sprite, const FSpriteSoundFrame& Frame,
			const std::optional<FSoundPoint>& Point);
		std::optional<FSoundPoint> SoundPoint(const Simulation::FSprite& Sprite, const FSpriteSoundFrame& Frame,
			bool Unplaced, int16 X, int16 Y) const;
		void Follow(const Simulation::FSprite& Sprite, const FSpriteSoundFrame& Frame);
		FSoundManager& Manager;
		std::vector<FSpriteSound> Active;
		float Before = 0;
		FSoundPoint Centre{};
		bool AllowHidden = false;
	};
}
