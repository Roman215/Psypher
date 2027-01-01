#pragma once

#include "Formats/Cri/CueSheet.h"
#include "Foundation/BigEndian.h"

#include <span>

namespace Psypher::Cri::CueLists
{
	inline constexpr uint16 NoList = 0xFFFF;

	/** The events a track's list holds that this port carries. */
	enum EEvent : uint16
	{
		EndOfList = 0,
		/** A loop's end: its number (u16), then its length in milliseconds (u32). */
		LoopEnd = 1200,
		/** Loops' marks: for each four bytes, a loop's number and how many times it returns (u16 each). */
		LoopMark = 1201,
		PlayItem = 2000,
		Wait = 2001,
		/** The track's end, which stops the sounds it played. */
		EndTrack = 4000,
	};

	/** How a sequence chooses the tracks a start plays. */
	enum class ESequenceKind : uint8
	{
		Every = 0,
		/** One by chance, by the tracks' weights. */
		Weighted = 3,
		/** One by chance, by the weights of all but the last chosen. */
		WithoutRepeat = 4,
		/** The one after the last chosen while starts come within the combo's time of each other, else the first. */
		Combo = 6,
	};

	/** A command list of the sheet, empty for none. */
	inline std::span<const uint8> ListOf(const FCueSheet& Sheet, uint16 Index)
	{
		if (Index == NoList || Index >= Sheet.CommandLists().size())
		{
			return {};
		}
		return Sheet.CommandLists()[Index];
	}

	/** Whether a command list holds a command of Code. */
	inline bool ListHolds(std::span<const uint8> List, uint16 Code)
	{
		for (std::size_t At = 0; At + 3 <= List.size(); At += 3 + List[At + 2])
		{
			if (BigEndian::ReadU16(List, At) == Code)
			{
				return true;
			}
		}
		return false;
	}

	/** The wave a synth plays (in memory or streamed), when it plays just one. */
	inline const FWaveform* WaveformOf(const FCueSheet& Sheet, uint16 SynthIndex)
	{
		if (SynthIndex >= Sheet.Synths().size())
		{
			return nullptr;
		}
		const FSynth& Synth = Sheet.Synths()[SynthIndex];
		if (Synth.Items.size() != 1 || Synth.Items[0].Kind != ECueItem::Waveform
			|| Synth.Items[0].Index >= Sheet.Waveforms().size())
		{
			return nullptr;
		}
		return &Sheet.Waveforms()[Synth.Items[0].Index];
	}
}
