#pragma once

#include "Simulation/Interface/InterfaceScreen.h"

#include <array>
#include <vector>

namespace Psypher
{
	class FPlayerInventory;
	class FWorldItem;
	struct FInventoryItem;

	/** An item laid on a pallet: its place in her bag (-1 for one she lacks, shown only), and the item its icon shows;
	 * the bag it is of (or the item box). */
	struct FPalletItem
	{
		int32 Place = -1;
		int32 Item = 0;
		FPlayerInventory* From = nullptr;
	};

	/**
	 * A pallet of the item menu's: a row of places that items of her bag are laid on one by one, each icon flying from
	 * the bag to its place and off again as the last is taken back. An item keeps its place in her bag meanwhile, set
	 * aside.
	 */
	class PSYPHERCORE_API FItemPallet : public FInterfaceScreen
	{
	public:
		explicit FItemPallet(int32 InMost) : Most(InMost) {}

		/** The side of the stage it is shown on: -1 the left, 1 the right. */
		float Side = 1.0f;
		const std::vector<FPalletItem>& Items() const { return Laid; }
		int32 Count() const { return static_cast<int32>(Laid.size()); }
		bool Full() const { return Most <= Count(); }

		/** A record of her bag may be laid on it: one not set aside nor used up, and no accessory she wears. */
		static bool Admits(const FPlayerInventory& Bag, int32 Place);
		/** A record laid on its next place, its icon flying there. */
		void Lay(FPlayerInventory& Bag, int32 Place);
		/** The same without the flight, or set aside: shown only. */
		void Show(FPalletItem Item) { Laid.push_back(Item); }
		/** The last one taken back, its icon flying off. */
		void TakeBack();
		/** Everything let go of at once, the bag left as it is. */
		void Clear();
		/** An icon is still in flight; the turns the one of a place has left. */
		bool Flying() const;
		int32 FlightLeft(int32 Index) const { return Flights[static_cast<std::size_t>(Index)]; }

	protected:
		/** An icon sent off to or from a place. */
		void SendIcon(int32 Index);
		/** The last one taken off, its record in her bag put back. */
		void Remove();
		void Carry(FScreenFrame& Frame) override;

		const int32 Most;
		std::vector<FPalletItem> Laid;

	private:
		/** The turns each place's icon has left to fly. */
		std::array<int32, 20> Flights{};
	};

	/** The seeds' pallet: up to twelve seeds to plant in a row. */
	class PSYPHERCORE_API FSeedPallet final : public FItemPallet
	{
	public:
		FSeedPallet() : FItemPallet(12) {}

		/** Each seed made in her hands as she begins to plant them, the first shown. */
		std::vector<FWorldItem*> InHands;

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
	};

	/**
	 * The food's pallet: up to ten things to eat one after the other, the last laid first. It keeps them once it has
	 * closed, as she eats.
	 */
	class PSYPHERCORE_API FFoodPallet final : public FItemPallet
	{
	public:
		FFoodPallet() : FItemPallet(10) {}

		/** The place in her bag of the next one to eat (the first record of its item), or -1. */
		int32 NextPlace(const FPlayerInventory& Bag) const;
		/** The last one eaten: what it leaves stays on the pallet in its place if it is food, else it is taken off. */
		void Eaten(int32 Left);
		/** She is struck as she eats: what is left is put back. */
		void PutBack();

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
	};

	/** The accessories' pallet, up with the menu: the three places of her own, nothing laid on it but the icons that fly
	 * to and from them. */
	class PSYPHERCORE_API FAccessoryPallet final : public FItemPallet
	{
	public:
		FAccessoryPallet() : FItemPallet(3) {}

		/** An accessory's icon sent to or from its place. */
		void Send(int32 Place) { SendIcon(Place); }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
	};
}
