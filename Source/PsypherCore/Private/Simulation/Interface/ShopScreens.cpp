#include "Simulation/Interface/ShopScreens.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The choice's animations: its panel opening, shown and closing, its cursor on a line and taking it. */
		namespace Choices
		{
			constexpr int32 Opens = 0x311, Shown = 0x312, Closes = 0x313, CursorRests = 0x314, CursorTakes = 0x315;
			constexpr int32 Lines = 4;
		}
		/** The wares', the same. */
		namespace Goods
		{
			constexpr int32 Opens = 0x316, Shown = 0x317, Closes = 0x318, CursorRests = 0x319, CursorTakes = 0x31A;
		}
		/** The wares' steps as they run: read, what is taken weighed against her purse, the purchase asked, paid, left. */
		constexpr uint16 Reading = 0, Weighing = 1, Asking = 2, Paying = 3, Leaving = 4;
		/** The most pieces of a line (of one sold only once, one). */
		constexpr int32 MostPieces = 9;
		/** The notices that she lacks the money and that she takes too many; the question whether she buys. */
		constexpr int32 NotEnoughMoney = 0x8B, TooMany = 0x8C, BuyThese = 0x8D;
		constexpr int32 NoticeFrames = 90;
		constexpr int32 MostGold = 999999;
	}

	void FShopChoice::SetAnimations(const FSpriteAnimationSet* Set)
	{
		FInterfaceScreen::SetAnimations(Set);
		CursorPicture.SetAnimations(Set);
	}

	void FShopChoice::FinishPictures()
	{
		Panel.Step();
		CursorPicture.Step();
	}

	void FShopChoice::WhileOpening(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			Chosen = EChoice::None;
			Panel.Change(Choices::Opens);
		}
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FShopChoice::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.Steps()[1] == 1)
		{
			if (Sequence.OnEntry(1, true))
			{
				CursorPicture.Change(Choices::CursorTakes);
			}
			if (CursorPicture.TurnedBack())
			{
				Chosen = static_cast<EChoice>(Cursor);
				Sequence.SetStep(0, ScreenStep::Closing);
			}
			return;
		}
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(Choices::Shown);
			CursorPicture.Change(Choices::CursorRests);
		}
		if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			// Her box is opened only where one stands on the stage.
			if (Cursor != static_cast<int32>(EChoice::ItemBox) || Frame.Objects.HasItemBox())
			{
				Sequence.SetStep(1, 1);
			}
			else
			{
				Frame.PlaySound(MenuSound::Refused);
			}
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Cursor = static_cast<int32>(EChoice::Leave);
			Sequence.SetStep(1, 1);
		}
		else if (Frame.Repeated(ELogicalInput::MenuUp) || Frame.Repeated(ELogicalInput::MenuDown))
		{
			Cursor = (Cursor + (Frame.Repeated(ELogicalInput::MenuUp) ? Choices::Lines - 1 : 1)) % Choices::Lines;
			Frame.PlaySound(MenuSound::Cursor);
		}
	}

	void FShopChoice::WhileClosing(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(Choices::Closes);
		}
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	void FShopWares::SetAnimations(const FSpriteAnimationSet* Set)
	{
		FInterfaceScreen::SetAnimations(Set);
		CursorPicture.SetAnimations(Set);
	}

	void FShopWares::FinishPictures()
	{
		Panel.Step();
		CursorPicture.Step();
	}

	void FShopWares::SetLines(std::vector<FShopLine> InLines)
	{
		Offered = std::move(InLines);
		Taken.assign(Offered.size(), 0);
	}

	bool FShopWares::LineChanged()
	{
		const bool bChanged = Cursor != LastLine;
		LastLine = Cursor;
		return bChanged;
	}

	void FShopWares::WhileOpening(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			PieceCount = Cursor = 0;
			Panel.Change(Goods::Opens);
		}
		if (Panel.TurnedBack())
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FShopWares::WhileClosing(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(1, true))
		{
			Frame.Screens.Shop->Total = 0;
			Panel.Change(Goods::Closes);
		}
		if (Panel.TurnedBack())
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	void FShopWares::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(Goods::Shown);
		}
		FQuestionDialog& Question = Frame.Screens.Question;
		int32& Gold = Frame.Player.Inventory.Gold;
		switch (Sequence.Steps()[1])
		{
		case Reading:
			ReadInputs(Frame);
			return;
		case Weighing:
			if (Frame.Screens.Shop->Total <= Gold)
			{
				Sequence.SetStep(1, Asking);
				return;
			}
			Tell(Frame, NotEnoughMoney);
			Result = EResult::None;
			Sequence.SetStep(1, Reading);
			return;
		case Asking:
			if (Sequence.OnEntry(1, true))
			{
				Question.Ask(BuyThese);
			}
			if (Question.Closed())
			{
				Sequence.SetStep(1, Question.Answer() == FQuestionDialog::EAnswer::Yes ? Paying : Reading);
			}
			return;
		case Paying:
			if (Sequence.OnEntry(1, true))
			{
				CursorPicture.Change(Goods::CursorTakes);
			}
			if (CursorPicture.TurnedBack())
			{
				Frame.PlaySound(MenuSound::Paid);
				Gold = std::clamp(Gold - Frame.Screens.Shop->Total, 0, MostGold);
				Close();
			}
			return;
		case Leaving:
			Close();
			return;
		default:
			return;
		}
	}

	void FShopWares::ReadInputs(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(1, true))
		{
			CursorPicture.Change(Goods::CursorRests);
		}
		if (Frame.Repeated(ELogicalInput::MenuUp))
		{
			MoveLine(Frame, -1);
		}
		else if (Frame.Repeated(ELogicalInput::MenuDown))
		{
			MoveLine(Frame, 1);
		}
		else if (Frame.Repeated(ELogicalInput::MenuRight))
		{
			TakeOne(Frame);
		}
		else if (Frame.Repeated(ELogicalInput::MenuLeft))
		{
			PutOneBack(Frame);
		}
		else if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			Confirm(Frame);
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Hush(Frame);
			Frame.PlaySound(MenuSound::Cancelled);
			Result = EResult::Left;
			Sequence.SetStep(1, Leaving);
		}
		int32& Total = Frame.Screens.Shop->Total;
		Total = 0;
		for (std::size_t Index = 0; Index < Offered.size(); ++Index)
		{
			Total += Shop::BuyingPrice(Offered[Index], Frame.Player, Frame.Objects.Settings) * Taken[Index];
		}
	}

	void FShopWares::MoveLine(FScreenFrame& Frame, int32 Step)
	{
		Hush(Frame);
		if (const int32 Count = static_cast<int32>(Offered.size()); 0 < Count)
		{
			Cursor = (Cursor + Count + Step) % Count;
		}
		Frame.PlaySound(MenuSound::Cursor);
	}

	void FShopWares::TakeOne(FScreenFrame& Frame)
	{
		if (Offered.empty())
		{
			return;
		}
		const auto At = static_cast<std::size_t>(Cursor);
		if ((Offered[At].Flag != -1 ? 1 : MostPieces) <= Taken[At])
		{
			return;
		}
		if (FRefinedObjects::MostLyingItems - Frame.Objects.LyingItems() <= PieceCount)
		{
			Tell(Frame, TooMany);
			return;
		}
		++PieceCount;
		++Taken[At];
		Frame.PlaySound(MenuSound::Cursor);
	}

	void FShopWares::PutOneBack(FScreenFrame& Frame)
	{
		if (Offered.empty() || Taken[static_cast<std::size_t>(Cursor)] <= 0)
		{
			return;
		}
		if (0 < PieceCount)
		{
			--PieceCount;
			Hush(Frame);
		}
		--Taken[static_cast<std::size_t>(Cursor)];
		Frame.PlaySound(MenuSound::Cursor);
	}

	void FShopWares::Confirm(FScreenFrame& Frame)
	{
		Frame.Inputs.Suppress(ELogicalInput::MenuConfirm);
		if (Frame.Screens.Shop->Total == 0 && !Offered.empty())
		{
			if (FRefinedObjects::MostLyingItems - Frame.Objects.LyingItems() <= PieceCount)
			{
				Tell(Frame, TooMany);
				return;
			}
			Taken[static_cast<std::size_t>(Cursor)] = 1;
		}
		Frame.PlaySound(MenuSound::Decided);
		Result = EResult::Bought;
		Sequence.SetStep(1, Weighing);
	}

	void FShopWares::Tell(FScreenFrame& Frame, int32 Message)
	{
		Frame.PlaySound(MenuSound::Refused);
		FMessageDialog& Notice = Frame.Screens.Message;
		if (Notice.Message() != Message)
		{
			Notice.Dismiss();
		}
		Notice.ShowFor(Message, NoticeFrames);
	}

	void FShopWares::Hush(FScreenFrame& Frame) { Frame.Screens.Message.Dismiss(); }

	void FShopScreen::SetAnimations(const FSpriteAnimationSet* Set)
	{
		FInterfaceScreen::SetAnimations(Set);
		Purse.SetAnimations(Set);
		Choice.SetAnimations(Set);
		Wares.SetAnimations(Set);
		Sale.SetAnimations(Set);
	}

	void FShopScreen::CloseParts()
	{
		Purse.Close();
		Choice.Close();
		Wares.Close();
		Sale.Close();
	}

	void FShopScreen::WhileOpening(FScreenFrame&)
	{
		Purse.Open();
		Choice.Open();
		Sequence.SetStep(0, ScreenStep::Running);
	}

	void FShopScreen::Carry(FScreenFrame& Frame)
	{
		Purse.Logic(Frame);
		Choice.Logic(Frame);
		Wares.Logic(Frame);
		Sale.Logic(Frame);
	}

	void FShopScreen::FinishPictures()
	{
		Purse.Finish();
		Choice.Finish();
		Wares.Finish();
		Sale.Finish();
	}
}
