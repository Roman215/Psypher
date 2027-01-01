#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace Psypher
{
	/**
	 * Bytes read at any offset: a file on disk, or a file inside a package read through its encryption and
	 * compression. Every source may be read from several threads at once.
	 */
	class IByteSource
	{
	public:
		virtual ~IByteSource() = default;

		virtual uint64 Size() const = 0;

		/** Fills Into with the bytes at Offset: an error when they lie past the end or cannot be read. */
		virtual std::optional<FError> Read(uint64 Offset, std::span<uint8> Into) const = 0;
	};

	using FByteSourcePtr = std::shared_ptr<const IByteSource>;

	/** A file the player has given that lies in no folder there is to look through: its name, and its bytes (none: it is not where it
	 * was). */
	struct FGivenFile
	{
		std::string Name;
		FByteSourcePtr Bytes;
	};

	/** A file on disk, kept open while the source lives. */
	PSYPHERCORE_API TResult<FByteSourcePtr> OpenFileSource(const std::filesystem::path& Path);

	/** A file on disk that is open only while it is read, so that whoever makes it may save over it. Once they have, it can no longer
	 * be read: what was told of it need not hold any more. */
	PSYPHERCORE_API TResult<FByteSourcePtr> OpenLentSource(const std::filesystem::path& Path);

	/** A range of another source, which the range keeps alive. The range must lie within the source. */
	PSYPHERCORE_API FByteSourcePtr MakeRangeSource(FByteSourcePtr Source, uint64 Offset, uint64 Size);

	/** Sources read as one, each after the one before it. */
	PSYPHERCORE_API FByteSourcePtr MakeJoinedSource(std::vector<FByteSourcePtr> Parts);

	/** Bytes that are there already. */
	PSYPHERCORE_API FByteSourcePtr MakeHeldSource(std::vector<uint8> Bytes);

	/** Bytes of a source, refused before anything is allocated when they would lie past its end. */
	PSYPHERCORE_API TResult<std::vector<uint8>> ReadBytes(const IByteSource& Source, uint64 Offset, uint64 Size);
}
