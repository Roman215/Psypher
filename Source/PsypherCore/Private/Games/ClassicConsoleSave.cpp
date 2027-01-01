#include "Games/ClassicConsoleSave.h"

#include <algorithm>
#include <numeric>
#include <string>

namespace Psypher
{
	using namespace Simulation;

	namespace
	{
		/** A game: the sum of its bytes, five characters, the flags, and what the list of the saves shows of it. */
		constexpr std::size_t Characters = 4, EachCharacter = 0xC64, Words = 0x3EFC, WordCount = 0x200, Bits = 0x4700, BitCount = 0x1000,
			Time = 0x4904, Year = 0x4908, Month = 0x490A, Day = 0x490B, BooksTold = 0x490C, Kept = 0x4910;
		/** A character: how she was at each of the times she is kept, then the time she has been played. */
		constexpr std::size_t EachTime = 0x420, HerTime = 0xC60;
		/** At one of them: her numbers, her bags, her purse, and where she was. */
		constexpr std::size_t Life = 0, MostLife = 4, Stock = 8, LifeExperience = 0xC, Experience = 0x14, Fed = 0x1C, Ailments = 0x28,
			AilmentsLeft = 0x2C, LifeLevel = 0x44, StrengthLevel = 0x45, Over = 0x4C, Bags = 0x50, EachBag = 0x84, Purse = 0x368,
			Zone = 0x3EC, ZoneLength = 0x20, Across = 0x40C, Down = 0x410, Stage = 0x414, Chapter = 0x416, Act = 0x417, Won = 0x418, Been = 0x41C;
		/** A bag: how many places it has, its looks, then its places. */
		constexpr std::size_t FirstPlace = 4, EachPlace = 0x10;
		/** What lies in one: the item, how it stands, what is left of it, its number in its kind, how many of it there are. */
		constexpr std::size_t Stands = 2, Left = 3, Number = 8, Count = 0xC;
		constexpr uint8 StandsWorn = 2;

		/** The word that tells which of her bags is open. */
		constexpr int32 OpenBag = 0x1F0;

		std::optional<FClassicCarried> ThingIn(const FConsoleFields& Place)
		{
			const uint16 Item = Place.U16(0);
			std::optional<FClassicCarried> Thing = FClassicCarried::Of(Item);
			if (Thing)
			{
				Thing->Number = static_cast<uint8>(Place.U32(Number));
				Thing->Grade = Place.U8(Left);
				Thing->bWorn = Place.U8(Stands) == StandsWorn && Thing->How() == EClassicUse::Worn;
			}
			return Thing;
		}

		std::size_t PlacesOf(const FConsoleFields& Bag) { return std::min<std::size_t>(Bag.U8(0), FClassicBag::Most); }

		FClassicBags BagsIn(const FConsoleFields& In, int32 Open)
		{
			FClassicBags Hers;
			for (std::size_t Which = 0; Which < FClassicBags::Most; ++Which)
			{
				const FConsoleFields From = In.At(Which * EachBag);
				const std::size_t Places = PlacesOf(From), To = Hers.Count();
				if (Places == 0 || !Hers.Add(Places, std::min(From.U8(1), FClassicBags::LargestLooks))) { continue; }
				for (std::size_t Place = 0; Place < Places; ++Place)
				{
					if (const auto Thing = ThingIn(From.At(FirstPlace + Place * EachPlace))) { (void)Hers.Bag(To).PutBack(*Thing, Place, true); }
				}
			}
			if (0 < Hers.Count()) { Hers.TurnTo(Open); }
			return Hers;
		}

		FClassicPurse PurseIn(const FConsoleFields& In)
		{
			FClassicPurse Hers;
			for (std::size_t Place = 0; Place < FClassicPurse::Kinds; ++Place)
			{
				const FConsoleFields From = In.At(FirstPlace + Place * EachPlace);
				const auto Kind = static_cast<std::size_t>(From.U16(0) - ClassicItem::FirstCoin);
				if (FClassicPurse::Kinds <= Kind) { continue; }
				// A coin she had once stays in its place though none of it is left.
				(void)Hers.Places().PutBack(*FClassicCarried::Of(From.U16(0)), Place, true);
				Hers.Set(Kind, From.S32(Count));
			}
			return Hers;
		}

		FClassicKept KeptIn(const FConsoleFields& In, int32 Open)
		{
			FClassicKept Was;
			if (0 < In.S32(MostLife))
			{
				FClassicPlayerKept& Her = Was.Her.emplace();
				Her.Life = In.S32(Life);
				Her.LifeLevel = In.U8(LifeLevel);
				Her.StrengthLevel = In.U8(StrengthLevel);
				Her.Experience = In.S32(Experience);
				Her.LifeExperience = In.S32(LifeExperience);
				Her.Stock = In.S16(Stock);
				Her.Fed = In.S32(Fed);
				for (std::size_t Which = 0; Which < Her.Ailments.size(); ++Which)
				{
					constexpr float Whole = 65535.0f;
					const auto Degree = static_cast<uint8>(In.U32(Ailments) >> 2 * Which & 3);
					if (Degree != 0) { Her.Ailments[Which] = {Degree, static_cast<float>(In.U16(AilmentsLeft + 2 * Which)) / Whole}; }
				}
				Her.Bags = BagsIn(In.At(Bags), Open);
				Her.Purse = PurseIn(In.At(Purse));
			}
			Was.Over = In.S32(Over);
			const std::span<const uint8> Name = In.Raw(Zone, ZoneLength);
			Was.At.File.assign(Name.begin(), std::ranges::find(Name, uint8{0}));
			if (!Was.At.File.empty())
			{
				Was.At.Place = {In.F32(Across), In.F32(Down)};
				Was.At.Stage = In.U8(Stage);
				Was.At.Won = In.U32(Won);
				Was.At.Been = In.U32(Been);
				Was.Chapter = In.U8(Chapter);
				Was.Act = In.U8(Act);
			}
			return Was;
		}
	}

	std::unique_ptr<FClassicSave> ClassicConsoleSave::Read(const FConsoleFields& In)
	{
		const std::span<const uint8> Summed = In.Raw(Characters, Each - Characters);
		if ((In.U32(Kept) & 1) == 0 || In.U32(0) != std::accumulate(Summed.begin(), Summed.end(), 0u)) { return nullptr; }
		auto Game = std::make_unique<FClassicSave>();
		for (std::size_t Word = 0; Word < WordCount; ++Word) { Game->Flags.SetWord(static_cast<int32>(Word), In.S32(Words + 4 * Word)); }
		for (std::size_t Bit = 0; Bit < BitCount; ++Bit)
		{
			if (In.Bit(Bits, Bit)) { Game->Flags.SetBit(static_cast<int32>(Bit), true); }
		}
		Game->KeptFlags = Game->Flags;
		Game->BooksTold = std::min<int32>(In.U8(BooksTold), FClassicSave::Books);
		Game->Steps = In.U32(Time);
		Game->Saved = {.Year = In.U16(Year), .Month = In.U8(Month), .Day = In.U8(Day)};
		const int32 Open = Game->Flags.Word(OpenBag);
		for (std::size_t Who = 0; Who < Game->Kept.size(); ++Who)
		{
			const FConsoleFields Hers = In.At(Characters + Who * EachCharacter);
			Game->StepsOf[Who] = Hers.U32(HerTime);
			for (std::size_t When = 0; When < FClassicSave::Whens; ++When) { Game->Kept[Who][When] = KeptIn(Hers.At(When * EachTime), Open); }
		}
		// Only what the port would read of a game of its own is one.
		auto Checked = FClassicSave::Read(Game->Write());
		return Checked ? std::move(*Checked) : nullptr;
	}
}
