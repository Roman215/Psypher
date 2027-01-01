#include "Simulation/Interface/ExchangeScreen.h"

#include "Formats/RefinedParameters.h"
#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/PlayerInventory.h"

namespace Psypher
{
	namespace
	{
		/** Its steps as it runs: choosing, and the views changing places. */
		constexpr uint16 Choosing = 0, ChangingOver = 1;
		/** Every box open to each character (ITEMEDIT.OPEN_ALL_ITEMBOX), and the frames the views change places over
		 * (ITEMEDIT.SCALE_TIME). */
		constexpr std::size_t AllBoxesOpen = 5842, ChangeFrames = 5861;
		/** The messages that her bag and that the box is full, and how long each stays. */
		constexpr int32 BagFull = 0x2E7, BoxFull = 0x2F1;
		constexpr int32 LastColumn = 7;
	}

	FExchangeScreen::FExchangeScreen(FRefinedPlayer& Player)
	{
		Box.BoxOf = Player.OwnBox();
		Player.Inventory.TakeWorkingCounts();
		Player.ItemBox().TakeWorkingCounts();
	}

	void FExchangeScreen::SetAnimations(const FSpriteAnimationSet* Set)
	{
		FInterfaceScreen::SetAnimations(Set);
		Bag.SetAnimations(Set);
		Box.SetAnimations(Set);
	}

	void FExchangeScreen::WhileOpening(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			From().Open();
			To().Open();
			From().bCursorHidden = false;
			To().bCursorHidden = true;
		}
		if (From().Running())
		{
			From().Reset(Frame.Player);
			To().Reset(Frame.Player);
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FExchangeScreen::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.Steps()[1] == ChangingOver)
		{
			Sequence.OnEntry(1, true);
			const int32 Frames = Frame.Objects.Parameters().Int(ChangeFrames);
			Crossed = static_cast<float>(Sequence.Ages()[1]) / static_cast<float>(Frames);
			if (static_cast<uint32>(Frames) <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, Choosing);
			}
			return;
		}
		if (Frame.Pressed(ELogicalInput::MenuTriangle))
		{
			ShowNextBox(Frame);
			return;
		}
		if (CrossOver())
		{
			Frame.PlaySound(MenuSound::CrossesOver);
			Sequence.SetStep(1, ChangingOver);
			return;
		}
		switch (From().Key)
		{
		case FItemBag::EKey::Taken: Exchange(Frame); return;
		case FItemBag::EKey::Left: Sequence.SetStep(0, ScreenStep::Closing); return;
		default: return;
		}
	}

	bool FExchangeScreen::MaySwitchBoxes(const FRefinedPlayer& Player, const FRefinedParameters& Parameters)
	{
		return Player.Progress.bAllBoxesOpen || Parameters.Float(AllBoxesOpen) != 0.0f;
	}

	void FExchangeScreen::ShowNextBox(FScreenFrame& Frame)
	{
		FRefinedPlayer& Player = Frame.Player;
		if (!MaySwitchBoxes(Player, Frame.Objects.Parameters()))
		{
			return;
		}
		Frame.PlaySound(MenuSound::NextBox);
		Box.BoxOf = (Box.BoxOf + 1) % Player.ItemBoxes.size();
		Box.Shown(Player).PutInOrder();
		Box.Reset(Player);
	}

	bool FExchangeScreen::CrossOver()
	{
		if (From().Key != (bFromBag ? FItemBag::EKey::PastLast : FItemBag::EKey::PastFirst))
		{
			return false;
		}
		To().Select(From().Row, bFromBag ? 0 : LastColumn);
		bFromBag = !bFromBag;
		From().bCursorHidden = false;
		To().bCursorHidden = true;
		return true;
	}

	void FExchangeScreen::Exchange(FScreenFrame& Frame)
	{
		FRefinedPlayer& Player = Frame.Player;
		FPlayerInventory& Source = From().Shown(Player);
		FPlayerInventory& Goal = To().Shown(Player);
		const int32 Place = From().FrontPlace();
		const FInventoryItem* Record = Source.RecordAt(Place);
		if (Record == nullptr || !FPlayerInventory::Present(*Record) || !Player.Inventory.MayDiscard(*Record))
		{
			Frame.PlaySound(MenuSound::Refused);
			return;
		}
		if (!Goal.MayStore(*Record, bFromBag ? FPlayerInventory::BoxCapacity : FPlayerInventory::Capacity(Player.Progress)))
		{
			// Refused twice over: as anything that may not go, and as the message's own.
			Frame.PlaySound(MenuSound::Refused);
			Frame.Screens.Message.Dismiss();
			Frame.Refuse(bFromBag ? BoxFull : BagFull);
			return;
		}
		Frame.PlaySound(MenuSound::Decided);
		Goal.Store(*Record, !bFromBag);
		Source.TakeOneAt(Place);
		Source.PutInOrder();
		Goal.PutInOrder();
		From().Reset(Player);
		To().Reset(Player);
	}

	void FExchangeScreen::WhileClosing(FScreenFrame&)
	{
		if (Sequence.OnEntry(1, true))
		{
			From().Close();
			To().Close();
			Bag.bCursorHidden = Box.bCursorHidden = false;
		}
		if (From().Step() == ScreenStep::Closed)
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	void FExchangeScreen::Carry(FScreenFrame& Frame)
	{
		Bag.Logic(Frame);
		Box.Logic(Frame);
	}

	void FExchangeScreen::FinishPictures()
	{
		Bag.Finish();
		Box.Finish();
	}
}
