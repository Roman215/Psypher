#include "Platforms/PlayStation4/PfsInodes.h"

#include "Foundation/LittleEndian.h"

#include <algorithm>

namespace Psypher::PlayStation4
{
	namespace
	{
		constexpr std::size_t SignedInodeSize = 0x2C8;
		constexpr std::size_t PlainInodeSize = 0xA8;
		/** A signed block pointer: a 32-byte signature, then the block's number. */
		constexpr std::size_t SignedPointerSize = 36;
		constexpr std::size_t SignatureSize = 32;
		/** In a plain image, the mark in place of a file's later pointers: its blocks follow its first. */
		constexpr uint32 ContiguousMark = 0xFFFFFFFFu;
	}

	FPfsInodes::FPfsInodes(const IByteSource& InImage, const FPfsHeader& InHeader)
		: Image(&InImage), Header(InHeader), ImageBlocks(InImage.Size() / InHeader.BlockSize)
	{
	}

	TResult<FPfsInodes> FPfsInodes::Read(const IByteSource& Image, const FPfsHeader& Header)
	{
		FPfsInodes Result(Image, Header);
		const std::size_t InodeSize = Header.IsSigned() ? SignedInodeSize : PlainInodeSize;
		const uint64 PerBlock = Header.BlockSize / InodeSize;
		if (Header.InodeBlockCount == 0 || Header.InodeBlockCount >= Result.ImageBlocks || Header.InodeCount > PerBlock * Header.InodeBlockCount)
		{
			return MakeError("a file system whose inodes do not fit it");
		}
		TResult<std::vector<uint8>> Table = ReadBytes(Image, Header.BlockSize, Header.InodeBlockCount * Header.BlockSize);
		if (!Table)
		{
			return Table.Error();
		}
		const std::size_t Stride = Header.IsSigned() ? SignedPointerSize : 4;
		const std::size_t Number = Header.IsSigned() ? SignatureSize : 0;
		Result.Inodes.resize(static_cast<std::size_t>(Header.InodeCount));
		for (std::size_t Index = 0; Index < Result.Inodes.size(); ++Index)
		{
			const std::size_t At = static_cast<std::size_t>(Index / PerBlock * Header.BlockSize + Index % PerBlock * InodeSize);
			const std::span<const uint8> Bytes = std::span<const uint8>(*Table).subspan(At, InodeSize);
			FInode& Inode = Result.Inodes[Index];
			Inode.Size = LittleEndian::ReadU64(Bytes, 0x08);
			Inode.Blocks = LittleEndian::ReadU32(Bytes, 0x60);
			for (std::size_t Pointer = 0; Pointer < PointerCount; ++Pointer)
			{
				Inode.Direct[Pointer] = LittleEndian::ReadU32(Bytes, 0x64 + Pointer * Stride + Number);
			}
			for (std::size_t Pointer = 0; Pointer < IndirectCount; ++Pointer)
			{
				Inode.Indirect[Pointer] = LittleEndian::ReadU32(Bytes, 0x64 + (PointerCount + Pointer) * Stride + Number);
			}
		}
		return Result;
	}

	TResult<uint64> FPfsInodes::FirstBlock(uint32 Index) const
	{
		const FInode& Inode = Inodes[Index];
		if (Inode.Size > static_cast<uint64>(Inode.Blocks) * Header.BlockSize)
		{
			return MakeError("a file system whose file outgrows its blocks");
		}
		if (Inode.Blocks == 0)
		{
			return uint64{0};
		}
		const uint64 First = Inode.Direct[0];
		if (!Header.IsSigned())
		{
			if (Inode.Blocks > 1 && Inode.Direct[1] != ContiguousMark)
			{
				return MakeError("a file system laying a file out in pieces");
			}
		}
		else
		{
			TResult<std::vector<uint32>> Blocks = SignedBlocks(Inode);
			if (!Blocks)
			{
				return Blocks.Error();
			}
			for (std::size_t Block = 0; Block < Blocks->size(); ++Block)
			{
				if ((*Blocks)[Block] != First + Block)
				{
					return MakeError("a file system laying a file out in pieces");
				}
			}
		}
		if (First == 0 || First > ImageBlocks || Inode.Blocks > ImageBlocks - First)
		{
			return MakeError("a file system pointing past its end");
		}
		return First;
	}

	/** A signed image's pointers: twelve in the inode, then a block of pointers, then a block of blocks of them. */
	TResult<std::vector<uint32>> FPfsInodes::SignedBlocks(const FInode& Inode) const
	{
		const std::size_t Wanted = Inode.Blocks;
		const std::size_t PerBlock = Header.BlockSize / SignedPointerSize;
		if (Wanted > PointerCount + PerBlock + PerBlock * PerBlock)
		{
			return MakeError("a file system file too large to read");
		}
		std::vector<uint32> Blocks(Inode.Direct.begin(), Inode.Direct.begin() + static_cast<std::ptrdiff_t>(std::min(Wanted, PointerCount)));
		Blocks.reserve(Wanted);
		if (Blocks.size() < Wanted)
		{
			if (std::optional<FError> Error = AppendPointers(Inode.Indirect[0], Wanted - Blocks.size(), Blocks))
			{
				return *Error;
			}
		}
		if (Blocks.size() < Wanted)
		{
			std::vector<uint32> Tables;
			if (std::optional<FError> Error = AppendPointers(Inode.Indirect[1], (Wanted - Blocks.size() + PerBlock - 1) / PerBlock, Tables))
			{
				return *Error;
			}
			for (const uint32 Table : Tables)
			{
				if (std::optional<FError> Error = AppendPointers(Table, Wanted - Blocks.size(), Blocks))
				{
					return *Error;
				}
			}
		}
		return Blocks;
	}

	std::optional<FError> FPfsInodes::AppendPointers(uint32 Table, std::size_t Wanted, std::vector<uint32>& Blocks) const
	{
		if (Table == 0 || Table >= ImageBlocks)
		{
			return MakeError("a file system pointing past its end");
		}
		TResult<std::vector<uint8>> Bytes = ReadBytes(*Image, static_cast<uint64>(Table) * Header.BlockSize, Header.BlockSize);
		if (!Bytes)
		{
			return Bytes.Error();
		}
		const std::size_t Count = std::min(Wanted, Bytes->size() / SignedPointerSize);
		for (std::size_t Index = 0; Index < Count; ++Index)
		{
			Blocks.push_back(LittleEndian::ReadU32(*Bytes, Index * SignedPointerSize + SignatureSize));
		}
		return std::nullopt;
	}
}
