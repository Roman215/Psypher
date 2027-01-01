#pragma once

#include "Foundation/ByteSource.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <string>
#include <string_view>
#include <vector>

namespace Psypher
{
	/** A file on a disc: its path from the root ("PS3_GAME/PARAM.SFO"), and where its bytes lie, a large file's in several pieces. */
	struct FDiscFile
	{
		struct FPiece
		{
			uint64 Offset = 0;
			uint64 Size = 0;
		};
		std::string Path;
		std::vector<FPiece> Pieces;
	};

	/** A disc's image (ISO 9660, as an .iso file holds it), its files read in place. */
	class FDiscImage
	{
	public:
		/** Opens an image, called by Name in an error: when the bytes are none, or end before all its files do. */
		PSYPHERCORE_API static TResult<FDiscImage> Open(FByteSourcePtr Image, const std::string& Name);

		/** All files, in the order of their paths. */
		const std::vector<FDiscFile>& Files() const { return AllFiles; }

		PSYPHERCORE_API FByteSourcePtr OpenFile(const FDiscFile& File) const;

	private:
		FDiscImage(FByteSourcePtr InBytes, std::vector<FDiscFile> InFiles) : Bytes(std::move(InBytes)), AllFiles(std::move(InFiles)) {}

		FByteSourcePtr Bytes;
		std::vector<FDiscFile> AllFiles;
	};
}
