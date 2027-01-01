#include "Formats/DiscImage.h"

#include "Foundation/LittleEndian.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		constexpr uint64 SectorSize = 0x800;
		constexpr uint64 DescriptorSector = 16;
		constexpr std::string_view DescriptorMark("\1CD001", 6);
		constexpr std::size_t RootRecord = 156, LeastRecord = 34, NameAt = 33;
		constexpr uint8 FolderFlag = 0x02, GoesOnFlag = 0x80;
		/** Bounds no disc comes near; they keep a damaged image from going round in circles. */
		constexpr std::size_t MostFolders = 0x1000;
		constexpr uint64 LargestFolder = 0x1000000;

		struct FRecord
		{
			FDiscFile::FPiece Lies;
			uint8 Flags = 0;
			std::string Name;
		};

		/** An entry of a folder: its name without the version at its end (";1"). */
		FRecord ReadRecord(std::span<const uint8> Bytes)
		{
			FRecord Record;
			// An extended attribute record, where there is one, lies before the file.
			Record.Lies = {(static_cast<uint64>(LittleEndian::ReadU32(Bytes, 2)) + Bytes[1]) * SectorSize, LittleEndian::ReadU32(Bytes, 10)};
			Record.Flags = Bytes[25];
			const std::size_t Length = std::min<std::size_t>(Bytes[32], Bytes.size() - NameAt);
			Record.Name.assign(reinterpret_cast<const char*>(Bytes.data() + NameAt), Length);
			Record.Name.resize(std::min(Record.Name.find(';'), Record.Name.size()));
			if (Record.Name.ends_with('.'))
			{
				Record.Name.pop_back();
			}
			return Record;
		}

		void AddPiece(FDiscFile& File, const FDiscFile::FPiece& Piece)
		{
			if (!File.Pieces.empty() && File.Pieces.back().Offset + File.Pieces.back().Size == Piece.Offset)
			{
				File.Pieces.back().Size += Piece.Size;
				return;
			}
			File.Pieces.push_back(Piece);
		}
	}

	TResult<FDiscImage> FDiscImage::Open(FByteSourcePtr Image, const std::string& Name)
	{
		const auto Descriptor = ReadBytes(*Image, DescriptorSector * SectorSize, SectorSize);
		if (!Descriptor || !std::equal(DescriptorMark.begin(), DescriptorMark.end(), Descriptor->begin()))
		{
			return MakeError(Name + " is not a disc image");
		}

		struct FFolder
		{
			FDiscFile::FPiece Lies;
			std::string Path;
		};
		const std::span<const uint8> Root = std::span(*Descriptor).subspan(RootRecord, LeastRecord);
		std::vector<FFolder> Folders{{ReadRecord(Root).Lies, ""}};
		std::vector<FDiscFile> Files;
		for (std::size_t Index = 0; Index < Folders.size(); ++Index)
		{
			const FFolder Folder = Folders[Index];
			const auto Records = ReadBytes(*Image, Folder.Lies.Offset, std::min(Folder.Lies.Size, LargestFolder));
			if (!Records)
			{
				return MakeError(Name + " is cut short");
			}
			if (MostFolders < Folders.size())
			{
				return MakeError(Name + " is damaged");
			}
			bool bGoesOn = false;
			for (std::size_t At = 0; At < Records->size();)
			{
				const std::size_t Length = (*Records)[At];
				if (Length == 0)
				{
					// No entry lies across two sectors: the rest of this one is empty.
					At = (At / SectorSize + 1) * SectorSize;
					continue;
				}
				if (Length < LeastRecord || Records->size() - At < Length)
				{
					return MakeError(Name + " is damaged");
				}
				FRecord Record = ReadRecord(std::span(*Records).subspan(At, Length));
				At += Length;
				// The folder itself and the one above it, named by a single byte.
				if (Record.Name.size() == 1 && static_cast<uint8>(Record.Name[0]) <= 1)
				{
					continue;
				}
				const std::string Path = Folder.Path + Record.Name;
				if ((Record.Flags & FolderFlag) != 0)
				{
					Folders.push_back({Record.Lies, Path + "/"});
					continue;
				}
				if (Image->Size() < Record.Lies.Offset || Image->Size() - Record.Lies.Offset < Record.Lies.Size)
				{
					return MakeError(Name + " is cut short");
				}
				if (!bGoesOn || Files.back().Path != Path)
				{
					Files.push_back({Path, {}});
				}
				AddPiece(Files.back(), Record.Lies);
				bGoesOn = (Record.Flags & GoesOnFlag) != 0;
			}
		}
		std::ranges::sort(Files, {}, &FDiscFile::Path);
		return FDiscImage(std::move(Image), std::move(Files));
	}

	FByteSourcePtr FDiscImage::OpenFile(const FDiscFile& File) const
	{
		std::vector<FByteSourcePtr> Pieces;
		for (const FDiscFile::FPiece& Piece : File.Pieces)
		{
			Pieces.push_back(MakeRangeSource(Bytes, Piece.Offset, Piece.Size));
		}
		return Pieces.size() == 1 ? Pieces.front() : MakeJoinedSource(std::move(Pieces));
	}
}
