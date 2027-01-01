#include "Games/TrophyRecord.h"

#include "Foundation/SaveArchive.h"
#include "Simulation/Classic/ClassicTrophies.h"
#include "Text/PortLines.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** What the file begins with, and the version of what follows. */
		constexpr uint32 FileMark = 0x50525450, FileVersion = 1;

		void Exchange(FSaveArchive& Archive, std::array<std::optional<FSaveDate>, Trophy::Count>& Earned)
		{
			for (std::optional<FSaveDate>& When : Earned)
			{
				Archive.Maybe(When, [&Archive](FSaveDate& Date)
				{
					for (int32* Field : {&Date.Year, &Date.Month, &Date.Day, &Date.Hour, &Date.Minute, &Date.Second})
					{
						Archive.Value(*Field);
					}
				});
			}
		}
	}

	int32 FTrophyRecord::Count() const
	{
		return static_cast<int32>(std::ranges::count_if(Earned, [](const auto& When) { return When.has_value(); }));
	}

	std::vector<int32> FTrophyRecord::Earn(const FTrophySet& Asked, const FSaveDate& Now)
	{
		std::vector<int32> New;
		const auto Take = [&](std::size_t Number)
		{
			if (!Earned[Number])
			{
				Earned[Number] = Now;
				New.push_back(static_cast<int32>(Number));
			}
		};
		for (std::size_t Number = 0; Number < Asked.size(); ++Number)
		{
			if (Asked.test(Number))
			{
				Take(Number);
			}
		}
		constexpr auto All = static_cast<std::size_t>(Trophy::Every);
		if (!Earned[All] && Count() == static_cast<int32>(Trophy::Count) - 1)
		{
			Take(All);
		}
		return New;
	}

	void FTrophyRecord::Join(const FTrophyRecord& Other)
	{
		for (std::size_t Number = 0; Number < Earned.size(); ++Number)
		{
			const std::optional<FSaveDate>& There = Other.Earned[Number];
			if (There && (!Earned[Number] || *There < *Earned[Number])) { Earned[Number] = There; }
		}
	}

	std::vector<uint8> FTrophyRecord::Write() const
	{
		FSaveArchive Archive;
		uint32 Mark = FileMark, Version = FileVersion;
		Archive.Value(Mark);
		Archive.Value(Version);
		auto Kept = Earned;
		Exchange(Archive, Kept);
		return Archive.TakeWritten();
	}

	FTrophyRecord FTrophyRecord::Read(std::span<const uint8> Bytes)
	{
		FSaveArchive Archive(Bytes);
		uint32 Mark = 0, Version = 0;
		Archive.Value(Mark);
		Archive.Value(Version);
		FTrophyRecord Record;
		if (Mark != FileMark || Version != FileVersion)
		{
			return Record;
		}
		Exchange(Archive, Record.Earned);
		return Archive.IsThrough() ? Record : FTrophyRecord{};
	}

	std::vector<FTrophy> TrophiesOfClassic(std::vector<FTrophy> Trophies, ELanguage Language)
	{
		constexpr std::array<std::pair<int32, int32>, 4> ForOthers{{{Trophy::LongChain, PortLine::ClassicChain}, {Trophy::EveryDish, PortLine::ClassicDishes},
			{Simulation::ClassicTrophy::BothLevels, PortLine::ClassicLevels}, {Simulation::ClassicTrophy::LastBook, PortLine::ClassicLastBook}}};
		for (FTrophy& Each : Trophies) { Each.Name.append(" ").append(PortLineIn(Language, PortLine::OfClassic)); }
		for (const auto& [Number, Line] : ForOthers)
		{
			if (static_cast<std::size_t>(Number) < Trophies.size()) { Trophies[static_cast<std::size_t>(Number)].Detail = PortLineIn(Language, Line); }
		}
		return Trophies;
	}

	std::vector<std::string> LinesOfTrophies(std::span<const FTrophy> Trophies, const FTrophyRecord& Record, ELanguage Language)
	{
		const auto Line = [Language](int32 Number) { return std::string(PortLineIn(Language, Number)); };
		const auto Digits = [](int32 Number)
		{
			const std::string Written = std::to_string(Number);
			return std::string(2 - std::min<std::size_t>(Written.size(), 2), '0') + Written;
		};
		std::vector<std::string> Lines{Line(PortLine::Trophies) + "  " + std::to_string(Record.Count()) + "/"
			+ std::to_string(Trophies.size())};
		for (std::size_t Number = 0; Number < Trophies.size(); ++Number)
		{
			const FTrophy& Trophy = Trophies[Number];
			const std::optional<FSaveDate>& When = Record.When(static_cast<int32>(Number));
			const bool bTold = When || !Trophy.bHidden;
			Lines.push_back(bTold ? Trophy.Name : Line(PortLine::HiddenTrophy));
			Lines.push_back(Line(PortLine::PlatinumTrophy + static_cast<int32>(Trophy.Grade)) + ": "
				+ (bTold ? Trophy.Detail : Line(PortLine::HiddenTrophyHelp)));
			Lines.push_back(When ? std::to_string(When->Year) + "/" + Digits(When->Month) + "/" + Digits(When->Day)
				: Line(PortLine::NotYetEarned));
		}
		return Lines;
	}
}
