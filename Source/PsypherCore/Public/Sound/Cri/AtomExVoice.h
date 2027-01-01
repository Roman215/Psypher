#pragma once

#include "Foundation/Types.h"
#include "Sound/Cri/AtomExParameters.h"

#include <memory>
#include <span>

namespace Psypher::Cri
{
	class FAtomPlayer;

	/** What an update of a sound gives its player besides its pause. */
	namespace AtomExGiven
	{
		constexpr uint8 Volume = 0x01;
		/** Each channel's speakers' levels, by the pan. */
		constexpr uint8 Levels = 0x02;
		constexpr uint8 FrequencyRatio = 0x04;
		constexpr uint8 Sends = 0x08;
		constexpr uint8 Release = 0x10;
		/** A sound's first update. */
		constexpr uint8 All = 0x1F;
	}

	/**
	 * A sound of the sound library's upper level on the lower level's player it was given: the wave of one synth of a
	 * cue, and the parameters its sources merged to. Set up, its player is readied with the wave, where in it to start,
	 * its envelope and a frequency ratio of at least 1 (by which the player sizes its decoder's packets); its first
	 * update then resumes the player (unless the sound is paused) and gives it the sound's volume (its fader's factor in
	 * it), its speakers' levels by the pan, its true frequency ratio, its sends and its envelope's release. Every later
	 * update gives the player the sound's pause, or its category's; one after its sources merged again gives what
	 * changed: all of it after its player's update, the volume after its fader's, what their AISACs drove and every send
	 * after an AISAC's.
	 */
	class FAtomExVoice
	{
	public:
		/** The library's greatest frequency ratio: the configuration's pitch range of two octaves up. */
		static constexpr float MostRatio = 4.0f;

		/** The sound of Wave (Channels channels) with Parameters, on Player: its bytes kept by Owner while the sound and its
		 * player need them, or, without one, outliving its playing. */
		PSYPHERCORE_API FAtomExVoice(FAtomPlayer& Player, std::span<const uint8> Wave, uint32 Channels,
			const FAtomExParameters& Parameters, std::shared_ptr<const void> Owner = nullptr);

		FAtomPlayer& Player() const { return *Sound; }

		/** Its player readied and prepared to play the wave, paused. */
		PSYPHERCORE_API void SetUp();

		/** Its sources merged again. */
		void SetParameters(const FAtomExParameters& Merged) { Parameters = Merged; }

		/** Its pause (paused itself, or by its category) given to its player, and what Given names of its parameters
		 * (AtomExGiven). */
		PSYPHERCORE_API void Update(uint8 Given, bool bPaused);

	private:
		FAtomPlayer* Sound;
		std::span<const uint8> Wave;
		std::shared_ptr<const void> WaveOwner;
		uint32 Channels;
		FAtomExParameters Parameters;
	};
}
