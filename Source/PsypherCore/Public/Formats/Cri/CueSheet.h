#pragma once

#include "Formats/Cri/Afs2Archive.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace Psypher::Cri
{
	/** What a cue, a synth's item or a play command refers to. */
	enum class ECueItem : uint16
	{
		Waveform = 1,
		Synth = 2,
		Sequence = 3,
	};

	/** A sound the game plays by its number or name. */
	struct FCue
	{
		uint32 Id = 0;
		std::string Name;
		ECueItem Reference = ECueItem::Sequence;
		uint16 ReferenceIndex = 0;
		/** Milliseconds; all ones for a cue that loops. */
		uint32 Length = 0;
		/** The game's own mark on the cue (its effects player damps a repeat of a cue marked `c`). */
		std::string UserData;
	};

	/** A cue's sequence: its tracks, its command list and how it chooses among its tracks. */
	struct FCueSequence
	{
		std::vector<uint16> Tracks;
		uint16 Command = 0;
		uint8 Type = 0;
		/** A weight a track (percentages) for the sequences that choose one by chance; empty for the others. */
		std::vector<uint16> TrackWeights;
		/** Its own AISACs (graphs driving its parameters), by their rows. */
		std::vector<uint16> LocalAisacs;
	};

	/** A track: the command list of its event (what it plays), and its own. */
	struct FCueTrack
	{
		uint16 Event = 0;
		uint16 Command = 0;
		/** Its own AISACs, by their rows. */
		std::vector<uint16> LocalAisacs;
	};

	/** An item a synth plays. */
	struct FSynthItem
	{
		ECueItem Kind = ECueItem::Waveform;
		uint16 Index = 0;
	};

	struct FSynth
	{
		std::vector<FSynthItem> Items;
		uint16 Command = 0;
		uint8 Type = 0;
		/** The configuration's voice limit group its voices count in; empty for none. */
		std::string VoiceLimitGroup;
		/** Its own AISACs, by their rows. */
		std::vector<uint16> LocalAisacs;
	};

	/** An AISAC: graphs that drive a sound's parameters from the value of a control. */
	struct FCueAisac
	{
		uint16 Control = 0;
		/** 1: its control is the time of the sequence or track it belongs to, when no auto modulation drives it. */
		uint8 Type = 0;
		/** The control's random range at a start. */
		float RandomRange = 0.0f;
		/** The auto modulation that drives its control, or all ones. */
		uint16 AutoModulation = 0;
		std::vector<uint16> Graphs;
	};

	/** A graph: its control points, ascending, and a value at each (signed, over a scale by the parameter it drives). */
	struct FCueGraph
	{
		/** What it drives. */
		uint16 Type = 0;
		std::vector<float> Controls;
		std::vector<int16> Destinations;
	};

	/** A wave a synth plays: where it is kept, its form, and its loop's points when it loops. */
	struct FWaveform
	{
		uint16 MemoryId = 0;
		uint16 StreamId = 0;
		uint8 EncodeType = 0;
		bool bStreamed = false;
		uint8 Channels = 0;
		uint8 LoopFlag = 0;
		uint16 Rate = 0;
		/** For a looping wave, the samples to the loop's end. */
		uint32 Samples = 0;
		/** The index of its loop's points, or all ones. */
		uint16 Extension = 0;
	};

	/** A command of a list: its code and its bytes. */
	struct FCueCommand
	{
		uint16 Code = 0;
		std::span<const uint8> Bytes;
	};

	/**
	 * One of CRI's ADX2 cue sheets (`.acb`): a header table whose columns hold the sheet's other tables (each @UTF) and
	 * its waves. A cue refers to a sequence; a sequence to its tracks; a track's event is a command list whose commands
	 * play synths; a synth refers to its waveforms; a waveform names its wave in the memory archive inside the sheet or
	 * in the stream archive beside it, whose header the sheet carries. A sequence, a track or a synth may have AISACs of
	 * its own, each graphs driving its sounds' parameters. Refused when a reference points past its table.
	 */
	class FCueSheet
	{
	public:
		PSYPHERCORE_API static TResult<FCueSheet> Parse(std::span<const uint8> Bytes);

		/** A command list's commands, refused when one runs past the list's end. */
		PSYPHERCORE_API static TResult<std::vector<FCueCommand>> Commands(std::span<const uint8> List);

		const std::string& Name() const { return SheetName; }
		uint32 Version() const { return SheetVersion; }
		const std::vector<FCue>& Cues() const { return CueList; }
		const std::vector<FCueSequence>& Sequences() const { return SequenceList; }
		const std::vector<FCueTrack>& Tracks() const { return TrackList; }
		const std::vector<FSynth>& Synths() const { return SynthList; }
		const std::vector<std::vector<uint8>>& CommandLists() const { return CommandList; }
		const std::vector<FWaveform>& Waveforms() const { return WaveformList; }
		/** Each looping waveform's loop: its first sample and the sample after its last. */
		const std::vector<std::pair<uint32, uint32>>& Loops() const { return LoopList; }
		/** The names the sheet's commands refer to by index (the buses a send names). */
		const std::vector<std::string>& StringValues() const { return StringList; }
		const std::vector<FCueAisac>& Aisacs() const { return AisacList; }
		const std::vector<FCueGraph>& Graphs() const { return GraphList; }

		/** The waves kept in the sheet, as stored, and their archive's header. */
		const std::vector<uint8>& MemoryWaves() const { return Memory; }
		const std::optional<FAfs2Archive>& MemoryArchive() const { return MemoryHeader; }
		/** The header of the stream archive beside the sheet. */
		const std::optional<FAfs2Archive>& StreamArchive() const { return StreamHeader; }

		/** A memory waveform's bytes; empty for a streamed one or one its archive lacks. */
		PSYPHERCORE_API std::span<const uint8> MemoryWave(const FWaveform& Waveform) const;

		PSYPHERCORE_API const FCue* FindCue(uint32 Id) const;

	private:
		FCueSheet() = default;

		std::string SheetName;
		uint32 SheetVersion = 0;
		std::vector<FCue> CueList;
		std::vector<FCueSequence> SequenceList;
		std::vector<FCueTrack> TrackList;
		std::vector<FSynth> SynthList;
		std::vector<std::vector<uint8>> CommandList;
		std::vector<FWaveform> WaveformList;
		std::vector<std::pair<uint32, uint32>> LoopList;
		std::vector<std::string> StringList;
		std::vector<FCueAisac> AisacList;
		std::vector<FCueGraph> GraphList;
		std::vector<uint8> Memory;
		std::optional<FAfs2Archive> MemoryHeader;
		std::optional<FAfs2Archive> StreamHeader;
	};
}
