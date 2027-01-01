#include "Sound/Cri/AtomExStreamWave.h"

#include "Formats/Cri/HcaHeader.h"

#include <algorithm>
#include <utility>

namespace Psypher::Cri
{
	FAtomExStreamWave::FAtomExStreamWave(FByteSourcePtr Archive, uint64 Start, uint64 Size)
		: Source(std::move(Archive))
		, Begin(Start)
		, Wave(static_cast<std::size_t>(Size))
		, HasRead((Wave.size() + PieceSize - 1) / PieceSize, false)
		, Unread(HasRead.size())
	{
	}

	bool FAtomExStreamWave::ReadFor(uint32 Milliseconds)
	{
		constexpr std::size_t FirstPieces = 2;
		if (IsWhole())
		{
			return true;
		}
		if (!ReadPiece(0))
		{
			return false;
		}
		Next = 0;
		if (const TResult<FHcaHeader> Header = FHcaHeader::Parse(Wave))
		{
			const auto PieceOf = [&](uint64 Sample)
			{
				const uint64 At = Header->HeaderSize + Sample / HcaBlockSamples * Header->BlockSize;
				return std::min(static_cast<std::size_t>(At / PieceSize), HasRead.size() - 1);
			};
			uint64 Sample = uint64{Milliseconds} * Header->Rate / 1000;
			if (Header->bHasLoop)
			{
				const uint64 From = Header->LoopStartSample();
				const uint64 To = Header->LoopEndSample();
				Again = PieceOf(From);
				Sample = From < To && To <= Sample ? (Sample - From) % (To - From) + From : Sample;
			}
			Next = PieceOf(Sample);
		}
		for (std::size_t Piece = Next == 0 ? 1 : 0; Piece < FirstPieces && !IsWhole(); ++Piece)
		{
			if (!ReadOn())
			{
				return false;
			}
		}
		return true;
	}

	bool FAtomExStreamWave::ReadOn()
	{
		for (const std::size_t From : {Next, Again, std::size_t{0}})
		{
			const auto Found = std::find(HasRead.begin() + static_cast<std::ptrdiff_t>(From), HasRead.end(), false);
			if (Found != HasRead.end())
			{
				return ReadPiece(static_cast<std::size_t>(Found - HasRead.begin()));
			}
		}
		return false;
	}

	bool FAtomExStreamWave::ReadAll()
	{
		while (!IsWhole())
		{
			if (!ReadOn())
			{
				return false;
			}
		}
		return true;
	}

	bool FAtomExStreamWave::ReadPiece(std::size_t Piece)
	{
		if (HasRead[Piece])
		{
			return true;
		}
		const std::size_t At = Piece * PieceSize;
		if (Source->Read(Begin + At, std::span(Wave).subspan(At, std::min(PieceSize, Wave.size() - At))))
		{
			return false;
		}
		HasRead[Piece] = true;
		--Unread;
		return true;
	}
}
