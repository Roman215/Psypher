#include "Sound/Cri/AtomPlayer.h"

#include "Formats/Cri/HcaHeader.h"

#include <algorithm>

namespace Psypher::Cri
{
	namespace
	{
		/** The least of a wave's first run its format is read from. */
		constexpr std::size_t FormatBytes = 0x40;
	}

	bool FAtomPlayer::ReadFormat()
	{
		FAtomDataPacket* First = Line.Ready.Take();
		if (First == nullptr)
		{
			return false;
		}
		Line.Ready.PutBack(*First);
		if (First->Bytes.size() < FormatBytes)
		{
			State = EState::Failed;
			return false;
		}
		TResult<FHcaHeader> Header = FHcaHeader::Parse(First->Bytes);
		if (!Header)
		{
			State = EState::Failed;
			return false;
		}
		const auto BlockSize = static_cast<int32>(Header->BlockSize);
		const auto HeaderSize = static_cast<int32>(Header->HeaderSize);
		Format.Channels = Header->Channels;
		Format.Rate = Header->Rate;
		Format.Samples = static_cast<int64>(Header->Samples());
		Format.HeaderSize = HeaderSize;
		Format.BlockSize = BlockSize;
		Format.Volume = Header->Volume;
		Format.Loops = Header->bHasLoop ? -1 : 0;
		Format.LoopStartByte = Header->bHasLoop ? static_cast<int32>(Header->LoopStart) * BlockSize + HeaderSize : 0;
		Format.LoopEndByte = Header->bHasLoop ? BlockSize + HeaderSize + static_cast<int32>(Header->LoopEnd) * BlockSize : 0;
		Format.LoopStartSample = Header->bHasLoop ? static_cast<int64>(Header->LoopStartSample()) : 0;
		Format.LoopEndSample = Header->bHasLoop ? static_cast<int64>(Header->LoopEndSample()) : 0;
		return true;
	}

	void FAtomPlayer::TrimData()
	{
		// The first run cut short: to the header alone when a start time asks for a later block, else to the loop's end.
		const int32 Size = bSeeking ? Format.HeaderSize : Format.LoopEndByte;
		if (!bGiving)
		{
			// The library would read a file here, which a player of data in memory cannot.
			State = EState::Failed;
			return;
		}
		FAtomDataPacket* Packet = Line.Ready.Take();
		if (Packet == nullptr)
		{
			return;
		}
		Packet->bEnd = false;
		if (static_cast<std::size_t>(Size) <= Packet->Bytes.size())
		{
			Packet->Bytes = Packet->Bytes.first(static_cast<std::size_t>(Size));
		}
		Line.Ready.PutBack(*Packet);
		State = EState::AwaitData;
	}

	void FAtomPlayer::Supply()
	{
		if (bGiving)
		{
			return;
		}
		bGiving = bNextSet;
		bNextSet = false;
		if (!bGiving)
		{
			return;
		}
		FAtomDataPacket* Packet = Line.Free.Take();
		if (Packet == nullptr)
		{
			return;
		}
		Packet->bEnd = false;
		Packet->Bytes = Data.subspan(static_cast<std::size_t>(NextOffset), static_cast<std::size_t>(NextSize));
		Line.Ready.Give(*Packet);
	}

	void FAtomPlayer::SupplyNext()
	{
		if (!bGiving)
		{
			if (!bEndGiven)
			{
				FAtomDataPacket* Packet = Line.Free.Take();
				if (Packet == nullptr)
				{
					return;
				}
				Packet->Bytes = {};
				Packet->bEnd = true;
				Line.Ready.Give(*Packet);
				bEndGiven = true;
			}
			return;
		}
		if (Line.Free.IsEmpty())
		{
			return;
		}
		const auto Size = static_cast<int32>(Data.size());
		if (!bSeeking)
		{
			if (!bNextSet && bLooping)
			{
				// A count below zero is for ever; else the runs of the loop left, the last run not given.
				const int32 Left = Format.Loops - (Format.Loops > 0 ? 1 : 0);
				if (Left != 0)
				{
					Format.Loops = Left;
					NextOffset = std::min(Size, Format.LoopStartByte);
					NextSize = Format.LoopStartByte <= Size ? Format.LoopEndByte - Format.LoopStartByte : 0;
					bNextSet = true;
				}
				else
				{
					bLooping = false;
					Format.Loops = 0;
				}
			}
		}
		else
		{
			int64 Sample = StartSample;
			if (Format.Loops != 0 && Format.LoopEndSample <= Sample)
			{
				Sample = (Sample - Format.LoopStartSample) % (Format.LoopEndSample - Format.LoopStartSample)
					+ Format.LoopStartSample;
			}
			if (Sample < Format.Samples)
			{
				int64 Offset = int64{Format.BlockSize} * (Sample / HcaBlockSamples) + Format.HeaderSize;
				if (Format.Loops != 0 && Format.LoopEndByte <= Offset)
				{
					Offset = Format.LoopStartByte;
				}
				const auto At = static_cast<int32>(Offset);
				if (At >= 0)
				{
					int32 End = Size;
					if (bLooping)
					{
						End = Format.LoopEndByte;
						if (Format.LoopEndByte < At)
						{
							bLooping = false;
							End = Size;
						}
					}
					NextOffset = std::min(At, Size);
					NextSize = At <= Size ? End - At : 0;
					bNextSet = true;
				}
			}
			bSeeking = false;
		}
		bGiving = false;
		Supply();
	}
}
