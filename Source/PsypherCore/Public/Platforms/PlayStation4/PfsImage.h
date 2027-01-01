#pragma once

#include "Foundation/ByteSource.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher::PlayStation4
{
	/** What a PFS image, the PS4's file system, says of itself in its first block, which is never encrypted. */
	struct FPfsHeader
	{
		uint16 Mode = 0;
		uint32 BlockSize = 0;
		uint64 InodeCount = 0;
		uint64 InodeBlockCount = 0;
		/** With the package's key, it gives the image's own encryption keys. */
		std::array<uint8, 16> Seed{};

		/** A signed image's block pointers each carry a signature beside the block's number. */
		bool IsSigned() const { return (Mode & 0x1) != 0; }
		bool IsEncrypted() const { return (Mode & 0x4) != 0; }
	};

	PSYPHERCORE_API TResult<FPfsHeader> ReadPfsHeader(const IByteSource& Image);

	/** A file of a PFS image: its path under the image's root ("sce_sys/param.sfo"), its size, and its first block, the rest following it. */
	struct FPfsFile
	{
		std::string Path;
		uint64 Size = 0;
		uint64 FirstBlock = 0;
	};

	/** A PFS image's files, read from its inodes and directories. */
	class FPfsImage
	{
	public:
		/** Reads the files of an image whose bytes are given plain (its encryption already undone). */
		PSYPHERCORE_API static TResult<FPfsImage> Open(FByteSourcePtr Image);

		const std::vector<FPfsFile>& Files() const { return AllFiles; }

		/** A file by its path, matched exactly. */
		PSYPHERCORE_API const FPfsFile* Find(std::string_view Path) const;

		/** A file's bytes. */
		PSYPHERCORE_API FByteSourcePtr OpenFile(const FPfsFile& File) const;

	private:
		FPfsImage() = default;

		FByteSourcePtr Bytes;
		uint32 BlockSize = 0;
		std::vector<FPfsFile> AllFiles;
	};
}
