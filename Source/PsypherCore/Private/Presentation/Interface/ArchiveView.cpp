#include "Presentation/Interface/ArchiveView.h"

#include "Formats/RefinedParameters.h"

#include <algorithm>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 DarkView = 0x2E, FrameView = 0x3B, TableView = 0x3C, FrontView = 0x3D;

		/** The interface's animations: the frame about it all, the paper under the table, the cursor and what lies over it, and the
		 * digits from 0. */
		constexpr int32 FramePicture = 0x25E, Paper = 0x25F, Over = 0x260, CursorPicture = 0x261, Digits = 0x28B;
		constexpr std::array<float, 2> DarkSize{1920.0f, 1080.0f};

		/** The papers one under another; the first line of the view stands so far above the cursor's. */
		constexpr int32 Papers = 4;
		constexpr float PaperDown = 150.0f, ViewDown = 60.0f;
		constexpr int32 LinesUnder = 0, CellsOver = 1;

		/** A cell's middle from where its picture is placed; half a line's width; what is seen of one, from the middle. */
		constexpr float MiddleAcross = -218.0f, MiddleDown = -185.0f, HalfLine = 8.0f, Seen = 254.0f;

		/** The digits' places, and the colours of the story's days and of those after it, of the line's inside, the words, a cell that
		 * is not open and each book's. */
		constexpr float DigitAcross = 8.0f;
		constexpr std::array<uint8, 4> DayInk{0xFF, 0xFF, 0xE1, 0xFF}, LaterInk{0x14, 0xFF, 0xE1, 0xFF}, LineInk{0x40, 0x40, 0x40, 0xFF},
			WordsInk{0x20, 0x0A, 0x00, 0xFF}, LockedInk{0x40, 0x40, 0x40, 0xFF};
		constexpr std::array<std::array<uint8, 4>, 7> BookInks{{{0x96, 0x00, 0xFF, 0xFF}, {0x00, 0x96, 0xFF, 0xFF}, {0xFF, 0x96, 0x00, 0xFF},
			{0x96, 0x96, 0x96, 0xFF}, {0xFF, 0x00, 0x64, 0xFF}, {0xC8, 0xC8, 0xC8, 0xFF}, {0xB4, 0xC8, 0x32, 0xFF}}};
		/** The rows that are numbered: the story's days up to one, then those from another on, but for the hundredth. */
		constexpr int32 LastDay = 93, FirstLater = 100, NumberedRows = 120, LaterFrom = 99;

		/** A scene's text is so many lines after its name; how the buttons are named, by the order shown. */
		constexpr int32 TextAfterName = 0xD2;
		constexpr int32 ToTimeLine = 0x335, ToBooksLine = 0x336;

		namespace Parameter
		{
			/** Each text's place across and down, its scale, its lines' gap and its width; the shade over the name. */
			constexpr std::size_t Name = 0x1910, NameGap = 0x1913, NameWidth = 0x1914, Text = 0x1915, TextGap = 0x1918, TextWidth = 0x1919,
				LetterStep = 0x191A, Shade = 0x191B;
		}
	}

	void FArchiveView::FLine::Lie(float Across, float Top, float Bottom)
	{
		constexpr float Inset = 1.0f;
		Edge->bHidden = Inside->bHidden = Bottom <= Top;
		Edge->Position = Inside->Position = {Across, (Top + Bottom) * 0.5f};
		Edge->Size = {2.0f * HalfLine, Bottom - Top};
		Inside->Size = {2.0f * (HalfLine - Inset), std::max(Bottom - Top - 2.0f * Inset, 0.0f)};
	}

	FArchiveView::FLine FArchiveView::MakeLine(FWidget& Within)
	{
		FLine Made{&Within.Carry<FBoxWidget>(std::array{0.0f, 0.0f}), &Within.Carry<FBoxWidget>(std::array{0.0f, 0.0f})};
		Made.Edge->Colour.Now = {0, 0, 0, 0xFF};
		Made.Inside->Colour.Now = LineInk;
		Made.Edge->bHidden = Made.Inside->bHidden = true;
		return Made;
	}

	FArchiveView::FArchiveView(const FInterfaceArtwork& InArtwork, const FRefinedParameters& Parameters)
		: Artwork(InArtwork), Dark(DarkSize), Frame(Artwork, FramePicture)
	{
		Dark.View = DarkView;
		Dark.Colour.Now = {0, 0, 0, 0xFF};
		Frame.View = FrameView;
		Table.View = TableView;
		Front.View = FrontView;

		for (int32 Index = 0; Index < Papers; ++Index)
		{
			Table.Carry<FSpriteWidget>(Artwork, Paper).Position[1] = static_cast<float>(Index) * PaperDown - ViewDown;
		}
		FWidget& Lines = Table.Carry<FWidget>();
		Lines.Layer = LinesUnder;
		for (FLine& Column : Columns)
		{
			Column = MakeLine(Lines);
		}
		FWidget& Cells = Table.Carry<FWidget>();
		Cells.Layer = CellsOver;
		for (std::size_t Line = 0; Line < Rows.size(); ++Line)
		{
			FRow& Row = Rows[Line];
			const float Down = static_cast<float>(static_cast<int32>(Line) * FStoryArchive::Down) - ViewDown;
			for (FSpriteWidget** Digit : {&Row.Units, &Row.Tens})
			{
				*Digit = &Cells.Carry<FSpriteWidget>(Artwork, Digits);
				(*Digit)->Position[1] = Down;
			}
			for (std::size_t Column = 0; Column < Row.Cells.size(); ++Column)
			{
				Row.Links[Column] = MakeLine(Lines);
				Row.Cells[Column] = &Cells.Carry<FSpriteWidget>(Artwork, FStoryArchive::LockedPicture);
				Row.Cells[Column]->Position = {static_cast<float>(static_cast<int32>(Column) * FStoryArchive::Across), Down};
			}
		}

		Cursor = &Front.Carry<FSpriteWidget>(Artwork, CursorPicture);
		Front.Carry<FSpriteWidget>(Artwork, Over);
		const auto Words = [this, &Parameters](std::size_t Place, std::size_t Gap, std::size_t Width)
		{
			FTextWidget& Made = Front.Carry<FTextWidget>(Artwork, EGameFont::B);
			Made.Position = {Parameters.Float(Place), Parameters.Float(Place + 1)};
			Made.SetScale(Parameters.Float(Place + 2));
			Made.LineGap = Parameters.Float(Gap);
			Made.MostWidth = Parameters.Float(Width);
			Made.Colour.Now = WordsInk;
			return &Made;
		};
		Name = Words(Parameter::Name, Parameter::NameGap, Parameter::NameWidth);
		Shade = Words(Parameter::Name, Parameter::NameGap, Parameter::NameWidth);
		Shade->Colour.Now[3] = static_cast<uint8>(Parameters.Float(Parameter::Shade));
		Name->Across = Shade->Across = ETextAlignment::Centre;
		Text = Words(Parameter::Text, Parameter::TextGap, Parameter::TextWidth);
		Text->LetterStep = static_cast<uint16>(Parameters.Float(Parameter::LetterStep));
	}

	void FArchiveView::FollowRow(FRow& Row, const FStoryArchive& Story, int32 Line)
	{
		const int32 Place = Story.ViewRow() + Line, Number = Place + 1;
		const bool bNumbered = !Story.ByTime() && 0 <= Place && Place < NumberedRows && Number != FirstLater
			&& (Place < LastDay || FirstLater <= Number);
		constexpr int32 Ten = 10;
		Row.Units->bHidden = !bNumbered;
		Row.Tens->bHidden = !bNumbered || Number < Ten;
		if (bNumbered)
		{
			Row.Units->Change(Digits + Number % Ten);
			Row.Tens->Change(Digits + Number / Ten % Ten);
			Row.Units->Position[0] = Row.Tens->bHidden ? 0.0f : DigitAcross;
			Row.Tens->Position[0] = -DigitAcross;
			Row.Units->Colour.Now = Row.Tens->Colour.Now = Place < LaterFrom ? DayInk : LaterInk;
		}
		const float Middle = static_cast<float>(Line * FStoryArchive::Down) - ViewDown + MiddleDown;
		for (int32 Column = 0; Column < FStoryArchive::Columns; ++Column)
		{
			const auto Index = static_cast<std::size_t>(Column);
			const FArchiveCell* Cell = Story.At(Place, Column);
			FSpriteWidget& Picture = *Row.Cells[Index];
			Picture.bHidden = Cell == nullptr;
			if (Cell != nullptr)
			{
				const bool bOpen = Story.IsOpen(*Cell);
				Picture.Change(bOpen ? Cell->Picture : FStoryArchive::LockedPicture);
				Picture.Colour.Now = bOpen ? BookInks[Cell->Book] : LockedInk;
			}
			const bool bLeads = Cell != nullptr && Cell->bLeadsOn && Story.At(Place + 1, Column) != nullptr;
			Row.Links[Index].Lie(static_cast<float>(Column * FStoryArchive::Across) + MiddleAcross, Middle,
				bLeads ? Middle + static_cast<float>(FStoryArchive::Down) : Middle);
		}
	}

	void FArchiveView::FollowColumn(const FStoryArchive& Story, int32 Column)
	{
		// By time the scenes stand about one line alone.
		constexpr int32 TimeLine = 2;
		FLine& Behind = Columns[static_cast<std::size_t>(Column)];
		if (Story.ByTime() && Column != TimeLine)
		{
			Behind.Lie(0.0f, 0.0f, 0.0f);
			return;
		}
		const int32 Count = FStoryArchive::Rows(Story.ByTime());
		int32 First = Count, Last = -1;
		for (int32 Row = 0; Row < Count; ++Row)
		{
			if (Story.At(Row, Column) != nullptr)
			{
				First = std::min(First, Row);
				Last = Row;
			}
		}
		const float Above = static_cast<float>(Story.ViewRow() * FStoryArchive::Down) + ViewDown - MiddleDown;
		const auto DownTo = [Above](int32 Row) { return std::clamp(static_cast<float>(Row * FStoryArchive::Down) - Above, -Seen, Seen + ViewDown); };
		Behind.Lie(static_cast<float>(Column * FStoryArchive::Across) + MiddleAcross, DownTo(First), DownTo(Last));
	}

	void FArchiveView::Tell(const FStoryArchive& Story)
	{
		const FArchiveCell* Cell = Story.Chosen();
		const int32 Line = Cell != nullptr && Story.IsOpen(*Cell) ? Cell->Name : -1;
		Name->bHidden = Shade->bHidden = Text->bHidden = Line < 0;
		if (Told != Line)
		{
			Told = Line;
			Clock = 0.0f;
			if (0 <= Line)
			{
				Name->SetText(Artwork.Line(static_cast<std::size_t>(Line)));
				Shade->SetText(Artwork.Line(static_cast<std::size_t>(Line)));
				Text->SetText(Artwork.Line(static_cast<std::size_t>(Line + TextAfterName)));
			}
		}
		Text->Reveal(Clock);
	}

	void FArchiveView::Follow(const FArchiveScreen& Screen, const std::array<float, 2>& Eye, const FRefinedParameters& Parameters,
		FKeyLine& Keys)
	{
		const FStoryArchive& Story = Screen.Story();
		bShown = Screen.Shown();
		Dark.Position = Eye;
		// The table moves by what its view has yet to come.
		const FStoryArchive::FSlid& Slid = Story.Shown();
		Table.Position[1] = static_cast<float>(Story.ViewRow() * FStoryArchive::Down - Slid.View);
		for (std::size_t Line = 0; Line < Rows.size(); ++Line)
		{
			FollowRow(Rows[Line], Story, static_cast<int32>(Line));
		}
		for (int32 Column = 0; Column < FStoryArchive::Columns; ++Column)
		{
			FollowColumn(Story, Column);
		}
		Cursor->Position = {static_cast<float>(Slid.Across), static_cast<float>(Slid.Down)};
		Tell(Story);
		if (Screen.Running() && Story.HasBothOrders())
		{
			Keys.Tell(Story.ByTime() ? ToBooksLine : ToTimeLine, Parameters);
		}
	}

	void FArchiveView::Draw(FDisplayList& List)
	{
		if (bShown)
		{
			Dark.Draw(List);
			Frame.Draw(List);
			Front.Draw(List);
			Table.Draw(List);
		}
	}

	void FArchiveView::Step()
	{
		Frame.Step();
		Table.Step();
		Front.Step();
		Clock += 1.0f;
	}

	std::optional<int32> FArchiveView::PictureAt(std::size_t Line, std::size_t Column) const
	{
		const FSpriteWidget& Cell = *Rows[Line].Cells[Column];
		return Cell.bHidden ? std::nullopt : std::optional(Cell.Playing());
	}
}
