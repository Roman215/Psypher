#include "Simulation/Interface/ItemMenu.h"

#include "Formats/RefinedParameters.h"
#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/PlayerInventory.h"

#include "ItemMenuSteps.h"

#include <cmath>

namespace Psypher
{
	using namespace ItemMenuSteps;

	namespace
	{
		/** The frames the bag's view slides aside for a pallet or back (ITEMBAG.PALLET_MOVE_TIME). */
		constexpr std::size_t SlideFrames = 5801;
		/** A pallet's steps beside the view: brought up, read, put away. */
		constexpr uint16 BroughtUp = 0, Read = 1, AwayAgain = 2;
		/** Bringing one up: the side chosen, the view sliding, it opening, the first icon flying. */
		constexpr uint16 Choosing = 0, Sliding = 1, Opened = 2, Landing = 3;
		/** Putting one away: it closing, the view sliding back, done. */
		constexpr uint16 Leaving = 0, SlidingBack = 1, Done = 2;

		/** Half the stage's view, as it is at its usual zoom: she stands left or right of the middle. */
		constexpr float HalfView = 400.0f;
		constexpr int32 AboutMiddle = 5;
		/** Where the camera puts her beside a pallet: across from its side, and up. */
		constexpr float Aside = 100.0f, Above = -120.0f;

		/** The messages that a pallet is full and that an accessory is worn. */
		constexpr int32 PalletFull = 0x8F, AccessoryWorn = 0x41D;
		/** The accessories' steps: which way, worn in a free place, taken off, put in the last one's stead, done. */
		constexpr uint16 Weighing = 0, PuttingOn = 1, TakingOff = 2, Replacing = 3, Worn = 4;
		constexpr int32 LastPlace = 2;

		/** The side a pallet is shown on: away from her, or the way she faces while she stands about the middle. */
		float PalletSide(const FRefinedObjects& Objects, const FRefinedPlayer& Player)
		{
			const float Across = Objects.AcrossView(Player);
			const int32 Left = static_cast<int32>(std::abs(-HalfView - Across));
			const int32 Right = static_cast<int32>(std::abs(HalfView - Across));
			if (std::abs(Left - Right) < AboutMiddle)
			{
				return Player.Facing();
			}
			return Left < Right ? 1.0f : -1.0f;
		}

		/** How far a slide is, by its age. */
		float SlideShare(FScreenFrame& Frame, uint32 Age)
		{
			return static_cast<float>(Age) / static_cast<float>(Frame.Objects.Parameters().Int(SlideFrames));
		}
	}

	void FItemMenu::SetMode(EMenuMode Next)
	{
		Mode = Next;
		Ring.Listing = Next;
	}

	void FItemMenu::SwapViews(FScreenFrame& Frame, bool bForBox)
	{
		if (Sequence.Steps()[1] == 0)
		{
			if (Sequence.OnEntry(1, true))
			{
				View().Close();
			}
			if (View().Step() == ScreenStep::Closed)
			{
				Sequence.NextStep(1);
			}
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			if (bForBox)
			{
				bBoxShown = !bBoxShown;
			}
			else
			{
				// The save keeps the view she leaves it with.
				bBagShown = !bBagShown;
				Frame.Player.Progress.bShowsWholeBag = bBagShown;
			}
			View().Open();
		}
		if (View().Running())
		{
			Sequence.SetStep(0, ReadingStep());
		}
	}

	bool FItemMenu::BringUp(FScreenFrame& Frame, FItemPallet& Pallet, EMenuMode With)
	{
		FPlayerInventory& Inventory = Frame.Player.Inventory;
		bInputsFree = false;
		switch (Sequence.Steps()[2])
		{
		case Choosing:
			Bag.bCursorHidden = bBagShown || Bag.bCursorHidden;
			Pallet.Side = PalletSide(Frame.Objects, Frame.Player);
			Frame.Objects.FramePlayer({Pallet.Side * Aside, Above});
			Sequence.SetStep(2, bBagShown ? Sliding : Opened);
			return false;
		case Sliding:
			Bag.Aside = Pallet.Side * SlideShare(Frame, Sequence.Ages()[2]);
			if (static_cast<uint32>(Frame.Objects.Parameters().Int(SlideFrames)) <= Sequence.Ages()[2])
			{
				Sequence.SetStep(2, Opened);
			}
			return false;
		case Opened:
			if (Sequence.OnEntry(2, true))
			{
				Bag.bCursorHidden = !bBagShown && Bag.bCursorHidden;
				Pallet.Open();
			}
			if (!Pallet.Running())
			{
				return false;
			}
			BroughtWith = View().FrontPlace();
			if (With == EMenuMode::Mixing)
			{
				Frame.Screens.Mix.SetBase(Inventory, BroughtWith);
				SetMode(With);
				if (!bBagShown)
				{
					Ring.TurnTo(Frame.Objects.Settings.Options.MixingOpensAt);
				}
			}
			else
			{
				Pallet.Lay(Inventory, BroughtWith);
				SetMode(With);
				View().Narrow(Frame.Player, With);
			}
			Sequence.SetStep(2, Landing);
			return false;
		case Landing:
			return !Pallet.Flying();
		default:
			return false;
		}
	}

	bool FItemMenu::PutAway(FScreenFrame& Frame, const FItemPallet& Pallet)
	{
		bInputsFree = false;
		switch (Sequence.Steps()[2])
		{
		case Leaving:
			if (Pallet.Step() != ScreenStep::Closed)
			{
				return false;
			}
			SetMode(EMenuMode::Browsing);
			Bag.bCursorHidden = bBagShown || Bag.bCursorHidden;
			Sequence.SetStep(2, bBagShown ? SlidingBack : Done);
			return false;
		case SlidingBack:
			Bag.Aside = Pallet.Side * (1.0f - SlideShare(Frame, Sequence.Ages()[2]));
			if (static_cast<uint32>(Frame.Objects.Parameters().Int(SlideFrames)) <= Sequence.Ages()[2])
			{
				Sequence.SetStep(2, Done);
			}
			return false;
		case Done:
			Bag.bCursorHidden = !bBagShown && Bag.bCursorHidden;
			Frame.Player.FrameForItem();
			return true;
		default:
			return false;
		}
	}

	bool FItemMenu::LayOn(FScreenFrame& Frame, FItemPallet& Pallet)
	{
		FPlayerInventory& Inventory = View().Shown(Frame.Player);
		const int32 Place = View().FrontPlace();
		if (!FItemPallet::Admits(Inventory, Place))
		{
			Frame.PlaySound(MenuSound::Refused);
			return false;
		}
		if (Pallet.Full())
		{
			Frame.Refuse(PalletFull);
			return false;
		}
		Frame.PlaySound(MenuSound::Decided);
		Pallet.Lay(Inventory, Place);
		return true;
	}

	bool FItemMenu::TakeFrom(FItemPallet& Pallet)
	{
		const bool bLast = Pallet.Count() <= 1;
		Pallet.TakeBack();
		return bLast;
	}

	void FItemMenu::Resume(const FRefinedPlayer& Player)
	{
		if (BroughtWith != -1)
		{
			if (bBagShown)
			{
				Bag.Reset(Player);
			}
			else if (Ring.ShowPlace(Player, BroughtWith))
			{
				bReady = false;
			}
			BroughtWith = -1;
		}
		Sequence.SetStep(0, ScreenStep::Running);
		Sequence.StopRepeating = true;
	}

	void FItemMenu::MixStep(FScreenFrame& Frame)
	{
		FMagicMix& Mix = Frame.Screens.Mix;
		FPlayerInventory& Inventory = Frame.Player.Inventory;
		switch (Sequence.Steps()[1])
		{
		case BroughtUp:
			if (BringUp(Frame, Mix, EMenuMode::Mixing))
			{
				Sequence.SetStep(1, Read);
			}
			return;
		case Read:
			if (Mix.Running() && Mix.Page == FMagicMix::EPage::Pallet)
			{
				if (!bReady)
				{
					return;
				}
				bInputsFree = false;
				if (!ReadMixing(Frame, Mix))
				{
					return;
				}
				Mix.Consider(Inventory, View().FrontPlace());
			}
			// The view stands still behind the recipes.
			View().bPaused = Mix.Page != FMagicMix::EPage::Pallet;
			if (!View().bPaused && Mix.Step() == ScreenStep::Closed)
			{
				Sequence.NextStep(1);
			}
			return;
		case AwayAgain:
			if (PutAway(Frame, Mix))
			{
				// What was mixed is at the ring's front already; let go of, the base is turned to again.
				if (bBagShown)
				{
					BroughtWith = -1;
				}
				Resume(Frame.Player);
			}
			return;
		default:
			return;
		}
	}

	bool FItemMenu::ReadMixing(FScreenFrame& Frame, FMagicMix& Mix)
	{
		FPlayerInventory& Inventory = Frame.Player.Inventory;
		FLessons& Lessons = Frame.Objects.Lessons;
		const FInventoryItem* Front = Inventory.RecordAt(View().FrontPlace());
		if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			if (Mix.Flying())
			{
				return false;
			}
			if (!Lessons.MayMixWith(Front))
			{
				Frame.PlaySound(MenuSound::Refused);
				return false;
			}
			if (Mix.MayMix(Frame))
			{
				Frame.PlaySound(MenuSound::Decided);
				View().bLogicHeld = true;
				Mix.Mix();
				Sequence.StopRepeating = true;
			}
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			// The last thing laid taken back; with nothing laid, the mixing let go of; a lesson may hold either.
			if (!Lessons.TakeBack(Front, 0 < Mix.Count()))
			{
				return false;
			}
			Frame.PlaySound(MenuSound::Cancelled);
			if (Mix.Count() < 1)
			{
				Mix.ReleaseBase(Inventory);
				Mix.Close();
				Sequence.StopRepeating = true;
			}
			else
			{
				Mix.TakeBack();
			}
		}
		else if (Frame.Pressed(ELogicalInput::MenuSquare))
		{
			if (!Lessons.MayLay(Front))
			{
				Frame.PlaySound(MenuSound::Refused);
				return false;
			}
			if (Front != nullptr && Inventory.IsWorn(*Front))
			{
				Frame.Refuse(AccessoryWorn);
				Sequence.StopRepeating = true;
				return false;
			}
			const std::optional<FInventoryItem> Laid = Front != nullptr ? std::optional(*Front) : std::nullopt;
			if (LayOn(Frame, Mix))
			{
				Lessons.Laid(Laid ? &*Laid : nullptr);
			}
		}
		else if (Frame.Pressed(ELogicalInput::MenuTriangle))
		{
			if (Mix.Flying())
			{
				return false;
			}
			Mix.OpenList();
			Sequence.StopRepeating = true;
		}
		else
		{
			bInputsFree = true;
		}
		return true;
	}

	void FItemMenu::SeedsStep(FScreenFrame& Frame)
	{
		FSeedPallet& Pallet = Frame.Screens.Seeds;
		switch (Sequence.Steps()[1])
		{
		case BroughtUp:
			if (BringUp(Frame, Pallet, EMenuMode::Seeds))
			{
				Sequence.SetStep(1, Read);
			}
			return;
		case Read:
			if (!bReady)
			{
				return;
			}
			bInputsFree = false;
			if (Frame.Pressed(ELogicalInput::MenuConfirm))
			{
				Frame.PlaySound(MenuSound::Decided);
				SetMode(EMenuMode::Browsing);
				State = EState::SeedsTaken;
			}
			else if (Frame.Pressed(ELogicalInput::MenuSquare))
			{
				if (MayPlant(Frame, Frame.Player.Inventory.RecordAt(View().FrontPlace()), Pallet.Count()))
				{
					LayOn(Frame, Pallet);
				}
				else
				{
					Frame.PlaySound(MenuSound::Refused);
				}
			}
			else if (Frame.Pressed(ELogicalInput::MenuCancel))
			{
				Frame.PlaySound(MenuSound::Cancelled);
				if (TakeFrom(Pallet))
				{
					Pallet.Close();
					Sequence.SetStep(1, AwayAgain);
				}
			}
			else
			{
				bInputsFree = true;
			}
			return;
		case AwayAgain:
			if (PutAway(Frame, Pallet))
			{
				Resume(Frame.Player);
			}
			return;
		default:
			return;
		}
	}

	void FItemMenu::FoodStep(FScreenFrame& Frame)
	{
		FFoodPallet& Pallet = Frame.Screens.Food;
		switch (Sequence.Steps()[1])
		{
		case BroughtUp:
			if (BringUp(Frame, Pallet, EMenuMode::Food))
			{
				Sequence.SetStep(1, Read);
			}
			return;
		case Read:
			if (!bReady)
			{
				return;
			}
			bInputsFree = false;
			if (Frame.Pressed(ELogicalInput::MenuConfirm))
			{
				Frame.PlaySound(MenuSound::Decided);
				Frame.Player.MakeEffect(EffectKind::FoodInTurn, -1, {static_cast<float>(Pallet.Count()), 0.0f, 0.0f});
				Pallet.Close();
				State = EState::FoodTaken;
				SetMode(EMenuMode::Browsing);
			}
			else if (Frame.Pressed(ELogicalInput::MenuSquare))
			{
				const FInventoryItem* Record = Frame.Player.Inventory.RecordAt(View().FrontPlace());
				if (Record != nullptr && FPlayerInventory::IsFood(*Record))
				{
					LayOn(Frame, Pallet);
				}
				else
				{
					Frame.PlaySound(MenuSound::Refused);
				}
			}
			else if (Frame.Pressed(ELogicalInput::MenuCancel))
			{
				Frame.PlaySound(MenuSound::Cancelled);
				if (TakeFrom(Pallet))
				{
					Pallet.Close();
					Sequence.SetStep(1, AwayAgain);
				}
			}
			else
			{
				bInputsFree = true;
			}
			return;
		case AwayAgain:
			if (PutAway(Frame, Pallet))
			{
				if (bBagShown)
				{
					Bag.Reset(Frame.Player);
				}
				else if (BroughtWith == -1)
				{
					Ring.ResetTo(Frame.Player, ItemRingKind::Seed);
				}
				Resume(Frame.Player);
			}
			return;
		default:
			return;
		}
	}

	void FItemMenu::EquipStep(FScreenFrame& Frame)
	{
		FEquipScreen& Equip = Frame.Screens.Equip;
		if (Sequence.OnEntry(0, true))
		{
			Equip.Open();
			View().bPaused = true;
		}
		else if (Equip.Closed())
		{
			View().bPaused = false;
			View().Reset(Frame.Player);
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FItemMenu::WearStep(FScreenFrame& Frame)
	{
		FRefinedPlayer& Player = Frame.Player;
		FAccessoryPallet& Pallet = Frame.Screens.Accessories;
		const FInventoryItem* Record = Player.Inventory.RecordAt(View().FrontPlace());
		const uint16 Current = Sequence.Steps()[1];
		const bool bEntered = Sequence.OnEntry(1, true);
		switch (Current)
		{
		case Weighing:
			bInputsFree = false;
			Sequence.SetStep(1, Record != nullptr && Player.Inventory.IsWorn(*Record) ? TakingOff : PuttingOn);
			return;
		case PuttingOn:
			if (bEntered)
			{
				const int32 Free = Player.Inventory.FreePlace();
				if (Free == -1)
				{
					Sequence.SetStep(1, Replacing);
					return;
				}
				Pallet.Send(Free);
				return;
			}
			break;
		case TakingOff:
			if (bEntered)
			{
				if (Record != nullptr)
				{
					Pallet.Send(Player.Inventory.WornPlace(*Record));
					Player.TakeOffAccessory(Record->Serial);
				}
				return;
			}
			if (!Pallet.Flying())
			{
				Sequence.SetStep(1, Worn);
			}
			return;
		case Replacing:
			if (bEntered)
			{
				// With no place free, the last one's accessory makes way.
				Pallet.Send(LastPlace);
				Player.TakeOffAccessory(Player.Inventory.Worn[static_cast<std::size_t>(LastPlace)]);
				return;
			}
			break;
		case Worn:
			View().Reset(Player);
			bInputsFree = true;
			Sequence.SetStep(0, ScreenStep::Running);
			Sequence.StopRepeating = true;
			return;
		default:
			return;
		}
		// Its icon there, it is worn.
		if (!Pallet.Flying())
		{
			if (Record != nullptr)
			{
				Player.WearAccessory(Record->Serial, Player.Inventory.FreePlace());
			}
			Sequence.SetStep(1, Worn);
		}
	}
}
