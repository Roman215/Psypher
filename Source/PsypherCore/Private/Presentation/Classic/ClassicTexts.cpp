#include "Presentation/Classic/ClassicTexts.h"

#include "Simulation/Classic/ClassicPad.h"

#include <algorithm>
#include <string>
#include <tuple>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr int32 FirstRepeat = 20, NextRepeat = 4;

		/** A leaf's texts: how many, the first of their names in the list and over the text, and of the texts themselves, by which their
		 * bits are counted too. */
		struct FLeaf
		{
			int32 Count, ListNames, Names, First;
		};
		constexpr std::array<FLeaf, FClassicTexts::Leaves> LeafTable{{{17, 0xEA, 0x24A, 0x2E7}, {26, 0xBE, 0x21E, 0x2BB}, {18, 0xD8, 0x238, 0x2D5},
			{34, 0x81, 0x1E1, 0x27E}, {26, 0xA4, 0x204, 0x2A1}}};
		/** The first bit of those found, and of those read, by the number of the text. */
		constexpr int32 FoundFrom = 0x275, ReadFrom = 0x27E, FirstRead = 0x401;

		/** The texts from this number on have pages, up to six each: the first one's message. */
		constexpr int32 FirstPaged = 0x2D5, MostPages = 6;
		constexpr std::size_t ShortestPage = 5;
		constexpr std::array<int16, 35> FirstPages{0x2F8, 0x2FE, 0x304, 0x30A, 0x310, 0x316, 0x31C, 0x322, 0x328, 0x32E, 0x334, 0x340, 0x352, 0x358,
			0x33A, 0x346, 0x34C, 0x35E, 0x364, 0x36A, 0x370, 0x376, 0x37C, 0x382, 0x388, 0x38E, 0x394, 0x39A, 0x3A0, 0x3A6, 0x3AC, 0x3B2, 0x3B8, 0x3BE, 0x3C4};

		constexpr uint32 GroundView = ClassicViews::ArchiveTable, RowView = ClassicViews::ArchiveFront;
		constexpr float LineDown = 30.0f, TensX = -10.0f, NameX = -245.0f, NameY = -73.0f, TextX = 52.0f, TitleY = -118.0f, BodyY = -73.0f, BodyWidth = 240.0f;
		constexpr std::array<float, 2> PageAt{-33.0f, -13.0f}, BackAt{45.0f, 184.0f}, OnAt{244.0f, 184.0f};
		/** The buttons that turn the pages, by the words' numbers for them. */
		constexpr int32 BackButton = 6, OnButton = 4;
		constexpr std::array<uint8, 4> Ink{0x20, 0x0A, 0x00, 0xFF};

		/** A leaf's sign by its name: as it rests, and as the chosen one. */
		std::string SignName(std::size_t Leaf, bool bChosen)
		{
			// The fourth one's has a name of its own.
			constexpr std::size_t Odd = 3;
			return Leaf == Odd && bChosen ? "AR_40" : "AR_" + std::to_string(Leaf + 1) + (bChosen ? "B" : "A");
		}
		std::string DigitName(int32 Digit) { return "AR_" + std::to_string(Digit); }
		std::string PageName(int32 Number) { return "AR_PAGE_" + std::to_string(Number); }

		int32 LinesOf(const FLeaf& Leaf) { return std::min(Leaf.Count, static_cast<int32>(FClassicTexts::Lines)); }

		void Put(FSprite& Sprite, float X, float Y) { Sprite.Matrix.Rows[3] = {X, Y, 0.0f, 1.0f}; }
	}

	FClassicTexts::FClassicTexts(const FClassicPen& InPen, FClassicFlags& InFlags)
		: Pen(InPen), Flags(InFlags), Ground(InPen.Sprite("AR__BASE_00", GroundView)), Title(InPen.Sprite("AR_1C", GroundView)), Bar(InPen.Sprite("AR_SELECT", GroundView))
		, Up(InPen.Sprite("AR_CURSOR_1", GroundView)), Down(InPen.Sprite("AR_CURSOR_2", GroundView)), PageCounted(InPen.Sprite(PageName(1), GroundView))
		, PageShown(InPen.Sprite(PageName(1), GroundView)), Back(InPen.Button(BackButton, GroundView)), On(InPen.Button(OnButton, GroundView))
	{
		Put(PageShown, PageAt[0], PageAt[1]);
		Put(Back, BackAt[0], BackAt[1]);
		Put(On, OnAt[0], OnAt[1]);
		for (std::size_t Leaf = 0; Leaf < Leaves; ++Leaf) { Signs[Leaf] = Pen.Sprite(SignName(Leaf, Leaf == Chosen), GroundView); }
		for (std::size_t Index = 0; Index < Lines; ++Index)
		{
			const float Y = static_cast<float>(Index) * LineDown;
			FLine& Made = Rows[Index];
			Made = {Pen.Sprite(DigitName(0), RowView), Pen.Sprite(DigitName(0), RowView), Pen.Sprite("AR_C", RowView), Pen.Sprite("AR_NEW", RowView)};
			Put(Made.Ones, 0.0f, Y);
			Put(Made.Tens, TensX, Y);
			Put(Made.Mark, 0.0f, Y);
			Put(Made.New, 0.0f, Y);
		}
	}

	bool FClassicTexts::IsFound(int32 Which) const { return Flags.Bit(LeafTable[Chosen].First - FoundFrom + Which); }
	bool FClassicTexts::IsRead(int32 Which) const { return Flags.Bit(FirstRead + LeafTable[Chosen].First - ReadFrom + Which); }

	int32 FClassicTexts::Body() const
	{
		const int32 Number = LeafTable[Chosen].First + Text();
		return FirstPaged <= Number ? FirstPages[static_cast<std::size_t>(Number - FirstPaged)] + Turned : Number;
	}

	int32 FClassicTexts::PageCount() const
	{
		const int32 Number = LeafTable[Chosen].First + Text();
		if (Number < FirstPaged) { return 1; }
		int32 Count = 0;
		while (Count < MostPages && ShortestPage < Pen.Message(FirstPages[static_cast<std::size_t>(Number - FirstPaged)] + Count).size()) { ++Count; }
		return Count;
	}

	void FClassicTexts::MarkRead()
	{
		if (Turned + 1 < PageCount() || !IsFound(Text())) { return; }
		Flags.SetBit(FirstRead + LeafTable[Chosen].First - ReadFrom + Text(), true);
	}

	void FClassicTexts::GoLine(int32 Way)
	{
		MarkRead();
		const FLeaf& Leaf = LeafTable[Chosen];
		const int32 Shown = LinesOf(Leaf), Last = Leaf.Count - Shown;
		Line += Way;
		if (Line < 0)
		{
			Line = View == 0 ? Shown - 1 : 0;
			View = View == 0 ? Last : View - 1;
		}
		else if (Shown <= Line)
		{
			Line = View < Last ? Shown - 1 : 0;
			View = View < Last ? View + 1 : 0;
		}
		Turned = 0;
	}

	void FClassicTexts::GoLeaf(int32 Way)
	{
		MarkRead();
		Chosen = (Chosen + Leaves + static_cast<std::size_t>(Way + static_cast<int32>(Leaves))) % Leaves;
		const FLeaf& Leaf = LeafTable[Chosen];
		if (const int32 Last = Leaf.Count - LinesOf(Leaf); Last < View)
		{
			View = Last;
			Line = LinesOf(Leaf) - 1;
		}
		Turned = 0;
	}

	void FClassicTexts::TurnPage(int32 Way)
	{
		const int32 Pages = PageCount();
		Turned = std::clamp(Turned + Way, 0, std::max(Pages - 1, 0));
		if (0 < Way && 1 < Pages) { MarkRead(); }
	}

	void FClassicTexts::Open(int32 Message)
	{
		// The leaf any of whose numbers it is (the first leaf's last text is left to it, as all else is); there the cursor goes down
		// to it from the top, past those before it unread.
		const auto Holds = [Message](const FLeaf& Leaf)
		{
			return std::ranges::any_of(std::array{Leaf.ListNames, Leaf.Names, Leaf.First},
				[&](int32 From) { return static_cast<uint32>(Message - From) < static_cast<uint32>(Leaf.Count); });
		};
		Chosen = 0;
		for (std::size_t Leaf = 1; Leaf < Leaves; ++Leaf)
		{
			if (Holds(LeafTable[Leaf])) { Chosen = Leaf; }
		}
		const FLeaf& Leaf = LeafTable[Chosen];
		const int32 Shown = LinesOf(Leaf), Which = std::clamp(Message - Leaf.Names, 0, Leaf.Count - 1);
		View = std::max(Which - (Shown - 1), 0);
		Line = Which - View;
		Turned = 0;
		bLeft = false;
	}

	int32 FClassicTexts::Step(const FClassicPad& Pad)
	{
		const std::tuple Was{Chosen, Text(), Turned};
		if (Pad.Pressed(EClassicButton::NextPage)) { TurnPage(1); }
		if (Pad.Pressed(EClassicButton::PageBefore)) { TurnPage(-1); }
		if (Pad.Pressed(EClassicButton::Left)) { GoLeaf(-1); }
		if (Pad.Pressed(EClassicButton::Right)) { GoLeaf(1); }
		if (Pad.Repeats(EClassicButton::Up, FirstRepeat, NextRepeat)) { GoLine(-1); }
		if (Pad.Repeats(EClassicButton::Down, FirstRepeat, NextRepeat)) { GoLine(1); }
		bLeft = Pad.Pressed(EClassicButton::Cancel);
		return bLeft ? ClassicSounds::Cancel : Was != std::tuple{Chosen, Text(), Turned} ? ClassicSounds::Move : 0;
	}

	void FClassicTexts::Draw(FDisplayList& List)
	{
		const FLeaf& Leaf = LeafTable[Chosen];
		for (std::size_t Index = 0; Index < Lines; ++Index)
		{
			FLine& Row = Rows[Index];
			const int32 Which = View + static_cast<int32>(Index), Number = Which + 1;
			constexpr int32 Ten = 10;
			(void)FClassicPen::Change(Row.Ones, DigitName(Number % Ten));
			(void)FClassicPen::Change(Row.Tens, DigitName(Number / Ten % Ten));
			Pen.Draw(List, Row.Ones);
			Pen.Draw(List, Row.Tens);
			Pen.Draw(List, Row.Mark);
			if (!IsFound(Which)) { continue; }
			if (!IsRead(Which)) { Pen.Draw(List, Row.New); }
			FClassicPen::FWords Name = Pen.Letter(Pen.Message(Leaf.ListNames + Which), RowView, true);
			Pen.Draw(List, Name, NameX, static_cast<float>(Index) * LineDown + NameY);
		}

		Pen.Draw(List, Ground);
		for (std::size_t Each = 0; Each < Leaves; ++Each)
		{
			(void)FClassicPen::Change(Signs[Each], SignName(Each, Each == Chosen));
			Pen.Draw(List, Signs[Each]);
		}
		(void)FClassicPen::Change(Title, "AR_" + std::to_string(Chosen + 1) + "C");
		Pen.Draw(List, Title);
		Bar.Matrix.Rows[3][1] = static_cast<float>(Line) * LineDown;
		Pen.Draw(List, Bar);
		if (0 < View) { Pen.Draw(List, Up); }
		if (View < Leaf.Count - LinesOf(Leaf)) { Pen.Draw(List, Down); }
		if (!IsFound(Text())) { return; }

		const int32 Pages = PageCount();
		(void)FClassicPen::Change(PageCounted, PageName(std::max(Pages, 1)));
		(void)FClassicPen::Change(PageShown, PageName(Turned + 1));
		Pen.Draw(List, PageCounted);
		Pen.Draw(List, PageShown);
		if (0 < Turned) { Pen.Draw(List, Back); }
		if (Turned + 1 < Pages) { Pen.Draw(List, On); }
		const auto Write = [&](int32 Message, float Y, float Width)
		{
			FClassicPen::FWords Words = Pen.Letter(Pen.Message(Message), RowView, true);
			Words.Box.Colour = Ink;
			Pen.Draw(List, Words, TextX, Y, Width);
		};
		Write(Leaf.Names + Text(), TitleY, FClassicPen::AnyWidth);
		Write(Body(), BodyY, BodyWidth);
	}
}
