#include "Simulation/Interface/MenuScreen.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** An item's animations, and the title's, which is never under the cursor. */
		constexpr FMenuItem::FAnimations ItemAnimations = {0x39D, 0x39E, 0x39F, 0x3A0};
		constexpr FMenuItem::FAnimations TitleAnimations = {0x36F, 0x370, 0x39F, 0x371};
	}

	void FMenuItem::WhileOpening(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			bWords = false;
			Panel.Change(Animations[0]);
		}
		if (Panel.Marked())
		{
			bWords = true;
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FMenuItem::WhileRunning(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(Animations[1]);
		}
		if (UnderTheCursor())
		{
			Sequence.SetStep(0, UnderCursor);
		}
	}

	void FMenuItem::InStep(FScreenFrame&, uint16 Step)
	{
		if (Step != UnderCursor)
		{
			return;
		}
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(Animations[2]);
		}
		if (!UnderTheCursor())
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FMenuItem::WhileClosing(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			bWords = false;
			Panel.Change(Animations[3]);
		}
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	FMenuScreen::FMenuScreen(int32 InRows, int32 InTitle) : Filled(InRows), Laid(InRows), Heading(TitleAnimations, -1, Cursor)
	{
		for (int32 Row = 0; Row < InRows; ++Row)
		{
			Entries.push_back(std::make_unique<FMenuItem>(ItemAnimations, Row, Cursor));
		}
		Heading.Line = InTitle;
	}

	int32 FMenuScreen::BackdropAnimation() const { return std::min(Rows(), MostBacked) * 3 + 0x36D; }

	void FMenuScreen::SetAnimations(const FSpriteAnimationSet* Set)
	{
		FInterfaceScreen::SetAnimations(Set);
		for (const std::unique_ptr<FMenuItem>& Entry : Entries)
		{
			Entry->SetAnimations(Set);
		}
		Heading.SetAnimations(Set);
	}

	void FMenuScreen::Fill(int32 Count)
	{
		for (int32 Row = Filled; Row < Count; ++Row)
		{
			Entries[static_cast<std::size_t>(Row)]->Open();
		}
		for (int32 Row = Count; Row < Filled; ++Row)
		{
			Entries[static_cast<std::size_t>(Row)]->Close();
		}
		Filled = Count;
	}

	void FMenuScreen::Empty()
	{
		Fill(0);
		Heading.Close();
	}

	bool FMenuScreen::IsEmpty() const
	{
		return Heading.Closed() && std::ranges::all_of(Entries, [](const std::unique_ptr<FMenuItem>& Entry) { return Entry->Closed(); });
	}

	void FMenuScreen::Head(int32 InTitle)
	{
		Heading.Line = InTitle;
		Heading.Open();
	}

	void FMenuScreen::WhileOpening(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			// Made anew each time in the original, its items and title with it.
			Cursor = 0;
			bHidden = false;
			SetUp(Frame);
			Panel.Change(BackdropAnimation() - 1);
			for (int32 Row = 0; Row < Filled; ++Row)
			{
				FMenuItem& Entry = *Entries[static_cast<std::size_t>(Row)];
				Entry.Sequence.SetStep(0, ScreenStep::Closed);
				Entry.Open();
			}
			Heading.Sequence.SetStep(0, ScreenStep::Closed);
			Heading.Open();
		}
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FMenuScreen::WhileClosing(FScreenFrame&)
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			Sequence.SetStep(1, 1);
			break;
		case 1:
			if (Sequence.OnEntry(1, true))
			{
				Panel.Change(BackdropAnimation() + 1);
				for (const std::unique_ptr<FMenuItem>& Entry : Entries)
				{
					Entry->Close();
				}
				Heading.Close();
			}
			if (Panel.Marked())
			{
				Sequence.SetStep(1, 2);
			}
			break;
		default:
			Sequence.SetStep(0, ScreenStep::Closed);
			break;
		}
	}

	void FMenuScreen::Carry(FScreenFrame& Frame)
	{
		for (const std::unique_ptr<FMenuItem>& Entry : Entries)
		{
			Entry->Logic(Frame);
		}
		Heading.Logic(Frame);
	}

	void FMenuScreen::FinishPictures()
	{
		FInterfaceScreen::FinishPictures();
		for (const std::unique_ptr<FMenuItem>& Entry : Entries)
		{
			Entry->Finish();
		}
		Heading.Finish();
	}
}
