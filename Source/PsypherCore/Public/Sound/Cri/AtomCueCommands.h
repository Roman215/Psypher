#pragma once

#include "Formats/Cri/AtomRandom.h"
#include "Formats/Cri/SoundConfiguration.h"
#include "Foundation/Types.h"
#include "Sound/Cri/AtomExParameters.h"

#include <optional>
#include <span>
#include <string>

namespace Psypher::Cri
{
	/** Whose settings a command list holds. */
	enum class EAtomCueSource : uint8
	{
		Sequence,
		Track,
		/** A track of a sequence that chooses one. */
		ChosenTrack,
		Synth,
	};

	/** A combo's command: how long after a start the next goes on to the next track, and where it goes past the last. */
	struct FAtomCueCombo
	{
		uint32 Milliseconds = 0;
		/** All ones for the first track. */
		uint16 LoopBackTrack = 0;
		/** The library's time (microseconds) the sequence last started, as the sheet stores it until it first does. */
		uint64 StoredStart = 0;
	};

	/** A cue's limit: how many of its playbacks may sound at once, in which of its sheet's slots they are counted, and
	 * what a start finds with the slot full: 0 for the oldest stopped in its place. */
	struct FAtomCueLimit
	{
		uint16 Limit = 0;
		uint16 Slot = 0;
		uint8 Mode = 0;
	};

	/** What a command list set besides the parameters. */
	struct FAtomCueSettings
	{
		/** The category the cue's sound belongs to, by its id. */
		std::optional<uint32> Category;
		/** How the sounds made after it in a serving of the playback take a voice from others of their voice limit group:
		 * 1 when a new sound needs a priority above the one it would replace (else at least its). */
		std::optional<uint8> VoiceControl;
		std::optional<FAtomCueCombo> Combo;
		std::optional<FAtomCueLimit> CueLimit;
		/** False once a chance to play was missed: the commands after it were not applied, and the source does not
		 * play. */
		bool bPlays = true;
	};

	/**
	 * Whether every command of a settings list that can be applied is one this port carries for that source: a combo
	 * only a sequence's, a voice control only a synth's, a chance to play only a track's of a sequence that plays every
	 * track (the commands after a chance of 0 are never applied), a cue's limit only a sequence's and only stopping the
	 * oldest; not the commands the banks do not use.
	 */
	PSYPHERCORE_API bool CueCommandsCarried(std::span<const uint8> List, EAtomCueSource Source);

	/** Whether a settings list holds a chance to play of 0, which drops its source at every start. */
	PSYPHERCORE_API bool CueCommandsNeverPlay(std::span<const uint8> List);

	/**
	 * A settings command list of a cue's sequence, track or synth applied to that source's parameters, as the library's
	 * sequencer applies it: volumes, pitches, pan angles, the centre and low-frequency levels, the envelope's times, the
	 * priority, the category, sends to the buses of the attached DSP setting by name (Names are the cue sheet's, a send
	 * to a bus the setting lacks going nowhere), the voice control, the combo and the cue's limit; random ranges drawn
	 * from Random. A
	 * chance to play draws over 0 to 100 and must be above the draw's whole part (its low byte), else the source does
	 * not play and the list is left there. False when a command runs past the list's end.
	 */
	PSYPHERCORE_API bool ApplyCueCommands(std::span<const uint8> List, std::span<const std::string> Names,
		std::span<const FSoundBus> Buses, FAtomRandom& Random, FAtomExParameters& Parameters, FAtomCueSettings& Settings);
}
