#pragma once

#include "Sound/SpriteSounds.h"

#include <memory>

namespace Psypher
{
	class FRefinedSound;
	namespace Presentation { class FDisplayList; }

	/**
	 * The running game's sound as what stands on a stage and what lies over it speak to it: the sounds its sprites'
	 * timelines fire, placed by the view each is drawn in, those an object plays on itself, and those the game plays by
	 * number alone. Whoever sounds asks for it and finds none where the game runs unheard.
	 */
	class FStageSounds
	{
	public:
		/** Views is the display's list, whose views' settings are read as they stand. */
		FStageSounds(FSoundManager& InManager, FRefinedSound& InOwner, const Presentation::FDisplayList& InViews)
			: Manager(InManager), Owner(InOwner), Views(InViews) {}

		/** A sound of the game's by its number, nowhere on the stage: a menu's, a door's. */
		PSYPHERCORE_API void Play(int32 Number) const;
		/** The effects whose cues loop paused while the stage is held, and let go. */
		PSYPHERCORE_API void PauseEffects(bool bPause) const;
		/** For this frame, the ambience held down. */
		void HoldAmbience() const;
		/** A view's clip matrix (none: no such view). */
		const Simulation::FMatrix44* ClipOf(int32 View) const;

		FSoundManager& Manager;
		FRefinedSound& Owner;
		bool bEnglishVoices = false;

	private:
		const Presentation::FDisplayList& Views;
	};

	/**
	 * A sprite as it is heard: it is stepped through its voice, which plays its timeline's sounds as its time passes them,
	 * and keeps those its owner plays on it. Where the game runs unheard only the sprite is stepped.
	 */
	class FSpriteVoice
	{
	public:
		/** What the sprite's owner says of its sounds; the view's matrix and the voices' language are the stage's. */
		PSYPHERCORE_API void Step(const FStageSounds* Stage, Simulation::FSprite& Sprite, Simulation::ISpriteEvents* Events,
			const FSpriteSoundFrame& Frame);
		/** The sprite set to another time of its animation: what its timeline holds in between sounds, unless skipped. */
		PSYPHERCORE_API void Seek(const FStageSounds* Stage, Simulation::FSprite& Sprite, Simulation::ISpriteEvents* Events,
			float Time, const FSpriteSoundFrame& Frame);
		/** A sound its owner plays on it, by the owner's number and at a level of 127. */
		PSYPHERCORE_API void Play(const FStageSounds* Stage, const Simulation::FSprite& Sprite, int32 Number, uint8 Level,
			const FSpriteSoundFrame& Frame);
		/** What still sounds muted, while the sprite stands held. */
		PSYPHERCORE_API void Mute();
		const FSpriteSounds* Sounds() const { return Kept.get(); }

	private:
		FSpriteSounds& Made(const FStageSounds& Stage);
		std::unique_ptr<FSpriteSounds> Kept;
	};
}
