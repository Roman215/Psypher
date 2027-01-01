#include "Presentation/Classic/ClassicFigures.h"

#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Random/LibraryRandom.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>
#include <utility>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr float LetterWidth = 16.0f;
		/** The letters' animations are named by their codes from the blank on; at these keys they come, stand, and go either way. */
		constexpr int32 FirstLetter = 0x20, ComingKey = 0, StandingKey = 6, AwayKey = 7, UpKey = 13;
		constexpr int32 StepsApart = 3;
		/** They are seen only so far from the middle. */
		constexpr float SeenAcross = 432.0f, SeenDown = 256.0f;
		constexpr FSpriteColour Dim{64, 64, 64, 255};

		/** How wide each is, from the blank on (those past them: as all are). */
		constexpr std::array<uint8, 201> Widths{
			12, 10, 16, 16, 16, 20, 16, 16, 11, 11, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
			16, 16, 10, 10, 16, 16, 16, 17, 18, 16, 16, 16, 16, 15, 15, 16, 16, 9, 13, 16, 15, 19, 16, 16,
			16, 16, 16, 16, 16, 16, 16, 20, 16, 16, 16, 12, 16, 12, 16, 16, 16, 16, 16, 16, 16, 16, 12, 16,
			16, 9, 10, 16, 9, 19, 16, 16, 16, 16, 13, 16, 13, 16, 16, 19, 16, 16, 16, 16, 16, 16, 16, 12,
			10, 16, 16, 16, 16, 16, 16, 16, 16, 12, 16, 16, 16, 16, 16, 16, 16, 11, 11, 16, 10, 16, 16, 16,
			11, 11, 16, 22, 22, 22, 17, 16, 16, 16, 16, 16, 16, 20, 16, 16, 16, 16, 16, 10, 10, 10, 10, 16,
			16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 20, 16, 16,
			16, 16, 16, 10, 10, 10, 10, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16,
			16, 16, 16, 16, 16, 16, 16, 20, 20};

		int32 CodeOf(char Letter) { return static_cast<int32>(static_cast<uint8>(Letter)) - FirstLetter; }
		bool IsMarked(const FSprite& Sprite) { return (Sprite.Flags & SpriteFlags::Marked) != 0; }

		/** The name of a letter's animation in the Japanese art, which names each by what it is and has none for some. */
		std::string JapaneseNameOf(char Letter)
		{
			if ('a' <= Letter && Letter <= 'z') { return std::string("S_") + static_cast<char>(Letter - 'a' + 'A'); }
			if (('0' <= Letter && Letter <= '9') || ('A' <= Letter && Letter <= 'Z')) { return std::string(1, Letter); }
			constexpr std::pair<char, std::string_view> Signs[]{{'!', "BIKKURI"}, {'"', "INYOU_B_1"}, {'#', "INYOU_A_2"}, {'$', "INYOU_B_2"}, {'&', "HYPHEN"},
				{'\'', "INYOU_A_1"}, {'(', "KAKKO_A_1"}, {')', "KAKKO_A_2"}, {'*', "BATU"}, {'+', "PLUS"}, {'-', "MINUS"}, {'/', "NANAME"}, {':', "COLON"},
				{';', "SEMICOLON"}, {'=', "EQUAL"}, {'?', "HATENA"}, {'@', "POINT_2"}, {'[', "KAKKO_B_1"}, {']', "KAKKO_B_2"}, {'^', "POINT_1"}, {'_', "UNDER"},
				{'~', "WARU"}};
			const auto Sign = std::ranges::find(Signs, Letter, &std::pair<char, std::string_view>::first);
			return std::string(Sign != std::end(Signs) ? Sign->second : "SPACE");
		}

		std::string NameOf(const FSprite& Sprite, char Letter)
		{
			std::string Name = ClassicNumberText("_%03d", CodeOf(Letter));
			return 0 <= Sprite.FindAnimation(Name) ? Name : JapaneseNameOf(Letter);
		}
	}

	FClassicFigures::FClassicFigures(const FClassicPen& InPen, uint32 InView, std::array<float, 2> InAt, float InSize)
		: Pen(InPen), View(InView), At(InAt), Size(InSize)
	{
	}

	void FClassicFigures::Tell(std::string_view Text)
	{
		const bool bSame = !Letters.empty() && Text.size() == Shown.size() && Letters.size() == Shown.size();
		Shown = Text;
		if (!bSame)
		{
			Letters.clear();
			Letters.resize(Shown.size());
		}
		for (std::size_t Each = 0; Each < Letters.size(); ++Each)
		{
			FLetter& Letter = Letters[Each];
			if (!bSame)
			{
				Letter.Sprite = Pen.Sprite({}, View);
				Letter.Wait = static_cast<int32>(Each) * StepsApart;
			}
			FClassicPen::Change(Letter.Sprite, NameOf(Letter.Sprite, Shown[Each]));
		}
		if (!bSame) { Lay(); }
	}

	void FClassicFigures::Set(std::string_view Text)
	{
		if (Shown == Text) { return; }
		Tell(Text);
		Rest();
	}

	void FClassicFigures::Say(std::string_view Text) { Tell(Text); }

	bool FClassicFigures::IsWritten() const
	{
		return std::ranges::all_of(Letters, [](const FLetter& Letter) { return Letter.Phase == EPhase::Rests; });
	}

	void FClassicFigures::Rest()
	{
		for (FLetter& Letter : Letters)
		{
			Letter.Phase = EPhase::Rests;
			Letter.bBegun = true;
			Letter.Wait = 0;
			Letter.Sprite.RestoreTrackKey(StandingKey);
		}
	}

	void FClassicFigures::Clear()
	{
		Shown.clear();
		Letters.clear();
	}

	void FClassicFigures::Go(EGoes How)
	{
		for (FLetter& Letter : Letters)
		{
			Letter.Phase = EPhase::Goes;
			Letter.bBegun = false;
			Letter.GoesFrom = How == EGoes::Away ? AwayKey : UpKey;
		}
	}

	void FClassicFigures::Shake(int32 Steps, int32 By)
	{
		for (FLetter& Letter : Letters)
		{
			Letter.Off = {};
			Letter.Shakes = Steps;
			Letter.By = By;
		}
	}

	float FClassicFigures::WidthOf(std::size_t Letter) const
	{
		const auto Code = static_cast<std::size_t>(CodeOf(Shown[Letter]));
		return Code < Widths.size() ? static_cast<float>(Widths[Code]) : LetterWidth;
	}

	void FClassicFigures::Lay()
	{
		const float Y = std::trunc(At[1]);
		float X = std::trunc(At[0]);
		for (std::size_t Each = 0; Each < Letters.size(); ++Each)
		{
			Letters[Each].Stands = {X, Y};
			if (!bFitted) { X += std::trunc(Size * LetterWidth); }
			// From the middle of each to the middle of the next.
			else { X += Size * 0.5f * (WidthOf(Each) + (Each + 1 < Letters.size() ? WidthOf(Each + 1) : 0.0f)); }
		}
	}

	void FClassicFigures::MoveTo(const std::array<float, 2>& To)
	{
		At = To;
		Lay();
	}

	void FClassicFigures::Resize(float To)
	{
		if (Size == To) { return; }
		Size = To;
		Lay();
	}

	void FClassicFigures::Fit()
	{
		bFitted = true;
		Lay();
	}

	void FClassicFigures::DimZeros()
	{
		for (std::size_t Each = 0; Each + 1 < Letters.size() && Shown[Each] == '0'; ++Each) { Letters[Each].Sprite.Colours[0] = Dim; }
	}

	void FClassicFigures::Step(FLibraryRand& Random)
	{
		const auto Enter = [](FLetter& Letter, EPhase Next)
		{
			Letter.Phase = Next;
			Letter.bBegun = false;
		};
		bool bLeft = Letters.empty();
		for (FLetter& Letter : Letters)
		{
			bool bGone = false;
			if (Letter.Wait < 1 || --Letter.Wait < 1)
			{
				if (Letter.Phase == EPhase::Comes)
				{
					if (!std::exchange(Letter.bBegun, true)) { Letter.Sprite.RestoreTrackKey(ComingKey); }
					if (IsMarked(Letter.Sprite)) { Enter(Letter, EPhase::Rests); }
				}
				if (Letter.Phase == EPhase::Rests && !std::exchange(Letter.bBegun, true)) { Letter.Sprite.RestoreTrackKey(StandingKey); }
				if (Letter.Phase == EPhase::Goes)
				{
					if (!std::exchange(Letter.bBegun, true))
					{
						Letter.Sprite.SetAnimation(Letter.Sprite.Animation, 0.0f, nullptr);
						Letter.Sprite.RestoreTrackKey(Letter.GoesFrom);
					}
					bGone = IsMarked(Letter.Sprite);
				}
			}
			bLeft = bLeft || !bGone;
			Letter.Sprite.Flags = bGone ? Letter.Sprite.Flags | SpriteFlags::Undrawn : Letter.Sprite.Flags;
			Letter.Off = {};
			if (Letter.Shakes < 1) { continue; }
			for (int32& Off : Letter.Off)
			{
				const int32 By = (Random.Next() & 1) != 0 ? Letter.By : 0;
				Off = (Letter.Shakes & 1) != 0 ? -By : By;
			}
			--Letter.Shakes;
		}
		if (!bLeft) { Clear(); }
	}

	void FClassicFigures::Draw(FDisplayList& List)
	{
		for (std::size_t Each = 0; Each < Letters.size(); ++Each)
		{
			FLetter& Letter = Letters[Each];
			if (0 < Letter.Wait || (Letter.Sprite.Flags & SpriteFlags::Undrawn) != 0) { continue; }
			const bool bSeen = std::fabs(Letter.Stands[0]) <= SeenAcross && std::fabs(Letter.Stands[1]) <= SeenDown;
			Letter.Sprite.Matrix = ScaleRotateZXY({Size, Size}, {});
			Letter.Sprite.Matrix.Rows[3] = {Letter.Stands[0] + static_cast<float>(Letter.Off[0]), Letter.Stands[1] + static_cast<float>(Letter.Off[1]), 0.0f, 1.0f};
			if (bSeen && Shown[Each] != ' ') { Pen.Draw(List, Letter.Sprite); }
			else { Letter.Sprite.Step(nullptr); }
		}
	}

	std::string ClassicNumberText(const char* Format, int32 Number)
	{
		char Text[48];
		std::snprintf(Text, sizeof(Text), Format, Number);
		return Text;
	}

	std::string ClassicTimeText(uint64 Steps, int32 HourDigits)
	{
		constexpr double StepsASecond = 59.94;
		const auto Seconds = static_cast<uint64>(static_cast<double>(Steps) / StepsASecond);
		const uint64 Most = HourDigits == 2 ? 100 : 1000;
		char Text[16];
		std::snprintf(Text, sizeof(Text), "%0*d:%02d:%02d", HourDigits, static_cast<int32>(Seconds / 3600 % Most),
			static_cast<int32>(Seconds / 60 % 60), static_cast<int32>(Seconds % 60));
		return Text;
	}

	std::string ClassicClockText(int32 Steps)
	{
		char Text[40];
		std::snprintf(Text, sizeof(Text), "%02d:%02d:%02d", Steps / 3600, Steps / 60 % 60, Steps % 60 * 100 / 60);
		return Text;
	}
}
