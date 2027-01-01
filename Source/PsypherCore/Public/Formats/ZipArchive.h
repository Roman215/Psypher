#pragma once

#include "Foundation/ByteSource.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <span>
#include <string>
#include <vector>

namespace Psypher
{
	/** A file in a zip file: its path there (UTF-8, slashes between folders), its sizes packed and unpacked, how it is packed, its
	 * check, and where its own header stands. */
	struct FZipEntry
	{
		std::string Path;
		uint64 HeaderAt = 0;
		uint64 PackedSize = 0;
		uint64 Size = 0;
		uint16 Method = 0;
		uint32 Check = 0;
	};

	/** A zip file, its large form (Zip64) too, whose files are stored whole or packed with Deflate and not encrypted. */
	class FZipArchive
	{
	public:
		/** Reads the list of its files; they are read when asked for. Those packed or encrypted in a way not read are left out. */
		PSYPHERCORE_API static TResult<FZipArchive> Open(FByteSourcePtr Bytes);

		const std::vector<FZipEntry>& Entries() const { return Files; }

		/** A file's bytes, unpacked and checked. */
		PSYPHERCORE_API TResult<std::vector<uint8>> Read(const FZipEntry& Entry) const;

	private:
		explicit FZipArchive(FByteSourcePtr InBytes) : Bytes(std::move(InBytes)) {}

		FByteSourcePtr Bytes;
		std::vector<FZipEntry> Files;
	};

	/** A file for a zip file: its path there, and its bytes. */
	struct FZippedFile
	{
		std::string Path;
		std::vector<uint8> Bytes;
	};
	/** A zip file of these, stored as they are. */
	PSYPHERCORE_API std::vector<uint8> WriteZip(std::span<const FZippedFile> Files);
}
