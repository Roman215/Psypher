#pragma once

#include "Formats/Cri/CueSheet.h"
#include "Formats/WaveFile.h"
#include "Foundation/ByteSource.h"
#include "Foundation/Types.h"
#include "Sound/Cri/AtomCueCommands.h"
#include "Sound/Cri/AtomExStreamWave.h"

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace Psypher::Cri
{
	/**
	 * A cue sheet as the sound library holds it loaded, with what the library writes into the sheet's tables while it
	 * plays: each sequence's last chosen track (none when loaded), which a sequence choosing without repeat skips next
	 * time, the time a combo's command last started its sequence, which it keeps in the command itself (as the sheet
	 * stores it until then), and the playbacks each cue limit's slot counts, in the order they started. Loading the
	 * sheet again starts them afresh.
	 *
	 * A sheet whose waves are streamed is loaded with its stream archive: a streamed wave is read from it once a sound of
	 * it starts, and kept while any sound plays it.
	 */
	class FAtomExCueSheet
	{
	public:
		/** Sheet must outlive this; Stream is its stream archive, where it has one. */
		PSYPHERCORE_API explicit FAtomExCueSheet(const FCueSheet& Sheet, FByteSourcePtr Stream = nullptr);

		const FCueSheet& Sheet() const { return *Source; }

		/** The cue's waveform as the library describes the cue: the first its sequence plays, its tracks searched in turn,
		 * each track's plays in their order, a synth's items in theirs; null for no such cue, or one that plays none. */
		PSYPHERCORE_API const FWaveform* CueWaveform(uint32 CueId) const;

		/** Whether a sound of the waveform can start: in memory, or streamed from the archive the sheet was loaded with. */
		PSYPHERCORE_API bool CanPlay(const FWaveform& Waveform) const;
		/** A streamed waveform's wave, for whoever takes it to read from the stream archive: the one a sound still plays, if
		 * there is one; null when the archive does not hold it. */
		PSYPHERCORE_API std::shared_ptr<FAtomExStreamWave> StreamWave(const FWaveform& Waveform);

		/** Every waveform a cue may play, by their places in the sheet. */
		PSYPHERCORE_API std::vector<std::size_t> CueWaveforms(uint32 CueId) const;

		/** A recording of the player's own in the place of a waveform's wave, read each time it is played; none where it cannot be read:
		 * the sheet's own is heard then. */
		using FRecording = std::function<std::optional<FWaveFile>()>;
		PSYPHERCORE_API void Replace(std::size_t Waveform, FRecording Recording);
		/** That recording as a wave of the library's; null for a waveform without one. */
		PSYPHERCORE_API std::shared_ptr<const std::vector<uint8>> ReplacedWave(const FWaveform& Waveform);
		/** How long a waveform is as it is heard: its samples, and how many there are a second. */
		PSYPHERCORE_API std::pair<uint32, uint32> Length(const FWaveform& Waveform);

		/** A sequence's last chosen track, -1 for none. */
		int16 LastTrack(uint16 Sequence) const { return LastTracks[Sequence]; }
		void SetLastTrack(uint16 Sequence, int16 Track) { LastTracks[Sequence] = Track; }

		/** The library's time (microseconds) the combo command of List last started its sequence, Stored when it never
		 * has; Now kept in its place. */
		PSYPHERCORE_API uint64 ExchangeComboStart(uint16 List, uint64 Stored, uint64 Now);

		/** A place of the cue limit's slot claimed for Playback: with the slot full, the oldest playback it counts gives
		 * up its place, and is returned to be stopped. */
		PSYPHERCORE_API std::optional<uint32> ClaimCueLimit(const FAtomCueLimit& Limit, uint32 Playback);
		/** Playback's place given back, once it is let go. */
		PSYPHERCORE_API void ReleaseCueLimit(uint32 Playback);

	private:
		/** One, its wave while any sound plays it, and its length once that has been asked for. */
		struct FReplacement
		{
			FRecording Recording;
			std::weak_ptr<const std::vector<uint8>> Wave;
			std::optional<std::pair<uint32, uint32>> Length;
		};
		FReplacement* ReplacementOf(const FWaveform& Waveform);

		const FCueSheet* Source;
		FByteSourcePtr StreamArchive;
		std::vector<int16> LastTracks;
		std::map<uint16, uint64> ComboStarts;
		/** Each slot's playbacks, oldest first. */
		std::map<uint16, std::vector<uint32>> CueLimitSlots;
		std::map<uint16, std::weak_ptr<FAtomExStreamWave>> StreamWaves;
		/** By their waveforms' places. */
		std::map<std::size_t, FReplacement> Replacements;
	};
}
