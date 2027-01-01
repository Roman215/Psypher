#include "Formats/Cri/CpkArchive.h"

#include "Foundation/LittleEndian.h"
#include "Foundation/PathText.h"
#include "Formats/Cri/Layla.h"
#include "Formats/Cri/UtfTable.h"

#include <algorithm>
#include <array>

namespace Psypher::Cri
{
	namespace
	{
		constexpr std::array<uint8, 4> Signature = {'C', 'P', 'K', ' '};
		/** Each table sits behind a chunk header of its own: its name, a word, and its size. */
		constexpr std::size_t ChunkHeader = 0x10;

		TResult<FUtfTable> ReadTable(const IByteSource& Bytes, uint64 Chunk)
		{
			TResult<std::vector<uint8>> Head = ReadBytes(Bytes, Chunk, ChunkHeader);
			if (!Head)
			{
				return Head.Error();
			}
			const uint64 Size = LittleEndian::ReadU64(*Head, 8);
			TResult<std::vector<uint8>> Body = ReadBytes(Bytes, Chunk + ChunkHeader, Size);
			if (!Body)
			{
				return Body.Error();
			}
			return FUtfTable::Parse(*Body);
		}
	}

	TResult<FCpkArchive> FCpkArchive::Open(const std::filesystem::path& Path)
	{
		TResult<FByteSourcePtr> Bytes = OpenFileSource(Path);
		if (!Bytes)
		{
			return MakeError("the archive " + PathText(Path) + " cannot be opened");
		}
		return Open(std::move(*Bytes), NameText(Path));
	}

	TResult<FCpkArchive> FCpkArchive::Open(FByteSourcePtr Bytes, std::string Name)
	{
		TResult<std::vector<uint8>> Head = ReadBytes(*Bytes, 0, ChunkHeader);
		if (!Head || !std::equal(Signature.begin(), Signature.end(), Head->begin()))
		{
			return MakeError(Name + " is not a CPK archive");
		}
		TResult<FUtfTable> Header = ReadTable(*Bytes, 0);
		if (!Header)
		{
			return MakeError(Name + ": " + Header.Error().Message);
		}
		const std::optional<uint64> TocOffset = Header->Integer(0, "TocOffset");
		const std::optional<uint64> TocSize = Header->Integer(0, "TocSize");
		if (!TocOffset || !TocSize || *TocOffset == 0 || *TocSize <= ChunkHeader)
		{
			return MakeError(Name + " has no table of contents");
		}
		const uint64 ContentOffset = Header->Integer(0, "ContentOffset").value_or(*TocOffset);
		const uint64 FilesBase = std::min(*TocOffset, ContentOffset);

		FCpkArchive Archive;
		TResult<std::vector<uint8>> Stored = ReadBytes(*Bytes, *TocOffset, *TocSize);
		if (!Stored)
		{
			return MakeError(Name + ": " + Stored.Error().Message);
		}
		Archive.TableOfContents = std::move(*Stored);
		TResult<FUtfTable> Contents = FUtfTable::Parse(std::span<const uint8>(Archive.TableOfContents).subspan(ChunkHeader));
		if (!Contents)
		{
			return MakeError(Name + ": " + Contents.Error().Message);
		}
		Archive.Files.reserve(Contents->RowCount());
		for (std::size_t Row = 0; Row < Contents->RowCount(); ++Row)
		{
			const std::string_view Directory = Contents->Text(Row, "DirName").value_or("");
			const std::string_view FileName = Contents->Text(Row, "FileName").value_or("");
			const std::optional<uint64> Offset = Contents->Integer(Row, "FileOffset");
			const std::optional<uint64> Size = Contents->Integer(Row, "FileSize");
			if (!Offset || !Size)
			{
				return MakeError(Name + ": a file without its place in the table of contents");
			}
			FCpkEntry Entry;
			Entry.Path = Directory.empty() ? std::string(FileName) : std::string(Directory) + "/" + std::string(FileName);
			Entry.Offset = FilesBase + *Offset;
			Entry.StoredSize = static_cast<uint32>(*Size);
			Entry.Size = static_cast<uint32>(Contents->Integer(Row, "ExtractSize").value_or(*Size));
			Archive.Files.push_back(std::move(Entry));
		}
		Archive.Bytes = std::move(Bytes);
		Archive.ArchiveName = std::move(Name);
		return Archive;
	}

	const FCpkEntry* FCpkArchive::Find(std::string_view FilePath) const
	{
		const auto Found = std::find_if(Files.begin(), Files.end(), [FilePath](const FCpkEntry& Entry) { return Entry.Path == FilePath; });
		return Found == Files.end() ? nullptr : &*Found;
	}

	TResult<std::vector<uint8>> FCpkArchive::Read(const FCpkEntry& Entry) const
	{
		TResult<std::vector<uint8>> Stored = ReadBytes(*Bytes, Entry.Offset, Entry.StoredSize);
		if (!Stored)
		{
			return MakeError(Entry.Path + ": " + Stored.Error().Message);
		}
		if (Entry.Size != Entry.StoredSize && IsLaylaPacked(*Stored))
		{
			return UnpackLayla(*Stored);
		}
		return Stored;
	}

	TResult<FByteSourcePtr> FCpkArchive::OpenStored(const FCpkEntry& Entry) const
	{
		if (Entry.Size != Entry.StoredSize)
		{
			return MakeError(Entry.Path + ": packed, so it cannot be read in place");
		}
		if (Entry.Offset > Bytes->Size() || Entry.StoredSize > Bytes->Size() - Entry.Offset)
		{
			return MakeError(Entry.Path + ": runs past the archive's end");
		}
		return MakeRangeSource(Bytes, Entry.Offset, Entry.StoredSize);
	}
}
