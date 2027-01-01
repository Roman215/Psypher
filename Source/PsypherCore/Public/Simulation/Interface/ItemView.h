#pragma once

#include "Simulation/Interface/InterfaceScreen.h"

#include <array>
#include <span>
#include <utility>
#include <vector>

namespace Psypher
{
	class FItemMenu;
	class FPlayerInventory;

	/** The item ring's categories, by the game's numbers: each a ring (or several) of the bag's items of its kind. */
	namespace ItemRingKind
	{
		constexpr int32 Food = 0, Potion = 1, Material = 2, Other = 3, Accessory = 4, Mandragora = 5, Seed = 6;
	}

	/** One ring: a category's items, each by its place in her bag. */
	struct FItemRingCategory
	{
		int32 Kind = 0;
		std::vector<int32> Places;
	};

	/** What the item menu is doing with her bag, which its view shows accordingly. */
	enum class EMenuMode : int32
	{
		Browsing = 0,
		/** Things laid out for a merchant: the ring shows everything, as browsing. */
		Selling = 1,
		Mixing = 2,
		/** Seeds laid on their pallet: the ring shows nothing else. */
		Seeds = 3,
		/** Food laid on its pallet: the ring shows what may be eaten. */
		Food = 4,
		/** An item for a door or a locked chest: the ring shows the keys she holds. */
		Keys = 5,
	};

	/** A view of her bag the item menu shows: the ring, or the whole bag in rows. */
	class PSYPHERCORE_API FItemView : public FInterfaceScreen
	{
	public:
		/** The place in her bag of the item at its front, or -1. */
		virtual int32 FrontPlace() const = 0;
		/** What it shows: her bag, or an item box. */
		virtual FPlayerInventory& Shown(FRefinedPlayer& Player) const;
		const FPlayerInventory& Shown(const FRefinedPlayer& Player) const { return Shown(const_cast<FRefinedPlayer&>(Player)); }
		/** Made anew from her bag as it is now. */
		virtual void Reset(const FRefinedPlayer& Player) = 0;
		/** The same, showing what a mode of the menu's lets her lay down. */
		virtual void Narrow(const FRefinedPlayer& Player, EMenuMode Mode) = 0;
		/** Made anew and turned to a place of her bag; whether the menu waits for it to get there. */
		virtual bool ShowPlace(const FRefinedPlayer& Player, int32 Place) = 0;
	};

	/**
	 * The item ring: her bag's items by category, ten to a ring at most, one of them at the ring's front. It opens once
	 * her pose reaches its mark, turns an item at a time, changes category, and closes, each over ten frames.
	 */
	class PSYPHERCORE_API FItemRing final : public FItemView
	{
	public:
		/** The ring shown, and the item at its front (a place within the ring). */
		int32 Category = 0, Place = 0;
		/** How far out its items stand as it opens, closes and changes, out of a hundred; how far it has still to turn to
		 * bring the one at its front there, in degrees. */
		float Spread = 0.0f, Turns = 0.0f;
		/** What its rings are made of: all her bag, or what the menu lets her lay down. */
		EMenuMode Listing = EMenuMode::Browsing;
		const std::vector<FItemRingCategory>& Categories() const { return Rings; }
		/** The ring shown, held within the rings; none without any. */
		const FItemRingCategory* Shown() const;
		using FItemView::Shown;
		/** The menu it is a view of. */
		FItemMenu* Owner = nullptr;
		/** The keys of the round she is in, which a ring of keys shows beside a chest's. */
		std::span<const int32> RoundKeys;
		/** It was just made of keys and she holds none: told once. */
		bool TakeNoKeys() { return std::exchange(bNoKeys, false); }

		int32 FrontPlace() const override;
		void Reset(const FRefinedPlayer& Player) override;
		void Narrow(const FRefinedPlayer& Player, EMenuMode Mode) override;
		bool ShowPlace(const FRefinedPlayer& Player, int32 BagPlace) override;
		/** Made anew, showing the first ring of a kind (the first ring when there is none). */
		void ResetTo(const FRefinedPlayer& Player, int32 Kind);
		/** Turned to the first ring of a kind, when there is one. */
		void TurnTo(int32 Kind);

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;

	private:
		/** The rings made from her bag: each loose item into the first ring of its category with room, then the
		 * mandragoras' and the seeds' fixed places, by category. */
		void Rebuild(const FPlayerInventory& Bag);
		void AddFixed(int32 Kind, int32 First, int32 Last);
		/** An item put in the first ring of its category with room, or in a new one. */
		void Add(int32 Kind, int32 BagPlace, std::size_t Capacity);
		/** The ring and its front held within what there is; a stack she has none of at the front passed over. */
		void Refresh(const FPlayerInventory& Bag);
		/** The category asked for taken, its rings made anew. */
		void TakePending(const FPlayerInventory& Bag);
		void Turn(FScreenFrame& Frame);
		/** The part of a turn still to go, of one that goes one way or the other. */
		void ShowTurn(float Way, uint32 Age);

		std::vector<FItemRingCategory> Rings;
		/** The category it is changing to (-1 none), the place to be at its front (-1: the one that is; kept for every
		 * change after it), the kind of ring its next refresh turns to (-1 none), and whether a change was asked. */
		int32 PendingCategory = -1, PendingPlace = -1, WantedKind = -1;
		bool bChangeAsked = false, bNoKeys = false;
	};

	/**
	 * Her bag in rows: four of eight places (a second page of them once her bag has grown), then the seeds' seven and the
	 * mandragoras' five, with a cursor on one of them. An item box is shown the same way, over four pages.
	 */
	class PSYPHERCORE_API FItemBag final : public FItemView
	{
	public:
		/** Whose view it is: the item menu's of her bag, an exchange's of her bag, or a view of an item box. */
		enum class EPart { MenuBag, ExchangeBag, Box };
		/** What its keys last said, for the exchange to read: the item at its front taken, left, or the cursor moved on
		 * past the last place of its row or back before the first. */
		enum class EKey : int32 { None = 0, Taken = 1, Left = 2, PastLast = 3, PastFirst = 4 };

		explicit FItemBag(EPart InPart = EPart::MenuBag) : Part(InPart) {}

		EKey Key = EKey::None;
		/** The character whose box it shows. */
		std::size_t BoxOf = 0;
		/** The cursor put on a place of a row, or on its last when it has fewer. */
		void Select(int32 InRow, int32 InColumn);
		/** The page, the row and the place within it the cursor is on. */
		int32 Page = 0, Row = 0;
		int32 Column() const { return Columns[static_cast<std::size_t>(Row)]; }
		/** The cursor put away: while the view slides aside for a pallet, or the other view of an exchange is chosen from. */
		bool bCursorHidden = false;
		/** How far aside it stands for a pallet: 0 in its place, 1 or -1 wholly, to the one hand or the other. */
		float Aside = 0.0f;

		/** Its panel is up, as it opens, runs and closes. */
		bool PanelUp() const;
		bool ShowsBox() const { return Part == EPart::Box; }
		/** There is more than a page to show; how many there may be. */
		bool HasPages() const { return bPages; }
		int32 PageCount() const { return Part == EPart::Box ? 4 : 2; }
		/** The places of a row. */
		static int32 RowLength(int32 Row);

		int32 FrontPlace() const override;
		using FItemView::Shown;
		FPlayerInventory& Shown(FRefinedPlayer& Player) const override;
		void Reset(const FRefinedPlayer& Player) override;
		void Narrow(const FRefinedPlayer& Player, EMenuMode) override { Reset(Player); }
		bool ShowPlace(const FRefinedPlayer& Player, int32 BagPlace) override;

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;

	private:
		/** Its panel opening, then settled for a moment. */
		void OpenPanel(FScreenFrame& Frame);
		void MoveRow(int32 Step);
		/** The panel over the loose items, the same for every character when it is a box's. */
		int32 PanelOf(int32 OfBag, int32 OfBox, const FRefinedPlayer& Player) const;

		const EPart Part;

		static constexpr std::size_t RowCount = 6;
		std::array<int32, RowCount> Columns{};
		/** Her bag holds more than a page. */
		bool bPages = true;
		/** Her bag's records, as last looked at. */
		int32 Records = 0;
	};
}
