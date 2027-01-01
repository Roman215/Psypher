#pragma once

#include "Simulation/Interface/CookMenu.h"
#include "Simulation/Interface/InterfaceScreen.h"
#include "Simulation/Interface/ItemPallet.h"
#include "Simulation/Items/Shop.h"

#include <vector>

namespace Psypher
{
	/** What the player does at a merchant's, chosen from four: to buy, to sell, to open her item box, to leave. */
	class PSYPHERCORE_API FShopChoice final : public FInterfaceScreen
	{
	public:
		enum class EChoice : int32 { None = -1, Buy = 0, Sell = 1, ItemBox = 2, Leave = 3 };

		/** What was chosen, once it has closed. */
		EChoice Chosen = EChoice::None;
		/** The line the cursor is on, kept from one opening to the next. */
		int32 Line() const { return Cursor; }
		/** The animation its cursor plays. */
		int32 CursorAnimation() const { return CursorPicture.Playing(); }

		void SetAnimations(const FSpriteAnimationSet* Set) override;

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		int32 Cursor = 0;
		FScreenSprite CursorPicture;
	};

	/** What the merchant offers, a line for each thing, and how many pieces of each the player takes. */
	class PSYPHERCORE_API FShopWares final : public FInterfaceScreen
	{
	public:
		enum class EResult : int32 { None = 0, Bought = 1, Left = 2 };

		/** Its lines, none taken of any. */
		void SetLines(std::vector<FShopLine> InLines);
		const std::vector<FShopLine>& Lines() const { return Offered; }
		/** How many pieces of each line are taken. */
		const std::vector<int32>& Pieces() const { return Taken; }
		/** All of them, as counted up and down. */
		int32 Counted() const { return PieceCount; }
		/** The line the cursor is on. */
		int32 Line() const { return Cursor; }
		/** The animation its cursor plays. */
		int32 CursorAnimation() const { return CursorPicture.Playing(); }
		/** The player is at its lines, nothing asked of her. */
		bool AtLines() const { return Running() && Sequence.Steps()[1] == 0; }
		/** The cursor is on another line than when last asked. */
		bool LineChanged();

		EResult Result = EResult::None;

		void SetAnimations(const FSpriteAnimationSet* Set) override;

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		void ReadInputs(FScreenFrame& Frame);
		/** The cursor a line on, round the list. */
		void MoveLine(FScreenFrame& Frame, int32 Step);
		void TakeOne(FScreenFrame& Frame);
		void PutOneBack(FScreenFrame& Frame);
		void Confirm(FScreenFrame& Frame);
		/** A notice that goes by itself. */
		static void Tell(FScreenFrame& Frame, int32 Message);
		/** The notice is taken away at once. */
		static void Hush(FScreenFrame& Frame);

		std::vector<FShopLine> Offered;
		std::vector<int32> Taken;
		int32 PieceCount = 0, Cursor = 0, LastLine = 0;
		FScreenSprite CursorPicture;
	};

	/** What the player lays out to sell, of her bag and of her item box: up to twenty things. */
	class PSYPHERCORE_API FSalePallet final : public FItemPallet
	{
	public:
		FSalePallet() : FItemPallet(20) {}

		/** The price of the thing at her menu's front. */
		int32 FrontPrice = 0;

		/** Asked to sell: a question first. */
		void Sell() { Sequence.SetStep(0, Selling); }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void InStep(FScreenFrame& Frame, uint16 Current) override;

	private:
		static constexpr uint16 Selling = 5;

		/** Everything laid out sold, or what stands at the menu's front when nothing is. */
		void SellAll(FScreenFrame& Frame);
	};

	/**
	 * A merchant's shop over the stage, which goes on behind it: the player's purse, what she does, and the wares or the
	 * pallet she sells from. Made as a merchant asks for it, who opens its parts, reads what was chosen and ends it.
	 */
	class PSYPHERCORE_API FShopScreen final : public FInterfaceScreen
	{
	public:
		/** Every part of it shut. */
		void CloseParts();

		/** Her purse and how full her bag and her box are. */
		FPanelScreen Purse{0x30E, 0x30F, 0x310};
		bool bPurseHidden = false;
		/** The price of what she has taken of the wares, or of all she would sell now: what is laid out, or while nothing
		 * is, the thing at her menu's front. */
		int32 Total = 0;
		/** What she took of the wares is paid for, to be handed over. */
		bool bPaid = false;
		FShopChoice Choice;
		FShopWares Wares;
		FSalePallet Sale;

		void SetAnimations(const FSpriteAnimationSet* Set) override;

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void Carry(FScreenFrame& Frame) override;
		void FinishPictures() override;
	};
}
