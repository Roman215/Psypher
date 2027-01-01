#include "Formats/TrophyPack.h"

#include "Foundation/Aes.h"
#include "Foundation/BigEndian.h"

#include <algorithm>
#include <array>
#include <optional>
#include <string_view>

namespace Psypher
{
	namespace
	{
		constexpr uint32 Magic = 0xDCA24D00;
		constexpr std::size_t EntrySize = 0x40, NameSize = 32;
		constexpr uint32 MostEntries = 4096;
		constexpr std::string_view SetOfTheGame = "NPWR10696_00";
		/** The key the PS4 keeps every game's trophy texts under. */
		constexpr std::array<uint8, 16> ConsoleKey{0x21, 0xF4, 0x1A, 0x6B, 0xAD, 0x8A, 0x1D, 0x3E, 0xCA, 0x7A, 0xD5, 0x86, 0xC1, 0x01,
			0xB7, 0xA9};

		struct FEntry
		{
			std::string Name;
			std::span<const uint8> Bytes;
		};

		/** The number a language's texts are filed under. */
		std::string_view NumberOf(ELanguage Language)
		{
			switch (Language)
			{
			case ELanguage::French: return "02";
			case ELanguage::Spanish: return "03";
			case ELanguage::German: return "04";
			case ELanguage::Italian: return "05";
			case ELanguage::Japanese: return "00";
			case ELanguage::Chinese: return "10";
			default: return "01";
			}
		}

		/** The PS4's: the texts of a game's set under a key of its own, chained from the block before them. */
		std::string Decrypt(std::span<const uint8> Bytes)
		{
			constexpr std::size_t Block = FAes::BlockSize;
			std::array<uint8, Block> Key{};
			std::copy(SetOfTheGame.begin(), SetOfTheGame.end(), Key.begin());
			FAes(ConsoleKey).EncryptBlock(Key.data(), Key.data());
			const FAes Cipher(Key);
			std::string Text;
			std::array<uint8, Block> Plain{};
			for (std::size_t At = Block; At + Block <= Bytes.size(); At += Block)
			{
				Cipher.DecryptBlock(Bytes.data() + At, Plain.data());
				for (std::size_t Index = 0; Index < Block; ++Index)
				{
					Text.push_back(static_cast<char>(Plain[Index] ^ Bytes[At - Block + Index]));
				}
			}
			return Text;
		}

		/** What stands between two marks, the first from a place on. */
		std::optional<std::string_view> Between(std::string_view Text, std::string_view Opens, std::string_view Closes, std::size_t From = 0)
		{
			const std::size_t First = Text.find(Opens, From);
			if (First == std::string_view::npos)
			{
				return std::nullopt;
			}
			const std::size_t Last = Text.find(Closes, First + Opens.size());
			return Last != std::string_view::npos ? std::optional(Text.substr(First + Opens.size(), Last - First - Opens.size())) : std::nullopt;
		}

		TResult<std::vector<FTrophy>> ReadTexts(std::string_view Text)
		{
			if (Between(Text, "<npcommid>", "</npcommid>") != SetOfTheGame)
			{
				return MakeError("a trophy pack of another game, or one that does not open");
			}
			std::vector<FTrophy> Trophies;
			for (std::size_t At = Text.find("<trophy "); At != std::string_view::npos; At = Text.find("<trophy ", At + 1))
			{
				const auto One = Between(Text, "<trophy ", "</trophy>", At);
				const auto Grade = One ? Between(*One, "ttype=\"", "\"") : std::nullopt;
				const auto Name = One ? Between(*One, "<name>", "</name>") : std::nullopt;
				const auto Detail = One ? Between(*One, "<detail>", "</detail>") : std::nullopt;
				if (!Grade || Grade->size() != 1 || !Name || !Detail)
				{
					return MakeError("a damaged trophy pack");
				}
				FTrophy& Trophy = Trophies.emplace_back();
				Trophy.Grade = *Grade == "P" ? ETrophyGrade::Platinum : *Grade == "G" ? ETrophyGrade::Gold
					: *Grade == "S" ? ETrophyGrade::Silver : ETrophyGrade::Bronze;
				Trophy.bHidden = Between(*One, "hidden=\"", "\"") == "yes";
				Trophy.Name = *Name;
				Trophy.Detail = *Detail;
			}
			return Trophies;
		}
	}

	std::optional<EPlatform> TrophyPackPlatform(std::span<const uint8> Pack)
	{
		constexpr uint32 FirstOfPlayStation4 = 3;
		if (Pack.size() < 0x60 || BigEndian::ReadU32(Pack, 0) != Magic)
		{
			return std::nullopt;
		}
		return BigEndian::ReadU32(Pack, 4) < FirstOfPlayStation4 ? EPlatform::PlayStation3 : EPlatform::PlayStation4;
	}

	TResult<std::vector<FTrophy>> ReadTrophyPack(std::span<const uint8> Pack, ELanguage Language)
	{
		const std::optional<EPlatform> Platform = TrophyPackPlatform(Pack);
		if (!Platform)
		{
			return MakeError("not a trophy pack");
		}
		const std::size_t First = Platform == EPlatform::PlayStation3 ? 0x40 : 0x60;
		const uint32 Count = BigEndian::ReadU32(Pack, 0x10);
		if (BigEndian::ReadU32(Pack, 0x14) != EntrySize || MostEntries < Count || Pack.size() < First + Count * EntrySize)
		{
			return MakeError("a damaged trophy pack");
		}
		std::vector<FEntry> Entries;
		for (std::size_t At = First; At < First + Count * EntrySize; At += EntrySize)
		{
			const auto Name = Pack.subspan(At, NameSize);
			const uint64 Offset = BigEndian::ReadU64(Pack, At + NameSize), Size = BigEndian::ReadU64(Pack, At + NameSize + 8);
			if (Pack.size() < Offset || Pack.size() - Offset < Size)
			{
				return MakeError("a damaged trophy pack");
			}
			Entries.push_back({std::string(Name.begin(), std::ranges::find(Name, uint8{0})),
				Pack.subspan(static_cast<std::size_t>(Offset), static_cast<std::size_t>(Size))});
		}
		const auto Find = [&Entries](std::string_view Name) -> const FEntry*
		{
			const auto Found = std::ranges::find(Entries, Name, &FEntry::Name);
			return Found != Entries.end() ? &*Found : nullptr;
		};
		std::string Text;
		for (const std::string& Name : {"TROP_" + std::string(NumberOf(Language)), std::string("TROP")})
		{
			if (const FEntry* Plain = Find(Name + ".SFM"))
			{
				Text.assign(Plain->Bytes.begin(), Plain->Bytes.end());
				break;
			}
			if (const FEntry* Closed = Find(Name + ".ESFM"))
			{
				Text = Decrypt(Closed->Bytes);
				break;
			}
		}
		auto Trophies = ReadTexts(Text);
		if (!Trophies)
		{
			return Trophies;
		}
		for (std::size_t Number = 0; Number < Trophies->size(); ++Number)
		{
			const std::string Digits = std::to_string(Number);
			if (const FEntry* Picture = Find("TROP" + std::string(3 - std::min<std::size_t>(Digits.size(), 3), '0') + Digits + ".PNG"))
			{
				(*Trophies)[Number].Picture.assign(Picture->Bytes.begin(), Picture->Bytes.end());
			}
		}
		return Trophies;
	}
}
