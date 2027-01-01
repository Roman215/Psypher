#include "Platforms/PlayStation4/Package.h"

#include "Foundation/Aes.h"
#include "Foundation/BigEndian.h"
#include "Foundation/PathText.h"
#include "Foundation/Sha256.h"
#include "Platforms/PlayStation4/PfsViews.h"

#include <algorithm>
#include <array>
#include <optional>

namespace Psypher::PlayStation4
{
	namespace
	{
		constexpr std::array<uint8, 4> Magic{0x7F, 'C', 'N', 'T'};
		constexpr std::size_t HeaderSize = 0x1000;
		constexpr std::size_t ContentIdSize = 36;
		constexpr std::size_t EntrySize = 32;
		constexpr uint32 MostEntries = 0x10000;
		constexpr uint32 KeysEntry = 0x10, TrophyEntry = 0x1400;
		constexpr uint32 EncryptedEntry = 0x80000000u;
		/** The keys entry: a digest of the content id, then one digest per key the passcode gives. */
		constexpr std::size_t KeyDigests = 32;
		constexpr std::size_t KeyCount = 7;
		/** The key that opens the file system image is the passcode's key 1. */
		constexpr uint32 ImageKeyIndex = 1;
		/** Images whose keys are derived the newer way, which no dump tool's package is known to use. */
		constexpr uint64 NewerKeys = 0x2000000000000000ull;
		/** Every dump tool makes its packages with this passcode. */
		constexpr std::string_view DumpPasscode = "00000000000000000000000000000000";
		constexpr std::string_view ImageFile = "pfs_image.dat";

		using FKey = FSha256::FDigest;

		std::span<const uint8> AsBytes(std::string_view Text)
		{
			return {reinterpret_cast<const uint8*>(Text.data()), Text.size()};
		}

		/** A key the passcode gives: the hashes of its index and of the content id, and the passcode, hashed together. */
		FKey PasscodeKey(std::string_view ContentId, uint32 Index)
		{
			std::array<uint8, 4> IndexBytes{};
			BigEndian::WriteU32(IndexBytes, 0, Index);
			std::array<uint8, 48> PaddedId{};
			std::copy(ContentId.begin(), ContentId.end(), PaddedId.begin());
			FSha256 Hash;
			Hash.Update(FSha256::Hash(IndexBytes));
			Hash.Update(FSha256::Hash(PaddedId));
			Hash.Update(AsBytes(DumpPasscode));
			return Hash.Finish();
		}

		/** What the package keeps to check a key without holding it: its hash crossed with the key itself. */
		FKey KeyCheck(const FKey& Key)
		{
			FKey Check = FSha256::Hash(Key);
			for (std::size_t Index = 0; Index < Check.size(); ++Index)
			{
				Check[Index] ^= Key[Index];
			}
			return Check;
		}

		/** The image's data and tweak keys, from the package's key and the image's seed. */
		FAesXts128 ImageCipher(const FKey& PackageKey, const std::array<uint8, 16>& Seed)
		{
			std::array<uint8, 4 + 16> Message{1, 0, 0, 0};
			std::copy(Seed.begin(), Seed.end(), Message.begin() + 4);
			const FKey Keys = FSha256::Hmac(PackageKey, Message);
			return FAesXts128(std::span<const uint8, 16>(Keys.data() + 16, 16), std::span<const uint8, 16>(Keys.data(), 16));
		}

		/** One of the entries a package keeps beside its image, as its table tells of it. */
		struct FEntry
		{
			bool bEncrypted = false;
			uint32 Offset = 0, Size = 0;
		};

		std::optional<FEntry> FindEntry(std::span<const uint8> Table, uint32 Id)
		{
			for (std::size_t At = 0; At + EntrySize <= Table.size(); At += EntrySize)
			{
				if (BigEndian::ReadU32(Table, At) == Id)
				{
					return FEntry{(BigEndian::ReadU32(Table, At + 8) & EncryptedEntry) != 0, BigEndian::ReadU32(Table, At + 16),
						BigEndian::ReadU32(Table, At + 20)};
				}
			}
			return std::nullopt;
		}

		TResult<std::vector<uint8>> ReadEntries(const IByteSource& File, std::span<const uint8> Header)
		{
			const uint32 Count = BigEndian::ReadU32(Header, 0x10);
			if (Count > MostEntries)
			{
				return MakeError("a damaged package");
			}
			return ReadBytes(File, BigEndian::ReadU32(Header, 0x18), uint64{Count} * EntrySize);
		}

		TResult<FKey> PackageKey(const IByteSource& File, std::span<const uint8> Table, const std::string& ContentId)
		{
			const std::optional<FEntry> Entry = FindEntry(Table, KeysEntry);
			if (!Entry)
			{
				return MakeError("a package without its keys");
			}
			if (Entry->bEncrypted || Entry->Size < KeyDigests * (KeyCount + 1))
			{
				return MakeError("a package whose keys are not a dump tool's");
			}
			TResult<std::vector<uint8>> Digests = ReadBytes(File, Entry->Offset, KeyDigests * (KeyCount + 1));
			if (!Digests)
			{
				return Digests.Error();
			}
			const FKey Key = PasscodeKey(ContentId, ImageKeyIndex);
			const FKey Check = KeyCheck(Key);
			if (!std::equal(Check.begin(), Check.end(), Digests->begin() + KeyDigests * (1 + ImageKeyIndex)))
			{
				return MakeError("a package that does not open with the passcode dump tools use");
			}
			return Key;
		}
	}

	TResult<FPackage> FPackage::Open(const std::filesystem::path& Path)
	{
		TResult<FByteSourcePtr> File = OpenFileSource(Path);
		return File ? Open(std::move(*File), NameText(Path)) : TResult<FPackage>(File.Error());
	}

	TResult<FPackage> FPackage::Open(FByteSourcePtr File, const std::string& Name)
	{
		TResult<std::vector<uint8>> Header = ReadBytes(*File, 0, HeaderSize);
		if (!Header || !std::equal(Magic.begin(), Magic.end(), Header->begin()))
		{
			return MakeError(Name + " is not a PS4 package");
		}
		const auto IdStart = Header->begin() + 0x40;
		std::string ContentId(IdStart, std::find(IdStart, IdStart + ContentIdSize, uint8{0}));
		const uint64 Flags = BigEndian::ReadU64(*Header, 0x408);
		const uint64 ImageOffset = BigEndian::ReadU64(*Header, 0x410);
		const uint64 ImageSize = BigEndian::ReadU64(*Header, 0x418);
		if (ContentId.size() != ContentIdSize || ImageOffset > File->Size() || ImageSize > File->Size() - ImageOffset)
		{
			return MakeError(Name + " is a damaged PS4 package");
		}
		if ((Flags & NewerKeys) != 0)
		{
			return MakeError(Name + " is a PS4 package of a kind not supported");
		}
		const TResult<std::vector<uint8>> Entries = ReadEntries(*File, *Header);
		if (!Entries)
		{
			return MakeError(Name + ": " + Entries.Error().Message);
		}
		TResult<FKey> Key = PackageKey(*File, *Entries, ContentId);
		if (!Key)
		{
			return MakeError(Name + ": " + Key.Error().Message);
		}

		FByteSourcePtr Outer = MakeRangeSource(File, ImageOffset, ImageSize);
		TResult<FPfsHeader> OuterHeader = ReadPfsHeader(*Outer);
		if (!OuterHeader)
		{
			return MakeError(Name + ": " + OuterHeader.Error().Message);
		}
		if (OuterHeader->IsEncrypted())
		{
			Outer = MakeDecryptedImage(std::move(Outer), ImageCipher(*Key, OuterHeader->Seed), OuterHeader->BlockSize);
		}
		TResult<FPfsImage> OuterImage = FPfsImage::Open(std::move(Outer));
		if (!OuterImage)
		{
			return MakeError(Name + ": " + OuterImage.Error().Message);
		}
		const FPfsFile* Inner = OuterImage->Find(ImageFile);
		if (Inner == nullptr)
		{
			return MakeError(Name + " is a PS4 package without its game's files");
		}
		TResult<FByteSourcePtr> Unpacked = OpenCompressedImage(OuterImage->OpenFile(*Inner));
		if (!Unpacked)
		{
			return MakeError(Name + ": " + Unpacked.Error().Message);
		}
		TResult<FPfsImage> InnerImage = FPfsImage::Open(std::move(*Unpacked));
		if (!InnerImage)
		{
			return MakeError(Name + ": " + InnerImage.Error().Message);
		}
		FByteSourcePtr Trophies;
		if (const std::optional<FEntry> Entry = FindEntry(*Entries, TrophyEntry);
			Entry && !Entry->bEncrypted && Entry->Offset <= File->Size() && Entry->Size <= File->Size() - Entry->Offset)
		{
			Trophies = MakeRangeSource(File, Entry->Offset, Entry->Size);
		}
		return FPackage(std::move(ContentId), std::move(*InnerImage), std::move(Trophies));
	}
}
