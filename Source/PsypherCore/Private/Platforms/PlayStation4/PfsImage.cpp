#include "Platforms/PlayStation4/PfsImage.h"

#include "Foundation/LittleEndian.h"
#include "Platforms/PlayStation4/PfsInodes.h"

#include <algorithm>

namespace Psypher::PlayStation4
{
	namespace
	{
		constexpr uint64 Version = 1;
		constexpr uint64 Magic = 20130315;
		constexpr std::size_t HeaderSize = 0x380;
		constexpr std::size_t SeedOffset = 0x370;
		/** The header's own inode, in the 64-bit signed form; nonzero indirect pointers there would move the inode table. */
		constexpr std::size_t HeaderIndirectPointers = 0x2B0;
		constexpr std::size_t HeaderPointerSize = 40;
		constexpr std::size_t HeaderIndirectCount = 5;
		constexpr uint16 WideInodes = 0x2;
		constexpr uint32 RootInode = 0;
		constexpr std::string_view UserRoot = "uroot";

		enum class EDirentKind : uint32
		{
			File = 2,
			Directory = 3,
			Self = 4,
			Parent = 5,
		};

		struct FDirent
		{
			uint32 Inode = 0;
			EDirentKind Kind = EDirentKind::File;
			std::string Name;
		};

		/** Walks an image's folders from its root, listing the files under "uroot", where the game's files are. */
		class FTreeReader
		{
		public:
			FTreeReader(const IByteSource& InImage, const FPfsHeader& InHeader, const FPfsInodes& InInodes)
				: Image(InImage), Header(InHeader), Inodes(InInodes), Visited(InInodes.Count(), false)
			{
			}

			std::optional<FError> ReadFiles(std::vector<FPfsFile>& Files)
			{
				Visited[RootInode] = true;
				TResult<std::vector<FDirent>> Root = ReadDirectory(RootInode);
				if (!Root)
				{
					return Root.Error();
				}
				const auto User = std::find_if(Root->begin(), Root->end(), [](const FDirent& Entry) { return Entry.Kind == EDirentKind::Directory && Entry.Name == UserRoot; });
				if (User == Root->end())
				{
					return MakeError("a file system without its root folder");
				}
				return ReadTree(User->Inode, "", Files);
			}

		private:
			/** Depth first, each folder's entries in their order. */
			std::optional<FError> ReadTree(uint32 Inode, const std::string& Prefix, std::vector<FPfsFile>& Files)
			{
				if (Visited[Inode])
				{
					return MakeError("a file system whose folders loop");
				}
				Visited[Inode] = true;
				TResult<std::vector<FDirent>> Entries = ReadDirectory(Inode);
				if (!Entries)
				{
					return Entries.Error();
				}
				for (const FDirent& Entry : *Entries)
				{
					if (Entry.Kind == EDirentKind::Directory)
					{
						if (std::optional<FError> Error = ReadTree(Entry.Inode, Prefix + Entry.Name + "/", Files))
						{
							return Error;
						}
						continue;
					}
					TResult<uint64> First = Inodes.FirstBlock(Entry.Inode);
					if (!First)
					{
						return First.Error();
					}
					Files.push_back(FPfsFile{Prefix + Entry.Name, Inodes.Size(Entry.Inode), *First});
				}
				return std::nullopt;
			}

			TResult<std::vector<FDirent>> ReadDirectory(uint32 Inode)
			{
				TResult<uint64> First = Inodes.FirstBlock(Inode);
				if (!First)
				{
					return First.Error();
				}
				std::vector<FDirent> Entries;
				for (uint64 Block = *First; Block < *First + Inodes.Blocks(Inode); ++Block)
				{
					TResult<std::vector<uint8>> Bytes = ReadBytes(Image, Block * Header.BlockSize, Header.BlockSize);
					if (!Bytes)
					{
						return Bytes.Error();
					}
					if (std::optional<FError> Error = ReadDirents(*Bytes, Entries))
					{
						return *Error;
					}
				}
				return Entries;
			}

			/** A folder block's entries, the links to itself and its parent left out: each its inode, kind, name's length and own length, then the name. */
			std::optional<FError> ReadDirents(std::span<const uint8> Block, std::vector<FDirent>& Entries) const
			{
				constexpr std::size_t DirentHeader = 16;
				std::size_t At = 0;
				while (At + DirentHeader <= Block.size())
				{
					const uint32 Inode = LittleEndian::ReadU32(Block, At);
					const uint32 Kind = LittleEndian::ReadU32(Block, At + 4);
					const uint32 NameLength = LittleEndian::ReadU32(Block, At + 8);
					const uint32 Length = LittleEndian::ReadU32(Block, At + 12);
					if (Length == 0)
					{
						break;
					}
					if (Length < DirentHeader + NameLength || Length > Block.size() - At || Inode >= Inodes.Count()
						|| Kind < static_cast<uint32>(EDirentKind::File) || Kind > static_cast<uint32>(EDirentKind::Parent))
					{
						return MakeError("a damaged folder in a file system");
					}
					const EDirentKind DirentKind = static_cast<EDirentKind>(Kind);
					if (DirentKind == EDirentKind::File || DirentKind == EDirentKind::Directory)
					{
						std::string Name(reinterpret_cast<const char*>(Block.data() + At + DirentHeader), NameLength);
						if (Name.empty() || Name.find_first_of(std::string_view("/\0", 2)) != std::string::npos)
						{
							return MakeError("a file system with a misnamed file");
						}
						Entries.push_back(FDirent{Inode, DirentKind, std::move(Name)});
					}
					At += Length;
				}
				return std::nullopt;
			}

			const IByteSource& Image;
			const FPfsHeader& Header;
			const FPfsInodes& Inodes;
			std::vector<bool> Visited;
		};
	}

	TResult<FPfsHeader> ReadPfsHeader(const IByteSource& Image)
	{
		TResult<std::vector<uint8>> Bytes = ReadBytes(Image, 0, HeaderSize);
		if (!Bytes || LittleEndian::ReadU64(*Bytes, 0) != Version || LittleEndian::ReadU64(*Bytes, 8) != Magic)
		{
			return MakeError("not a PS4 file system image");
		}
		FPfsHeader Header;
		Header.Mode = LittleEndian::ReadU16(*Bytes, 0x1C);
		Header.BlockSize = LittleEndian::ReadU32(*Bytes, 0x20);
		Header.InodeCount = LittleEndian::ReadU64(*Bytes, 0x30);
		Header.InodeBlockCount = LittleEndian::ReadU64(*Bytes, 0x40);
		std::copy_n(Bytes->begin() + SeedOffset, Header.Seed.size(), Header.Seed.begin());
		const bool bBlockSize = Header.BlockSize >= 0x1000 && Header.BlockSize <= 0x100000 && (Header.BlockSize & (Header.BlockSize - 1)) == 0;
		bool bMovedInodes = false;
		for (std::size_t Pointer = 0; Pointer < HeaderIndirectCount; ++Pointer)
		{
			bMovedInodes = bMovedInodes || LittleEndian::ReadU64(*Bytes, HeaderIndirectPointers + Pointer * HeaderPointerSize) != 0;
		}
		if (!bBlockSize || (Header.Mode & WideInodes) != 0 || bMovedInodes || Header.InodeCount == 0)
		{
			return MakeError("a PS4 file system image of a kind not supported");
		}
		return Header;
	}

	TResult<FPfsImage> FPfsImage::Open(FByteSourcePtr Image)
	{
		TResult<FPfsHeader> Header = ReadPfsHeader(*Image);
		if (!Header)
		{
			return Header.Error();
		}
		TResult<FPfsInodes> Inodes = FPfsInodes::Read(*Image, *Header);
		if (!Inodes)
		{
			return Inodes.Error();
		}
		FPfsImage Result;
		if (std::optional<FError> Error = FTreeReader(*Image, *Header, *Inodes).ReadFiles(Result.AllFiles))
		{
			return *Error;
		}
		Result.Bytes = std::move(Image);
		Result.BlockSize = Header->BlockSize;
		return Result;
	}

	const FPfsFile* FPfsImage::Find(std::string_view Path) const
	{
		const auto Found = std::find_if(AllFiles.begin(), AllFiles.end(), [Path](const FPfsFile& File) { return File.Path == Path; });
		return Found == AllFiles.end() ? nullptr : &*Found;
	}

	FByteSourcePtr FPfsImage::OpenFile(const FPfsFile& File) const
	{
		return MakeRangeSource(Bytes, File.FirstBlock * BlockSize, File.Size);
	}
}
