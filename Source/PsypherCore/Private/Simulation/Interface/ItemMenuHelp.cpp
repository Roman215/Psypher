#include "Simulation/Interface/ItemMenu.h"

#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/PlayerInventory.h"

#include "ItemMenuSteps.h"

namespace Psypher
{
	namespace
	{
		constexpr int32 Egg = 0xD4, Unmixable = 0x193;
		/** The kinds of item that are used in their own way; a text (or a key item) is only used. */
		constexpr int32 SeedKind = 0, MaterialKind = 3, AccessoryKind = 4, PotionKind = 6, TextKind = 15;

		/** The game's lines that name the buttons, and what they do. */
		namespace HelpLine
		{
			constexpr int32 Circle = 823, Square = 824, Triangle = 825, TouchPad = 826;
			constexpr int32 Use = 827, Mix = 828, Execute = 829, Add = 830, LookUp = 831, Plant = 832, PlantInBulk = 833,
				PutOn = 834, TakeOff = 835, Equipment = 836, Sell = 837, SellInBulk = 838, Eat = 839, EatInBulk = 840;
		}

		/** The lines that name a view's buttons, by what its front is: for the ring, whose front has its own buttons
		 * beside it, and for the bag. */
		enum EFront : std::size_t { Used, Nothing, Mixed, Unworn, Worn, Seed, Eaten, MixedInto, MixedDetails };
		constexpr int32 RingLines[] = {770, 772, 776, 781, 782, 778, 770, 793, 794};
		constexpr int32 BagLines[] = {771, 773, 777, 783, 784, 779, 774, 795, 796};
		/** Those of the menu's other steps. */
		constexpr int32 SeedsLine = 780, FoodLine = 775, RecipeList = 797, Recipe = 798, RecipeDetails = 799;
		constexpr int32 SellRingWithBox = 785, SellRing = 786, SellBagWithBox = 787, SellBag = 788, SellBox = 789;

		EFront FrontOf(const FInventoryItem* Record, const FRefinedPlayer& Player)
		{
			if (Record == nullptr || !FPlayerInventory::Present(*Record))
			{
				return Nothing;
			}
			switch (Record->Item != 0 ? ItemKind(Record->Item) : -1)
			{
			case SeedKind: return Seed;
			case MaterialKind:
			case PotionKind: return Mixing::Taught(Player) && Record->Item != Unmixable ? Mixed : Used;
			case AccessoryKind: return Player.Inventory.IsWorn(*Record) ? Worn : Unworn;
			default: return FPlayerInventory::IsFood(*Record) ? Eaten : Used;
			}
		}
	}

	const FInventoryItem* FItemMenu::Chosen(const FRefinedPlayer& Player) const
	{
		return View().Shown(Player).RecordAt(View().FrontPlace());
	}

	std::vector<FItemMenu::FButtonHelp> FItemMenu::Help(const FStageScreens& Screens, const FRefinedObjects& Objects,
		const FRefinedPlayer& Player) const
	{
		using EForm = FButtonHelp::EForm;
		const FInventoryItem* Record = Chosen(Player);
		if (Record == nullptr || FPlayerInventory::Exhausted(*Record))
		{
			return {};
		}
		if (Screens.Mix.Running() && Screens.Mix.Page == FMagicMix::EPage::Pallet)
		{
			return {{HelpLine::Circle, HelpLine::Execute}, {HelpLine::Square, HelpLine::Add},
				{HelpLine::Triangle, HelpLine::LookUp}};
		}
		if (Mode == EMenuMode::Selling)
		{
			return {{HelpLine::Circle, HelpLine::Sell, false, EForm::Wider},
				{HelpLine::Square, HelpLine::SellInBulk, false, EForm::Wider}};
		}
		const bool bPresent = FPlayerInventory::Present(*Record);
		const bool bUsable = bPresent && (Record->Item != Egg || MayLayDown(Player));
		const FButtonHelp Use{HelpLine::Circle, HelpLine::Use, !bUsable};
		const FButtonHelp Mix{HelpLine::Square, HelpLine::Mix, !MayMix(Objects, Player, Record)};
		switch (Record->Item != 0 ? ItemKind(Record->Item) : -1)
		{
		case SeedKind:
		{
			const bool bPlantable = bPresent && MayLayDown(Player) && Objects.LyingItems() < FRefinedObjects::MostLyingItems;
			return {{HelpLine::Circle, HelpLine::Plant, !bPlantable, EForm::Wide},
				{HelpLine::Square, HelpLine::PlantInBulk, !bPlantable, EForm::Wide}};
		}
		case MaterialKind:
			return {{HelpLine::Circle, HelpLine::Use, Mix.bBarred}, Mix};
		case AccessoryKind:
			return {{HelpLine::Circle, Player.Inventory.IsWorn(*Record) ? HelpLine::TakeOff : HelpLine::PutOn, !bPresent,
				EForm::Wider}, {HelpLine::TouchPad, HelpLine::Equipment, !bPresent, EForm::Wider}};
		case PotionKind:
			return Mixing::Taught(Player) ? std::vector<FButtonHelp>{Use, Mix} : std::vector<FButtonHelp>{Use};
		case TextKind:
			return {Use};
		default:
			break;
		}
		if (FPlayerInventory::IsFood(*Record))
		{
			return {{HelpLine::Circle, HelpLine::Eat, !bPresent, EForm::Wide},
				{HelpLine::Square, HelpLine::EatInBulk, !bPresent, EForm::Wide}};
		}
		return Record->Item == Egg ? std::vector<FButtonHelp>{Use} : std::vector<FButtonHelp>{};
	}

	std::optional<FItemMenu::FTold> FItemMenu::Tells(const FStageScreens& Screens, const FRefinedPlayer& Player) const
	{
		const uint16 Current = Step();
		if (Current != ScreenStep::Running && (Current < ItemMenuSteps::MixingWith || Current == ItemMenuSteps::Equipping))
		{
			return std::nullopt;
		}
		const std::span<const int32> Lines = bBagShown ? BagLines : RingLines;
		const FInventoryItem* Record = Chosen(Player);
		FTold Told{Lines[FrontOf(Record, Player)], Record};
		bool bDescribes = true;
		switch (Current)
		{
		case ItemMenuSteps::MixingWith:
			bDescribes = Screens.Mix.Page == FMagicMix::EPage::Pallet;
			Told.Line = bDescribes ? Lines[Screens.Mix.bDetails ? MixedDetails : MixedInto]
				: Screens.Mix.Page == FMagicMix::EPage::List ? RecipeList : Screens.Mix.bDetails ? RecipeDetails : Recipe;
			break;
		case ItemMenuSteps::LayingSeeds:
			Told.Line = bBagShown ? SeedsLine : -1;
			break;
		case ItemMenuSteps::LayingFood:
			Told.Line = bBagShown ? FoodLine : -1;
			break;
		case ItemMenuSteps::Selling:
			Told.Line = bBoxShown ? SellBox : bBagShown ? (bMayOpenBox ? SellBagWithBox : SellBag)
				: bMayOpenBox ? SellRingWithBox : SellRing;
			break;
		default:
			break;
		}
		if (!bDescribes || Record == nullptr || Record->Item == 0 || FPlayerInventory::Exhausted(*Record)
			|| FPlayerInventory::OnPallet(*Record))
		{
			Told.Record = nullptr;
		}
		return Told;
	}
}
