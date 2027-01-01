#pragma once

#include "Simulation/Interface/ItemView.h"

#include <optional>

namespace Psypher
{
	class FItemPallet;
	class FMagicMix;
	class FSalePallet;
	struct FInventoryItem;

	/**
	 * The in-stage interface's item menu, which the item ring's action opens: it shows a view of her bag (the ring, or the
	 * whole bag in rows), reads the menu's buttons while she waits, and tells her what was chosen by its state. Beside the
	 * view it brings up the mixing, the seeds' and the food's pallets and the equipment screen, and has her wear an
	 * accessory or take it off.
	 */
	class PSYPHERCORE_API FItemMenu final : public FInterfaceScreen
	{
	public:
		/** What it tells the player's ring action. */
		enum class EState : int32
		{
			None = 0,
			Shown = 1,
			/** An item was taken to be used. */
			Taken = 2,
			/** An item is to be thrown away: the menu stays up. */
			Discarded = 3,
			/** Nothing more is to be sold. */
			SaleOver = 5,
			Cancelled = 6,
			/** The seeds on their pallet are to be planted in a row. */
			SeedsTaken = 7,
			/** The food on its pallet is to be eaten. */
			FoodTaken = 8,
		};

		/** The menu of her whole bag; or, for the keys, the window a door or a locked chest asks for one with: a ring of the
		 * keys she holds, with no other view and nothing beside it. */
		explicit FItemMenu(EMenuMode For = EMenuMode::Browsing);
		FItemMenu(const FItemMenu&) = delete;
		FItemMenu& operator=(const FItemMenu&) = delete;

		EState State = EState::None;
		FItemRing Ring;
		FItemBag Bag;
		/** No button of the menu's was read this frame: the view may read its own. */
		bool bInputsFree = false;
		/** The ring is not changing category: the menu reads its buttons. */
		bool bReady = true;
		/** What it is doing with her bag. */
		EMenuMode Mode = EMenuMode::Browsing;

		/** The view shown: one of its own, or while she sells, her item box. */
		FItemView& View() { return bBoxShown ? static_cast<FItemView&>(*Box) : OwnView(); }
		const FItemView& View() const { return bBoxShown ? static_cast<const FItemView&>(*Box) : OwnView(); }
		bool ShowsBag() const { return bBagShown; }
		/** The place in her bag of the item at the view's front, or -1. */
		int32 ChosenPlace() const { return View().FrontPlace(); }
		/** The record there, of her bag or of the item box the view shows; none when it has nothing at its front. */
		const FInventoryItem* Chosen(const FRefinedPlayer& Player) const;
		/** The view made anew and shown again, as when her ring action begins with the menu already up. */
		void ShowAgain(const FRefinedPlayer& Player);
		/** Asked to open for a merchant's shop, where she sells from it. */
		void OpenToSell()
		{
			Open();
			SetMode(EMenuMode::Selling);
		}
		/** A sale asked has been answered: the view made anew if her bag has changed, and the menu read again. */
		void ResumeSelling(const FRefinedPlayer& Player, bool bSold);
		/** It reads her buttons: as she browses, or as she sells from it. */
		bool Reads() const { return Step() == ScreenStep::Running || Step() == ReadingStep(); }
		/** What a mixing made shown at the view's front. */
		void ShowMade(const FRefinedPlayer& Player, int32 Place);

		/** A button it reads as its view stands and what that does, by the game's lines; barred, it would do nothing
		 * now. The view shows each in a form as wide as its group's words need. */
		struct FButtonHelp
		{
			enum class EForm : uint8 { Narrow, Wide, Wider };
			int32 Button = 0, Action = 0;
			bool bBarred = false;
			EForm Form = EForm::Narrow;
		};
		std::vector<FButtonHelp> Help(const FStageScreens& Screens, const FRefinedObjects& Objects,
			const FRefinedPlayer& Player) const;
		/** What it has told while it reads her buttons: the game's line that names them (-1 none; a ring of keys has
		 * none told), and the record whose item is described (none: nothing). Between its steps it has nothing told. */
		struct FTold
		{
			int32 Line = -1;
			const FInventoryItem* Record = nullptr;
		};
		std::optional<FTold> Tells(const FStageScreens& Screens, const FRefinedPlayer& Player) const;

		void SetAnimations(const FSpriteAnimationSet* Set) override;

	protected:
		void WhileClosed(FScreenFrame& Frame) override;
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void InStep(FScreenFrame& Frame, uint16 Step) override;
		void Carry(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		// Its buttons (ItemMenu.cpp).
		/** The button that takes the item at the front, and the one that lays it on a pallet or mixes it. */
		void Take(FScreenFrame& Frame, const FInventoryItem* Record);
		void LayOut(FScreenFrame& Frame, const FInventoryItem* Record);
		void ThrowAway(FScreenFrame& Frame, const FInventoryItem* Record);
		/** A seed (or the egg) may be laid on the floor she stands on: none that a body carries. */
		static bool MayLayDown(const FRefinedPlayer& Player);
		/** A seed may be planted: there, on such a floor, with room for one more item to lie about, or a message. */
		static bool MayPlant(FScreenFrame& Frame, const FInventoryItem* Record, int32 Others);
		/** The item at the front may be mixed into (under a lesson, taken as any item is). */
		static bool MayMix(const FRefinedObjects& Objects, const FRefinedPlayer& Player, const FInventoryItem* Record);

		// Its other steps (ItemMenuPallets.cpp).
		/** The view changed for another: the ring for the bag, or either for the item box. */
		void SwapViews(FScreenFrame& Frame, bool bForBox);
		void MixStep(FScreenFrame& Frame);
		void SeedsStep(FScreenFrame& Frame);
		void FoodStep(FScreenFrame& Frame);
		/** What she lays out for a merchant, on his shop's pallet. */
		void SellStep(FScreenFrame& Frame);
		void ReadSelling(FScreenFrame& Frame, FSalePallet& Sale);
		/** The equipment screen over the view, until it is closed. */
		void EquipStep(FScreenFrame& Frame);
		/** The accessory at the front worn in her first free place (the third is freed for it), or taken off. */
		void WearStep(FScreenFrame& Frame);
		/** What it does with her bag, which its ring is made by. */
		void SetMode(EMenuMode Next);
		/** A pallet brought up beside the view with the item at its front laid on it; true once it is. */
		bool BringUp(FScreenFrame& Frame, FItemPallet& Pallet, EMenuMode With);
		/** A pallet that has closed put away; true once it is. */
		bool PutAway(FScreenFrame& Frame, const FItemPallet& Pallet);
		/** The item at the front laid on a pallet, or a message that it is full. */
		bool LayOn(FScreenFrame& Frame, FItemPallet& Pallet);
		/** The last one taken back from a pallet; true when it was the last of all. */
		static bool TakeFrom(FItemPallet& Pallet);
		/** Back to the menu's own buttons, the view at the item the pallet was brought up with. */
		void Resume(const FRefinedPlayer& Player);
		/** The mixing's buttons; false when one was pressed that does nothing more this frame. */
		bool ReadMixing(FScreenFrame& Frame, FMagicMix& Mix);

		FItemView& OwnView() { return bBagShown ? static_cast<FItemView&>(Bag) : Ring; }
		const FItemView& OwnView() const { return bBagShown ? static_cast<const FItemView&>(Bag) : Ring; }

		bool bBagShown = false, bBoxShown = false;
		/** Her item box as the shop's exchange shows it, while she sells; whether one stands on this stage. */
		FItemBag* Box = nullptr;
		bool bMayOpenBox = false;
		/** The step a change of view goes back to. */
		uint16 ReadingStep() const;
		/** The place in her bag of the item a pallet was brought up with, or -1. */
		int32 BroughtWith = -1;
	};
}
