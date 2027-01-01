#include "Simulation/Interface/PauseMenu.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/LogicalInputs.h"
#include "Simulation/Story/StoryArchive.h"

namespace Psypher
{
	namespace
	{
		/** Each item's animations follow its first, thirteen apart: the first item's 325 (LIST_A0). */
		constexpr int32 FirstItem = 0x145, ItemAnimations = 13;
		/** An item's animations by their offsets: coming in, resting, going, coming to the cursor, under it, chosen,
		 * leaving it; a barred item's resting, going as the menu closes, coming in, coming to the cursor, under it and
		 * leaving it. */
		namespace Offset
		{
			constexpr int32 Coming = 0, Resting = 1, Closing = 2, ToCursor = 3, Under = 4, Chosen = 5, FromCursor = 6;
			constexpr int32 BarredResting = 7, BarredGoing = 8, BarredComing = 9, BarredToCursor = 10, BarredUnder = 11,
				BarredFromCursor = 12;
		}
		/** The frame's animations: coming in and going (LIST_FRAME_1 and _3). */
		constexpr int32 FrameComing = 0x1AD, FrameGoing = 0x1AF;
		/** The frames past which the list may stand once its first item has come in. */
		constexpr uint32 ComingFrames = 20;
		/** The fades out to the skills screen and back in from it. */
		constexpr int32 SkillsFadeOut = 20, SkillsFadeIn = 10;

		/** The list's own steps (level 1) while it runs: waiting to take the item it was opened on, choosing, an
		 * item taken. */
		constexpr uint16 Waiting = 0, Choosing = 1, Taken = 2;
	}

	void FPauseItem::Show(int32 Offset, int32 BarredOffset)
	{
		Panel.Change(First + (bBarred ? BarredOffset : Offset));
	}

	void FPauseItem::WhileOpening(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(First + Offset::Coming);
		}
	}

	void FPauseItem::WhileRunning(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			Show(Offset::Resting, Offset::BarredResting);
		}
		if (UnderTheCursor())
		{
			SetStep(UnderCursor);
		}
	}

	void FPauseItem::WhileClosing(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(First + Offset::Closing);
		}
		if (Panel.Marked())
		{
			SetStep(ScreenStep::Closed);
		}
	}

	void FPauseItem::InStep(FScreenFrame&, uint16 Step)
	{
		switch (Step)
		{
		case UnderCursor:
			switch (Sequence.Steps()[1])
			{
			case 0:
				if (Sequence.OnEntry(1, true))
				{
					Show(Offset::ToCursor, Offset::BarredToCursor);
				}
				if (Played())
				{
					Sequence.SetStep(1, 1);
				}
				break;
			case 1:
				Panel.Change(First + (bTaken ? Offset::Chosen : bBarred ? Offset::BarredUnder : Offset::Under));
				if (!UnderTheCursor())
				{
					Sequence.SetStep(1, 2);
				}
				break;
			case 2:
				if (Sequence.OnEntry(1, true))
				{
					Show(Offset::FromCursor, Offset::BarredFromCursor);
				}
				if (Played())
				{
					SetStep(ScreenStep::Running);
				}
				break;
			default:
				break;
			}
			break;
		case BarredComing:
			// Come in barred; its second step is never reached.
			if (Sequence.Steps()[1] == 1)
			{
				if (Sequence.OnEntry(1, true))
				{
					Panel.Change(First + Offset::BarredResting);
				}
				break;
			}
			if (Sequence.OnEntry(1, true))
			{
				Panel.Change(First + Offset::BarredComing);
			}
			if (Played())
			{
				SetStep(ScreenStep::Running);
			}
			break;
		case Going:
			if (bBarred)
			{
				Panel.Change(First + Offset::BarredGoing);
				if (!Panel.Marked())
				{
					break;
				}
			}
			SetStep(Gone);
			break;
		default:
			break;
		}
	}

	FPauseMenu::FPauseMenu()
	{
		for (int32 Place = 0; Place < ItemCount; ++Place)
		{
			Items[static_cast<std::size_t>(Place)] =
				std::make_unique<FPauseItem>(FirstItem + ItemAnimations * Place, Place, Cursor);
		}
	}

	void FPauseMenu::SetAnimations(const FSpriteAnimationSet* Set)
	{
		FInterfaceScreen::SetAnimations(Set);
		for (const std::unique_ptr<FPauseItem>& Item : Items)
		{
			Item->SetAnimations(Set);
		}
	}

	void FPauseMenu::OpenOn(int32 InStart)
	{
		Start = InStart;
		Open();
	}

	void FPauseMenu::Choose(int32 Index)
	{
		// The list goes round from either end.
		Cursor = (Index % ItemCount + ItemCount) % ItemCount;
	}

	void FPauseMenu::Bar(const FScreenFrame& Frame)
	{
		const FRefinedObjects& Objects = Frame.Objects;
		// A battle is retried only once it has begun in its delayed way; there is no way back in the manager's mode 5,
		// the one past the five books'.
		if (!Objects.BattleDelayed)
		{
			Items[Retry]->bBarred = true;
		}
		if (Objects.Settings.StageMode == 5)
		{
			Items[WayBack]->bBarred = true;
		}
		// Under a lesson only one item stays open: the skills under the skills' two, else the options.
		if (const FLesson* Lesson = Objects.Lessons.Running())
		{
			const int32 Open = (Lesson->Number() & ~1) == SkillsLesson ? Skills : Options;
			for (int32 Index = 0; Index < ItemCount; ++Index)
			{
				Items[static_cast<std::size_t>(Index)]->bBarred |= Index != Open;
			}
		}
	}

	void FPauseMenu::WhileOpening(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			// Made anew each time in the original: its list at the top, its waits as made.
			Cursor = Answer = 0;
			StartWait = 60;
			TakenWait = 10;
			bHidden = false;
			Panel.Change(FrameComing);
			Frame.Screens.PlayerPanel.Open();
			for (const std::unique_ptr<FPauseItem>& Item : Items)
			{
				Item->bBarred = Item->bTaken = false;
				Item->Open();
			}
			Bar(Frame);
		}
		if (Items[0]->Picture().Marked() && ComingFrames < Sequence.Ages()[0])
		{
			for (const std::unique_ptr<FPauseItem>& Item : Items)
			{
				Item->SetStep(Item->bBarred ? FPauseItem::BarredComing : ScreenStep::Running);
			}
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FPauseMenu::WhileRunning(FScreenFrame& Frame)
	{
		FPauseItem& Chosen = *Items[static_cast<std::size_t>(Cursor)];
		switch (Sequence.Steps()[1])
		{
		case Waiting:
			if (Sequence.OnEntry(1, true))
			{
				if (Start == 0)
				{
					Sequence.SetStep(1, Choosing);
					break;
				}
				StartWait = 60;
				TakenWait = 20;
				switch (Start)
				{
				case 3:
					Choose(Scenes);
					StartWait = 0;
					break;
				case 2:
					Start = 0;
					Choose(Texts);
					break;
				case 1:
					Start = 0;
					StartWait = 20;
					TakenWait = 10;
					Choose(Skills);
					break;
				default:
					Choose(Skills);
					break;
				}
			}
			if (static_cast<uint32>(StartWait) < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, Taken);
			}
			break;
		case Choosing:
			if (Sequence.OnEntry(1, true))
			{
				Chosen.bTaken = false;
				Frame.Inputs.Suppress(ELogicalInput::Pause);
			}
			if (Frame.Pressed(ELogicalInput::MenuConfirm))
			{
				if (Chosen.bBarred)
				{
					Frame.PlaySound(MenuSound::Refused);
					break;
				}
				TakenWait = 10;
				Sequence.SetStep(1, Taken);
			}
			else if (Frame.Repeated(ELogicalInput::MenuUp))
			{
				Choose(Cursor - 1);
			}
			else if (Frame.Repeated(ELogicalInput::MenuDown))
			{
				Choose(Cursor + 1);
			}
			else if (Frame.Pressed(ELogicalInput::MenuCancel) || Frame.Pressed(ELogicalInput::Pause))
			{
				Frame.Inputs.Suppress(ELogicalInput::Pause);
				Sequence.SetStep(0, ScreenStep::Closing);
			}
			break;
		case Taken:
			if (Sequence.OnEntry(1, true))
			{
				if (Chosen.bBarred)
				{
					Sequence.SetStep(1, Choosing);
					break;
				}
				Chosen.bTaken = true;
			}
			if (static_cast<uint32>(TakenWait) < Sequence.Ages()[1])
			{
				Sequence.SetStep(0, static_cast<uint16>(FirstWay + Cursor));
			}
			break;
		default:
			break;
		}
	}

	void FPauseMenu::WhileClosing(FScreenFrame& Frame)
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				Panel.Change(FrameGoing);
				for (const std::unique_ptr<FPauseItem>& Item : Items)
				{
					Item->SetStep(FPauseItem::Going);
				}
				Frame.Screens.PlayerPanel.Close();
			}
			for (const std::unique_ptr<FPauseItem>& Item : Items)
			{
				if (Item->Step() != FPauseItem::Gone)
				{
					return;
				}
			}
			Sequence.SetStep(1, 1);
			break;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				for (const std::unique_ptr<FPauseItem>& Item : Items)
				{
					Item->Close();
				}
			}
			if (Items.back()->Step() == ScreenStep::Closed)
			{
				Sequence.SetStep(0, ScreenStep::Closed);
			}
			break;
		default:
			break;
		}
	}

	void FPauseMenu::InStep(FScreenFrame& Frame, uint16 Step)
	{
		if (Step < FirstWay)
		{
			return;
		}
		switch (Step - FirstWay)
		{
		case Skills:
			SkillsWay(Frame);
			break;
		case Equipment:
			EquipmentWay(Frame);
			break;
		case Retry:
			SimpleWay(Frame.Screens.Retry);
			break;
		case WayBack:
			SimpleWay(Frame.Screens.WayBack);
			break;
		case Texts:
			TextsWay(Frame);
			break;
		case Scenes:
			ScenesWay(Frame);
			break;
		case Options:
			SimpleWay(Frame.Screens.OptionsMenu);
			break;
		case System:
			SimpleWay(Frame.Screens.SystemMenu);
			break;
		default:
			break;
		}
	}

	void FPauseMenu::SkillsWay(FScreenFrame& Frame)
	{
		FStageScreens& Screens = Frame.Screens;
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				// Without her tree there is no screen to make: back to the list, as the menu does for any.
				if (Screens.MakeSkills(Frame) == nullptr)
				{
					Sequence.SetStep(0, ScreenStep::Running);
					break;
				}
				Screens.Fade.Begin(FScreenFade::EWay::Out, SkillsFadeOut);
			}
			if (Screens.Fade.Over(FScreenFade::EWay::Out))
			{
				Screens.PlayerPanel.Hide(true);
				Sequence.NextStep(1);
			}
			break;
		case 1:
			if (Sequence.OnEntry(1, true) && Screens.Skills != nullptr)
			{
				Screens.Skills->Open();
				bHidden = true;
			}
			if (Screens.Skills == nullptr)
			{
				Sequence.NextStep(1);
			}
			break;
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				Screens.Fade.Begin(FScreenFade::EWay::In, SkillsFadeIn);
				Screens.PlayerPanel.Hide(false);
				bHidden = false;
			}
			if (Screens.Fade.Over(FScreenFade::EWay::In))
			{
				Sequence.SetStep(0, ScreenStep::Running);
			}
			break;
		default:
			break;
		}
	}

	void FPauseMenu::EquipmentWay(FScreenFrame& Frame)
	{
		FEquipScreen& Equip = Frame.Screens.Equip;
		if (Sequence.OnEntry(0, true))
		{
			Equip.Open();
			bHidden = true;
			return;
		}
		if (Equip.Closed())
		{
			bHidden = false;
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FPauseMenu::TextsWay(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Frame.Screens.OpenShelf({});
			return;
		}
		const FBookshelfScreen* Shelf = Frame.Screens.Shelf.get();
		bHidden = Shelf != nullptr && Shelf->CoversMenu();
		Frame.Screens.PlayerPanel.Hide(bHidden);
		if (Shelf == nullptr)
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FPauseMenu::ScenesWay(FScreenFrame& Frame)
	{
		FStageScreens& Screens = Frame.Screens;
		FStoryArchive* Story = Frame.Objects.Archive;
		if (Story != nullptr && Sequence.OnEntry(0, true))
		{
			Screens.OpenArchive(*Story, FArchiveScreen::EFrom::Menu, Start == 3);
			return;
		}
		bHidden = Screens.Archive != nullptr && Screens.Archive->Shown();
		Screens.PlayerPanel.Hide(bHidden);
		if (Screens.Archive != nullptr)
		{
			return;
		}
		Start = 0;
		if (Story == nullptr || !Story->bAsked)
		{
			Sequence.SetStep(0, ScreenStep::Running);
			return;
		}
		// A scene follows behind the dark: nothing is seen to close.
		Answer = FSimpleMenu::ArchivedScene;
		for (const std::unique_ptr<FPauseItem>& Item : Items)
		{
			Item->SetStep(ScreenStep::Closed);
		}
		Screens.PlayerPanel.Sequence.SetStep(0, ScreenStep::Closed);
		Sequence.SetStep(0, ScreenStep::Closed);
	}

	void FPauseMenu::SimpleWay(FSimpleMenu& Menu)
	{
		if (Sequence.OnEntry(0, true))
		{
			Answer = FSimpleMenu::NoAnswer;
			Menu.OpenFor(Answer);
			return;
		}
		if (!Menu.Closed())
		{
			return;
		}
		if (Answer != FSimpleMenu::NoAnswer)
		{
			Close();
			return;
		}
		Sequence.SetStep(0, ScreenStep::Running);
	}

	void FPauseMenu::Carry(FScreenFrame& Frame)
	{
		for (const std::unique_ptr<FPauseItem>& Item : Items)
		{
			Item->Logic(Frame);
		}
	}

	void FPauseMenu::FinishPictures()
	{
		FInterfaceScreen::FinishPictures();
		for (const std::unique_ptr<FPauseItem>& Item : Items)
		{
			Item->Finish();
		}
	}
}
