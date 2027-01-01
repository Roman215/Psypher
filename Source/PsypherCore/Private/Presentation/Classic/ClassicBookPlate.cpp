#include "Presentation/Classic/ClassicBookPlate.h"

#include <algorithm>
#include <cstdio>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr uint32 View = ClassicViews::Plate;
		constexpr float Size = 0.6f;
		constexpr int32 MostMoney = 999999;
		constexpr std::array<float, 2> LevelAt{67.0f, -180.0f}, PsypherAt{67.0f, -160.0f}, MoneyAt{18.0f, -140.0f}, TimeAt{10.0f, -120.0f};
		constexpr std::array<float, 2> BattlesTimeAt{-180.0f, -150.0f};
		constexpr float LinesX = -265.0f, NameDown = 25.0f;
		constexpr std::array<float, 2> LinesY{-165.0f, -140.0f};

		std::string Written(const char* Format, int32 Number)
		{
			char Text[16];
			std::snprintf(Text, sizeof(Text), Format, Number);
			return Text;
		}
	}

	FClassicBookPlate::FClassicBookPlate(const FClassicPen& InPen) : Pen(InPen) {}

	int32 FClassicBookPlate::AreaLine(int32 Area, int32 OfBook)
	{
		// Two of them know one area by another name.
		constexpr int32 First = 0x4DD, TwoNames = 4, OtherName = 0x84C, Second = 1, Fifth = 4;
		constexpr std::array<int32, 28> Named{1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 31, 33, 36, 37, 40, 41, 42, 43, 44, 45};
		if (Area == TwoNames && (OfBook == Second || OfBook == Fifth)) { return OtherName; }
		const auto Found = std::ranges::find(Named, Area);
		return Found != Named.end() ? First + static_cast<int32>(Found - Named.begin()) : 0;
	}

	void FClassicBookPlate::Tell(int32 Book, const FClassicBookStanding& Standing)
	{
		const bool bBattles = Book == LastBattles, bStory = Book < LastBattles;
		const auto Add = [this](std::string_view Name) -> FSprite& { return Sprites.emplace_back(Pen.Sprite(Name, View)); };
		if (Told != Book)
		{
			Told = Book;
			Figures.clear();
			if (bStory)
			{
				for (const std::array<float, 2>& At : {LevelAt, PsypherAt, MoneyAt, TimeAt}) { Figures.emplace_back(Pen, View, At, Size); }
			}
			if (bBattles) { Figures.emplace_back(Pen, View, BattlesTimeAt, Size); }
		}
		Sprites.clear();
		if (bStory)
		{
			Add("BOOK_SE_BASE_A");
			Add("BOOK_SE_NAME" + std::to_string(Book + 1));
			Figures[0].Set(Written("%02d", Standing.Level));
			Figures[1].Set(Written("%02d", Standing.PsypherLevel));
			Figures[2].Set(Written("%06dG", std::min(Standing.Money, MostMoney)));
			Figures[3].Set(ClassicTimeText(Standing.Steps, 2));
		}
		if (bBattles)
		{
			Add("BOOK_SE_BASE_B");
			Figures[0].Set(ClassicTimeText(Standing.Steps, 2));
			for (std::size_t Battle = 0; Battle < Standing.Sent.size(); ++Battle)
			{
				if (Standing.Sent[Battle] < 0) { continue; }
				Add("BOOK_SE_B_NAME" + std::to_string(Standing.Sent[Battle] + 1)).Matrix.Rows[3][1] = static_cast<float>(Battle) * NameDown;
			}
		}
		const FClassicBookStanding::FAt Now = bStory && Standing.At ? *Standing.At : FClassicBookStanding::FAt{};
		const std::array<int32, 2> Messages{Now.Act, Now.Place};
		for (std::size_t Line = 0; Line < Lines.size(); ++Line)
		{
			if (Lines[Line].Message == Messages[Line]) { continue; }
			Lines[Line] = {Messages[Line], Pen.Letter(Pen.Message(Messages[Line]), View)};
		}
	}

	std::vector<std::string> FClassicBookPlate::Numbers() const
	{
		std::vector<std::string> All;
		for (const FClassicFigures& Each : Figures) { All.push_back(Each.Text()); }
		return All;
	}

	void FClassicBookPlate::Draw(FDisplayList& List)
	{
		for (FSprite& Sprite : Sprites) { Pen.Draw(List, Sprite); }
		for (FClassicFigures& Of : Figures) { Of.Draw(List); }
		for (std::size_t Line = 0; Line < Lines.size(); ++Line)
		{
			if (Lines[Line].Message != 0) { Pen.Draw(List, Lines[Line].Words, LinesX, LinesY[Line]); }
		}
	}
}
