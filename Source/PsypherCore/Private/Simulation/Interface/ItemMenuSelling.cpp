#include "Simulation/Interface/ItemMenu.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/ShopScreens.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/PlayerInventory.h"

#include "ItemMenuSteps.h"

#include <algorithm>

namespace Psypher
{
	using namespace ItemMenuSteps;

	namespace
	{
		/** The steps of a sale beside the view: the pallet brought up, read, put away. */
		constexpr uint16 BroughtUp = 0, Read = 1, AwayAgain = 2;

		/** The sale's pallet: opening, shown, closing. */
		constexpr int32 Opens = 0x31D, ShownLoop = 0x31E, Closes = 0x31F;
		constexpr int32 SellThese = 0x8E;
		constexpr int32 MostGold = 999999;
	}

	uint16 FItemMenu::ReadingStep() const { return Mode == EMenuMode::Selling ? Selling : ScreenStep::Running; }

	void FItemMenu::SellStep(FScreenFrame& Frame)
	{
		FShopScreen* Shop = Frame.Screens.Shop.get();
		if (Shop == nullptr)
		{
			return;
		}
		FSalePallet& Sale = Shop->Sale;
		switch (Sequence.Steps()[1])
		{
		case BroughtUp:
			if (Sale.Running())
			{
				Sequence.SetStep(1, Read);
			}
			else if (Sequence.OnEntry(1, true))
			{
				Sale.Open();
			}
			return;
		case Read:
			if (bReady && Sale.Running())
			{
				ReadSelling(Frame, Sale);
			}
			return;
		case AwayAgain:
			if (Sale.Step() == ScreenStep::Closed)
			{
				State = EState::SaleOver;
				Sequence.SetStep(0, ScreenStep::Running);
			}
			return;
		default:
			return;
		}
	}

	void FItemMenu::ReadSelling(FScreenFrame& Frame, FSalePallet& Sale)
	{
		bInputsFree = false;
		if (Frame.Pressed(ELogicalInput::MenuView))
		{
			if (!bBoxShown)
			{
				Sequence.SetStep(0, Swapping);
			}
		}
		else if (bMayOpenBox && Box != nullptr && Frame.Pressed(ELogicalInput::MenuTriangle))
		{
			Sequence.SetStep(0, ChangingBox);
		}
		else if (Frame.Pressed(ELogicalInput::MenuSquare))
		{
			LayOn(Frame, Sale);
		}
		else if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			if (0 < Frame.Screens.Shop->Total)
			{
				// The view stands as it is until she has answered.
				View().bLogicHeld = true;
				Sale.Sell();
				Sequence.StopRepeating = true;
			}
			else
			{
				Frame.PlaySound(MenuSound::Refused);
			}
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			// The last thing laid taken back; with nothing laid, the sale is over.
			if (Sale.Count() != 0)
			{
				Frame.PlaySound(MenuSound::Cancelled);
				Sale.TakeBack();
				return;
			}
			Sale.Close();
			Sequence.SetStep(1, AwayAgain);
		}
		else
		{
			bInputsFree = true;
		}
	}

	void FItemMenu::ResumeSelling(const FRefinedPlayer& Player, bool bSold)
	{
		if (bSold)
		{
			View().Narrow(Player, Mode);
		}
		Sequence.SetStep(0, Selling);
		bInputsFree = true;
		View().bLogicHeld = false;
	}

	void FSalePallet::WhileOpening(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(Opens);
		}
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FSalePallet::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(ShownLoop);
		}
		const FItemMenu& Menu = Frame.Screens.Menu;
		const FPlayerInventory& Source = Menu.View().Shown(Frame.Player);
		const FInventoryItem* Front = Source.RecordAt(Menu.ChosenPlace());
		FrontPrice = Front != nullptr && !Frame.Player.Inventory.IsWorn(*Front) && FPlayerInventory::Present(*Front)
			&& !FPlayerInventory::OnPallet(*Front) ? Shop::SellingPrice(*Front) : 0;
		int32& Total = Frame.Screens.Shop->Total;
		Total = FrontPrice;
		if (!Laid.empty())
		{
			Total = 0;
			for (const FPalletItem& Each : Laid)
			{
				const FInventoryItem* Record = Each.From->RecordAt(Each.Place);
				Total += Record != nullptr ? Shop::SellingPrice(*Record) : 0;
			}
		}
	}

	void FSalePallet::WhileClosing(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(Closes);
			Clear();
		}
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	void FSalePallet::InStep(FScreenFrame& Frame, uint16 Current)
	{
		if (Current != Selling)
		{
			return;
		}
		FQuestionDialog& Question = Frame.Screens.Question;
		if (Sequence.OnEntry(0, true))
		{
			Question.Ask(SellThese);
		}
		if (!Question.Closed())
		{
			return;
		}
		const bool bSold = Question.Answer() == FQuestionDialog::EAnswer::Yes;
		if (bSold)
		{
			SellAll(Frame);
		}
		Sequence.SetStep(0, ScreenStep::Running);
		Frame.Screens.Menu.ResumeSelling(Frame.Player, bSold);
	}

	void FSalePallet::SellAll(FScreenFrame& Frame)
	{
		const FItemView& View = Frame.Screens.Menu.View();
		if (Laid.empty())
		{
			Lay(View.Shown(Frame.Player), View.FrontPlace());
		}
		// Each leaves its record emptied where it is, so that the places of the others hold until all are gone.
		for (const FPalletItem& Each : Laid)
		{
			if (FInventoryItem* Record = Each.From->RecordAt(Each.Place))
			{
				FPlayerInventory::TakeOne(*Record);
			}
		}
		FPlayerInventory& Bag = Frame.Player.Inventory;
		int32& Total = Frame.Screens.Shop->Total;
		Bag.Gold = std::clamp(Bag.Gold + Total, 0, MostGold);
		Total = 0;
		Bag.PutInOrder();
		if (Frame.Screens.Exchange != nullptr)
		{
			Frame.Screens.Exchange->Box.Shown(Frame.Player).PutInOrder();
		}
		Clear();
		Frame.PlaySound(MenuSound::Paid);
	}
}
