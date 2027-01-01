#include "Presentation/Classic/ClassicPause.h"

#include "Presentation/RefinedViews.h"
#include "Simulation/Classic/ClassicPad.h"

#include <string>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr uint32 View = ClassicViews::Archive;
		constexpr std::string_view FrameOpens = "LIST_FRAME_1_00", FrameStands = "LIST_FRAME_2_00", FrameCloses = "LIST_FRAME_3_00";
		constexpr int32 OpensSound = 0x149, ClosesSound = 0x14A, DarkSteps = 20;
		constexpr std::array<uint8, 4> Black{0, 0, 0, 255}, Clear{0, 0, 0, 0};

		/** What is asked before a row does what it is for, and after a game was saved. */
		constexpr int32 AsksAgain = 0x47B, AsksBase = 0x47C, AsksSave = 0x47F, AsksSaveInRoom = 0x481, AsksOn = 0x7FB;
		/** What is said of the rows; and of them while how she stands is shown by one button only. */
		constexpr int32 FirstHint = 0x7FC, WithOneButton = 6, OtherShows = 8;

		/** The steps a row that can be chosen still stands as the menu closes. */
		constexpr int32 RowWaits = 15;

		std::string RowPlays(std::size_t Number, char Which)
		{
			// The second row's name for the wide screen is short of a figure.
			constexpr std::size_t Odd = 1;
			return std::string("LIST_") + static_cast<char>('A' + Number) + Which + (Number == Odd && Which == '8' ? "_0" : "_00");
		}

		bool IsMarked(const FSprite& Sprite) { return (Sprite.Flags & SpriteFlags::Marked) != 0; }
	}

	FClassicPause::FRow::FRow(const FClassicPen& Pen, std::size_t InNumber, bool bInShut)
		: Sprite(Pen.Sprite(RowPlays(InNumber, '1'), View)), bShut(bInShut), Number(InNumber)
	{
	}

	bool FClassicPause::FRow::Plays(char Which)
	{
		(void)FClassicPen::Change(Sprite, RowPlays(Number, Which));
		return IsMarked(Sprite);
	}

	void FClassicPause::FRow::Leave()
	{
		Phase = EPhase::Waits;
		Waited = 0;
	}

	void FClassicPause::FRow::Step()
	{
		constexpr char Comes = '1', Rests = '2', Goes = '3', Turns = '4', Stands = '5', Taken = '6', TurnsBack = '7', Shut = '8', ShutGoes = '9';
		switch (Phase)
		{
		case EPhase::Comes:
			if (!Plays(Comes)) { break; }
			Phase = bShut ? EPhase::ShowsShut : EPhase::Rests;
			if (!bShut) { break; }
			[[fallthrough]];
		case EPhase::ShowsShut:
			if (Plays(Shut)) { Phase = EPhase::Rests; }
			break;
		case EPhase::Rests:
			(void)Plays(bShut ? Shut : Rests);
			if (!bShut && bChosen) { Phase = EPhase::Turns; }
			break;
		case EPhase::Turns:
			if (!Plays(Turns)) { break; }
			Phase = EPhase::Stands;
			[[fallthrough]];
		case EPhase::Stands:
			(void)Plays(Stands);
			if (bTaken) { Phase = EPhase::Taken; }
			if (!bChosen) { Phase = EPhase::TurnsBack; }
			break;
		case EPhase::Taken:
			(void)Plays(Taken);
			if (!bTaken) { Phase = EPhase::Stands; }
			if (!bChosen) { Phase = EPhase::TurnsBack; }
			break;
		case EPhase::TurnsBack:
			if (Plays(TurnsBack)) { Phase = EPhase::Rests; }
			break;
		case EPhase::Waits:
		{
			const bool bMarked = Plays(bShut ? ShutGoes : Rests);
			if (bShut ? !bMarked : ++Waited <= RowWaits) { break; }
			Phase = EPhase::Goes;
			[[fallthrough]];
		}
		case EPhase::Goes:
			if (Plays(Goes)) { Phase = EPhase::Gone; }
			break;
		case EPhase::Gone: break;
		}
	}

	FClassicPause::FClassicPause(const FClassicPauseParts& InParts, const FWhere& InWhere)
		: Parts(InParts), Where(InWhere), Frame(InParts.Pen.Sprite(FrameOpens, View))
		, Rows{FRow{InParts.Pen, 0, InWhere.bNoAgain}, FRow{InParts.Pen, 1, InWhere.bNoBase}, FRow{InParts.Pen, 2, false},
			FRow{InParts.Pen, 3, InWhere.bNoArchive}, FRow{InParts.Pen, 4, InWhere.bNoSave}, FRow{InParts.Pen, 5, false}}
		, Hint(InParts.Pen)
	{
		Play(OpensSound);
	}

	void FClassicPause::Play(int32 Sound) const
	{
		if (Sound != 0) { Parts.Plays(Sound); }
	}

	void FClassicPause::StandOn(int32 Which)
	{
		Row = Which;
		for (std::size_t Each = 0; Each < Rows.size(); ++Each)
		{
			Rows[Each].bChosen = static_cast<int32>(Each) == Row;
			Rows[Each].bTaken = Rows[Each].bTaken && Rows[Each].bChosen;
		}
	}

	void FClassicPause::Ask(int32 Message, EPhase Next)
	{
		Asked.emplace(Parts.Pen, Message, FClassicYesNo::EChoice::Yes);
		Enter(Next);
	}

	void FClassicPause::Close(EEnd How)
	{
		Given = How;
		Play(ClosesSound);
		for (FRow& Each : Rows) { Each.Leave(); }
		Enter(EPhase::Closes);
	}

	void FClassicPause::Take()
	{
		Play(ClassicSounds::Take);
		Rows[static_cast<std::size_t>(Row)].bTaken = true;
		switch (Chosen())
		{
		case ERow::Again: return Ask(AsksAgain, EPhase::Asks);
		case ERow::Base: return Ask(AsksBase, EPhase::Asks);
		case ERow::Save: return Ask(Where.bRoom ? AsksSaveInRoom : AsksSave, EPhase::Asks);
		case ERow::Texts:
			Reads.emplace(Parts.Pen, Parts.Flags);
			return Enter(EPhase::Texts);
		case ERow::Options:
			Sets.emplace(Parts.Pen, Parts.Flags, Parts.Options, Where.Book, Parts.Port);
			return Enter(EPhase::Options);
		case ERow::Archive:
			Dark.To(Black, DarkSteps);
			return Enter(EPhase::Darkens);
		}
	}

	void FClassicPause::Choose(const FClassicPad& Pad)
	{
		const auto Go = [this](int32 Way)
		{
			constexpr int32 Count = static_cast<int32>(RowCount);
			Play(ClassicSounds::Move);
			int32 To = Row;
			do { To = (To + Way + Count) % Count; }
			while (Rows[static_cast<std::size_t>(To)].bShut);
			StandOn(To);
		};
		if (Pad.Pressed(EClassicButton::Up)) { Go(-1); }
		if (Pad.Pressed(EClassicButton::Down)) { Go(1); }
		if (Pad.Pressed(EClassicButton::Cancel) || Pad.Pressed(EClassicButton::Options)) { Close(EEnd::GoesOn); }
		else if (Pad.Pressed(EClassicButton::Take)) { Take(); }
		else if (Pad.Pressed(EClassicButton::Stats) || Pad.Pressed(EClassicButton::StatsToo))
		{
			Tells = Parts.MakesBoard();
			if (Tells != nullptr) { Enter(EPhase::Board); }
		}
	}

	void FClassicPause::Hear(FClassicYesNo::EAnswer Answer)
	{
		if (Answer == FClassicYesNo::EAnswer::None) { return; }
		const bool bYes = Answer == FClassicYesNo::EAnswer::Yes;
		if (Phase == EPhase::AsksOn) { return Close(Answer == FClassicYesNo::EAnswer::No ? EEnd::Leaves : EEnd::GoesOn); }
		Rows[static_cast<std::size_t>(Row)].bTaken = false;
		if (Chosen() != ERow::Save)
		{
			if (bYes) { Close(Chosen() == ERow::Again ? EEnd::Again : EEnd::Base); }
			else { Enter(EPhase::Chooses); }
			return;
		}
		if (!bYes) { return Ask(AsksOn, EPhase::AsksOn); }
		Saves.emplace(Parts.Pen, Parts.Wings, Parts.Saves, FClassicSavesWindow::EFor::Saving, Parts.Writes);
		Enter(EPhase::Saves);
	}

	void FClassicPause::Step(const FClassicPad& Pad)
	{
		Dark.Step(false);
		Hint.Step();
		if (Asked)
		{
			Play(Asked->Step(FClassicAsks::Of(Pad)));
			if (Phase != EPhase::Asks && Phase != EPhase::AsksOn && Asked->IsGone()) { Asked.reset(); }
		}
		switch (Phase)
		{
		case EPhase::Opens:
			if (!IsMarked(Frame)) { break; }
			StandOn(!Where.bNoAgain ? 0 : static_cast<int32>(Where.bNoSave ? ERow::Options : ERow::Save));
			Enter(EPhase::Chooses);
			break;
		case EPhase::Chooses:
			(void)FClassicPen::Change(Frame, FrameStands);
			Choose(Pad);
			break;
		case EPhase::Asks:
		case EPhase::AsksOn: Hear(Asked->Answer()); break;
		case EPhase::Options:
			Play(Sets->Step(Pad));
			if (!Sets->IsOver()) { break; }
			Sets.reset();
			Enter(EPhase::Chooses);
			break;
		case EPhase::Texts:
			if (const int32 Sound = Reads->Step(Pad); Parts.Options.Port.Mends(EPortFix::ArchiveSounds)) { Play(Sound); }
			if (!Reads->IsOver()) { break; }
			Reads.reset();
			Enter(EPhase::Chooses);
			break;
		case EPhase::Darkens:
			if (!Dark.Over()) { break; }
			Parts.TellsStory();
			Table.emplace(Parts.Pen, Parts.Story, Parts.Options.Port.Mends(EPortFix::ArchiveSounds));
			Enter(EPhase::Archive);
			break;
		case EPhase::Archive:
			Play(Table->Step(Pad));
			if (Table->IsOpen()) { break; }
			Table.reset();
			if (Parts.Story.bAsked)
			{
				Given = EEnd::PlaysScene;
				Enter(EPhase::Over);
				break;
			}
			Dark.To(Clear, DarkSteps);
			Enter(EPhase::Clears);
			break;
		case EPhase::Clears:
			if (Dark.Over()) { Enter(EPhase::Chooses); }
			break;
		case EPhase::Saves:
			Play(Saves->Step(Pad));
			if (Saves->Answer() == FClassicSavesWindow::EAnswer::None) { break; }
			Saves.reset();
			Ask(AsksOn, EPhase::AsksOn);
			break;
		case EPhase::Board:
			Tells->Step(Pad);
			if (!Tells->IsGone()) { break; }
			Tells.reset();
			Enter(EPhase::Chooses);
			break;
		case EPhase::Closes:
		{
			(void)FClassicPen::Change(Frame, FrameCloses);
			bool bGone = IsMarked(Frame);
			for (const FRow& Each : Rows) { bGone = bGone && Each.IsGone(); }
			if (bGone) { Enter(EPhase::Over); }
			break;
		}
		case EPhase::Over: break;
		}
		for (FRow& Each : Rows) { Each.Step(); }
	}

	int32 FClassicPause::Says() const
	{
		return FirstHint + Row + (OtherShows <= Parts.Flags.Word(ClassicWord::StatsButton) ? WithOneButton : 0);
	}

	void FClassicPause::Draw(FDisplayList& List)
	{
		if (Phase == EPhase::Over) { return; }
		if (Tells != nullptr)
		{
			Tells->Draw(List);
			Hint.Draw(List);
			return;
		}
		// It comes from the edge of what is seen, however wide.
		const FClassicPlacing AtEdge{.View = std::nullopt, .Off = {-GaugesBeside(List.Screen.Shown, EHudArea::Screen), 0.0f}};
		const FClassicPen Side = Parts.Pen.PlacedBy(AtEdge);
		Side.Draw(List, Frame);
		for (FRow& Each : Rows)
		{
			if (!Each.IsGone()) { Side.Draw(List, Each.Sprite); }
		}
		if (Phase == EPhase::Chooses) { Hint.Ask(Says()); }
		Hint.Draw(List);
		if (Asked) { Asked->Draw(List); }
		if (Sets) { Sets->Draw(List); }
		if (Reads) { Reads->Draw(List); }
		if (Saves) { Saves->Draw(List); }
		if (Phase == EPhase::Archive && Table) { Table->Draw(List); }
		else if (Phase == EPhase::Darkens || Phase == EPhase::Archive || Phase == EPhase::Clears) { DrawClassicFade(List, ClassicViews::OverAll, Dark.Colour()); }
	}
}
