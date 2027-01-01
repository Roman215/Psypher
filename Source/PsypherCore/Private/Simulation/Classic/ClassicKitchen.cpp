#include "Simulation/Classic/ClassicKitchen.h"

#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicShop.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Simulation
{
	namespace
	{
		/** Its sounds: a row taken, a recipe she cannot have, leaving, a row pointed at, a page turned. */
		constexpr int32 TakesSound = 0x14E, CannotSound = 0x151, LeavesSound = 0x14F, PointsSound = 0x14D, TurnsSound = 0x125;
		/** A way held on goes on from its step so far, then every so many. */
		constexpr int32 RepeatsFirst = 15, RepeatsThen = 4;
		/** How much of the way it goes in a step, and how little that is once it is there. */
		constexpr float Slides = 0.1f, Settled = 0.5f;
		/** The camera goes so far right of where it stands while the menu is all in. */
		constexpr float CameraFrom = 300.0f, CameraBy = 128.0f;
		/** The layer of the screen the ingredients are shown on, and where each is, the wide screen's places. */
		constexpr uint8 IngredientLayer = 0x3C;
		constexpr std::array<std::array<float, 2>, FClassicKitchen::Rows> IngredientsAt{{
			{187.0f, 136.5f}, {222.0f, 183.5f}, {250.0f, 128.5f}, {285.0f, 175.5f}, {313.0f, 120.5f}, {348.0f, 167.5f}}};

		bool IsCoin(uint16 Item) { return ClassicItem::FirstCoin <= Item && Item < ClassicItem::FirstCoin + FClassicPurse::Kinds; }
		std::size_t CoinKind(uint16 Item) { return static_cast<std::size_t>(Item - ClassicItem::FirstCoin); }
		/** Where her bags' option keeps each thing in its place. */
		constexpr int32 PlacesKept = 0x1A4;
	}

	FClassicKitchen::FClassicKitchen(EClassicKitchen InKitchen, FClassicKitchenKept& InKept, const IClassicKitchenLooks* InLooks)
		: Own(InKitchen), Kept(InKept), Looks(InLooks)
	{
		Kept.Page = std::clamp(Kept.Page, 0, Pages() - 1);
		Kept.Row = std::clamp(Kept.Row, 0, Rows - 1);
		Fill();
	}

	const FClassicRecipe* FClassicKitchen::RecipeOf(int32 OfRow) const
	{
		const int32 Index = First() + OfRow;
		if (OfRow < 0 || Rows <= OfRow || Count() <= Index) { return nullptr; }
		return &ClassicRecipes(Own)[static_cast<std::size_t>(Index)];
	}

	const FClassicRecipe* FClassicKitchen::Chosen() const
	{
		return Taken ? &ClassicRecipes(Own)[static_cast<std::size_t>(*Taken)] : nullptr;
	}

	float FClassicKitchen::CameraX() const { return (1.0f - Slid / Out) * CameraBy + CameraFrom; }

	void FClassicKitchen::Step(const FClassicPad& Pad, FClassicWorld& World, FClassicPlayer& Her, FClassicFlags& Flags)
	{
		if (Now == EPart::Gone) { return; }
		Said = 0;
		Named.reset();
		switch (Now)
		{
		case EPart::Comes: Come(); break;
		case EPart::Chooses: Choose(Pad, World, Her, Flags); break;
		case EPart::Goes: Go(); break;
		default: break;
		}
		Moved = ((bIn ? 0.0f : Out) - Slid) * Slides;
		Slid += Moved;
		if (FClassicActor* const Camera = World.Find("camera")) { Camera->Place[0] = CameraX(); }
	}

	void FClassicKitchen::Enter(EPart Part)
	{
		Now = Part;
		bBegins = true;
	}

	void FClassicKitchen::EnterLine(EChoosing Choosing)
	{
		Line = Choosing;
		bLineBegins = true;
	}

	void FClassicKitchen::Come()
	{
		if (std::exchange(bBegins, false)) { bIn = true; }
		// It is chosen from as soon as it begins to come.
		if (std::fabs(Moved) <= Settled) { Enter(EPart::Chooses); }
	}

	void FClassicKitchen::Go()
	{
		if (std::exchange(bBegins, false))
		{
			ClearIngredients();
			bIn = false;
			return;
		}
		if (std::fabs(Moved) <= Settled) { Now = EPart::Gone; }
	}

	void FClassicKitchen::Choose(const FClassicPad& Pad, FClassicWorld& World, FClassicPlayer& Her, FClassicFlags& Flags)
	{
		if (std::exchange(bBegins, false)) { EnterLine(EChoosing::Rows); }
		switch (Line)
		{
		case EChoosing::Rows: ChooseRow(Pad, World, Her, Flags); break;
		case EChoosing::Takes:
			if (std::exchange(bLineBegins, false)) { SetPointer(PointerTakes); }
			if (PointerOver()) { EnterLine(EChoosing::Asks); }
			break;
		case EChoosing::Asks:
			if (std::exchange(bLineBegins, false))
			{
				SetPointer(PointerAsks);
				if (World.Shops != nullptr) { World.Shops->Ask(Asks); }
			}
			switch (World.Shops != nullptr ? World.Shops->Answer() : IClassicShops::EAnswer::Yes)
			{
			case IClassicShops::EAnswer::Yes:
				Orders(Her, Flags, World.Mends.bSpendsCooksCoins);
				SetPointer(PointerAway);
				Enter(EPart::Goes);
				break;
			case IClassicShops::EAnswer::No: EnterLine(EChoosing::Rows); break;
			default: break;
			}
			break;
		default: break;
		}
	}

	void FClassicKitchen::ChooseRow(const FClassicPad& Pad, FClassicWorld& World, FClassicPlayer& Her, const FClassicFlags& Flags)
	{
		if (std::exchange(bLineBegins, false))
		{
			Taken.reset();
			SetPointer(PointerAway);
			ClearIngredients();
		}
		const int32 PointerBefore = PointerAnimation;
		if (Pad.Pressed(EClassicButton::Take))
		{
			SaysLeft = 0;
			if (PointerAnimation == PointerOn && Filled[static_cast<std::size_t>(Kept.Row)])
			{
				if (Knows(Flags, Kept.Row) && HasAll())
				{
					Play(World, TakesSound);
					EnterLine(EChoosing::Takes);
				}
				else
				{
					SaysLeft = SaysFor;
					Play(World, CannotSound);
				}
			}
			else if (PointerAnimation != PointerOn)
			{
				Play(World, PointsSound);
				ShowIngredients(World, Her, Flags);
				SetPointer(PointerOn);
			}
		}
		else if (Pad.Pressed(EClassicButton::Cancel))
		{
			SaysLeft = 0;
			Play(World, LeavesSound);
			SetPointer(PointerAway);
			Enter(EPart::Goes);
		}
		else if (Pad.Repeats(EClassicButton::Right, RepeatsFirst, RepeatsThen)) { TurnPage(1, World); }
		else if (Pad.Repeats(EClassicButton::Left, RepeatsFirst, RepeatsThen)) { TurnPage(-1, World); }
		else if (const bool bDown = Pad.Repeats(EClassicButton::Down, RepeatsFirst, RepeatsThen); bDown || Pad.Repeats(EClassicButton::Up, RepeatsFirst, RepeatsThen))
		{
			SaysLeft = 0;
			int32 To = Kept.Row;
			if (PointerAnimation != PointerAway)
			{
				for (int32 Tried = 1; Tried < Rows; ++Tried)
				{
					const int32 Next = (Kept.Row + (bDown ? Tried : Rows - Tried)) % Rows;
					if (Filled[static_cast<std::size_t>(Next)])
					{
						To = Next;
						break;
					}
				}
			}
			// Round to the same row, nothing happens.
			if (To != Kept.Row || PointerAnimation == PointerAway)
			{
				Kept.Row = To;
				Play(World, PointsSound);
				SetPointer(PointerOn);
				ShowIngredients(World, Her, Flags);
			}
		}
		if (0 < SaysLeft)
		{
			if (!Knows(Flags, Kept.Row)) { Said = SaysUnknown; }
			else if (!HasAll()) { Said = SaysLacks; }
			--SaysLeft;
		}
		if (PointerBefore != PointerAway)
		{
			const FClassicRecipe* const Pointed = RecipeOf(Kept.Row);
			Named = Pointed != nullptr && Knows(Flags, Kept.Row) ? Pointed->Name : 0;
		}
	}

	void FClassicKitchen::Orders(FClassicPlayer& Her, FClassicFlags& Flags, bool bSpendsCoins)
	{
		const int32 Index = First() + Kept.Row;
		Taken = Index;
		const int32 Eaten = ClassicRecipeEaten(Own, static_cast<std::size_t>(Index));
		Flags.SetWord(Eaten, Flags.Word(Eaten) + 1);
		// What it takes is hers no more: the coins are paid out of her purse, the things taken out of her bags.
		for (const FIngredient& Each : Needs)
		{
			if (Each.Item == 0) { continue; }
			if (IsCoin(Each.Item))
			{
				(void)Her.Purse.Pay(CoinKind(Each.Item), 1);
				if (bSpendsCoins) { Her.Purse.Settle(); }
				continue;
			}
			if (const FClassicCarried* const Thing = FindWholeClassicItem(Her.Bags, Each.Item)) { Her.Bags.TakeOut(*Thing, Flags.Word(PlacesKept) != 0); }
		}
	}

	void FClassicKitchen::Fill()
	{
		for (int32 Row = 0; Row < Rows; ++Row) { Filled[static_cast<std::size_t>(Row)] = First() + Row < Count(); }
	}

	void FClassicKitchen::TurnPage(int32 By, FClassicWorld& World)
	{
		Kept.Page = (Kept.Page + By + Pages()) % Pages();
		Kept.Row = 0;
		Fill();
		ClearIngredients();
		Play(World, TurnsSound);
		SetPointer(PointerAway);
	}

	void FClassicKitchen::ShowIngredients(FClassicWorld& World, FClassicPlayer& Her, const FClassicFlags& Flags)
	{
		ClearIngredients();
		const FClassicRecipe* const Shown = RecipeOf(Kept.Row);
		if (Shown == nullptr || !Knows(Flags, Kept.Row)) { return; }
		for (std::size_t Slot = 0; Slot < Needs.size(); ++Slot)
		{
			const uint16 Item = Shown->Takes[Slot];
			if (Item == 0) { break; }
			const std::optional<FClassicCarried> What = FClassicCarried::Of(Item);
			if (!What) { continue; }
			FIngredient& Into = Needs[Slot];
			Into.Item = Item;
			Into.At = IngredientsAt[Slot];
			Into.Shown = &FClassicItem::Shown(World, Flags, Her, *What, Into.At, IngredientLayer);
			const bool bHas = IsCoin(Item) ? 0 < Her.Purse.Count(CoinKind(Item)) : FindWholeClassicItem(Her.Bags, Item) != nullptr;
			Into.Mark = bHas ? EMark::Has : EMark::Lacks;
		}
	}

	void FClassicKitchen::ClearIngredients()
	{
		for (FIngredient& Each : Needs)
		{
			if (Each.Shown != nullptr) { Each.Shown->bGone = true; }
			Each = {};
		}
	}

	bool FClassicKitchen::HasAll() const
	{
		bool bAny = false;
		for (const FIngredient& Each : Needs)
		{
			if (Each.Mark == EMark::Lacks) { return false; }
			bAny = bAny || Each.Mark == EMark::Has;
		}
		return bAny;
	}

	bool FClassicKitchen::Knows(const FClassicFlags& Flags, int32 OfRow) const
	{
		return RecipeOf(OfRow) != nullptr && KnowsClassicRecipe(Flags, Own, static_cast<std::size_t>(First() + OfRow));
	}

	void FClassicKitchen::SetPointer(int32 Animation) { PointerAnimation = Animation; }

	bool FClassicKitchen::PointerOver() const { return Looks == nullptr || Looks->IsPointerOver(PointerAnimation); }

	void FClassicKitchen::Play(FClassicWorld& World, int32 Sound) const
	{
		if (World.Sounds != nullptr) { World.Sounds->Play(Sound); }
	}
}
