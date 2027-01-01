#pragma once

#include "Foundation/Types.h"

#include <array>
#include <span>
#include <vector>

namespace Psypher::Simulation
{
	class FClassicActor;
	class FClassicPad;
	class FClassicPurse;
	class FClassicShop;
	class FClassicWorld;
	class IClassicSounds;

	/** One of a shop's goods: an item and its price (0: what the item is worth). */
	struct FClassicWare
	{
		uint16 Item = 0;
		uint16 Price = 0;
	};

	/** Where a shop's goods begin among all of them, and how many it has. */
	struct FClassicGoods
	{
		uint16 First = 0;
		uint8 Count = 0;
	};

	/** The windows of a seller's shop: what she chooses to do, its goods, her coins as she pays, what she has and the price,
	 * and what she pays and what comes back. */
	enum class EClassicShopWindow : uint8 { Menu, Goods, Coins, Worth, Paid };

	/** What only the drawing of a shop's windows knows. */
	class IClassicShopLooks
	{
	public:
		/** A window's own animation of that number has come to its end. */
		virtual bool IsOver(EClassicShopWindow Window, int32 Animation) const = 0;
		/** Its figures are all written out; and its coins have done fading. */
		virtual bool IsWritten(EClassicShopWindow Window) const = 0;
		virtual bool AreCoinsStill() const = 0;

	protected:
		~IClassicShopLooks() = default;
	};

	/** What a seller's shop asks of the game around it: the shop kept while she deals, the cockpit put away, a hint, a question. */
	class IClassicShops
	{
	public:
		enum class EAnswer : uint8 { None, Yes, No };

		/** A shop opened for a seller, an older one gone; the one there is (none: null); it is gone. */
		virtual FClassicShop& OpenShop(FClassicActor& Seller) = 0;
		virtual FClassicShop* Shop() = 0;
		virtual void CloseShop() = 0;
		/** The cockpit put away as a seller greets her, and back at its farewell. */
		virtual void ShowCockpit(bool bShown) = 0;
		/** For as long as each step asks: a hint at the screen's foot. */
		virtual void Hint(int32 Message) = 0;
		/** A question by yes or no that stands on yes; and how it was answered, once (none yet: None; left unanswered: No). */
		virtual void Ask(int32 Message) = 0;
		virtual EAnswer Answer() = 0;

	protected:
		~IClassicShops() = default;
	};

	/**
	 * The shop of one of the sellers of the Classic game's home and rest stages: its windows, each of which opens on an
	 * animation, stands open and shuts on another, and the deal she makes in it. The seller shows and hides them; they hear the
	 * pad as they stand open, the menu and the goods. Each window takes its step after the actors have had theirs.
	 */
	class FClassicShop
	{
	public:
		enum class EState : uint8 { Shut, Opens, Open, Shuts };
		/** What she chose in the menu. */
		enum class EMenu : uint8 { Buys, Sells, Leaves };
		/** How the goods were left: she has not the coins for them, she buys them, she bought nothing. */
		enum class EResult : uint8 { CannotPay, Bought, Left };
		/** How her paying went: not yet, she paid, she paid nothing and turned away. */
		enum class EPaying : uint8 { Not, Paid, Left };
		static constexpr std::size_t Windows = 5;
		/** The goods' lines shown at once, and the most of one that is bought. */
		static constexpr int32 LinesShown = 5;
		static constexpr int32 MostOfOne = 9;
		/** The things that may lie about, which what is bought counts against; the steps the message that there is no room stays. */
		static constexpr int32 MostLying = 30;
		static constexpr int32 NoRoomFor = 180;
		/** The message that there is no room. */
		static constexpr int32 NoRoom = 0x72D;
		/** Each window's animations, as it opens and as it shuts; it stays as it opened while it is open. */
		static constexpr std::array<std::array<int32, 2>, Windows> Animations{{{0x442, 0x446}, {0x43A, 0x43E}, {0x428, 0x42C}, {0x42E, 0x432}, {0x434, 0x438}}};

		/** For the seller spoken to, with what tells of its windows' drawing (none: each animation ends as it begins and all is
		 * written out at once). */
		explicit FClassicShop(FClassicActor& InSeller, const IClassicShopLooks* InLooks = nullptr) : Seller(&InSeller), Looks(InLooks) {}

		FClassicActor& SellerOf() const { return *Seller; }
		/** What the shop asks, as the drawing of its windows comes to know it; nothing as yet. */
		void Watch(const IClassicShopLooks* By) { Looks = By; }

		/** A window comes, unless it is open or opening; it goes, unless it is shut or shutting; all go. */
		PSYPHERCORE_API void Show(EClassicShopWindow Window, IClassicSounds* Sounds);
		PSYPHERCORE_API void Hide(EClassicShopWindow Window, IClassicSounds* Sounds);
		PSYPHERCORE_API void HideAll(IClassicSounds* Sounds);
		/** It is up, from as it is shown until it has shut; any is. */
		bool IsUp(EClassicShopWindow Window) const { return Of(Window).bUp; }
		PSYPHERCORE_API bool AnyUp() const;
		EState StateOf(EClassicShopWindow Window) const { return Of(Window).State; }

		/** Its goods, none of them counted yet. */
		PSYPHERCORE_API void Fill(std::span<const FClassicWare> Goods);
		std::span<const FClassicWare> Goods() const { return Wares; }
		/** How many of each are to be bought; what one costs. */
		std::span<const int32> Counts() const { return Bought; }
		PSYPHERCORE_API int32 PriceOf(std::size_t Ware) const;
		/** The one chosen, and the first of those shown; another than when last asked (once each time it is). */
		int32 Chosen() const { return Choice; }
		int32 FirstShown() const { return First; }
		PSYPHERCORE_API bool ChoosesAnew();
		EResult Result() const { return Left; }
		/** The message that there is no room is up, for so many steps more. */
		int32 SaysNoRoom() const { return NoRoomLeft; }

		/** The menu's row, and where its pointer is on the way to it. */
		EMenu Row() const { return static_cast<EMenu>(MenuRow); }
		float PointerAt(EClassicShopWindow Window) const { return Window == EClassicShopWindow::Menu ? MenuPointer : GoodsPointer; }

		/** What she has to pay, or what what she sells is worth; she paid; how her paying went. */
		int32 Price = 0;
		bool bPaid = false;
		EPaying Paying = EPaying::Not;

		/** A step of each window, in turn, with the pad and her purse, in the area she shops in. */
		PSYPHERCORE_API void Step(const FClassicPad& Pad, const FClassicPurse& Purse, const FClassicWorld& World);

	private:
		struct FWindow
		{
			EState State = EState::Shut;
			bool bUp = false;
			/** The line its state is on. */
			uint8 Line = 0;
		};

		FWindow& Of(EClassicShopWindow Window) { return Shown[static_cast<std::size_t>(Window)]; }
		const FWindow& Of(EClassicShopWindow Window) const { return Shown[static_cast<std::size_t>(Window)]; }
		void Enter(EClassicShopWindow Window, EState To);
		/** A step of one; run again while it changes its state as it goes. */
		void StepOne(EClassicShopWindow Window, const FClassicPad& Pad, const FClassicPurse& Purse, const FClassicWorld& World);
		void Runs(EClassicShopWindow Window, const FClassicPad& Pad, const FClassicPurse& Purse, const FClassicWorld& World);
		void ChoosesFromMenu(const FClassicPad& Pad, IClassicSounds* Sounds);
		void ChoosesGoods(const FClassicPad& Pad, const FClassicPurse& Purse, const FClassicWorld& World);
		/** Its animation of that number is over (with nothing to tell: at once). */
		bool Ends(EClassicShopWindow Window, int32 Animation) const;
		bool IsWritten(EClassicShopWindow Window) const;
		/** How many more things may lie about. */
		static int32 Room(const FClassicWorld& World);
		int32 AllCounted() const;
		void SayNoRoom(IClassicSounds* Sounds);

		FClassicActor* Seller;
		const IClassicShopLooks* Looks;
		std::array<FWindow, Windows> Shown{};
		int32 MenuRow = 0;
		float MenuPointer = 0.0f;
		std::vector<FClassicWare> Wares;
		std::vector<int32> Bought;
		int32 Choice = 0;
		int32 ChoiceAsked = 0;
		int32 First = 0;
		float GoodsPointer = 0.0f;
		EResult Left = EResult::CannotPay;
		int32 NoRoomLeft = 0;
	};
}
