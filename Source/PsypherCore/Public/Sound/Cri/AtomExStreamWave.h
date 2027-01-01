#pragma once

#include "Foundation/ByteSource.h"
#include "Foundation/Types.h"

#include <cstddef>
#include <span>
#include <vector>

namespace Psypher::Cri
{
	/**
	 * A streamed wave as the sounds playing it hold it: read from its archive in pieces, so that no step waits for the whole of a
	 * long one. What a sound plays first is read as it starts, the rest in the order it is played, a piece at each of the library's
	 * server calls: many times faster than a sound gets on. What has not been read yet is zeros.
	 */
	class FAtomExStreamWave
	{
	public:
		static constexpr std::size_t PieceSize = 128 * 1024;

		/** Size bytes of Archive from Start on, which must lie within it. */
		PSYPHERCORE_API FAtomExStreamWave(FByteSourcePtr Archive, uint64 Start, uint64 Size);

		/** The whole wave, read or not. */
		std::span<const uint8> Bytes() const { return Wave; }
		bool IsWhole() const { return Unread == 0; }

		/** What a sound started Milliseconds into it plays first is read, and what it plays after that comes next: false where it
		 * cannot be read. */
		PSYPHERCORE_API bool ReadFor(uint32 Milliseconds);
		/** The next piece read: false when none is left, or it cannot be read. */
		PSYPHERCORE_API bool ReadOn();
		/** All that is left read: false where it cannot be. */
		PSYPHERCORE_API bool ReadAll();

	private:
		bool ReadPiece(std::size_t Piece);

		FByteSourcePtr Source;
		uint64 Begin = 0;
		std::vector<uint8> Wave;
		std::vector<bool> HasRead;
		std::size_t Unread = 0;
		/** Where the reading goes on, and where the sound goes back to at its loop's end. */
		std::size_t Next = 0;
		std::size_t Again = 0;
	};
}
