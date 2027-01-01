#include "Simulation/Interface/MagicMix.h"

#include "Formats/RefinedParameters.h"
#include "Simulation/Effects/MixedItemEffect.h"
#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The mixing's parameters (MAGICMIX.*): its place on its side, the laid icons' scale, the base's icon's place and
		 * the laid icons' rows. */
		namespace Parameter
		{
			constexpr std::size_t PosX = 5908, PosY = 5909, IconScale = 5915, BaseX = 5916, BaseY = 5917;
			constexpr std::size_t RowX = 5939, RowY = 5940, StepX = 5941, StepY = 5942, SecondRowX = 5943;
			constexpr std::size_t FlashPace = 5956;
		}
		/** The icons of the first row. */
		constexpr int32 FirstRow = 6;

		/** Its animations, Gwendolyn's: opening, shown, closing; and the flash as it is made. */
		constexpr int32 Opens = 0x1E1, ShownLoop = 0x1E2, Closes = 0x1E3, FlashAnimation = 0x251;
		constexpr int32 BestGrade = 8;

		/** The steps of the mixing under way: begun, the one item laid, the items sent off, awaited, the flash, made. */
		constexpr uint16 Begun = 0, LaidAtOnce = 1, Sending = 2, Awaiting = 3, Flashing = 4, Finished = 5;
		/** The frames the one item has to fly to its place, those between two items sent, and the longest wait. */
		constexpr uint32 LayFrames = 61, SendInterval = 5, LongestWait = 200;
		constexpr uint32 LeastClosing = 10;

		/** The messages that nothing is there to mix, that an accessory is worn, and that a recipe is not found yet. */
		constexpr int32 NothingToMix = 0x41C, AccessoryWorn = 0x41D, RecipeUnknown = 0x41E;
		constexpr int32 UnknownFrames = 90;
	}

	void FMagicMix::SetAnimations(const FSpriteAnimationSet* Set)
	{
		FItemPallet::SetAnimations(Set);
		List.SetAnimations(Set);
		Recipe.SetAnimations(Set);
		Flash.SetAnimations(Set);
	}

	void FMagicMix::FinishPictures()
	{
		FItemPallet::FinishPictures();
		Flash.Step();
		List.Finish();
		Recipe.Finish();
	}

	void FMagicMix::Carry(FScreenFrame& Frame)
	{
		List.Logic(Frame);
		Recipe.Logic(Frame);
		FItemPallet::Carry(Frame);
	}

	void FMagicMix::SetBase(FPlayerInventory& Bag, int32 Place)
	{
		FInventoryItem* Record = Bag.RecordAt(Place);
		if (Record == nullptr)
		{
			return;
		}
		BaseRecord = *Record;
		BaseRecord.Flags &= static_cast<uint8>(~1u);
		Made = BaseRecord;
		Base = Place;
		if (!FPlayerInventory::LiesTogether(*Record))
		{
			Record->Flags |= 1;
		}
		CountTogether(Bag);
	}

	void FMagicMix::CountTogether(FPlayerInventory& Bag) const
	{
		const auto Leaves = [&Bag](int32 Place)
		{
			if (FInventoryItem* Record = Bag.RecordAt(Place); Record != nullptr && FPlayerInventory::LiesTogether(*Record))
			{
				FPlayerInventory::SetAside(*Record, 1);
			}
		};
		Bag.FreeTogether();
		Leaves(Base);
		for (const FPalletItem& Entry : Laid)
		{
			Leaves(Entry.Place);
		}
	}

	void FMagicMix::ReleaseBase(FPlayerInventory& Bag)
	{
		if (FInventoryItem* Record = Bag.RecordAt(Base))
		{
			Record->Flags &= static_cast<uint8>(~1u);
		}
		Base = -1;
		CountTogether(Bag);
	}

	void FMagicMix::Consider(const FPlayerInventory& Bag, int32 Place)
	{
		const FInventoryItem* Record = Bag.RecordAt(Place);
		Considered = Record != nullptr && FPlayerInventory::Present(*Record) && !FPlayerInventory::OnPallet(*Record)
			? Place : -1;
	}

	bool FMagicMix::Flashes() const { return Step() == Mixes && Sequence.Steps()[1] == Flashing; }

	bool FMagicMix::MayMix(FScreenFrame& Frame) const
	{
		if (!Laid.empty())
		{
			return true;
		}
		const FInventoryItem* Record = Frame.Player.Inventory.RecordAt(Considered);
		if (Record != nullptr && !Frame.Player.Inventory.IsWorn(*Record))
		{
			return true;
		}
		Frame.Refuse(Record != nullptr ? AccessoryWorn : NothingToMix);
		return false;
	}

	void FMagicMix::OpenList()
	{
		Page = EPage::List;
		List.Open();
		KeptItems = Laid;
		KeptBase = Base;
		Clear();
	}

	void FMagicMix::Reckon(const FRefinedPlayer& Player)
	{
		const FPlayerInventory& Bag = Player.Inventory;
		const float Ability = Player.MixingShare();
		int32 Item = BaseRecord.Item, Grade = BaseRecord.Grade, Points = BaseRecord.SortDetail;
		const auto MixIn = [&](const FInventoryItem& Added)
		{
			Item = Mixing::ResultOf(Added.Item, Item);
			Points += Mixing::PointsOf(Added, Item, Grade, Ability);
			while (Grade < BestGrade)
			{
				const int32 Next = Mixing::PointsThrough(Grade + 1) - Mixing::PointsThrough(Grade);
				if (Points < Next)
				{
					break;
				}
				Points -= Next;
				++Grade;
			}
		};
		if (Laid.empty())
		{
			if (const FInventoryItem* Record = Bag.RecordAt(Considered))
			{
				MixIn(*Record);
			}
		}
		for (const FPalletItem& Entry : Laid)
		{
			const FInventoryItem* Record = Bag.RecordAt(Entry.Place);
			MixIn(Record != nullptr ? *Record : FInventoryItem{Entry.Item});
		}
		Made.Item = Item;
		Made.SortDetail = Grade < BestGrade ? static_cast<int16>(Points) : int16{0};
		Made.Grade = static_cast<int8>(std::clamp(Grade, 0, BestGrade));
	}

	std::array<float, 2> FMagicMix::PlaceOfItem(int32 Index, const FRefinedParameters& Parameters) const
	{
		float X = static_cast<float>(Index) * Parameters.Float(Parameter::StepX) + Parameters.Float(Parameter::RowX);
		float Y = Parameters.Float(Parameter::RowY);
		if (FirstRow <= Index)
		{
			X -= Parameters.Float(Parameter::SecondRowX) + Parameters.Float(Parameter::StepX) * 6.0f;
			Y = Parameters.Float(Parameter::StepY) + Y;
		}
		return {Parameters.Float(Parameter::PosX) * Side + X, Parameters.Float(Parameter::PosY) + Y};
	}

	std::array<float, 2> FMagicMix::PlaceOfBase(const FRefinedParameters& Parameters) const
	{
		return {Parameters.Float(Parameter::PosX) * Side + Parameters.Float(Parameter::BaseX),
			Parameters.Float(Parameter::PosY) + Parameters.Float(Parameter::BaseY)};
	}

	void FMagicMix::WhileOpening(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Considered = -1;
			Base = -1;
			Page = EPage::Pallet;
		}
		Panel.Change(CharacterAnimation(Opens, Frame.Player));
		if (Panel.Marked())
		{
			Frame.PlaySound(MenuSound::MixingOpens);
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FMagicMix::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(CharacterAnimation(ShownLoop, Frame.Player));
		}
		switch (Page)
		{
		case EPage::Recipe:
			ReadRecipe(Frame);
			break;
		case EPage::List:
			ReadList(Frame);
			return;
		default:
			if (Base != -1)
			{
				Reckon(Frame.Player);
			}
			break;
		}
		if (Frame.Pressed(ELogicalInput::MenuView))
		{
			bDetails = !bDetails;
		}
	}

	void FMagicMix::ReadList(FScreenFrame& Frame)
	{
		if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			bDetails = false;
			if (!Frame.Answer(Mixing::RecipeFound(Frame.Player, List.Potion())))
			{
				Frame.Screens.Message.ShowFor(RecipeUnknown, UnknownFrames);
				return;
			}
			Recipe.Potion = List.Potion();
			List.Close();
			Recipe.Open();
			Page = EPage::Recipe;
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			// Back to the pallet as it was.
			Frame.PlaySound(MenuSound::Cancelled);
			bDetails = false;
			Page = EPage::Pallet;
			List.Close();
			Laid = KeptItems;
			SetBase(Frame.Player.Inventory, KeptBase);
		}
	}

	void FMagicMix::ReadRecipe(FScreenFrame& Frame)
	{
		if (Recipe.Choice == FRecipeChoice::EChoice::Mix)
		{
			Mix();
			Page = EPage::Pallet;
		}
		else if (Recipe.Choice == FRecipeChoice::EChoice::Back)
		{
			List.Open();
			Page = EPage::List;
			Clear();
			ReleaseBase(Frame.Player.Inventory);
		}
	}

	void FMagicMix::WhileClosing(FScreenFrame& Frame)
	{
		Frame.Screens.Menu.bInputsFree = false;
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(CharacterAnimation(Closes, Frame.Player));
			Recipe.Close();
			Clear();
			Frame.Player.Inventory.ClearPallets();
			return;
		}
		if (Panel.Marked() && LeastClosing < Sequence.Ages()[0])
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	void FMagicMix::InStep(FScreenFrame& Frame, uint16 Step)
	{
		if (Step != Mixes)
		{
			return;
		}
		FStageEffects& Effects = Frame.Objects.Effects();
		switch (Sequence.Steps()[1])
		{
		case Begun:
			// The inputs stand as they are until it is made.
			Frame.Screens.bInputsHeld = true;
			bLaidAtOnce = Laid.empty();
			Sequence.SetStep(1, bLaidAtOnce ? LaidAtOnce : Sending);
			break;
		case LaidAtOnce:
			if (Sequence.OnEntry(1, true))
			{
				Lay(Frame.Player.Inventory, Frame.Screens.Menu.View().FrontPlace());
			}
			if (LayFrames <= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, Sending);
			}
			break;
		case Sending:
			if (Sequence.OnEntry(1, true))
			{
				Sent = 0;
			}
			if (Sequence.Ages()[1] == static_cast<uint32>(Sent) * SendInterval)
			{
				SendItem(Frame, Sent);
				++Sent;
			}
			if (Count() <= Sent)
			{
				Sequence.SetStep(1, Awaiting);
			}
			break;
		case Awaiting:
			if (LongestWait < Sequence.Ages()[1])
			{
				Effects.EndAll(StageEffectKind::MixedItem);
			}
			if (Effects.Find(StageEffectKind::MixedItem) == nullptr)
			{
				Sequence.SetStep(1, Flashing);
			}
			break;
		case Flashing:
			if (Sequence.OnEntry(1, true))
			{
				Flash.Restart(FlashAnimation, Frame.Objects.Parameters().Float(Parameter::FlashPace));
				break;
			}
			if (Flash.TurnedBack())
			{
				Sequence.NextStep(1);
			}
			break;
		case Finished:
			Finish(Frame);
			Frame.Screens.bInputsHeld = false;
			Frame.Screens.Menu.View().bLogicHeld = false;
			break;
		default:
			break;
		}
	}

	void FMagicMix::SendItem(FScreenFrame& Frame, int32 Index)
	{
		if (Index < 0 || Count() <= Index)
		{
			return;
		}
		const FPalletItem& Entry = Laid[static_cast<std::size_t>(Index)];
		const FInventoryItem* Record = Frame.Player.Inventory.RecordAt(Entry.Place);
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		SendMixedItem(Frame.Objects, Record != nullptr ? Record->Item : Entry.Item,
			Record != nullptr ? Record->Grade : int8{0}, PlaceOfItem(Index, Parameters),
			Parameters.Float(Parameter::IconScale), PlaceOfBase(Parameters));
	}

	void FMagicMix::Finish(FScreenFrame& Frame)
	{
		FRefinedPlayer& Player = Frame.Player;
		FPlayerInventory& Bag = Player.Inventory;
		Reckon(Player);
		FInventoryItem Fresh{Made.Item, Made.Grade};
		Fresh.SortDetail = Made.SortDetail;
		// It goes into her bag whatever room there is: what it took makes the room.
		Bag.Store(Fresh);
		const auto UseUp = [&Bag](int32 Place)
		{
			if (FInventoryItem* Record = Bag.RecordAt(Place))
			{
				FPlayerInventory::TakeOne(*Record);
			}
		};
		UseUp(Base);
		if (bLaidAtOnce)
		{
			UseUp(Considered);
		}
		else
		{
			for (const FPalletItem& Entry : Laid)
			{
				UseUp(Entry.Place);
			}
		}
		Considered = -1;
		Base = -1;
		Bag.PutInOrder();
		Frame.Screens.Menu.ShowMade(Player, Bag.PlaceOf(Fresh.Item, Fresh.Grade));
		Frame.Objects.Lessons.Mixed(Fresh.Item);
		Frame.Objects.Trophies.Mix(Fresh.Grade);
		Close();
	}
}
