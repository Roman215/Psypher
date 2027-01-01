#include "Simulation/Interface/ItemMenu.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/PlayerInventory.h"

#include "ItemMenuSteps.h"

namespace Psypher
{
	using namespace ItemMenuSteps;

	namespace
	{
		/** The fixed records of her bag, whose working counts it takes anew. */
		constexpr int32 FixedRecords = 34;
		/** The kinds of item it takes its own way: the seeds, the material, the accessories, the potions. */
		constexpr int32 SeedKind = 0, MaterialKind = 3, AccessoryKind = 4, PotionKind = 6;
		/** The egg, which is not laid down on a floor a body carries. */
		constexpr int32 Egg = 0xD4;
		/** The messages that as many items lie about the stage as may. */
		constexpr int32 NoRoomToThrow = 0x2E9, NoRoomToPlant = 0x2EA;
		/** The message that she holds no key. */
		constexpr int32 NoKeys = 0x2EB;
	}

	FItemMenu::FItemMenu(EMenuMode For)
	{
		SetMode(For);
		Ring.Owner = this;
	}

	void FItemMenu::SetAnimations(const FSpriteAnimationSet* Set)
	{
		FInterfaceScreen::SetAnimations(Set);
		Ring.SetAnimations(Set);
		Bag.SetAnimations(Set);
	}

	void FItemMenu::FinishPictures()
	{
		FInterfaceScreen::FinishPictures();
		Ring.Finish();
		Bag.Finish();
	}

	void FItemMenu::Carry(FScreenFrame& Frame)
	{
		Ring.Logic(Frame);
		Bag.Logic(Frame);
		if (Ring.TakeNoKeys())
		{
			Frame.Screens.Message.Show(NoKeys);
			Close();
		}
	}

	void FItemMenu::ShowAgain(const FRefinedPlayer& Player)
	{
		View().Reset(Player);
		State = EState::Shown;
	}

	void FItemMenu::ShowMade(const FRefinedPlayer& Player, int32 Place)
	{
		BroughtWith = -1;
		if (View().ShowPlace(Player, Place))
		{
			bReady = false;
		}
	}

	void FItemMenu::WhileClosed(FScreenFrame&)
	{
		if (Sequence.OnEntry(1, true))
		{
			State = EState::None;
		}
	}

	void FItemMenu::WhileOpening(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(1, true))
		{
			// Her bag put in order, and the view she left it with asked to open on it.
			Frame.Player.Inventory.PutInOrder();
			bBagShown = Mode != EMenuMode::Keys && Frame.Player.Progress.bShowsWholeBag;
			View().Open();
			// What stands over the stage goes on under this menu, though the bar in it does not.
			Frame.Screens.Experience.bWindowHeld = false;
			bReady = true;
			State = EState::Shown;
			if (Mode == EMenuMode::Selling && Frame.Screens.Exchange != nullptr)
			{
				Box = &Frame.Screens.Exchange->Box;
			}
		}
		if (View().Running())
		{
			bMayOpenBox = Frame.Objects.HasItemBox();
			Sequence.SetStep(0, ReadingStep());
			Sequence.StopRepeating = true;
		}
	}

	bool FItemMenu::MayLayDown(const FRefinedPlayer& Player)
	{
		return !(Player.Grounded() && Player.Body.Ground.Contact.Owner != -1);
	}

	bool FItemMenu::MayPlant(FScreenFrame& Frame, const FInventoryItem* Record, int32 Others)
	{
		if (Record == nullptr || ItemKind(Record->Item) != SeedKind || !FPlayerInventory::Present(*Record)
			|| !MayLayDown(Frame.Player))
		{
			return false;
		}
		if (FRefinedObjects::MostLyingItems <= Frame.Objects.LyingItems() + Others)
		{
			Frame.Refuse(NoRoomToPlant);
			return false;
		}
		return Frame.Objects.Lessons.MayUse(*Record);
	}

	bool FItemMenu::MayMix(const FRefinedObjects& Objects, const FRefinedPlayer& Player, const FInventoryItem* Record)
	{
		if (Record == nullptr || !FPlayerInventory::Present(*Record))
		{
			return false;
		}
		// Under a lesson the game asks only what it asks of an item to be used.
		if (Objects.Lessons.Running() != nullptr)
		{
			return (Record->Item != Egg || MayLayDown(Player)) && Objects.Lessons.MayUse(*Record);
		}
		return Mixing::Taught(Player) && FPlayerInventory::MayMix(*Record);
	}

	void FItemMenu::WhileRunning(FScreenFrame& Frame)
	{
		FPlayerInventory& Inventory = Frame.Player.Inventory;
		if (Sequence.OnEntry(0, true))
		{
			for (int32 Place = 0; Place < FixedRecords; ++Place)
			{
				if (FInventoryItem* Record = Inventory.RecordAt(Place))
				{
					Record->WorkingCount = Record->Count;
				}
			}
			if (Mode != EMenuMode::Keys)
			{
				Frame.Screens.Accessories.Open();
			}
		}
		// It reads nothing while the ring changes category, nor until she is in her ring action.
		if (!bReady || Frame.Player.Action() != PlayerAction::ItemRing)
		{
			return;
		}
		bInputsFree = false;
		if (Frame.Pressed(ELogicalInput::MenuView))
		{
			// The keys have no other view, and the press hides a cancel beside it.
			if (Mode != EMenuMode::Keys)
			{
				Frame.Inputs.Suppress(ELogicalInput::MenuView);
				Sequence.SetStep(0, Swapping);
				return;
			}
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Frame.PlaySound(MenuSound::Cancelled);
			Sequence.SetStep(0, Cancelling);
			return;
		}
		const FInventoryItem* Record = Inventory.RecordAt(View().FrontPlace());
		if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			Take(Frame, Record);
		}
		else if (Frame.Pressed(ELogicalInput::MenuSquare))
		{
			LayOut(Frame, Record);
		}
		else if (Frame.Pressed(ELogicalInput::MenuEquip) && Record != nullptr && ItemKind(Record->Item) == AccessoryKind)
		{
			if (Frame.Answer(FPlayerInventory::Present(*Record)))
			{
				Sequence.SetStep(0, Equipping);
			}
		}
		else if (Frame.Held(ELogicalInput::MenuTriangle))
		{
			ThrowAway(Frame, Record);
		}
		else
		{
			bInputsFree = true;
		}
	}

	void FItemMenu::Take(FScreenFrame& Frame, const FInventoryItem* Record)
	{
		Sequence.StopRepeating = true;
		if (Record == nullptr)
		{
			Frame.PlaySound(MenuSound::Refused);
			return;
		}
		switch (ItemKind(Record->Item))
		{
		case MaterialKind:
			if (Frame.Answer(MayMix(Frame.Objects, Frame.Player, Record)))
			{
				Sequence.SetStep(0, MixingWith);
			}
			return;
		case AccessoryKind:
			if (Frame.Answer(FPlayerInventory::Present(*Record) && Frame.Objects.Lessons.MayUse(*Record)))
			{
				Sequence.SetStep(0, Wearing);
			}
			return;
		case SeedKind:
			if (!Frame.Answer(MayPlant(Frame, Record, 0)))
			{
				return;
			}
			break;
		default:
			if (!Frame.Answer(FPlayerInventory::Present(*Record) && (Record->Item != Egg || MayLayDown(Frame.Player))
				&& Frame.Objects.Lessons.MayUse(*Record)))
			{
				return;
			}
			break;
		}
		// Taken: the view stands as it is until the menu closes.
		State = EState::Taken;
		View().bLogicHeld = true;
	}

	void FItemMenu::LayOut(FScreenFrame& Frame, const FInventoryItem* Record)
	{
		const int32 Kind = Record != nullptr ? ItemKind(Record->Item) : -1;
		Sequence.StopRepeating = true;
		if (Kind == SeedKind)
		{
			if (Frame.Answer(MayPlant(Frame, Record, 0)))
			{
				Sequence.SetStep(0, LayingSeeds);
			}
		}
		else if (Kind == MaterialKind || Kind == PotionKind)
		{
			// Laid out to be mixed, as the lesson allows.
			const bool bMixes = Record != nullptr && FPlayerInventory::Present(*Record) && Mixing::Taught(Frame.Player)
				&& FPlayerInventory::MayMix(*Record) && Frame.Objects.Lessons.MayMix(*Record);
			if (Frame.Answer(bMixes))
			{
				Sequence.SetStep(0, MixingWith);
			}
		}
		else if (Record != nullptr && FPlayerInventory::IsFood(*Record))
		{
			if (Frame.Answer(FPlayerInventory::Present(*Record) && Frame.Objects.Lessons.MayUse(*Record)))
			{
				Sequence.SetStep(0, LayingFood);
			}
		}
		else
		{
			bInputsFree = true;
		}
	}

	void FItemMenu::ThrowAway(FScreenFrame& Frame, const FInventoryItem* Record)
	{
		// Thrown away, with the discard pressed while triangle is held.
		if (!Frame.Pressed(ELogicalInput::MenuDiscard))
		{
			return;
		}
		if (Record == nullptr || !Frame.Player.Inventory.MayDiscard(*Record))
		{
			Frame.PlaySound(MenuSound::Refused);
			return;
		}
		if (FRefinedObjects::MostLyingItems <= Frame.Objects.LyingItems())
		{
			Frame.Refuse(NoRoomToThrow);
			Frame.PlaySound(MenuSound::Refused);
			return;
		}
		if (!Frame.Objects.Lessons.MayDiscard(*Record))
		{
			Frame.PlaySound(MenuSound::Refused);
			return;
		}
		Frame.PlaySound(MenuSound::Cancelled);
		Frame.PlaySound(MenuSound::Decided);
		Sequence.StopRepeating = true;
		State = EState::Discarded;
	}

	void FItemMenu::WhileClosing(FScreenFrame& Frame)
	{
		bInputsFree = false;
		if (Sequence.OnEntry(0, true))
		{
			if (Mode != EMenuMode::Keys)
			{
				Frame.Screens.Accessories.Close();
			}
			Frame.Player.RecountEquipment();
			View().bLogicHeld = false;
			View().Close();
		}
		if (View().Step() == ScreenStep::Closed)
		{
			if (Mode == EMenuMode::Selling)
			{
				SetMode(EMenuMode::Browsing);
				// Left at her box, it opens at the ring again.
				bBagShown = bBagShown && !bBoxShown;
				bBoxShown = false;
				Box = nullptr;
			}
			bCloseAsked = false;
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	void FItemMenu::InStep(FScreenFrame& Frame, uint16 Current)
	{
		switch (Current)
		{
		case Swapping:
		case ChangingBox: SwapViews(Frame, Current == ChangingBox); break;
		case MixingWith: MixStep(Frame); break;
		case LayingSeeds: SeedsStep(Frame); break;
		case LayingFood: FoodStep(Frame); break;
		case Selling: SellStep(Frame); break;
		case Equipping: EquipStep(Frame); break;
		case Wearing: WearStep(Frame); break;
		case Cancelling:
			if (Sequence.OnEntry(0, true))
			{
				State = EState::Cancelled;
			}
			break;
		default:
			break;
		}
	}
}
