#include "Presentation/Classic/ClassicSavesWindow.h"

#include "Games/ClassicSaves.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Math/SingleFloat.h"
#include "Text/PortLines.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr int32 FirstRepeat = 15, NextRepeat = 4, WingsCome = 180;
		constexpr float RowsApart = 60.0f, StarsApart = 15.0f;
		constexpr std::string_view Frame = "DETA_BASE_00", EmptyFrame = "DETA_NO_00", Star = "DETA_STAR_1_00", StarMissing = "DETA_STAR_2_00",
			CursorPlays = "DETA_SELECT_00", WingsPlay = "BUT_1", WingsOther = "F", WorkSign = "MEDIA_INSTALL";
		constexpr FSpriteColour Rests{0x60, 0x60, 0x60, 0xFF}, Stands{0xFF, 0xFF, 0xFF, 0xFF};
		constexpr uint8 WingsAlpha = 0x88;

		/** Where a place's number, its time and its date stand, and how large they are. */
		constexpr std::array<float, 2> NumberAt{-210.0f, -173.0f}, TimeAt{-50.0f, -178.0f}, DateAt{-60.0f, -153.0f};
		constexpr float NumberSize = 0.75f, SmallSize = 0.6f;
		constexpr int32 HourDigits = 3;
		constexpr std::array<float, 2> BarAt{70.0f, -50.0f};

		constexpr int32 HintToSave = 0x7CB, HintToLoad = 0x7CC, SaysWriting = 0x7C1, SaysWritten = 0x7C2, AsksLeave = 0x7C3, AsksOver = 0x7C4,
			AsksOverBroken = 0x7C5, SaysFailed = 0x7F4;
		constexpr int32 MomentAfter = 3, WorksFade = 15, Whole = 255;
		constexpr std::array<float, 2> WorksAt{300.0f, 175.0f};
		constexpr float WorksSize = 0.8f;
	}

	FClassicSavesList::FClassicSavesList(const FClassicPen& InPen, const FClassicPen& InWings, FGames InGames, int32 StandsOn, bool bInToTheMinute)
		: Pen(InPen), WingsPen(InWings), bToTheMinute(bInToTheMinute), Cursor(InPen.Sprite(CursorPlays, ClassicViews::ArchiveTable))
		, Wings(InWings.Sprite(WingsPlay, ClassicViews::Archive)), Row(StandsOn)
	{
		Wings.Colours[0].A = WingsAlpha;
		CursorDown = static_cast<float>(Row) * RowsApart;
		Tell(std::move(InGames));
	}

	void FClassicSavesList::Tell(FGames InGames)
	{
		Games = std::move(InGames);
		if (Seen < static_cast<int32>(Games.size()) && !Bar)
		{
			Bar = Pen.Sprite(FClassicPen::ScrollBar, ClassicViews::ArchiveTable);
			Bar->Matrix.Rows[3] = {BarAt[0], BarAt[1], 0.0f, 1.0f};
		}
		Lay();
	}

	void FClassicSavesList::Lay()
	{
		First = std::clamp(First, std::max(Row - Seen + 1, 0), Row);
		Places.clear();
		for (int32 Index = First; Index < std::min(First + Seen, static_cast<int32>(Games.size())); ++Index)
		{
			FPlace& Made = Places.emplace_back();
			const FClassicSave* const Game = Games[static_cast<std::size_t>(Index)];
			const float Down = static_cast<float>(Index - First) * RowsApart;
			Made.bGame = Game != nullptr;
			Made.Frame = Pen.Sprite(Made.bGame ? Frame : EmptyFrame, ClassicViews::Archive);
			Made.Frame.Matrix.Rows[3][1] = Down;
			if (Game == nullptr) { continue; }
			for (std::size_t Book = 0; Book < Books; ++Book)
			{
				Made.Stars[Book] = Pen.Sprite(static_cast<int32>(Book) < Game->BooksTold ? Star : StarMissing, ClassicViews::Archive);
				Made.Stars[Book].Matrix.Rows[3] = {static_cast<float>(Book) * StarsApart, Down, 0.0f, 1.0f};
			}
			const auto Write = [&](const std::array<float, 2>& At, float Size, std::string_view Text)
			{
				Made.Figures.emplace_back(Pen, ClassicViews::Archive, std::array{At[0], At[1] + Down}, Size).Set(Text);
			};
			char Number[4], Date[16];
			std::snprintf(Number, sizeof(Number), "%02d", Index + 1);
			const FSaveDate& Of = Game->Saved;
			if (bToTheMinute) { std::snprintf(Date, sizeof(Date), "%02d/%02d %02d:%02d", Of.Day % 100, Of.Month % 100, Of.Hour % 100, Of.Minute % 100); }
			else { std::snprintf(Date, sizeof(Date), "%02d/%02d/%04d", Of.Day % 100, Of.Month % 100, Of.Year % 10000); }
			Write(NumberAt, NumberSize, Number);
			Write(TimeAt, SmallSize, ClassicTimeText(Game->Steps, HourDigits));
			Write(DateAt, SmallSize, Date);
		}
	}

	int32 FClassicSavesList::Step(const FClassicPad& Pad, bool bMayBeEmpty)
	{
		Taken.reset();
		if (Pad.Pressed(EClassicButton::Square)) { FClassicPen::Change(Wings, WingsOther); }
		const int32 Was = Row;
		if (Pad.Repeats(EClassicButton::Up, FirstRepeat, NextRepeat)) { Row = std::max(Row - 1, 0); }
		if (Pad.Repeats(EClassicButton::Down, FirstRepeat, NextRepeat)) { Row = std::min(Row + 1, static_cast<int32>(Games.size()) - 1); }
		if (Pad.Repeats(EClassicButton::Left, FirstRepeat, NextRepeat)) { Row = std::max(Row - Seen, 0); }
		if (Pad.Repeats(EClassicButton::Right, FirstRepeat, NextRepeat)) { Row = std::min(Row + Seen, static_cast<int32>(Games.size()) - 1); }
		if (Row < First || First + Seen <= Row) { Lay(); }
		if (Pad.Pressed(EClassicButton::Take))
		{
			if (!bMayBeEmpty && Games[static_cast<std::size_t>(Row)] == nullptr) { return ClassicSounds::Refuse; }
			Taken = Row;
			return ClassicSounds::Take;
		}
		if (Pad.Pressed(EClassicButton::Cancel))
		{
			Taken = LeftIt;
			return ClassicSounds::Cancel;
		}
		return Row != Was ? ClassicSounds::Move : 0;
	}

	void FClassicSavesList::Draw(FDisplayList& List)
	{
		for (std::size_t Index = 0; Index < Places.size(); ++Index)
		{
			FPlace& Place = Places[Index];
			const FSpriteColour& Colour = static_cast<int32>(Index) == Row - First ? Stands : Rests;
			Place.Frame.Colours[0] = Colour;
			Pen.Draw(List, Place.Frame);
			if (!Place.bGame) { continue; }
			for (FSprite& Each : Place.Stars)
			{
				Each.Colours[0] = Colour;
				Pen.Draw(List, Each);
			}
			for (FClassicFigures& Each : Place.Figures)
			{
				Each.Tint(Colour);
				Each.Draw(List);
			}
		}
		CursorDown += (static_cast<float>(Row - First) * RowsApart - CursorDown) * 0.5f;
		Cursor.Matrix.Rows[3][1] = CursorDown;
		Pen.Draw(List, Cursor);
		if (Bar)
		{
			FClassicPen::PoseShare(*Bar, static_cast<float>(Row) / static_cast<float>(Games.size() - 1));
			Pen.Draw(List, *Bar);
		}
		if (WingsCome < ++Steps) { WingsPen.Draw(List, Wings); }
	}

	FClassicSavesWindow::FClassicSavesWindow(const FClassicPen& InPen, const FClassicPen& InWings, const FClassicSaves& InSaves, EFor InFor, FWrites InWrites)
		: Pen(InPen), Saves(InSaves), For(InFor), Writes(std::move(InWrites)), Latest(InFor == EFor::GoingOn ? InSaves.Latest() : decltype(Latest)())
		, List(InPen, InWings, Games(), InFor == EFor::GoingOn ? 0 : InSaves.Last(), InFor == EFor::GoingOn), Works(InPen.Sprite(WorkSign))
	{
		Works.Matrix = ScaleRotateZXY({WorksSize, WorksSize}, {});
		Works.Matrix.Rows[3] = {WorksAt[0], WorksAt[1], 0.0f, 1.0f};
	}

	FClassicSavesList::FGames FClassicSavesWindow::Games() const
	{
		FClassicSavesList::FGames Found;
		for (const TSavedGame<FClassicSave>& Each : Latest) { Found.push_back(Each.Game); }
		const int32 Listed = For == EFor::GoingOn ? 0 : PlacesListed(Saves, FClassicSaves::OfOriginal, FClassicSaves::Places, For == EFor::Saving);
		for (int32 Place = 0; Place < Listed; ++Place) { Found.push_back(Saves.At(Place)); }
		return Found;
	}

	void FClassicSavesWindow::Enter(EPhase Next)
	{
		Phase = Next;
		Steps = 0;
	}

	void FClassicSavesWindow::Ask(int32 Message)
	{
		Asked.emplace(Pen, Message, FClassicYesNo::EChoice::Yes);
		Enter(EPhase::Asks);
	}

	void FClassicSavesWindow::Say(int32 Message)
	{
		if (Says) { Says->Ask(Message); }
		else { Says.emplace(Pen, Message, true); }
	}

	void FClassicSavesWindow::Take(int32 Which)
	{
		bLeaves = Which == FClassicSavesList::LeftIt;
		if (For != EFor::Saving) { Given = bLeaves ? EAnswer::GivenUp : EAnswer::Done; }
		else if (bLeaves) { Ask(AsksLeave); }
		else if (Saves.At(Which) != nullptr) { Ask(AsksOver); }
		else if (Saves.IsBroken(Which)) { Ask(AsksOverBroken); }
		else { Enter(EPhase::Writes); }
	}

	void FClassicSavesWindow::Hear(FClassicYesNo::EAnswer Answer)
	{
		if (Answer != FClassicYesNo::EAnswer::Yes) { Enter(EPhase::Chooses); }
		else if (bLeaves) { Given = EAnswer::GivenUp; }
		else { Enter(EPhase::Writes); }
	}

	int32 FClassicSavesWindow::Step(const FClassicPad& Pad)
	{
		if (Given != EAnswer::None) { return 0; }
		int32 Sound = 0;
		++Steps;
		if (Hint) { Hint->Step(); }
		if (Says) { Says->Step(); }
		if (Asked) { Sound = Asked->Step(FClassicAsks::Of(Pad)); }
		List.Rest();
		switch (Phase)
		{
		case EPhase::Chooses:
			Sound = List.Step(Pad, For == EFor::Saving);
			if (const std::optional<int32> Which = List.Answer()) { Take(*Which); }
			break;
		case EPhase::Asks:
			if (Asked->Answer() != FClassicYesNo::EAnswer::None) { Hear(Asked->Answer()); }
			break;
		case EPhase::Writes:
			Say(SaysWriting);
			if (!Says->IsWhole()) { break; }
			bWritten = Writes(List.Chosen());
			List.Tell(Games());
			Enter(EPhase::Wrote);
			break;
		case EPhase::Wrote:
			Say(SaysWriting);
			if (MomentAfter <= Steps) { Enter(EPhase::Tells); }
			break;
		case EPhase::Tells:
			Say(bWritten ? SaysWritten : SaysFailed);
			if (Pad.Pressed(EClassicButton::Take) || Pad.Pressed(EClassicButton::Cancel)) { Enter(EPhase::Told); }
			break;
		case EPhase::Told:
			if (Steps < MomentAfter) { break; }
			if (bWritten) { Given = EAnswer::Done; }
			else { Enter(EPhase::Chooses); }
			break;
		}
		if (Asked && Phase != EPhase::Asks && Asked->IsGone()) { Asked.reset(); }
		if (Says && Says->IsGone()) { Says.reset(); }
		if (Hint && Hint->IsGone()) { Hint.reset(); }
		return Sound;
	}

	void FClassicSavesWindow::Draw(FDisplayList& Into)
	{
		if (Given != EAnswer::None) { return; }
		List.Draw(Into);
		if (Phase == EPhase::Chooses)
		{
			if (!Hint) { Hint.emplace(Pen); }
			Hint->Ask(For == EFor::Saving ? HintToSave : For == EFor::Loading ? HintToLoad
				: PortLine::FirstSavedAs + static_cast<int32>(Latest[static_cast<std::size_t>(Place())].As));
		}
		if (Hint) { Hint->Draw(Into); }
		if (Asked) { Asked->Draw(Into); }
		if (Says) { Says->Draw(Into); }
		WorksShown = std::clamp(WorksShown + (Phase == EPhase::Writes || Phase == EPhase::Wrote ? WorksFade : -WorksFade), 0, Whole);
		if (0 < WorksShown && 0 <= Works.Animation)
		{
			Works.Colours[0].A = static_cast<uint8>(WorksShown);
			Pen.Draw(Into, Works);
		}
	}
}
