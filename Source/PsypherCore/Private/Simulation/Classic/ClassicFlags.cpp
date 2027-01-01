#include "Simulation/Classic/ClassicFlags.h"

#include "Foundation/SaveArchive.h"

#include <algorithm>
#include <initializer_list>
#include <ranges>

namespace Psypher::Simulation
{
	namespace
	{
		/** The bits that are one answer, by their first and how far apart they are. */
		struct FTogether
		{
			int32 First, Last, Every;
		};
		constexpr std::array Together{FTogether{0x28B, 0x28E, 3}, FTogether{0x290, 0x293, 3}, FTogether{0x295, 0x299, 2},
			FTogether{0x29A, 0x29E, 2}, FTogether{0x2A0, 0x2A3, 3}, FTogether{0x2A5, 0x2A8, 3}, FTogether{0x2A9, 0x2AC, 1},
			FTogether{0x2AE, 0x2B1, 1}, FTogether{0x2B4, 0x2B7, 1}, FTogether{0x2B9, 0x2BC, 1}};

		/** What a new game's words are, but for those that are 0. */
		struct FGiven
		{
			int32 Word, Is;
		};
		constexpr std::array NewGame{FGiven{ClassicWord::Difficulty, 1}, FGiven{ClassicWord::Vibration, 1}, FGiven{ClassicWord::Timer, 1},
			FGiven{ClassicWord::EnglishVoices, 1}, FGiven{0x19A, 1}, FGiven{0x19B, 1}, FGiven{0x19C, 1}, FGiven{0x19F, 1}, FGiven{0x1A7, 1},
			FGiven{0x1A8, 1}, FGiven{0x1AB, 1}, FGiven{0x1AE, 1}, FGiven{0x1AF, 1}, FGiven{0x1B1, 1}, FGiven{0x1CE, 2}, FGiven{0x1CF, 1},
			FGiven{0x1D0, 10}, FGiven{0x1D1, 5}, FGiven{0x1D2, 3}, FGiven{0x1D3, 4}, FGiven{0x1D4, 8}, FGiven{0x1D5, 6}, FGiven{0x1D6, 7},
			FGiven{0x1D7, 10}, FGiven{0x1D8, 10}, FGiven{0x1D9, 10}};
	}

	FClassicFlags::FClassicFlags()
	{
		for (int32 Number = ClassicWord::FirstSent; Number <= ClassicWord::BattlesWon; ++Number) { SetWord(Number, -1); }
		for (const FGiven& Given : NewGame) { SetWord(Given.Word, Given.Is); }
	}

	int32 FClassicFlags::Word(int32 Number) const
	{
		return 0 <= Number && static_cast<std::size_t>(Number) < WordCount ? Words[static_cast<std::size_t>(Number)] : 0;
	}

	void FClassicFlags::SetWord(int32 Number, int32 To)
	{
		if (0 <= Number && static_cast<std::size_t>(Number) < WordCount) { Words[static_cast<std::size_t>(Number)] = To; }
	}

	bool FClassicFlags::Bit(int32 Number) const
	{
		return 0 <= Number && static_cast<std::size_t>(Number) < BitCount && Bits[static_cast<std::size_t>(Number)];
	}

	void FClassicFlags::SetBit(int32 Number, bool bTo)
	{
		if (Number < 0 || BitCount <= static_cast<std::size_t>(Number)) { return; }
		Bits[static_cast<std::size_t>(Number)] = bTo;
		const auto Of = std::ranges::find_if(Together, [Number](const FTogether& Each)
		{
			return Each.First <= Number && Number <= Each.Last && (Number - Each.First) % Each.Every == 0;
		});
		if (Of == Together.end()) { return; }
		for (int32 Each = Of->First; Each <= Of->Last; Each += Of->Every) { Bits[static_cast<std::size_t>(Each)] = bTo; }
	}

	void FClassicFlags::Tell(int32 Book, int32 Chapter, int32 Act)
	{
		SetWord(ClassicWord::Chapter, Chapter);
		SetWord(ClassicWord::Act, Act);
		if (Book < 0 || ClassicWord::Books <= Book) { return; }
		SetWord(ClassicWord::FirstChapter + Book, Chapter);
		SetWord(ClassicWord::FirstAct + Book, Act);
		// A later chapter's first acts are no farther, until it comes to where the one before it ended.
		if (Chapter < Word(ClassicWord::FarthestChapter + Book) || Act < Word(ClassicWord::FarthestAct + Book)) { return; }
		SetWord(ClassicWord::FarthestChapter + Book, Chapter);
		SetWord(ClassicWord::FarthestAct + Book, Act);
	}

	void FClassicFlags::BeginAnew(int32 Book)
	{
		SetWord(ClassicWord::Chapter, 0);
		SetWord(ClassicWord::Act, 0);
		if (Book < 0 || ClassicWord::Books <= Book) { return; }
		SetWord(ClassicWord::FirstChapter + Book, 0);
		SetWord(ClassicWord::FirstAct + Book, 0);
	}

	void FClassicFlags::ForgetMaps(int32 Book)
	{
		const int32 Of = 0 <= Book && Book < ClassicWord::Books ? Book + 1 : 0;
		for (int32 Map = 0; Map < ClassicBit::MapsOfBook; ++Map) { SetBit(ClassicBit::Maps + ClassicBit::MapsOfBook * Of + Map, false); }
	}

	bool FClassicFlags::AreSentInOrder() const
	{
		return std::ranges::equal(Meant, std::views::iota(ClassicWord::FirstSent, ClassicWord::FirstSent + ClassicWord::Battles), {}, {},
			[this](int32 Number) { return Word(Number); });
	}

	bool FClassicFlags::TellRightOrder()
	{
		if (!AreSentInOrder()) { return false; }
		SetBit(ClassicBit::RightOrder, true);
		return true;
	}

	bool FClassicFlags::TellAllSeen()
	{
		if (Bit(ClassicBit::Ended)) { return true; }
		for (int32 Scene = 0; Scene < ClassicBit::LastScenesCount; ++Scene)
		{
			if (!Bit(ClassicBit::LastScenes + Scene)) { return false; }
		}
		SetBit(ClassicBit::Ended, true);
		return true;
	}

	int32 FClassicFlags::CountTexts() const
	{
		int32 Found = 0;
		for (int32 Text = ClassicBit::FirstText; Text <= ClassicBit::LastText; ++Text) { Found += Text != ClassicBit::NoText && Bit(Text) ? 1 : 0; }
		return Found;
	}

	void FClassicFlags::PutBack(const FClassicFlags& Kept)
	{
		const FClassicFlags Now = *this;
		*this = Kept;
		for (int32 Option = ClassicWord::FirstOption; Option <= ClassicWord::LastOption; ++Option) { SetWord(Option, Now.Word(Option)); }
	}

	void FClassicFlags::Exchange(FSaveArchive& Archive)
	{
		Archive.Value(Words);
		Archive.Value(Bits);
	}
}
