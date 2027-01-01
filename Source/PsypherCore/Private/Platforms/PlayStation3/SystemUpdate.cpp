#include "Platforms/PlayStation3/SystemUpdate.h"

#include "Formats/Inflate.h"
#include "Foundation/Aes.h"
#include "Foundation/BigEndian.h"

#include <algorithm>
#include <array>
#include <functional>
#include <optional>
#include <string>

namespace Psypher::PlayStation3
{
	namespace
	{
		using FBytes = std::span<const uint8>;
		using FBlock = std::array<uint8, FAes::BlockSize>;

		constexpr std::array<uint8, 8> UpdateMagic{'S', 'C', 'E', 'U', 'F', 0, 0, 0};
		constexpr std::array<uint8, 4> PackageMagic{'S', 'C', 'E', 0};
		/** Of the update's parts, the archive of the system's packages. */
		constexpr uint64 PackagesPart = 0x300;
		constexpr std::size_t PartsAt = 0x30, PartSize = 0x20;
		constexpr uint64 MostParts = 64;
		constexpr std::size_t MostUnpacked = 1 << 28;

		/** The key a package's own keys are kept under, and the block they are chained from. */
		constexpr std::array<uint8, 32> PackageKey{0xA9, 0x78, 0x18, 0xBD, 0x19, 0x3A, 0x67, 0xA1, 0x6F, 0xE8, 0x3A, 0x85, 0x5E, 0x1B, 0xE9,
			0xFB, 0x56, 0x40, 0x93, 0x8D, 0x4D, 0xBC, 0xB2, 0xCB, 0x52, 0xC5, 0xA2, 0xF8, 0xB0, 0x2B, 0x10, 0x31};
		constexpr FBlock PackageVector{0x4A, 0xCE, 0xF0, 0x12, 0x24, 0xFB, 0xEE, 0xDF, 0x82, 0x45, 0xF8, 0xFF, 0x10, 0x21, 0x1E, 0x6E};

		/** A file met in an archive, by its path there; whether that is enough. */
		using FMeet = std::function<bool(std::string_view Path, FBytes Bytes)>;

		/** Each file of a tar archive met, until it is enough. */
		void WalkTar(FBytes Archive, const FMeet& Meet)
		{
			constexpr std::size_t Block = 512, NameSize = 100, SizeAt = 124, SizeDigits = 11, KindAt = 156, MarkAt = 257;
			constexpr std::size_t FolderAt = 345, FolderSize = 155;
			constexpr std::string_view Mark = "ustar";
			const auto TextAt = [&Archive](std::size_t At, std::size_t Most)
			{
				const std::string_view Field(reinterpret_cast<const char*>(Archive.data() + At), Most);
				return Field.substr(0, std::min(Field.find('\0'), Most));
			};
			for (std::size_t At = 0; At + Block <= Archive.size() && Archive[At] != 0;)
			{
				uint64 Size = 0;
				for (const char Digit : TextAt(At + SizeAt, SizeDigits))
				{
					Size = '0' <= Digit && Digit <= '7' ? Size * 8 + static_cast<uint64>(Digit - '0') : Size;
				}
				if (Archive.size() - At - Block < Size)
				{
					return;
				}
				std::string Path(TextAt(At, NameSize));
				if (TextAt(At + MarkAt, Mark.size()) == Mark && Archive[At + FolderAt] != 0)
				{
					Path = std::string(TextAt(At + FolderAt, FolderSize)) + '/' + Path;
				}
				const uint8 Kind = Archive[At + KindAt];
				if ((Kind == 0 || Kind == '0') && Meet(Path, Archive.subspan(At + Block, static_cast<std::size_t>(Size))))
				{
					return;
				}
				At += Block + static_cast<std::size_t>((Size + Block - 1) / Block * Block);
			}
		}

		/** Bytes under a cipher that runs by a counter: the same there and back. */
		void Turn(const FAes& Cipher, FBlock Counter, std::span<uint8> Bytes)
		{
			FBlock Mask{};
			for (std::size_t At = 0; At < Bytes.size(); At += Mask.size())
			{
				Cipher.EncryptBlock(Counter.data(), Mask.data());
				const std::size_t Size = std::min(Mask.size(), Bytes.size() - At);
				for (std::size_t Index = 0; Index < Size; ++Index)
				{
					Bytes[At + Index] ^= Mask[Index];
				}
				for (std::size_t Digit = Counter.size(); 0 < Digit && ++Counter[Digit - 1] == 0; --Digit) {}
			}
		}

		FBlock BlockAt(FBytes Bytes, std::size_t At)
		{
			FBlock Block{};
			std::copy_n(Bytes.begin() + static_cast<std::ptrdiff_t>(At), Block.size(), Block.begin());
			return Block;
		}

		/** What a package of the system holds: the archive that is the last of its sections. */
		std::optional<std::vector<uint8>> OpenPackage(FBytes Package)
		{
			constexpr std::size_t Header = 0x20, KeysSize = 0x40, MetaHeader = 0x20, SectionSize = 0x30;
			constexpr uint32 Encrypted = 3, Compressed = 2, MostSections = 64;
			if (Package.size() < Header || !std::equal(PackageMagic.begin(), PackageMagic.end(), Package.begin()))
			{
				return std::nullopt;
			}
			const std::size_t KeysAt = Header + std::size_t{BigEndian::ReadU32(Package, 12)};
			const uint64 HeadersEnd = BigEndian::ReadU64(Package, 16);
			if (Package.size() < HeadersEnd || HeadersEnd < KeysAt + KeysSize + MetaHeader)
			{
				return std::nullopt;
			}
			std::array<uint8, KeysSize> Keys{};
			const FAes Outer(PackageKey);
			FBlock Chained = PackageVector;
			for (std::size_t At = 0; At < KeysSize; At += Chained.size())
			{
				const FBlock Closed = BlockAt(Package, KeysAt + At);
				Outer.DecryptBlock(Closed.data(), Keys.data() + At);
				for (std::size_t Index = 0; Index < Chained.size(); ++Index)
				{
					Keys[At + Index] ^= Chained[Index];
				}
				Chained = Closed;
			}
			// Nothing follows the key in its place, nor the counter in its own: the sign of a package that has opened.
			if (Keys[0x10] != 0 || Keys[0x30] != 0)
			{
				return std::nullopt;
			}
			const FBytes Closed = Package.subspan(KeysAt + KeysSize, static_cast<std::size_t>(HeadersEnd) - KeysAt - KeysSize);
			std::vector<uint8> Told(Closed.begin(), Closed.end());
			Turn(FAes(BlockAt(Keys, 0)), BlockAt(Keys, 0x20), Told);
			const std::size_t Sections = BigEndian::ReadU32(Told, 12), KeyCount = BigEndian::ReadU32(Told, 16);
			const std::size_t SectionKeys = MetaHeader + Sections * SectionSize;
			if (Sections == 0 || MostSections < Sections || Told.size() < SectionKeys + KeyCount * FAes::BlockSize)
			{
				return std::nullopt;
			}
			const FBytes Last = std::span(Told).subspan(SectionKeys - SectionSize, SectionSize);
			const uint64 At = BigEndian::ReadU64(Last, 0), Size = BigEndian::ReadU64(Last, 8);
			const std::size_t Key = BigEndian::ReadU32(Last, 0x24), Vector = BigEndian::ReadU32(Last, 0x28);
			if (Package.size() < At || Package.size() - At < Size)
			{
				return std::nullopt;
			}
			const FBytes Stored = Package.subspan(static_cast<std::size_t>(At), static_cast<std::size_t>(Size));
			std::vector<uint8> Bytes(Stored.begin(), Stored.end());
			if (BigEndian::ReadU32(Last, 0x20) == Encrypted)
			{
				if (KeyCount <= Key || KeyCount <= Vector)
				{
					return std::nullopt;
				}
				Turn(FAes(BlockAt(Told, SectionKeys + Key * FAes::BlockSize)), BlockAt(Told, SectionKeys + Vector * FAes::BlockSize), Bytes);
			}
			if (BigEndian::ReadU32(Last, 0x2C) != Compressed)
			{
				return Bytes;
			}
			auto Unpacked = InflateZlib(Bytes, MostUnpacked);
			return Unpacked ? std::optional(std::move(*Unpacked)) : std::nullopt;
		}

		/** The update's archive of packages. */
		TResult<std::vector<uint8>> ReadPackages(const IByteSource& Update)
		{
			const auto Header = ReadBytes(Update, 0, PartsAt);
			if (!Header || !std::equal(UpdateMagic.begin(), UpdateMagic.end(), Header->begin()))
			{
				return MakeError("not an update of the PS3's system");
			}
			const auto Parts = ReadBytes(Update, PartsAt, std::min(BigEndian::ReadU64(*Header, 0x18), MostParts) * PartSize);
			if (!Parts)
			{
				return Parts.Error();
			}
			for (std::size_t At = 0; At < Parts->size(); At += PartSize)
			{
				if (BigEndian::ReadU64(*Parts, At) == PackagesPart)
				{
					return ReadBytes(Update, BigEndian::ReadU64(*Parts, At + 8), BigEndian::ReadU64(*Parts, At + 16));
				}
			}
			return MakeError("an update of the PS3's system without its packages");
		}
	}

	TResult<std::vector<std::vector<uint8>>> ReadSystemUpdate(const IByteSource& Update, std::span<const std::string_view> Paths)
	{
		const auto Packages = ReadPackages(Update);
		if (!Packages)
		{
			return Packages.Error();
		}
		std::vector<std::vector<uint8>> Found(Paths.size());
		std::size_t Missing = Paths.size();
		const auto Take = [&](std::string_view Path, FBytes Bytes)
		{
			const auto Wanted = static_cast<std::size_t>(std::ranges::find(Paths, Path) - Paths.begin());
			if (Wanted < Paths.size() && Found[Wanted].empty() && !Bytes.empty())
			{
				Found[Wanted].assign(Bytes.begin(), Bytes.end());
				--Missing;
			}
			return Missing == 0;
		};
		WalkTar(*Packages, [&](std::string_view Name, FBytes Package)
		{
			if (Name.starts_with("dev_flash_"))
			{
				if (const auto Archive = OpenPackage(Package))
				{
					WalkTar(*Archive, Take);
				}
			}
			return Missing == 0;
		});
		if (Missing != 0)
		{
			return MakeError("an update of the PS3's system without the files looked for");
		}
		return Found;
	}
}
