#include "Presentation/Classic/ClassicStatusBoard.h"

#include "Presentation/Classic/ClassicRingView.h"
#include "Simulation/Classic/ClassicItems.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicPlayer.h"

#include <cstdio>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr uint32 BoardView = 0x2F, FiguresView = 0x30, WornView = 0x37;
		constexpr float Wide = 600.0f, Size = 0.75f, WorthSize = 0.6f;
		constexpr std::array<float, 2> StandsAt{-195.0f, 0.0f}, WornAt{-225.0f, 90.0f}, WordsAt{-142.0f, 129.0f};
		constexpr int32 FirstCoin = 0x263, CoinDrawings = 3, HourDigits = 2;
		/** One of them is drawn from the middle, not from the feet. */
		constexpr int32 DrawnHigher = 1;

		std::string OutOf(int32 Has, int32 Most)
		{
			char Text[32];
			std::snprintf(Text, sizeof(Text), "%04d/%04d", Has, Most);
			return Text;
		}
	}

	FClassicStatusBoard::FClassicStatusBoard(const FClassicPen& InPen, const FClassicArt& InThings, const FWhose& Whose)
		: Pen(InPen), Things(InThings), Steps(Whose.Steps), Ground(InPen.Sprite("STATUS", BoardView))
		, Name(InPen.Sprite("ST_" + std::to_string(Whose.Book + 1), BoardView)), HerArt(Whose.Her.OwnArt()), Stands(Whose.Her.OwnStand())
		, Higher(Whose.Book == DrawnHigher ? 48.0f : 0.0f)
	{
		FClassicPlayer& Her = Whose.Her;
		const auto Learns = [&](float Y, int32 Level, const std::string& Holds, std::optional<int32> Left, int32 Has)
		{
			constexpr float Lower = 25.0f;
			Tell(-20.0f, Y, ClassicNumberText("%02d", Level + 1), Size);
			Tell(50.0f, Y, Holds, Size);
			Tell(-20.0f, Y + Lower, Left ? ClassicNumberText("%05d", *Left) : "-----", Size);
			Tell(155.0f, Y + Lower, ClassicNumberText("%07d", Has), Size);
		};
		Learns(-155.0f, Her.LifeLevel(), OutOf(Her.Life(), Her.MostLife()), Her.LeftToLearn(true), Her.LifeExperience());
		Learns(-70.0f, Her.StrengthLevel(), OutOf(Her.Stock(), Her.MostStock()), Her.LeftToLearn(false), Her.Experience());
		Tell(40.0f, 0.0f, ClassicNumberText("%03d", Whose.Over), Size);
		TimeLine = Lines.size();
		Tell(170.0f, 0.0f, "--:--:--", Size);
		TellTime();
		Tell(-130.0f, 100.0f, ClassicNumberText("%06dG", Her.Purse.Worth()), Size);
		for (std::size_t Kind = 0; Kind < Coins; ++Kind)
		{
			constexpr float First = -20.0f, Apart = 60.0f;
			const float X = First + Apart * static_cast<float>(Kind);
			Tell(X, 50.0f, ClassicNumberText("%3dG", FClassicPurse::WorthOf(Kind)), WorthSize);
			Tell(X, 100.0f, ClassicNumberText("*%03d", Her.Purse.Count(Kind)), Size);
		}
		if (const FClassicCarried* const Wears = Her.Bags.Worn(); Wears != nullptr)
		{
			ThingLooks = Wears->Drawing();
			Worn = Pen.Message(FindClassicItem(Wears->Item)->Name);
			Words = Pen.Letter(Worn, FiguresView);
		}
	}

	void FClassicStatusBoard::Tell(float X, float Y, std::string_view Text, float Large)
	{
		FLine& Made = Lines.emplace_back(FLine{{X, Y}, FClassicFigures(Pen, FiguresView, {X, Y}, Large)});
		Made.Figures.Set(Text);
		Made.Figures.DimZeros();
	}

	void FClassicStatusBoard::TellTime()
	{
		constexpr FSpriteColour White{255, 255, 255, 255};
		if (Steps == nullptr) { return; }
		FClassicFigures& Time = Lines[TimeLine].Figures;
		Time.Set(ClassicTimeText(*Steps, HourDigits));
		Time.Tint(White);
		Time.DimZeros();
	}

	std::vector<std::string> FClassicStatusBoard::Told() const
	{
		std::vector<std::string> All;
		for (const FLine& Each : Lines) { All.push_back(Each.Figures.Text()); }
		return All;
	}

	void FClassicStatusBoard::Enter(EPhase Next)
	{
		Phase = Next;
		Taken = 0;
	}

	void FClassicStatusBoard::Step(const FClassicPad& Pad)
	{
		constexpr int32 Unseen = 3, Slides = 30;
		const auto Off = [](int32 By) { return static_cast<float>(By * By) / static_cast<float>(Slides * Slides) * -Wide; };
		const int32 Now = Taken++;
		TellTime();
		switch (Phase)
		{
		case EPhase::Waits:
			if (Taken == Unseen) { Enter(EPhase::Comes); }
			break;
		case EPhase::Comes:
			Aside = Off(Slides - Now);
			if (Now < Slides) { break; }
			Enter(EPhase::Open);
			[[fallthrough]];
		case EPhase::Open:
			if (Pad.Pressed(EClassicButton::Stats) || Pad.Pressed(EClassicButton::StatsToo) || Pad.Pressed(EClassicButton::Cancel)) { Enter(EPhase::Goes); }
			break;
		case EPhase::Goes:
			Aside = Off(Taken);
			if (Taken == Slides) { Enter(EPhase::Gone); }
			break;
		case EPhase::Gone: break;
		}
	}

	void FClassicStatusBoard::Draw(FDisplayList& List)
	{
		if (Phase == EPhase::Waits || Phase == EPhase::Gone) { return; }
		for (FSprite* const Each : {&Ground, &Name})
		{
			Each->Matrix.Rows[3] = {Aside, 0.0f, 0.0f, 1.0f};
			Pen.Draw(List, *Each);
		}
		const auto Show = [&](FClassicPicture& Picture, const FClassicArt& Art, int32 Drawing, float X, float Y, uint32 View)
		{
			DrawClassicThing(List, Picture, Art, Drawing, {Aside + X, Y}, 1.0f, View);
		};
		for (std::size_t Kind = 0; Kind < Coins; ++Kind)
		{
			constexpr float First = -10.0f, Apart = 60.0f, Y = 65.0f;
			const int32 Which = static_cast<int32>(Kind);
			Show(CoinsShown[Kind], Things, FirstCoin + CoinDrawings * Which, First + Apart * static_cast<float>(Which), Y, BoardView);
		}
		Show(Herself, HerArt, Stands, StandsAt[0], StandsAt[1] - Higher, BoardView);
		Show(Thing, Things, ThingLooks, WornAt[0], WornAt[1], WornView);
		for (FLine& Each : Lines)
		{
			Each.Figures.MoveTo({Aside + Each.At[0], Each.At[1]});
			Each.Figures.Draw(List);
		}
		if (!Worn.empty()) { Pen.Draw(List, Words, Aside + WordsAt[0], WordsAt[1]); }
	}
}
