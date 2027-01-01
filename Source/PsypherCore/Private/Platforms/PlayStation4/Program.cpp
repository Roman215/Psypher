#include "Platforms/PlayStation4/Program.h"

#include "Foundation/LittleEndian.h"

#include <algorithm>
#include <array>
#include <optional>

namespace Psypher::PlayStation4
{
	namespace
	{
		using namespace LittleEndian;
		using FBytes = std::span<const uint8>;

		constexpr std::array<uint8, 4> WrapperMark{0x4F, 0x15, 0x3D, 0x1D}, ProgramMark{0x7F, 'E', 'L', 'F'};
		constexpr std::size_t WrapperHeader = 0x20, WrapperEntry = 0x20, ProgramHeader = 0x40, HeaderSize = 56, RelocationSize = 24, TagSize = 16;
		constexpr uint64 Encrypted = 1 << 1, Compressed = 1 << 3, IsData = 1 << 11, HeaderShift = 20;

		/** The kinds of a program's parts: two that are loaded, the table of what linking needs, and that itself. */
		constexpr uint32 Loaded = 1, Dynamic = 2, Protected = 0x61000010, Linking = 0x61000000;
		constexpr uint64 Relocations = 0x6100002F, RelocationsLong = 0x61000031;
		/** A pointer into the program itself, counted from where it is loaded. */
		constexpr uint32 Relative = 8;

		FError Damaged() { return MakeError("a damaged program"); }

		bool Holds(FBytes Bytes, uint64 Offset, uint64 Size) { return Offset <= Bytes.size() && Size <= Bytes.size() - Offset; }
		bool StartsWith(FBytes Bytes, FBytes Mark) { return Mark.size() <= Bytes.size() && std::equal(Mark.begin(), Mark.end(), Bytes.begin()); }

		struct FHeader
		{
			uint32 Kind = 0;
			uint64 Offset = 0, Address = 0, Stored = 0;
		};

		/** The headers of a program's parts, which lie together near its start. */
		std::optional<std::vector<FHeader>> ReadHeaders(FBytes Program)
		{
			if (!Holds(Program, 0, ProgramHeader)) { return std::nullopt; }
			const uint64 First = ReadU64(Program, 0x20);
			const std::size_t Count = ReadU16(Program, 0x38);
			if (ReadU16(Program, 0x36) != HeaderSize || !Holds(Program, First, Count * HeaderSize)) { return std::nullopt; }
			std::vector<FHeader> Headers;
			for (std::size_t Index = 0; Index < Count; ++Index)
			{
				const FBytes Each = Program.subspan(static_cast<std::size_t>(First) + Index * HeaderSize, HeaderSize);
				Headers.push_back({ReadU32(Each, 0), ReadU64(Each, 8), ReadU64(Each, 16), ReadU64(Each, 32)});
			}
			return Headers;
		}

		/** Where each part of a program lies in the file: at its own offset, or where the wrapper's entry for it says. */
		TResult<std::vector<FBytes>> FindParts(FBytes File, std::vector<FHeader>& Headers)
		{
			std::vector<FBytes> Parts;
			if (StartsWith(File, ProgramMark))
			{
				auto Read = ReadHeaders(File);
				if (!Read) { return Damaged(); }
				Headers = std::move(*Read);
				for (const FHeader& Header : Headers)
				{
					if (!Holds(File, Header.Offset, Header.Stored)) { return Damaged(); }
					Parts.push_back(File.subspan(static_cast<std::size_t>(Header.Offset), static_cast<std::size_t>(Header.Stored)));
				}
				return Parts;
			}
			if (!StartsWith(File, WrapperMark) || !Holds(File, 0, WrapperHeader)) { return MakeError("not a PS4 program"); }
			const std::size_t Entries = ReadU16(File, 0x18), Start = WrapperHeader + Entries * WrapperEntry;
			auto Read = Holds(File, Start, ProgramHeader) ? ReadHeaders(File.subspan(Start)) : std::nullopt;
			if (!Read) { return Damaged(); }
			Headers = std::move(*Read);
			Parts.resize(Headers.size());
			for (std::size_t Index = 0; Index < Entries; ++Index)
			{
				const FBytes Entry = File.subspan(WrapperHeader + Index * WrapperEntry, WrapperEntry);
				const uint64 Is = ReadU64(Entry, 0), Offset = ReadU64(Entry, 8), Stored = ReadU64(Entry, 16);
				if ((Is & IsData) == 0) { continue; }
				if ((Is & (Encrypted | Compressed)) != 0) { return MakeError("a program that is still encrypted"); }
				if (Headers.size() <= Is >> HeaderShift || !Holds(File, Offset, Stored)) { return Damaged(); }
				Parts[static_cast<std::size_t>(Is >> HeaderShift)] = File.subspan(static_cast<std::size_t>(Offset), static_cast<std::size_t>(Stored));
			}
			// The table of what linking needs lies within that, and has no entry.
			for (std::size_t Index = 0; Index < Headers.size(); ++Index)
			{
				const FHeader& Own = Headers[Index];
				for (std::size_t About = 0; Parts[Index].empty() && About < Headers.size(); ++About)
				{
					const uint64 In = Own.Offset - Headers[About].Offset;
					if (Headers[About].Offset <= Own.Offset && Holds(Parts[About], In, Own.Stored))
					{
						Parts[Index] = Parts[About].subspan(static_cast<std::size_t>(In), static_cast<std::size_t>(Own.Stored));
					}
				}
			}
			return Parts;
		}
	}

	TResult<FProgram> FProgram::Read(std::span<const uint8> File)
	{
		std::vector<FHeader> Headers;
		const auto Parts = FindParts(File, Headers);
		if (!Parts) { return Parts.Error(); }
		FProgram Program;
		FBytes Links, Tags;
		for (std::size_t Index = 0; Index < Headers.size(); ++Index)
		{
			const FBytes Part = (*Parts)[Index];
			switch (Headers[Index].Kind)
			{
			case Loaded:
			case Protected:
				Program.Parts.push_back({Headers[Index].Address, {Part.begin(), Part.end()}});
				break;
			case Dynamic: Tags = Part; break;
			case Linking: Links = Part; break;
			default: break;
			}
		}
		uint64 First = 0, Long = 0;
		for (std::size_t At = 0; At + TagSize <= Tags.size(); At += TagSize)
		{
			const uint64 Tag = ReadU64(Tags, At), Value = ReadU64(Tags, At + 8);
			if (Tag == Relocations) { First = Value; }
			else if (Tag == RelocationsLong) { Long = Value; }
		}
		if (Program.Parts.empty() || !Holds(Links, First, Long)) { return Damaged(); }
		for (uint64 At = First; At + RelocationSize <= First + Long; At += RelocationSize)
		{
			const FBytes Each = Links.subspan(static_cast<std::size_t>(At), RelocationSize);
			if (ReadU32(Each, 8) != Relative) { continue; }
			const uint64 Address = ReadU64(Each, 0);
			for (FSegment& Segment : Program.Parts)
			{
				if (Segment.Address <= Address && Holds(Segment.Bytes, Address - Segment.Address, sizeof(uint64)))
				{
					const std::size_t In = static_cast<std::size_t>(Address - Segment.Address);
					std::copy_n(Each.begin() + 16, sizeof(uint64), Segment.Bytes.begin() + static_cast<std::ptrdiff_t>(In));
					break;
				}
			}
		}
		return Program;
	}

	std::span<const uint8> FProgram::At(uint64 Address, std::size_t Size) const
	{
		for (const FSegment& Segment : Parts)
		{
			if (Segment.Address <= Address && Holds(Segment.Bytes, Address - Segment.Address, Size))
			{
				return std::span(Segment.Bytes).subspan(static_cast<std::size_t>(Address - Segment.Address), Size);
			}
		}
		return {};
	}
}
