#include "Presentation/Classic/ClassicArchive.h"

#include "Presentation/ShapeDraw.h"
#include "Simulation/Classic/ClassicPad.h"

#include <algorithm>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr std::array<uint8, 4> Black{0, 0, 0, 255}, Clear{0, 0, 0, 0};
		constexpr int32 Comes = 60, Clears = 30;
		constexpr int32 FirstAcross = 10, NextAcross = 8, FirstDown = 20, NextDown = 3;

		/** The lines that name the scenes lie so far after the Refined sheet's, and each one's text so far after its name. */
		constexpr int32 NamesAfter = 0x11C, TextAfterName = 0xD1;

		/** The papers one under another; the first row in the view stands so far above the cursor's first. */
		constexpr int32 Papers = 4, RowsDrawn = 16;
		constexpr float PaperDown = 150.0f, ViewDown = 60.0f;
		/** Where a column's line and its links lie: their middle across from the column's place, and down from a row's. */
		constexpr float MiddleAcross = -218.0f, LineDown = -245.0f, LinkDown = -238.0f, HalfLine = 8.0f, Seen = 254.0f;

		constexpr float DigitAcross = 8.0f;
		constexpr int32 LastDay = 93, FirstLater = 100, LaterFrom = 99;
		constexpr FSpriteColour DayInk{0xFF, 0xFF, 0xE1, 0xFF}, LaterInk{0x14, 0xFF, 0xE1, 0xFF}, LockedInk{0x40, 0x40, 0x40, 0xFF};
		constexpr std::array<FSpriteColour, 7> BookInks{FSpriteColour{0x96, 0x00, 0xFF, 0xFF}, FSpriteColour{0x00, 0x96, 0xFF, 0xFF},
			FSpriteColour{0xFF, 0x96, 0x00, 0xFF}, FSpriteColour{0x96, 0x96, 0x96, 0xFF}, FSpriteColour{0xFF, 0x00, 0x64, 0xFF},
			FSpriteColour{0xC8, 0xC8, 0xC8, 0xFF}, FSpriteColour{0xB4, 0xC8, 0x32, 0xFF}};

		constexpr std::array<uint8, 4> WordsInk{0x20, 0x0A, 0x00, 0xFF}, LineInk{0x40, 0x40, 0x40, 0xFF};
		constexpr float WordsX = 80.0f, NameY = -115.0f, TextY = -10.0f, WordsWidth = 200.0f, NameWidth = 198.0f;

		/** The place of a scene's picture among the signs: these are fewer, and the last picture has an earlier one's. Each has a second
		 * animation after it, for a wide screen. */
		int32 SignOf(int32 Picture)
		{
			constexpr int32 Signs = 41, Last = 0x295, ForLast = 2;
			const int32 Place = Picture == Last ? ForLast : Picture - FStoryArchive::LockedPicture;
			return Place < Signs ? Place : 0;
		}

		FClassicChoice::FAsked AskedHow()
		{
			FClassicChoice::FAsked Made;
			Made.Rows = {{0x531, 0x535}, {0x532, 0x536}, {0x534, 0x538}};
			return Made;
		}

		void DrawBox(FDisplayList& List, float Middle, float Top, float Bottom, float Half, const std::array<uint8, 4>& Colour)
		{
			if (Bottom <= Top) { return; }
			const std::array<FShapeVertex, 2> Corners{{{{Middle - Half, Top, 0.0f}, Colour, {}}, {{Middle + Half, Bottom, 0.0f}, Colour, {}}}};
			FShapeDrawItem Item;
			Item.Kind = static_cast<uint32>(EShapeKind::Rectangles);
			Item.Vertices = Corners;
			List.Queue(ClassicViews::ArchiveTable, 0, 0, Item);
		}

		void DrawLine(FDisplayList& List, int32 Column, float Top, float Bottom)
		{
			constexpr float Inset = 1.0f;
			const float Middle = static_cast<float>(Column * FStoryArchive::Across) + MiddleAcross;
			DrawBox(List, Middle, Top, Bottom, HalfLine, Black);
			DrawBox(List, Middle, Top + Inset, Bottom - Inset, HalfLine - Inset, LineInk);
		}
	}

	FClassicArchive::FClassicArchive(const FClassicPen& InPen, FStoryArchive& InStory, bool bInSounds)
		: Pen(InPen), Story(InStory), bSounds(bInSounds)
		, Ground(InPen.Sprite("SC_BG_00", ClassicViews::Archive)), Over(InPen.Sprite("SC_BG2_00", ClassicViews::ArchiveFront))
		, Cursor(InPen.Sprite("SC_CURSOR_00", ClassicViews::ArchiveFront)), Paper(InPen.Sprite("SC_GLID_00", ClassicViews::Archive))
		, Digit(InPen.Sprite("SC_0", ClassicViews::ArchiveTable)), Sign(InPen.Sprite("SC_0_0", ClassicViews::ArchiveTable))
		, FirstSign(Sign.Animation)
	{
		Story.bAsked = false;
		Dark.To(Black, 0);
		Dark.Step(false);
		Dark.To(Clear, Comes);
		Tell();
	}

	void FClassicArchive::Tell()
	{
		const FArchiveCell* const Cell = Story.Chosen();
		const int32 Now = Cell != nullptr && Story.IsOpen(*Cell) ? Cell->Name + NamesAfter : 0;
		if (Now == Name) { return; }
		Name = Now;
		if (Name == 0) { return; }
		NameWords = Pen.Letter(Pen.Message(Name), ClassicViews::ArchiveWords, true);
		Words = Pen.Letter(Pen.Message(Name + TextAfterName), ClassicViews::ArchiveWords);
		NameWords.Box.Colour = Words.Box.Colour = WordsInk;
	}

	int32 FClassicArchive::Choose(const FClassicPad& Pad)
	{
		const FArchiveCell* const Cell = Story.Chosen();
		if (Pad.Pressed(EClassicButton::Cancel))
		{
			Dark.To(Black, Comes);
			Phase = EPhase::Goes;
			return ClassicSounds::Cancel;
		}
		if (Pad.Pressed(EClassicButton::Take) && Cell != nullptr && Story.IsOpen(*Cell))
		{
			Rows.emplace(Pen, AskedHow());
			Phase = EPhase::AsksHow;
			return ClassicSounds::Take;
		}
		bool bMoved = false;
		if (Pad.Repeats(EClassicButton::Left, FirstAcross, NextAcross)) { bMoved |= Story.GoAcross(-1); }
		if (Pad.Repeats(EClassicButton::Right, FirstAcross, NextAcross)) { bMoved |= Story.GoAcross(1); }
		if (Pad.Repeats(EClassicButton::Up, FirstDown, NextDown)) { bMoved |= Story.GoUp(); }
		if (Pad.Repeats(EClassicButton::Down, FirstDown, NextDown)) { bMoved |= Story.GoDown(); }
		Tell();
		return bMoved ? ClassicSounds::Move : 0;
	}

	int32 FClassicArchive::Step(const FClassicPad& Pad)
	{
		int32 Sound = 0;
		Dark.Step(false);
		switch (Phase)
		{
		case EPhase::Comes:
			if (Dark.Over()) { Phase = EPhase::Chooses; }
			break;
		case EPhase::Chooses:
			if (const int32 Done = Choose(Pad); bSounds) { Sound = Done; }
			break;
		case EPhase::AsksHow:
			Sound = Rows->Step(FClassicAsks::Of(Pad));
			if (!Rows->IsOver()) { break; }
			if (const int32 Taken = Rows->Choice.Answer(); Taken == 0 || Taken == 1)
			{
				Story.bToEnd = Taken == 1;
				Story.bAsked = true;
				Phase = EPhase::Gone;
			}
			else { Phase = EPhase::Chooses; }
			Rows.reset();
			break;
		case EPhase::Goes:
			if (!Dark.Over()) { break; }
			Phase = EPhase::Clears;
			Dark.To(Clear, Clears);
			break;
		case EPhase::Clears:
			if (Dark.Over()) { Phase = EPhase::Gone; }
			break;
		default: break;
		}
		Story.Slide();
		return Sound;
	}

	void FClassicArchive::DrawColumns(FDisplayList& List, float Off) const
	{
		for (int32 Column = 0; Column < FStoryArchive::Columns; ++Column)
		{
			int32 First = Story.RowsThere(), Last = -1;
			for (int32 Row = 0; Row < Story.RowsThere(); ++Row)
			{
				if (Story.At(Row, Column) == nullptr) { continue; }
				First = std::min(First, Row);
				Last = Row;
			}
			const auto DownTo = [&](int32 Row)
			{
				const float Y = static_cast<float>((Row - Story.ViewRow()) * FStoryArchive::Down) + LineDown + Off;
				return std::clamp(Y, -Seen - ViewDown, Seen + ViewDown);
			};
			DrawLine(List, Column, DownTo(First), DownTo(Last));
		}
	}

	void FClassicArchive::DrawDays(FDisplayList& List, float Off)
	{
		for (int32 Line = 0; Line < RowsDrawn; ++Line)
		{
			const int32 Row = Story.ViewRow() + Line, Day = Row + 1;
			if (Row < 0 || Story.RowsThere() <= Row || Day == FirstLater || (LastDay <= Row && Day < FirstLater)) { continue; }
			constexpr int32 Ten = 10;
			const bool bTens = Ten <= Day;
			const float Y = static_cast<float>(Line * FStoryArchive::Down) - ViewDown + Off;
			Digit.Colours[0] = Row < LaterFrom ? DayInk : LaterInk;
			const auto DrawDigit = [&](int32 Number, float X)
			{
				(void)FClassicPen::Change(Digit, "SC_" + std::to_string(Number));
				Digit.Matrix.Rows[3] = {X, Y, 0.0f, 1.0f};
				Pen.Draw(List, Digit);
			};
			DrawDigit(Day % Ten, bTens ? DigitAcross : 0.0f);
			if (bTens) { DrawDigit(Day / Ten % Ten, -DigitAcross); }
		}
	}

	void FClassicArchive::DrawCells(FDisplayList& List, float Off)
	{
		for (int32 Line = 0; Line < RowsDrawn; ++Line)
		{
			const int32 Row = Story.ViewRow() + Line;
			for (int32 Column = 0; Column < FStoryArchive::Columns; ++Column)
			{
				const FArchiveCell* const Cell = Story.At(Row, Column);
				if (Cell == nullptr) { continue; }
				const float Down = static_cast<float>(Line * FStoryArchive::Down) + Off;
				if (Cell->bLeadsOn && Story.At(Row + 1, Column) != nullptr)
				{
					DrawLine(List, Column, Down + LinkDown, Down + LinkDown + static_cast<float>(FStoryArchive::Down));
				}
				const bool bOpen = Story.IsOpen(*Cell);
				Sign.SetAnimation(FirstSign + SignOf(bOpen ? Cell->Picture : FStoryArchive::LockedPicture) * 2, 0.0f, nullptr);
				Sign.Colours[0] = bOpen ? BookInks[Cell->Book] : LockedInk;
				Sign.Matrix.Rows[3] = {static_cast<float>(Column * FStoryArchive::Across), Down - ViewDown, 0.0f, 1.0f};
				Pen.Draw(List, Sign);
			}
		}
	}

	void FClassicArchive::Draw(FDisplayList& List)
	{
		if (Phase < EPhase::Clears)
		{
			const FStoryArchive::FSlid& Slid = Story.Shown();
			// The table moves by what its view has yet to come.
			const auto Off = static_cast<float>(Story.ViewRow() * FStoryArchive::Down - Slid.View);
			Cursor.Matrix.Rows[3] = {static_cast<float>(Slid.Across), static_cast<float>(Slid.Down), 0.0f, 1.0f};
			Pen.Draw(List, Ground);
			Pen.Draw(List, Cursor);
			Pen.Draw(List, Over);
			for (int32 Each = 0; Each < Papers; ++Each)
			{
				Paper.Matrix.Rows[3][1] = static_cast<float>(Each) * PaperDown - ViewDown + Off;
				Pen.Draw(List, Paper);
			}
			DrawColumns(List, Off);
			DrawDays(List, Off);
			DrawCells(List, Off);
			if (Name != 0)
			{
				const float Width = std::min(WordsWidth, NameWords.Text.Width);
				Pen.Draw(List, NameWords, WordsX + (NameWidth - Width) * 0.5f, NameY, WordsWidth);
				Pen.Draw(List, Words, WordsX, TextY, WordsWidth);
			}
			if (Rows) { Rows->Draw(List); }
		}
		DrawClassicFade(List, ClassicViews::OverAll, Dark.Colour());
	}
}
