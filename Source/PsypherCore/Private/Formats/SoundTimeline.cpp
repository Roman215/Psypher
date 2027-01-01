#include "Formats/SoundTimeline.h"

#include "Foundation/BigEndian.h"
#include "Foundation/LittleEndian.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		constexpr std::size_t HeaderSize = 0x78;
		constexpr std::size_t CueSize = 16;

		/** The file's numbers in the byte order its flag names. */
		struct FTimelineReader
		{
			std::span<const uint8> Bytes;
			bool bBigEndian = false;

			uint16 U16(std::size_t At) const
			{
				return bBigEndian ? BigEndian::ReadU16(Bytes, At) : LittleEndian::ReadU16(Bytes, At);
			}

			uint32 U32(std::size_t At) const
			{
				return bBigEndian ? BigEndian::ReadU32(Bytes, At) : LittleEndian::ReadU32(Bytes, At);
			}

			/** A table's offset: the first four bytes of its slot on a big-endian file, all eight on a little-endian one. */
			uint64 Offset(std::size_t At) const
			{
				return bBigEndian ? BigEndian::ReadU32(Bytes, At) : LittleEndian::ReadU64(Bytes, At);
			}
		};
	}

	TResult<FSoundTimeline> ReadSoundTimeline(std::span<const uint8> Bytes)
	{
		if (Bytes.size() < HeaderSize || !std::equal(Bytes.begin(), Bytes.begin() + 4, "OTBM"))
		{
			return MakeError("sound timeline: not an OTBM file");
		}
		if (LittleEndian::ReadU32(Bytes, 8) != HeaderSize ||
			LittleEndian::ReadU32(Bytes, 4) != Bytes.size() - HeaderSize)
		{
			return MakeError("sound timeline: an unknown header");
		}
		const FTimelineReader In{Bytes, (Bytes[0x50] & 1) != 0};
		const std::size_t Animations = In.U16(0x56);
		const std::size_t Sequences = In.U16(0x58);
		const std::size_t Cues = In.U16(0x5A);
		const std::size_t SequenceTable = HeaderSize + 4 * Animations;
		const std::size_t CueTable = SequenceTable + 4 * Sequences;
		if (In.Offset(0x60) != HeaderSize || In.Offset(0x68) != SequenceTable || In.Offset(0x70) != CueTable ||
			CueTable + CueSize * Cues > Bytes.size())
		{
			return MakeError("sound timeline: the tables are not where the header puts them");
		}

		FSoundTimeline Timeline;
		const auto Name = Bytes.subspan(0x10, 0x40);
		Timeline.SpriteFile.assign(Name.begin(), std::find(Name.begin(), Name.end(), uint8{0}));
		Timeline.Animations.resize(Animations);
		for (std::size_t Animation = 0; Animation < Animations; ++Animation)
		{
			const std::size_t FirstSequence = In.U16(HeaderSize + 4 * Animation);
			const std::size_t SequenceCount = Bytes[HeaderSize + 4 * Animation + 2];
			if (FirstSequence + SequenceCount > Sequences)
			{
				return MakeError("sound timeline: an animation's sequences run past their table");
			}
			for (std::size_t Sequence = FirstSequence; Sequence < FirstSequence + SequenceCount; ++Sequence)
			{
				const std::size_t Entry = SequenceTable + 4 * Sequence;
				const std::size_t FirstCue = In.U16(Entry);
				const std::size_t CueCount = Bytes[Entry + 2];
				if (FirstCue + CueCount > Cues)
				{
					return MakeError("sound timeline: a sequence's cues run past their table");
				}
				FSoundCueTrack& Track = Timeline.Animations[Animation].emplace_back();
				Track.Sequence = Bytes[Entry + 3];
				for (std::size_t Cue = FirstCue; Cue < FirstCue + CueCount; ++Cue)
				{
					const std::size_t At = CueTable + CueSize * Cue;
					Track.Cues.push_back(FSoundCue{In.U16(At), Bytes[At + 2], Bytes[At + 3], In.U32(At + 4), Bytes[At + 8],
						static_cast<int16>(In.U16(At + 12)), static_cast<int16>(In.U16(At + 14))});
				}
			}
		}
		return Timeline;
	}
}
