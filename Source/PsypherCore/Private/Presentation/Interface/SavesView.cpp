#include "Presentation/Interface/SavesView.h"

#include "Formats/RefinedParameters.h"
#include "Simulation/Story/GameSave.h"
#include "Text/PortLines.h"

#include <string>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 View = 0x3D;
		constexpr int32 RowPicture = 0x32C, CursorPicture = 0x32B, BarPicture = 0x32E;
		constexpr int32 FadesIn = 15;
		constexpr int32 HelpWeight = 12;
		/** A place that cannot be chosen. */
		constexpr std::array<uint8, 4> Refused{0x80, 0x80, 0x80, 0xFF};
		/** Where a number past the original's begins, about its row's middle line, and its scale, with two digits and with three. */
		constexpr std::array<float, 2> NumberAt{79.0f, 26.0f};
		constexpr std::array<float, 2> NumberScale{0.84f, 0.64f};
		constexpr float NumberSpace = -1.5f;
		/** The help for each kind, in their order; the buttons, and those of the choice of a cleared game. */
		constexpr std::size_t FirstHelp = 0x2F3;
		constexpr int32 Buttons = 0x325, ButtonsToBegin = 0x326;

		/** How and when a game to go on with was saved. */
		std::string LineOf(const FInterfaceArtwork& Artwork, const TSavedGame<FGameSave>& Saved)
		{
			const auto Line = [&Artwork](int32 Number) { return std::string(Artwork.Line(static_cast<std::size_t>(Number))); };
			return Line(PortLine::FirstSavedAs + static_cast<int32>(Saved.As)) + "   " + Line(DateLine::Of(Saved.Game->Saved));
		}

		namespace Parameter
		{
			constexpr std::size_t ListX = 0x18F0, ListY = 0x18F1, RowHeight = 0x18F3;
		}

		namespace Track
		{
			constexpr int32 Empty = 0, Plate = 3, Number = 6, Story = 7, ToughStory = 8;
			/** The time's digits from the hundreds of hours, the year's, the month's and the day's; the difficulty. */
			constexpr int32 Time = 9, Date = 16, Difficulty = 24;
		}

		void Hold(FSpriteWidget& Row, int32 At, int32 Key)
		{
			Row.ShowTrack(At);
			Row.SetTrackKey(At, Key);
			Row.PauseTrack(At);
		}

		/** A number's last digits on tracks that follow one another. */
		void HoldNumber(FSpriteWidget& Row, int32 First, int32 Digits, int32 Value)
		{
			for (int32 Digit = Digits - 1; 0 <= Digit; --Digit, Value /= 10)
			{
				Hold(Row, First + Digit, Value % 10);
			}
		}
	}

	void TellSavedGame(FSpriteWidget& Row, const FGameSave* Game, int32 Place)
	{
		Row.Restart(RowPicture);
		Row.HideTracks();
		if (Game == nullptr || Game->Frames == 0)
		{
			Hold(Row, Track::Empty, 0);
			return;
		}
		const bool bTough = Game->bTough();
		Hold(Row, Track::Plate, bTough ? 1 : 0);
		if (Place < ISavePlaces::OfOriginal) { Hold(Row, Track::Number, Place); }
		Hold(Row, Track::Story, bTough ? 0 : Game->Parts());
		Hold(Row, Track::ToughStory, bTough ? Game->Parts() : 0);

		constexpr uint64 FramesASecond = 60;
		const int32 Seconds = static_cast<int32>(Game->Frames / FramesASecond);
		HoldNumber(Row, Track::Time, 3, Seconds / 3600);
		HoldNumber(Row, Track::Time + 3, 2, Seconds / 60 % 60);
		HoldNumber(Row, Track::Time + 5, 2, Seconds % 60);
		HoldNumber(Row, Track::Date, 4, Game->Saved.Year);
		HoldNumber(Row, Track::Date + 4, 2, Game->Saved.Month);
		HoldNumber(Row, Track::Date + 6, 2, Game->Saved.Day);
		Hold(Row, Track::Difficulty, static_cast<int32>(Game->Difficulty));
	}

	FSavesView::FSavesView(const FInterfaceArtwork& InArtwork, const FSpriteSheet& Sheet, const FRefinedParameters& Parameters)
		: Artwork(InArtwork), Lines([&]() -> FWidget&
		{
			Root.Carry<FSpriteWidget>(Sheet, 0);
			return Root.Carry<FWidget>();
		}()), Bar([&]() -> FSpriteWidget&
		{
			for (std::size_t Row = 0; Row < Rows.size(); ++Row)
			{
				Rows[Row] = &Lines.Carry<FSpriteWidget>(Artwork, RowPicture);
				Rows[Row]->Position[1] = static_cast<float>(Row) * Parameters.Float(Parameter::RowHeight);
				Numbers[Row] = &Rows[Row]->Carry<FTextWidget>(Artwork, EGameFont::C);
				Numbers[Row]->Position = NumberAt;
				Numbers[Row]->Down = ETextAlignment::Centre;
				Numbers[Row]->LetterSpace = NumberSpace;
			}
			return Lines.Carry<FSpriteWidget>(Artwork, BarPicture);
		}()), Cursor(Lines.Carry<FSpriteWidget>(Artwork, CursorPicture))
	{
		Root.View = View;
		Lines.Position = {Parameters.Float(Parameter::ListX), Parameters.Float(Parameter::ListY)};
		Lines.Colour.FadeAlphaTo(0, 0);
	}

	void FSavesView::Follow(const FSavesScreen& Screen, const FRefinedParameters& Parameters, FFootHelp& Foot, FKeyLine& Keys)
	{
		if (Screen.ListShown() && !bListUp)
		{
			bListUp = true;
			Lines.Colour.FadeAlphaTo(0xFF, static_cast<int32>(FSavesScreen::ComesIn));
		}
		const bool bToBegin = Screen.Kind() == FSavesScreen::EKind::Cleared, bLatest = Screen.Kind() == FSavesScreen::EKind::Latest;
		if (Screen.Top() != Top || Screen.Reads() != Read)
		{
			Top = Screen.Top();
			Read = Screen.Reads();
			for (int32 Row = 0; Row < FSavesScreen::Rows; ++Row)
			{
				FSpriteWidget& Told = *Rows[static_cast<std::size_t>(Row)];
				const FGameSave* const Game = Screen.GameAt(Top + Row);
				TellSavedGame(Told, Game, Top + Row);
				FTextWidget& Number = *Numbers[static_cast<std::size_t>(Row)];
				Number.bHidden = Top + Row < ISavePlaces::OfOriginal || Game == nullptr || Game->Frames == 0;
				Number.SetText(std::to_string(Top + Row + 1));
				Number.SetScale(NumberScale[Top + Row + 1 < 100 ? 0 : 1]);
				Told.bHidden = Screen.Count() <= Top + Row;
				Told.Colour.FadeTo(bToBegin && !Screen.CanTake(Top + Row) ? Refused : std::array<uint8, 4>{0xFF, 0xFF, 0xFF, 0xFF}, 0);
			}
			const int32 Below = Screen.Count() - FSavesScreen::Rows;
			Bar.bHidden = (bToBegin && Screen.Count() <= ISavePlaces::OfOriginal) || Below <= 0;
			Bar.StandAt(Below <= 0 ? 0.0f : static_cast<float>(Top) / static_cast<float>(Below));
			Bar.PauseTracks();
			Bar.ShowTrack(1, false);
		}
		Cursor.Position[1] = static_cast<float>(Screen.Choice() - Top) * Parameters.Float(Parameter::RowHeight);
		const FGameSave* Game = Screen.GameAt(Screen.Choice());
		const bool bTough = Game != nullptr && Game->bTough();
		Cursor.ShowTrack(0, !bTough);
		Cursor.ShowTrack(1, bTough);
		if (Screen.Chooses())
		{
			if (bLatest) { Foot.Tell(LineOf(Artwork, Screen.LatestAt(Screen.Choice())), HelpWeight, Parameters); }
			else { Foot.Tell(Artwork.Line(FirstHelp + static_cast<std::size_t>(Screen.Kind())), HelpWeight, Parameters); }
			Keys.Tell(bToBegin || bLatest ? ButtonsToBegin : Buttons, Parameters);
		}
	}

	void FSavesView::Leave()
	{
		if (!bLeaves)
		{
			bLeaves = true;
			Root.Colour.FadeAlphaTo(0, FadesIn);
		}
	}
}
