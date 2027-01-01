#pragma once

#include "Foundation/ByteSource.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher::Cri
{
	/** A file in a CPK archive: its path, where its bytes lie, and their size stored and unpacked. */
	struct FCpkEntry
	{
		std::string Path;
		uint64 Offset = 0;
		uint32 StoredSize = 0;
		uint32 Size = 0;
	};

	/**
	 * One of CRI's CPK archives, which hold the game's files on both consoles: a header table at 16 bytes in, giving
	 * where the table of contents is, and the files themselves, each stored whole or CRILAYLA-packed.
	 */
	class FCpkArchive
	{
	public:
		/** Reads the archive's header and table of contents; the files are read when asked for. Name is for messages. */
		PSYPHERCORE_API static TResult<FCpkArchive> Open(FByteSourcePtr Bytes, std::string Name);

		/** The same, for an archive that is a file of its own. */
		PSYPHERCORE_API static TResult<FCpkArchive> Open(const std::filesystem::path& Path);

		const std::string& Name() const { return ArchiveName; }
		const std::vector<FCpkEntry>& Entries() const { return Files; }

		/** The table of contents as stored: the same in every copy of the archive, whatever form a player keeps it in. */
		const std::vector<uint8>& StoredTableOfContents() const { return TableOfContents; }

		PSYPHERCORE_API const FCpkEntry* Find(std::string_view FilePath) const;

		/** A file's bytes, unpacked. */
		PSYPHERCORE_API TResult<std::vector<uint8>> Read(const FCpkEntry& Entry) const;

		/** A file stored whole, read in place as a source of its own: for the files too large to read at once. */
		PSYPHERCORE_API TResult<FByteSourcePtr> OpenStored(const FCpkEntry& Entry) const;

	private:
		FCpkArchive() = default;

		FByteSourcePtr Bytes;
		std::string ArchiveName;
		std::vector<FCpkEntry> Files;
		std::vector<uint8> TableOfContents;
	};
}
