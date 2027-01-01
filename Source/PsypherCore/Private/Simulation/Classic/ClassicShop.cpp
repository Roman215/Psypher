#include "Simulation/Classic/ClassicShop.h"

#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicItems.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>

namespace Psypher::Simulation
{
	namespace
	{
		/** A window comes and goes; the choice moves, is taken, is left; what cannot be. */
		constexpr int32 SoundShown = 0x15E;
		constexpr int32 SoundHidden = 0x15F;
		constexpr int32 SoundMoves = 0x14D;
		constexpr int32 SoundTakes = 0x14E;
		constexpr int32 SoundLeaves = 0x14F;
		constexpr int32 SoundCannot = 0x151;
		/** A way held goes on choosing after so many steps, then every so many. */
		constexpr int32 FirstRepeat = 15;
		constexpr int32 NextRepeat = 4;
		/** How far apart the menu's rows and the goods' lines are, and how much of the way there a pointer goes in a step. */
		constexpr float RowsApart = 30.0f;
		constexpr float LinesApart = 50.0f;
		constexpr float Eases = 0.25f;
		/** The menu's rows. */
		constexpr int32 Rows = 3;
		/** The goods' window chooses on its first line and is done on its second. */
		constexpr uint8 Chooses = 1;
		constexpr uint8 Done = 2;

		void Play(IClassicSounds* Sounds, int32 Sound)
		{
			if (Sounds != nullptr) { Sounds->Play(Sound); }
		}

		std::size_t Index(EClassicShopWindow Window) { return static_cast<std::size_t>(Window); }
	}

	void FClassicShop::Show(EClassicShopWindow Window, IClassicSounds* Sounds)
	{
		FWindow& It = Of(Window);
		if (It.State != EState::Shut && It.State != EState::Shuts) { return; }
		It.bUp = true;
		Play(Sounds, SoundShown);
		Enter(Window, EState::Opens);
	}

	void FClassicShop::Hide(EClassicShopWindow Window, IClassicSounds* Sounds)
	{
		const EState Now = Of(Window).State;
		if (Now != EState::Opens && Now != EState::Open) { return; }
		Play(Sounds, SoundHidden);
		Enter(Window, EState::Shuts);
	}

	void FClassicShop::HideAll(IClassicSounds* Sounds)
	{
		for (std::size_t Each = 0; Each < Windows; ++Each) { Hide(static_cast<EClassicShopWindow>(Each), Sounds); }
	}

	bool FClassicShop::AnyUp() const
	{
		return std::ranges::any_of(Shown, &FWindow::bUp);
	}

	void FClassicShop::Fill(std::span<const FClassicWare> Goods)
	{
		Wares.assign(Goods.begin(), Goods.end());
		Bought.assign(Wares.size(), 0);
	}

	int32 FClassicShop::PriceOf(std::size_t Ware) const
	{
		const FClassicWare& Each = Wares[Ware];
		if (Each.Price != 0) { return Each.Price; }
		const FClassicItemRecord* Record = FindClassicItem(Each.Item);
		return Record != nullptr ? Record->Worth : 0;
	}

	bool FClassicShop::ChoosesAnew()
	{
		if (Choice == ChoiceAsked) { return false; }
		ChoiceAsked = Choice;
		return true;
	}

	void FClassicShop::Step(const FClassicPad& Pad, const FClassicPurse& Purse, const FClassicWorld& World)
	{
		if (0 < NoRoomLeft) { --NoRoomLeft; }
		for (std::size_t Each = 0; Each < Windows; ++Each) { StepOne(static_cast<EClassicShopWindow>(Each), Pad, Purse, World); }
	}

	void FClassicShop::Enter(EClassicShopWindow Window, EState To)
	{
		FWindow& It = Of(Window);
		It.State = To;
		It.Line = 0;
	}

	void FClassicShop::StepOne(EClassicShopWindow Window, const FClassicPad& Pad, const FClassicPurse& Purse, const FClassicWorld& World)
	{
		// A window that comes into another state in its step goes on in that one at once.
		for (;;)
		{
			const EState Was = Of(Window).State;
			Runs(Window, Pad, Purse, World);
			if (Of(Window).State == Was) { return; }
		}
	}

	void FClassicShop::Runs(EClassicShopWindow Window, const FClassicPad& Pad, const FClassicPurse& Purse, const FClassicWorld& World)
	{
		FWindow& It = Of(Window);
		const auto& [Opening, Shutting] = Animations[Index(Window)];
		// The windows of figures stand open once these are written out, whatever their animations do.
		const bool bOfFigures = Window != EClassicShopWindow::Menu && Window != EClassicShopWindow::Goods;
		switch (It.State)
		{
		case EState::Shut:
			It.bUp = false;
			return;
		case EState::Opens:
			if (bOfFigures ? IsWritten(Window) : Ends(Window, Opening)) { Enter(Window, EState::Open); }
			return;
		case EState::Open:
			if (Window == EClassicShopWindow::Menu) { ChoosesFromMenu(Pad, World.Sounds); }
			else if (Window == EClassicShopWindow::Goods) { ChoosesGoods(Pad, Purse, World); }
			return;
		case EState::Shuts:
			// Her coins shut once they have done fading, after the animation.
			if (Window != EClassicShopWindow::Coins)
			{
				if (Ends(Window, Shutting)) { Enter(Window, EState::Shut); }
				return;
			}
			if (It.Line == 0 && Ends(Window, Shutting)) { It.Line = 1; }
			if (It.Line == 1 && (Looks == nullptr || Looks->AreCoinsStill())) { Enter(Window, EState::Shut); }
			return;
		}
	}

	void FClassicShop::ChoosesFromMenu(const FClassicPad& Pad, IClassicSounds* Sounds)
	{
		if (Pad.Repeats(EClassicButton::Up, FirstRepeat, NextRepeat))
		{
			Play(Sounds, SoundMoves);
			--MenuRow;
		}
		else if (Pad.Repeats(EClassicButton::Down, FirstRepeat, NextRepeat))
		{
			Play(Sounds, SoundMoves);
			++MenuRow;
		}
		else if (Pad.Pressed(EClassicButton::Take) || Pad.Pressed(EClassicButton::Cancel))
		{
			if (!Pad.Pressed(EClassicButton::Take))
			{
				Play(Sounds, SoundLeaves);
				MenuRow = static_cast<int32>(EMenu::Leaves);
			}
			else if (MenuRow == static_cast<int32>(EMenu::Leaves)) { Play(Sounds, SoundLeaves); }
			else if (MenuRow == static_cast<int32>(EMenu::Buys) || MenuRow == static_cast<int32>(EMenu::Sells)) { Play(Sounds, SoundTakes); }
			Hide(EClassicShopWindow::Menu, Sounds);
		}
		if (MenuRow < 0) { MenuRow = Rows - 1; }
		else if (Rows - 1 < MenuRow) { MenuRow = 0; }
		MenuPointer += (static_cast<float>(MenuRow) * RowsApart - MenuPointer) * Eases;
	}

	void FClassicShop::ChoosesGoods(const FClassicPad& Pad, const FClassicPurse& Purse, const FClassicWorld& World)
	{
		IClassicSounds* Sounds = World.Sounds;
		FWindow& It = Of(EClassicShopWindow::Goods);
		if (It.Line == 0) { It.Line = Chooses; }
		if (It.Line == Chooses && !Wares.empty())
		{
			const int32 Most = Room(World);
			const int32 Was = Choice;
			const int32 WasCount = Bought[static_cast<std::size_t>(Was)];
			int32& Count = Bought[static_cast<std::size_t>(Choice)];
			if (Pad.Repeats(EClassicButton::Up, FirstRepeat, NextRepeat))
			{
				NoRoomLeft = 0;
				--Choice;
			}
			else if (Pad.Repeats(EClassicButton::Down, FirstRepeat, NextRepeat))
			{
				NoRoomLeft = 0;
				++Choice;
			}
			else if (Pad.Repeats(EClassicButton::Right, FirstRepeat, NextRepeat))
			{
				if (Count < MostOfOne)
				{
					if (AllCounted() < Most) { ++Count; }
					else { SayNoRoom(Sounds); }
				}
			}
			else if (Pad.Repeats(EClassicButton::Left, FirstRepeat, NextRepeat))
			{
				if (0 < Count)
				{
					--Count;
					if (AllCounted() < Most + 1) { NoRoomLeft = 0; }
				}
			}
			else if (Pad.Pressed(EClassicButton::Take))
			{
				// Taken with nothing counted, one of the chosen is bought.
				if (std::max(AllCounted(), 1) < Most + 1)
				{
					NoRoomLeft = 0;
					Play(Sounds, SoundTakes);
					if (Price == 0) { Count = 1; }
					It.Line = Done;
					Left = EResult::Bought;
				}
				else { SayNoRoom(Sounds); }
			}
			else if (Pad.Pressed(EClassicButton::Cancel))
			{
				NoRoomLeft = 0;
				Play(Sounds, SoundLeaves);
				Left = EResult::Left;
				It.Line = Done;
			}
			const int32 Last = static_cast<int32>(Wares.size()) - 1;
			if (Choice < 0) { Choice = 0; }
			else if (Last < Choice) { Choice = Last; }
			if (Choice == Was)
			{
				Count = std::clamp(Count, 0, MostOfOne);
				if (Count != WasCount) { Play(Sounds, SoundMoves); }
			}
			else { Play(Sounds, SoundMoves); }
			Price = 0;
			for (std::size_t Each = 0; Each < Wares.size(); ++Each) { Price += PriceOf(Each) * Bought[Each]; }
			if (Choice < First) { First = Choice; }
			if (First + LinesShown <= Choice) { First = Choice - (LinesShown - 1); }
			GoodsPointer += (static_cast<float>(Choice - First) * LinesApart - GoodsPointer) * Eases;
		}
		if (It.Line == Done)
		{
			if (Left == EResult::Left) { Price = 0; }
			else if (Purse.Worth() < Price) { Left = EResult::CannotPay; }
			Hide(EClassicShopWindow::Goods, Sounds);
		}
	}

	bool FClassicShop::Ends(EClassicShopWindow Window, int32 Animation) const
	{
		return Looks == nullptr || Looks->IsOver(Window, Animation);
	}

	bool FClassicShop::IsWritten(EClassicShopWindow Window) const
	{
		return Looks == nullptr || Looks->IsWritten(Window);
	}

	int32 FClassicShop::Room(const FClassicWorld& World)
	{
		// What is held, the goods shown among it, does not lie about.
		int32 Lying = 0;
		for (const auto& Actor : World.Listed())
		{
			if (const FClassicItem* Item = Actor->AsItem(); Item != nullptr && !Item->bGone && Item->MayBeTaken()) { ++Lying; }
		}
		return MostLying - Lying;
	}

	int32 FClassicShop::AllCounted() const
	{
		int32 All = 0;
		for (const int32 Each : Bought) { All += Each; }
		return All;
	}

	void FClassicShop::SayNoRoom(IClassicSounds* Sounds)
	{
		Play(Sounds, SoundCannot);
		NoRoomLeft = NoRoomFor;
	}
}
