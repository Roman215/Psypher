#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <span>
#include <vector>

namespace Psypher::Cri
{
	/** A wave of an AFS2 archive: its id and where its bytes lie, from the archive's start. */
	struct FAfs2Wave
	{
		uint16 Id = 0;
		uint64 Start = 0;
		uint64 End = 0;

		bool operator==(const FAfs2Wave&) const = default;
	};

	/**
	 * One of CRI's AFS2 archives, which hold a cue sheet's waves: inside the sheet for the waves played from memory, in
	 * a file beside it for those streamed (whose header the sheet also carries). Little-endian: the signature, a version,
	 * the widths of an offset and of an id, the wave count, the alignment and a key's half, then the ids and one offset
	 * more than there are waves. A wave starts at its offset rounded up to the alignment and ends at the next offset.
	 */
	class FAfs2Archive
	{
	public:
		/** Reads the header at the start of Bytes, which need hold no more than the header itself. */
		PSYPHERCORE_API static TResult<FAfs2Archive> Parse(std::span<const uint8> Bytes);

		uint8 Version() const { return ArchiveVersion; }
		uint16 Alignment() const { return WaveAlignment; }
		const std::vector<FAfs2Wave>& Waves() const { return Entries; }

		PSYPHERCORE_API const FAfs2Wave* Find(uint16 Id) const;

	private:
		FAfs2Archive() = default;

		uint8 ArchiveVersion = 0;
		uint16 WaveAlignment = 0;
		std::vector<FAfs2Wave> Entries;
	};
}
