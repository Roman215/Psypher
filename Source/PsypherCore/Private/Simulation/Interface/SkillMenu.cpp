#include "Simulation/Interface/SkillMenu.h"

#include "Formats/RefinedParameters.h"
#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Math/EasedProgress.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Player/Skills.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		/** Its pages, by the second level of its running step. */
		constexpr uint16 SkillsPage = 0, ShortcutsPage = 2;
		/** The shortcuts' page's steps, by the third level: its list, the way back to the skills, the chooser. */
		constexpr uint16 ListStep = 0, BackStep = 1, ChooserStep = 2;
		/** The chooser's steps, by the fourth level: choosing, closing with a way taken, closing with none. */
		constexpr uint16 Choosing = 0, WayTaken = 1, NoWay = 2;
		/** The most rows the shortcuts' wheel shows, the most shortcuts, and the first four, which are never let go;
		 * the ways those four are always called by. */
		constexpr int32 MostShortcutRows = 10, MostShortcuts = 20, FixedShortcuts = 4;
		constexpr std::array<int32, 4> FixedInputs{0x53, 0x56, 0x55, 0x54};
		/** How far the shortcuts' chosen row parts those after it. */
		constexpr float ShortcutParting = -2.8f;
		/** The frames the chooser fades in and out over. */
		constexpr int32 ChooserFrames = 10;
		/** A row's turn, in its own ten-thousandths. */
		constexpr int32 WholeRow = 10000;
		/** The most rows its wheel's window shows. */
		constexpr int32 MostRows = 6;
		/** The frames its backdrop and its bar fade over as it opens, those all of it fade over as it closes, and the
		 * frames its closing takes. */
		constexpr int32 BackdropFrames = 15, BarFrames = 30, ClosingFades = 15, ClosingFrames = 16;
		/** The frames a page brings its wheel to the full. */
		constexpr int32 PageFrames = 5;
		constexpr FColourFade::FColour White{0xFF, 0xFF, 0xFF, 0xFF}, Clear{0, 0, 0, 0}, Dimmed{0x90, 0x90, 0x90, 0xFF};
		constexpr FColourFade::FColour Unseen{0xFF, 0xFF, 0xFF, 0};

		namespace Parameter
		{
			/** ABILITY: the wheel's centre and its reach each way, its first angle and the step between its slots; how
			 * its rows come in (their frames, easing in and out, the wait after the first, the angle they come from);
			 * how it turns (its speed's most and gain, and how far from a row's end it gathers speed and brakes). */
			constexpr std::size_t Centre = 1623, Reach = 1625, FirstAngle = 1627, AngleStep = 1628;
			constexpr std::size_t ComeFrames = 1629, ComeEaseIn = 1630, ComeEaseOut = 1631, ComeWait = 1632;
			constexpr std::size_t ComeFrom = 1633;
			constexpr std::size_t MostSpeed = 1766, SpeedGain = 1767, Gathers = 1768, Brakes = 1769;
			/** ABILITY: the shortcuts' wheel alike (its frames, easing, wait and angle as its rows come in; its centre,
			 * reach, first angle and step). */
			constexpr std::size_t ShortcutComeFrames = 1634, ShortcutComeEaseIn = 1635, ShortcutComeEaseOut = 1636;
			constexpr std::size_t ShortcutComeWait = 1637, ShortcutComeFrom = 1638;
			constexpr std::size_t ShortcutCentre = 1646, ShortcutReach = 1648, ShortcutFirstAngle = 1650;
			constexpr std::size_t ShortcutAngleStep = 1651;
		}

		int32 Wrapped(int32 Index, int32 Count)
		{
			return ((Index % Count) + Count) % Count;
		}
	}

	void FColourFade::Start(const FColour& To, int32 Over)
	{
		Target = To;
		Frames = Over;
		if (Over == 0)
		{
			Colour = To;
		}
	}

	void FColourFade::Step()
	{
		if (Frames == 0)
		{
			return;
		}
		for (std::size_t Part = 0; Part < Colour.size(); ++Part)
		{
			const int32 Left = static_cast<int32>(Target[Part]) - static_cast<int32>(Colour[Part]);
			Colour[Part] = static_cast<uint8>(Colour[Part] + Left / Frames);
		}
		--Frames;
	}

	void FSkillWheel::Make(int32 InCount, int32 InMostRows, const FWheelShape& InShape, const FWheelReel& InReel)
	{
		EntryCount = std::max(InCount, 1);
		MostRowCount = InMostRows;
		RowCount = std::min(InMostRows, EntryCount);
		Shape = InShape;
		Reel = InReel;
		Window.assign(static_cast<std::size_t>(RowCount), FRow{});
		// A slot more than the rows at either end, for the row that comes in and the one that leaves.
		Curve.assign(static_cast<std::size_t>(RowCount + 2), FSlot{});
		Left.reset();
		Chosen = WindowTop = 0;
		Motion = EMotion::Still;
		Pending = Offset = Speed = 0;
		Held = -1;
		Refresh();
	}

	void FSkillWheel::Resize(int32 InCount)
	{
		EntryCount = InCount;
		RowCount = std::min(MostRowCount, InCount);
	}

	void FSkillWheel::AddRow(int32 Entry)
	{
		Window.push_back(FRow{Entry});
		Curve.push_back(FSlot{});
	}

	void FSkillWheel::RemoveRow(int32 Row)
	{
		if (Row < 0 || static_cast<int32>(Window.size()) <= Row)
		{
			return;
		}
		Window.erase(Window.begin() + Row);
		if (!Curve.empty())
		{
			Curve.pop_back();
		}
	}

	void FSkillWheel::Restore(int32 SavedTop, int32 SavedRow)
	{
		WindowTop = std::min(SavedTop, EntryCount - 1);
		Select(WindowTop + SavedRow, true);
		Refresh();
	}

	int32 FSkillWheel::Shown() const
	{
		const int32 Row = Chosen - WindowTop;
		return Row < 0 ? Row + EntryCount : Row;
	}

	void FSkillWheel::Select(int32 Index, bool bHeldToEnds)
	{
		Chosen = bHeldToEnds ? std::clamp(Index, 0, EntryCount - 1) : Wrapped(Index, EntryCount);
		const int32 Was = WindowTop;
		if (RowCount < 2)
		{
			WindowTop = Chosen;
		}
		else
		{
			const int32 Lowest = WindowTop + Margin, Highest = WindowTop + RowCount - 1 - Margin;
			if (Highest < Chosen)
			{
				WindowTop += Chosen - Highest;
			}
			else if (Chosen < Lowest)
			{
				WindowTop += Chosen - Lowest;
			}
			WindowTop = std::clamp(WindowTop, 0, std::max(0, EntryCount - RowCount));
		}
		if (WindowTop != Was)
		{
			Refresh();
		}
	}

	bool FSkillWheel::Next()
	{
		if (EntryCount < 2)
		{
			Select(0);
			return false;
		}
		Select(Chosen + 1 > EntryCount - 1 ? 0 : Chosen + 1);
		return true;
	}

	bool FSkillWheel::Previous()
	{
		if (EntryCount < 2)
		{
			Select(0);
			return false;
		}
		Select(Chosen - 1 < 0 ? EntryCount - 1 : Chosen - 1);
		return true;
	}

	bool FSkillWheel::InWindow(int32 Row) const
	{
		// Toward an end of the entries the choice moves without the window.
		const int32 Moved = Row - Shown();
		if (Moved < 0 && Chosen + Moved < Margin)
		{
			return true;
		}
		if (0 < Moved && EntryCount - 1 - Margin < Chosen + Moved)
		{
			return true;
		}
		return Margin <= Row && Row < RowCount - Margin;
	}

	void FSkillWheel::PageDown()
	{
		const int32 Row = Shown();
		if (Row + 1 == RowCount)
		{
			Next();
			return;
		}
		WindowTop = std::clamp(WindowTop + RowCount, 0, EntryCount - 1);
		Select(Row + WindowTop, true);
		Refresh();
	}

	void FSkillWheel::PageUp()
	{
		int32 Row = Shown();
		if (Row == 0)
		{
			Previous();
			return;
		}
		const int32 Above = WindowTop - RowCount;
		WindowTop = Above < 0 ? 0 : std::min(Above, std::max(0, EntryCount - RowCount));
		if (Chosen < RowCount)
		{
			Row = 0;
		}
		Select(Row + WindowTop, true);
		Refresh();
	}

	void FSkillWheel::Refresh()
	{
		for (std::size_t Index = 0; Index < Window.size(); ++Index)
		{
			Window[Index].Entry = Wrapped(static_cast<int32>(Index) + WindowTop, EntryCount);
		}
		// The row that leaves, made anew while the wheel turns: the one just above the window turning down, below it
		// turning up. The rows' parts move with the entries.
		Left.reset();
		if ((Motion != EMotion::Down && Motion != EMotion::Up) || Window.empty())
		{
			return;
		}
		const bool bDown = Motion == EMotion::Down;
		if (bLeavingRow)
		{
			Left = FRow{Wrapped(bDown ? Window.front().Entry - 1 : Window.back().Entry + 1, EntryCount)};
		}
		if (bDown)
		{
			for (std::size_t Index = 0; Index + 1 < Window.size(); ++Index)
			{
				Window[Index].Parting = Window[Index + 1].Parting;
			}
			return;
		}
		for (std::size_t Index = Window.size() - 1; 0 < Index; --Index)
		{
			Window[Index].Parting = Window[Index - 1].Parting;
		}
		Window.front().Parting = 0.0f;
	}

	bool FSkillWheel::Turn(bool bUp, bool bDown, bool bRight, bool bLeft, bool bAgain)
	{
		const EMotion Began = Motion;
		switch (Motion)
		{
		case EMotion::Still:
			if (bUp)
			{
				Pending = std::min(Pending + 1, 2);
			}
			else if (bDown)
			{
				Pending = std::max(Pending - 1, -2);
			}
			else if (bRight)
			{
				Motion = EMotion::PageDown;
			}
			else if (bLeft)
			{
				Motion = EMotion::PageUp;
			}
			// What stays in the window is chosen at once; else the wheel turns.
			while (Pending != 0)
			{
				const int32 Row = Shown();
				if (Pending < 0)
				{
					if (!InWindow(Row + 1))
					{
						Motion = EMotion::Down;
						break;
					}
					++Pending;
					Next();
				}
				else
				{
					if (!InWindow(Row - 1))
					{
						Motion = EMotion::Up;
						break;
					}
					--Pending;
					Previous();
				}
			}
			if (Motion == EMotion::Still)
			{
				Offset = Speed = 0;
			}
			break;
		case EMotion::Up:
			if (bAgain)
			{
				Offset -= WholeRow;
				Previous();
				--Pending;
			}
			else if (bUp)
			{
				Pending = std::min(Pending + 1, 3);
			}
			if (Pending == 0 && -Reel.Gathers <= Offset)
			{
				// Braked to come to rest at the row's end.
				if (-Reel.Brakes < Offset)
				{
					const float Away = static_cast<float>(std::abs(Offset));
					Speed += 1.1920929e-07f <= Away
						? static_cast<int32>(static_cast<float>(Speed) * static_cast<float>(Speed) / (Away * -2.0f)) : 0;
				}
			}
			else
			{
				Speed = std::min(Speed + Reel.Gain, Reel.MostSpeed);
			}
			Speed = std::max(Speed, 100);
			break;
		case EMotion::Down:
			if (bAgain)
			{
				Offset += WholeRow;
				Next();
				++Pending;
			}
			else if (bDown)
			{
				Pending = std::max(Pending - 1, -3);
			}
			if (Pending != 0 || Reel.Gathers < Offset)
			{
				Speed = static_cast<int32>(std::max(static_cast<float>(Speed) - static_cast<float>(Reel.Gain),
					-static_cast<float>(Reel.MostSpeed)));
			}
			else if (Offset < Reel.Brakes)
			{
				const float Away = static_cast<float>(std::abs(Offset));
				Speed -= 1.1920929e-07f <= Away
					? static_cast<int32>(static_cast<float>(Speed) * static_cast<float>(Speed) / (Away * -2.0f)) : 0;
			}
			Speed = std::min(Speed, -100);
			break;
		case EMotion::PageDown:
			PageDown();
			Motion = EMotion::Still;
			break;
		case EMotion::PageUp:
			PageUp();
			Motion = EMotion::Still;
			break;
		}
		const EMotion Turned = Motion;
		const int32 Was = Offset;
		Offset += Speed;
		// Across a row's end it comes to rest, unless more rows are asked for.
		if ((Was < 0 && 0 <= Offset) || (0 < Was && Offset < 1))
		{
			Motion = EMotion::Still;
			if (Pending == 0)
			{
				Offset = Speed = 0;
			}
		}
		const float SlotOffset = static_cast<float>(Offset) / static_cast<float>(WholeRow) * Shape.Step;
		for (FSlot& Slot : Curve)
		{
			Slot.Offset = SlotOffset;
		}
		return Turned != EMotion::Still && Began != Turned;
	}

	void FSkillWheel::Open(const FWheelOpening& InOpening)
	{
		Opened = InOpening;
		for (FSlot& Slot : Curve)
		{
			Slot.From = Opened.From;
			Slot.To = 0.0f;
		}
	}

	bool FSkillWheel::Opening(int32 Age)
	{
		// The first slot comes in at once, the rest after the wait.
		int32 Start = 0;
		for (FSlot& Slot : Curve)
		{
			const float Progress = Simulation::EasedProgress(static_cast<float>(Age), static_cast<float>(Start),
				static_cast<float>(Start + Opened.Frames), static_cast<float>(Opened.EaseIn),
				static_cast<float>(Opened.EaseOut));
			Slot.Offset = Progress * Slot.To + (1.0f - Progress) * Slot.From;
			Start = Opened.Wait;
		}
		return Opened.Wait + Opened.Frames <= Age;
	}

	void FSkillWheel::Place(bool bInUse)
	{
		// While it turns, the slots at its ends fade as the rows come and go; else those two are bare.
		const float Share = std::abs(static_cast<float>(Offset) / static_cast<float>(WholeRow));
		const float Going = 1.0f < Share ? 255.0f : Share * 255.0f;
		const float Coming = 255.0f - Going;
		const int32 Last = static_cast<int32>(Curve.size()) - 1;
		float Angle = Shape.First;
		for (int32 Index = 0; Index <= Last; ++Index)
		{
			FSlot& Slot = Curve[static_cast<std::size_t>(Index)];
			Slot.Angle = Angle + Slot.Offset;
			if (Offset == 0)
			{
				Slot.Alpha = Index == 0 || Index == Last ? 0.0f : 255.0f;
			}
			else if (Offset < 0)
			{
				if (Index == 1)
				{
					Slot.Alpha = Coming;
				}
				else if (Index == 0)
				{
					Slot.Alpha = 0.0f;
				}
				else if (Index == Last)
				{
					Slot.Alpha = Going;
				}
			}
			else if (Index == Last || Index == Last - 1)
			{
				Slot.Alpha = Coming;
			}
			else if (Index == 0)
			{
				Slot.Alpha = Going;
			}
			Angle += Shape.Step;
		}
		const auto PlaceAt = [this](float Degrees)
		{
			const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(), Degrees * 0.017453292f);
			return std::array<float, 2>{Shape.Reach[0] * Way[0] + Shape.Centre[0], Shape.Reach[1] * Way[1] + Shape.Centre[1]};
		};
		// Each row stands a slot on, parted from the rows before it by their parts.
		const int32 ChosenRow = Marked();
		float Parted = 0.0f;
		for (std::size_t Index = 0; Index < Window.size(); ++Index)
		{
			FRow& Row = Window[Index];
			const float Toward = !bEmpty && bInUse && static_cast<int32>(Index) == ChosenRow ? Shape.Parting : 0.0f;
			Row.Parting += (Toward - Row.Parting) * 0.25f;
			if (Curve.size() <= Index + 1)
			{
				break;
			}
			const FSlot& Slot = Curve[Index + 1];
			Row.Place = PlaceAt(Slot.Angle + Parted);
			Row.Alpha = static_cast<uint8>(static_cast<int32>(Slot.Alpha) & 0xFF);
			Parted += Row.Parting;
		}
		if (Offset != 0 && Left)
		{
			const FSlot& Slot = Offset < 0 ? Curve.back() : Curve.front();
			Left->Place = PlaceAt(Slot.Angle);
			Left->Alpha = static_cast<uint8>(static_cast<int32>(Slot.Alpha) & 0xFF);
		}
	}

	int32 FShortcutChooser::Input(int32 Way) const
	{
		return static_cast<int32>(ELogicalInput::FirstSkillCall) + (bFirstTen ? 0 : Ways) + Way;
	}

	bool FShortcutChooser::Taken(int32 Way, const std::vector<FSkillShortcut>& Bound) const
	{
		const int32 Called = Input(Way);
		return std::any_of(Bound.begin(), Bound.end(),
			[this, Called](const FSkillShortcut& Shortcut) { return Shortcut.Input == Called && Shortcut.bAirOnly == bAirOnly; });
	}

	void FShortcutChooser::Up()
	{
		const int32 Above = Choice - Columns;
		Choice = Above < 0 ? Above + Ways : Above;
	}

	void FShortcutChooser::Down()
	{
		// Past the last row, the first row's way of the same column.
		const int32 Below = Choice + Columns;
		Choice = Ways - 1 < Below ? Below % Columns : Below;
	}

	void FShortcutChooser::Next()
	{
		Choice = Ways - 1 < Choice + 1 ? 0 : Choice + 1;
	}

	void FShortcutChooser::Previous()
	{
		Choice = Choice - 1 < 0 ? Ways - 1 : Choice - 1;
	}

	int32 FSkillMenu::Help() const
	{
		const FSkillMenuEntry* Entry = Running() && Sequence.Steps()[1] == SkillsPage ? ChosenEntry() : nullptr;
		return Entry != nullptr && Entry->Record != nullptr ? Entry->Record->MenuHelp : -1;
	}

	const FSkillMenuEntry* FSkillMenu::ChosenEntry() const
	{
		if (!Skills)
		{
			return nullptr;
		}
		const int32 Choice = Skills->Choice();
		return 0 <= Choice && Choice < static_cast<int32>(Shown.size()) ? &Shown[static_cast<std::size_t>(Choice)] : nullptr;
	}

	void FSkillMenu::Make(FScreenFrame& Frame)
	{
		FRefinedPlayer& Player = Frame.Player;
		Shown.clear();
		Skills.reset();
		States.clear();
		Bound.clear();
		Shortcuts.reset();
		Ways.reset();
		if (static_cast<uint32>(Player.Character) >= 5u)
		{
			return;
		}
		// Her learned skills that are used, by the order the save keeps (those of one order as they were).
		for (const FLearnedSkill& Learned : Player.Gauge.Learned)
		{
			if (Learned.Record != nullptr && !Learned.Record->bPassive)
			{
				Shown.push_back({Learned.Skill, Learned.Record,
					Player.Progress.SkillOrder[static_cast<std::size_t>(Learned.Skill)]});
			}
		}
		std::stable_sort(Shown.begin(), Shown.end(),
			[](const FSkillMenuEntry& A, const FSkillMenuEntry& B) { return A.Order < B.Order; });
		if (Shown.empty())
		{
			Shown.push_back({});
		}
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const FWheelShape Shape{{Parameters.Float(Parameter::Centre), Parameters.Float(Parameter::Centre + 1)},
			{Parameters.Float(Parameter::Reach), Parameters.Float(Parameter::Reach + 1)},
			Parameters.Float(Parameter::FirstAngle), Parameters.Float(Parameter::AngleStep)};
		const FWheelReel Reel{Parameters.Int(Parameter::MostSpeed), Parameters.Int(Parameter::SpeedGain),
			Parameters.Int(Parameter::Gathers), Parameters.Int(Parameter::Brakes)};
		Skills.emplace();
		Skills->bEmpty = Shown.front().Skill < 0;
		Skills->Make(static_cast<int32>(Shown.size()), MostRows, Shape, Reel);
		const auto Character = static_cast<std::size_t>(Player.Character);
		Skills->Restore(Player.Progress.SkillMenuTop[Character], Player.Progress.SkillMenuRow[Character]);
		States.assign(Shown.size(), FEntryState{});
		BackdropFade.Start(Clear, 0);
		WheelFade = FColourFade{};
		BarFade = FColourFade{{0, 0, 0, 0xFF}, {0, 0, 0, 0xFF}, 0};
		Keys = KeysLine;
		bInUse = true;

		// Her shortcuts: the first four called by their own ways whatever the save held, then those after to the first
		// with no way.
		std::array<FSkillShortcut, 20>& Saved = Player.Progress.Shortcuts[Character];
		for (std::size_t Index = 0; Index < FixedInputs.size(); ++Index)
		{
			Saved[Index].Input = FixedInputs[Index];
		}
		for (std::size_t Index = 0; Index < Saved.size(); ++Index)
		{
			if (FixedShortcuts <= static_cast<int32>(Index) && Saved[Index].Input == -1)
			{
				break;
			}
			Bound.push_back(Saved[Index]);
		}
		const FWheelShape ShortcutShape{
			{Parameters.Float(Parameter::ShortcutCentre), Parameters.Float(Parameter::ShortcutCentre + 1)},
			{Parameters.Float(Parameter::ShortcutReach), Parameters.Float(Parameter::ShortcutReach + 1)},
			Parameters.Float(Parameter::ShortcutFirstAngle), Parameters.Float(Parameter::ShortcutAngleStep), ShortcutParting};
		Shortcuts.emplace();
		Shortcuts->bLeavingRow = Shortcuts->bMarksChoice = false;
		Shortcuts->Make(static_cast<int32>(Bound.size()), MostShortcutRows, ShortcutShape, Reel);
		ShortcutFade = FColourFade{};
		bShortcutsInUse = false;
		Binding = ShortcutKeys = -1;
	}

	void FSkillMenu::WhileOpening(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Make(Frame);
		}
		if (!Skills)
		{
			Sequence.SetStep(0, ScreenStep::Closing);
			return;
		}
		if (Sequence.Steps()[1] != 0)
		{
			Sequence.SetStep(0, ScreenStep::Running);
			return;
		}
		const bool bEntered = Sequence.OnEntry(1, true);
		if (bEntered)
		{
			Frame.PlaySound(MenuSound::SkillMenuOpens);
			const FRefinedParameters& Parameters = Frame.Objects.Parameters();
			Skills->Open({Parameters.Float(Parameter::ComeFrom), Parameters.Int(Parameter::ComeWait),
				Parameters.Int(Parameter::ComeFrames), Parameters.Int(Parameter::ComeEaseIn),
				Parameters.Int(Parameter::ComeEaseOut)});
			ShortcutFade.Start(Dimmed, 0);
			Shortcuts->Open({Parameters.Float(Parameter::ShortcutComeFrom), Parameters.Int(Parameter::ShortcutComeWait),
				Parameters.Int(Parameter::ShortcutComeFrames), Parameters.Int(Parameter::ShortcutComeEaseIn),
				Parameters.Int(Parameter::ShortcutComeEaseOut)});
			BackdropFade.Start({0, 0, 0, 0x7F}, BackdropFrames);
		}
		const int32 Age = static_cast<int32>(Sequence.Ages()[0]);
		const bool bThrough = Skills->Opening(Age);
		if (bEntered)
		{
			BarFade.Start(White, BarFrames);
		}
		// Either wheel come in, it runs.
		if (Shortcuts->Opening(Age) || bThrough)
		{
			Sequence.NextStep(1);
		}
	}

	void FSkillMenu::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Shortcuts->bMarksChoice = false;
			Frame.Inputs.Suppress(ELogicalInput::L1Held);
		}
		if (Sequence.Steps()[1] == SkillsPage)
		{
			RunSkills(Frame);
		}
		else if (Sequence.Steps()[1] == ShortcutsPage)
		{
			RunShortcuts(Frame);
		}
	}

	void FSkillMenu::RunSkills(FScreenFrame& Frame)
	{
		FSkillWheel& Wheel = *Skills;
		if (Sequence.OnEntry(1, true))
		{
			WheelFade.Start(White, PageFrames);
			ShortcutFade.Start(Dimmed, PageFrames);
		}
		bInUse = true;
		bShortcutsInUse = false;
		const bool bUp = Frame.Repeated(ELogicalInput::MenuUp), bDown = Frame.Repeated(ELogicalInput::MenuDown);
		const bool bRight = Frame.Repeated(ELogicalInput::MenuRight), bLeft = Frame.Repeated(ELogicalInput::MenuLeft);
		if (bUp || bDown || bRight || bLeft)
		{
			Frame.PlaySound(MenuSound::Cursor);
		}
		bool bAgain = false;
		do
		{
			bAgain = Wheel.Turn(bUp, bDown, bRight, bLeft, bAgain);
		}
		while (bAgain);
		const bool bConfirm = Frame.Pressed(ELogicalInput::MenuConfirm);
		if (0 <= Wheel.Held)
		{
			if (bConfirm || Frame.Pressed(ELogicalInput::MenuOther))
			{
				Frame.PlaySound(MenuSound::Decided);
				Exchange();
			}
			else if (Frame.Pressed(ELogicalInput::MenuSquare) || Frame.Pressed(ELogicalInput::MenuCancel))
			{
				Frame.PlaySound(MenuSound::Cancelled);
				LetGo();
			}
			return;
		}
		if (bConfirm)
		{
			const FSkillMenuEntry* Entry = ChosenEntry();
			const int32 Skill = Entry != nullptr ? Entry->Skill : -1;
			if (!Frame.Player.SkillUsable(Skill))
			{
				Frame.PlaySound(MenuSound::Refused);
				return;
			}
			Frame.PlaySound(MenuSound::Decided);
			Frame.Player.TakeSkill(Skill);
			Sequence.SetStep(0, ScreenStep::Closing);
			Sequence.StopRepeating = true;
		}
		else if (Frame.Pressed(ELogicalInput::MenuSquare))
		{
			Frame.PlaySound(MenuSound::RingTurns);
			Sequence.SetStep(1, ShortcutsPage);
			Sequence.StopRepeating = true;
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			// The lesson of the skill menu keeps it up until a skill is used.
			if (const FLesson* Lesson = Frame.Objects.Lessons.Running(); Lesson != nullptr && Lesson->Number() == SkillsLesson)
			{
				Frame.PlaySound(MenuSound::Refused);
				return;
			}
			Frame.PlaySound(MenuSound::Cancelled);
			Sequence.SetStep(0, ScreenStep::Closing);
			Sequence.StopRepeating = true;
		}
		else if (Frame.Pressed(ELogicalInput::MenuOther))
		{
			Frame.PlaySound(MenuSound::HeldApart);
			Keys = HeldKeysLine;
			Wheel.Held = Wheel.Choice();
			Wheel.Refresh();
		}
	}

	void FSkillMenu::Exchange()
	{
		// The entries change places; the order each place sorts by stays with it.
		FSkillMenuEntry& Held = Shown[static_cast<std::size_t>(Skills->Held)];
		FSkillMenuEntry& Chosen = Shown[static_cast<std::size_t>(Skills->Choice())];
		std::swap(Held.Skill, Chosen.Skill);
		std::swap(Held.Record, Chosen.Record);
		LetGo();
	}

	void FSkillMenu::LetGo()
	{
		Keys = KeysLine;
		Skills->Held = -1;
		Skills->Refresh();
	}

	int32 FSkillMenu::ChosenSkill() const
	{
		const FSkillMenuEntry* Entry = ChosenEntry();
		return Entry != nullptr ? Entry->Skill : -1;
	}

	bool FSkillMenu::Blank(int32 Entry) const
	{
		return !Bound.empty() && Entry == static_cast<int32>(Bound.size()) - 1 && Bound.back().Input < 0;
	}

	void FSkillMenu::RunShortcuts(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(1, true))
		{
			WheelFade.Start(Dimmed, PageFrames);
			ShortcutFade.Start(White, PageFrames);
		}
		bInUse = false;
		bShortcutsInUse = true;
		switch (Sequence.Steps()[2])
		{
		case ListStep:
			RunShortcutList(Frame);
			break;
		case BackStep:
			Compact();
			Sequence.SetStep(1, SkillsPage);
			Sequence.StopRepeating = true;
			break;
		case ChooserStep:
			RunChooser(Frame);
			break;
		default:
			break;
		}
		// The help by the chosen shortcut: of the first four, whether it has a skill; of the rest, whether it has one or
		// is the one to add.
		const FSkillWheel& Wheel = *Shortcuts;
		const auto Row = static_cast<std::size_t>(Wheel.Shown());
		if (Wheel.Rows().size() <= Row)
		{
			return;
		}
		const int32 Entry = Wheel.Rows()[Row].Entry;
		if (static_cast<int32>(Bound.size()) <= Entry)
		{
			return;
		}
		const bool bSkill = 0 <= Bound[static_cast<std::size_t>(Entry)].Skill;
		if (Entry < FixedShortcuts)
		{
			ShortcutKeys = bSkill ? BoundLine : FirstEmptyLine;
		}
		else if (!Blank(Entry))
		{
			ShortcutKeys = bSkill ? BoundLine : EmptyLine;
		}
		else
		{
			ShortcutKeys = AddLine;
		}
	}

	void FSkillMenu::RunShortcutList(FScreenFrame& Frame)
	{
		FSkillWheel& Wheel = *Shortcuts;
		if (Sequence.OnEntry(2, true))
		{
			Compact();
			Offer(ChosenSkill());
		}
		const bool bUp = Frame.Repeated(ELogicalInput::MenuUp), bDown = Frame.Repeated(ELogicalInput::MenuDown);
		const bool bNext = Frame.Repeated(ELogicalInput::MenuNext);
		if (bUp || bDown || bNext)
		{
			Frame.PlaySound(MenuSound::Cursor);
		}
		bool bAgain = false;
		do
		{
			bAgain = Wheel.Turn(bUp, bDown, bNext, false, bAgain);
		}
		while (bAgain);
		const auto Row = static_cast<std::size_t>(Wheel.Shown());
		const bool bBlank = Row < Wheel.Rows().size() && Blank(Wheel.Rows()[Row].Entry);
		if (Frame.Pressed(ELogicalInput::MenuConfirm) || Frame.Pressed(ELogicalInput::MenuSquare))
		{
			// The one to add asks its way; any other is bound to the skill at once.
			if (bBlank)
			{
				Sequence.SetStep(2, ChooserStep);
				return;
			}
			Frame.PlaySound(MenuSound::Decided);
			Bind(Frame);
			Sequence.SetStep(2, BackStep);
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Frame.PlaySound(MenuSound::Cancelled);
			Sequence.SetStep(2, BackStep);
		}
		else if (Frame.Pressed(ELogicalInput::MenuTriangle))
		{
			if (!bBlank && Row < Wheel.Rows().size()
				&& Bound[static_cast<std::size_t>(Wheel.Rows()[Row].Entry)].Skill != -1)
			{
				Frame.PlaySound(MenuSound::HeldApart);
			}
			if (!bBlank && Row < Wheel.Rows().size())
			{
				Unbind(Frame);
			}
		}
	}

	void FSkillMenu::RunChooser(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(2, true))
		{
			Ways.emplace();
			Ways->Skill = ChosenSkill();
			Ways->Fade.Start(Unseen, 0);
			Ways->Fade.Start(White, ChooserFrames);
			return;
		}
		FShortcutChooser& Chooser = *Ways;
		if (Sequence.Steps()[3] != Choosing)
		{
			// Closing: gone once faded, back to the skills with a way taken, else to the list.
			if (Sequence.OnEntry(3, true))
			{
				Chooser.bLeaving = true;
				Chooser.Fade.Start(Unseen, ChooserFrames);
			}
			if (Chooser.Fade.Frames == 0)
			{
				const bool bTaken = Sequence.Steps()[3] == WayTaken;
				Ways.reset();
				Sequence.SetStep(2, bTaken ? BackStep : ListStep);
				Sequence.StopRepeating = true;
			}
			return;
		}
		bChooserTold = true;
		if (Frame.Repeated(ELogicalInput::MenuUp))
		{
			Frame.PlaySound(MenuSound::Cursor);
			Chooser.Up();
		}
		else if (Frame.Repeated(ELogicalInput::MenuDown))
		{
			Frame.PlaySound(MenuSound::Cursor);
			Chooser.Down();
		}
		else if (Frame.Repeated(ELogicalInput::MenuRight))
		{
			Frame.PlaySound(MenuSound::Cursor);
			Chooser.Next();
		}
		else if (Frame.Repeated(ELogicalInput::MenuLeft))
		{
			Frame.PlaySound(MenuSound::Cursor);
			Chooser.Previous();
		}
		else if (Frame.Pressed(ELogicalInput::MenuConfirm) || Frame.Pressed(ELogicalInput::MenuSquare))
		{
			if (Chooser.Taken(Chooser.Choice, Bound))
			{
				Frame.PlaySound(MenuSound::Refused);
				return;
			}
			Frame.PlaySound(MenuSound::Decided);
			// The one to add becomes the skill's shortcut by the way.
			const FSkillWheel& Wheel = *Shortcuts;
			const auto Row = static_cast<std::size_t>(Wheel.Shown());
			if (Row < Wheel.Rows().size() && Wheel.Rows()[Row].Entry < static_cast<int32>(Bound.size()))
			{
				Bound[static_cast<std::size_t>(Wheel.Rows()[Row].Entry)] =
					FSkillShortcut{ChosenSkill(), Chooser.Input(Chooser.Choice), Chooser.bAirOnly};
				WriteBack(Frame);
			}
			Sequence.SetStep(3, WayTaken);
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Frame.PlaySound(MenuSound::Cancelled);
			Sequence.SetStep(3, NoWay);
		}
	}

	void FSkillMenu::Compact()
	{
		FSkillWheel& Wheel = *Shortcuts;
		Wheel.bMarksChoice = false;
		// The rows that showed the one to add, before it goes.
		std::vector<int32> BlankRows;
		for (std::size_t Row = 0; Row < Wheel.Rows().size(); ++Row)
		{
			if (Blank(Wheel.Rows()[Row].Entry))
			{
				BlankRows.push_back(static_cast<int32>(Row));
			}
		}
		Bound.erase(std::remove_if(Bound.begin(), Bound.end(), [](const FSkillShortcut& Shortcut) { return Shortcut.Input == -1; }),
			Bound.end());
		Wheel.Resize(static_cast<int32>(Bound.size()));
		// Shorter than its window, its row goes; else the choice steps back a row while it showed.
		if (static_cast<int32>(Bound.size()) < MostShortcutRows)
		{
			for (auto Row = BlankRows.rbegin(); Row != BlankRows.rend(); ++Row)
			{
				Wheel.RemoveRow(*Row);
			}
		}
		else if (!BlankRows.empty())
		{
			Wheel.Previous();
		}
	}

	void FSkillMenu::Offer(int32 Skill)
	{
		FSkillWheel& Wheel = *Shortcuts;
		Wheel.bMarksChoice = true;
		Binding = Skill;
		const auto Count = static_cast<int32>(Bound.size());
		if (Count < MostShortcutRows)
		{
			Wheel.AddRow(Count);
		}
		if (Count < MostShortcuts)
		{
			Bound.push_back(FSkillShortcut{});
		}
		Wheel.Resize(static_cast<int32>(Bound.size()));
		Wheel.Select(std::max(Wheel.Choice(), 0));
	}

	void FSkillMenu::Bind(FScreenFrame& Frame)
	{
		FSkillWheel& Wheel = *Shortcuts;
		const int32 Choice = Wheel.Choice();
		if (static_cast<int32>(Bound.size()) <= Choice)
		{
			return;
		}
		Bound[static_cast<std::size_t>(Choice)].Skill = Binding;
		Wheel.Refresh();
		WriteBack(Frame);
	}

	void FSkillMenu::Unbind(FScreenFrame& Frame)
	{
		FSkillWheel& Wheel = *Shortcuts;
		const int32 Row = Wheel.Shown();
		const int32 Entry = Wheel.Rows()[static_cast<std::size_t>(Row)].Entry;
		if (static_cast<int32>(Bound.size()) <= Entry)
		{
			return;
		}
		FSkillShortcut& Shortcut = Bound[static_cast<std::size_t>(Entry)];
		if (Shortcut.Skill != -1)
		{
			// Its skill let go, its way kept.
			Shortcut.Skill = -1;
		}
		else
		{
			if (Entry < FixedShortcuts)
			{
				return;
			}
			const int32 WindowRows = Wheel.WindowRows();
			Bound.erase(Bound.begin() + Entry);
			if (static_cast<int32>(Bound.size()) < WindowRows)
			{
				Wheel.RemoveRow(Row);
			}
			Wheel.Resize(static_cast<int32>(Bound.size()));
			Wheel.Previous();
		}
		Wheel.Refresh();
		WriteBack(Frame);
	}

	void FSkillMenu::WriteBack(FScreenFrame& Frame) const
	{
		std::array<FSkillShortcut, 20>& Saved = Frame.Player.Progress.Shortcuts[static_cast<std::size_t>(Frame.Player.Character)];
		for (std::size_t Index = 0; Index < Saved.size(); ++Index)
		{
			Saved[Index] = Index < Bound.size() ? Bound[Index] : FSkillShortcut{};
		}
	}

	void FSkillMenu::WhileClosing(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Frame.Player.RefreshShortcuts();
			BackdropFade.Start(Clear, BackdropFrames);
			if (Skills)
			{
				WheelFade.Start(Clear, ClosingFades);
				BarFade.Start({0xFF, 0xFF, 0xFF, 0}, ClosingFades);
				bInUse = false;
				// The window and the order kept for the next time.
				FInventoryProgress& Progress = Frame.Player.Progress;
				const auto Character = static_cast<std::size_t>(Frame.Player.Character);
				Progress.SkillMenuTop[Character] = static_cast<uint8>(Skills->Top());
				Progress.SkillMenuRow[Character] = static_cast<uint8>(Skills->Shown());
				for (const FSkillMenuEntry& Entry : Shown)
				{
					if (Entry.Skill != -1)
					{
						Progress.SkillOrder[static_cast<std::size_t>(Entry.Skill)] = Entry.Order;
					}
				}
			}
			if (Shortcuts)
			{
				ShortcutFade.Start(Clear, ClosingFades);
				bShortcutsInUse = false;
			}
		}
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (!Skills || (WheelFade.Frames == 0 && ShortcutFade.Frames == 0))
			{
				Sequence.NextStep(1);
			}
			break;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				Skills.reset();
				States.clear();
				Shortcuts.reset();
				Bound.clear();
			}
			if (ClosingFrames <= static_cast<int32>(Sequence.Ages()[0]))
			{
				Sequence.NextStep(1);
			}
			break;
		default:
			Frame.Inputs.Suppress(ELogicalInput::L1Held);
			Sequence.SetStep(0, ScreenStep::Closed);
			break;
		}
	}

	void FSkillMenu::Carry(FScreenFrame& Frame)
	{
		// What its rows show of her: each skill usable now, or its cost more than she has.
		for (std::size_t Index = 0; Index < States.size(); ++Index)
		{
			FEntryState& State = States[Index];
			State.bUsable = Frame.Player.SkillUsable(Shown[Index].Skill, &State.bShort);
		}
		// The chooser's other ten ways, or the air only, by their buttons as the frame ends.
		if (Ways)
		{
			const bool bOther = Frame.Pressed(ELogicalInput::MenuOption) || Frame.Pressed(ELogicalInput::MenuOther);
			const bool bAir = Frame.Pressed(ELogicalInput::MenuTriangle);
			if (bOther)
			{
				Frame.PlaySound(MenuSound::Cursor);
			}
			if (bAir)
			{
				Frame.PlaySound(MenuSound::RingTurns);
			}
			if (bOther)
			{
				Ways->bFirstTen = !Ways->bFirstTen;
			}
			else if (bAir)
			{
				Ways->bAirOnly = !Ways->bAirOnly;
			}
		}
		Foot = bChooserTold ? ChooserLine : -1;
		bChooserTold = false;
	}

	void FSkillMenu::FinishPictures()
	{
		FInterfaceScreen::FinishPictures();
		BackdropFade.Step();
		if (Skills)
		{
			BarFade.Step();
			Skills->Place(bInUse);
			WheelFade.Step();
		}
		if (Shortcuts)
		{
			Shortcuts->Place(bShortcutsInUse);
			ShortcutFade.Step();
		}
		if (Ways)
		{
			Ways->Fade.Step();
		}
	}
}
