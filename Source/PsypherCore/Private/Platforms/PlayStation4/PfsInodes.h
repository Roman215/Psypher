#pragma once

#include "Foundation/ByteSource.h"
#include "Foundation/Result.h"
#include "Platforms/PlayStation4/PfsImage.h"

#include <array>
#include <vector>

namespace Psypher::PlayStation4
{
	/** A PFS image's inodes: each file's or folder's size, and the blocks that hold it. */
	class FPfsInodes
	{
	public:
		/** Reads the inode table, which follows the header's block. The image must outlive what is read. */
		static TResult<FPfsInodes> Read(const IByteSource& Image, const FPfsHeader& Header);

		std::size_t Count() const { return Inodes.size(); }
		uint64 Size(uint32 Inode) const { return Inodes[Inode].Size; }
		uint32 Blocks(uint32 Inode) const { return Inodes[Inode].Blocks; }

		/**
		 * The first of the consecutive blocks an inode's pointers name; an error when they are not consecutive, which no
		 * package is known to make. 0 for an empty file.
		 */
		TResult<uint64> FirstBlock(uint32 Inode) const;

	private:
		static constexpr std::size_t PointerCount = 12;
		static constexpr std::size_t IndirectCount = 5;

		struct FInode
		{
			uint64 Size = 0;
			uint32 Blocks = 0;
			std::array<uint32, PointerCount> Direct{};
			std::array<uint32, IndirectCount> Indirect{};
		};

		FPfsInodes(const IByteSource& InImage, const FPfsHeader& InHeader);

		TResult<std::vector<uint32>> SignedBlocks(const FInode& Inode) const;
		std::optional<FError> AppendPointers(uint32 Table, std::size_t Wanted, std::vector<uint32>& Blocks) const;

		const IByteSource* Image = nullptr;
		FPfsHeader Header;
		uint64 ImageBlocks = 0;
		std::vector<FInode> Inodes;
	};
}
