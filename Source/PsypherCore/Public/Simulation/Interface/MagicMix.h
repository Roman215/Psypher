#pragma once

#include "Simulation/Interface/ItemPallet.h"
#include "Simulation/PlayerInventory.h"

#include <array>
#include <optional>
#include <vector>

namespace Psypher
{
	/** The rules of mixing: what an item mixed into another makes of it, and how far it raises its grade. */
	namespace Mixing
	{
		/** A recipe of the game's, and how many there are. */
		struct FRecipe
		{
			/** The item mixed into, and those mixed into it (0 none): a number past the items is any item of a kind. */
			std::array<int32, 4> Items{};
			int32 Result = 0;
			/** The items a kind leaves out (0 none). */
			std::array<int32, 6> LeftOut{};
		};
		/** The potions the recipes make, each with a text she finds. */
		constexpr int32 FirstPotion = 0x177, PotionCount = 26;

		/** The recipes that make an item. */
		std::vector<FRecipe> RecipesOf(int32 Result);
		/** What a mixture becomes with an item mixed into it: itself when no recipe takes the item. */
		PSYPHERCORE_API int32 ResultOf(int32 Added, int32 Mixture);
		/**
		 * The points an item gives a mixture of a grade: its own, its grade's and its progress's, times her ability's
		 * share, more while the mixture's grade is below what the item is worth, and half of them when a material or a potion
		 * makes anything but itself.
		 */
		PSYPHERCORE_API int32 PointsOf(const FInventoryItem& Added, int32 Result, int32 Grade, float Ability);
		/** The points all the grades up to one take together. */
		int32 PointsThrough(int32 Grade);
		/**
		 * The first record of her bag from a place on that a recipe's item asks for: the item itself, or of its kind
		 * (those the recipe leaves out, and the accessories she wears, passed over), the lowest grade before the others;
		 * -1 when she has none.
		 */
		int32 FindFor(const FPlayerInventory& Bag, int32 Wanted, int32 From, const FRecipe& Recipe);
		/** She mixes nothing before she has been taught to (Gwendolyn: the others know). */
		bool Taught(const FRefinedPlayer& Player);
		/** A potion's recipe has been found. */
		PSYPHERCORE_API bool RecipeFound(const FRefinedPlayer& Player, int32 Potion);
		/** Her bag holds what one of a potion's recipes takes. */
		PSYPHERCORE_API bool MayMake(const FPlayerInventory& Bag, int32 Potion);
	}

	/** The list of the potions' recipes: rows of seven, those she has found to be looked into. */
	class PSYPHERCORE_API FRecipeList final : public FInterfaceScreen
	{
	public:
		static constexpr int32 RowLength = 7;

		/** The potion the cursor is on, by its place in the list, and itself. */
		int32 Chosen() const { return Row * RowLength + Column; }
		int32 Potion() const { return Mixing::FirstPotion + Chosen(); }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;

	private:
		static constexpr int32 Rows = 4;
		static int32 Length(int32 Row);
		int32 Row = 0, Column = 0;
	};

	/** A potion's recipes, one below the other: the one at the cursor is laid on the mixing's pallet to be looked at. */
	class PSYPHERCORE_API FRecipeChoice final : public FInterfaceScreen
	{
	public:
		/** What she chose: to mix the recipe as it is laid, or to go back to the list. */
		enum class EChoice : int32 { None = 0, Mix = 1, Back = 2 };

		/** The potion whose recipes it shows as it opens. */
		int32 Potion = 0;
		EChoice Choice = EChoice::None;
		/** The recipe at the cursor. */
		int32 Row = 0;

		/** The most recipes a potion has, and the cells of a row: the recipe's four items and what they make. */
		static constexpr int32 MostRows = 4;
		static constexpr int32 CellCount = 5;
		static constexpr int32 ResultCell = 4;
		/** An item of a recipe's row: the one found for it in her bag, or the recipe's own (0: the recipe has no more). */
		struct FCell
		{
			int32 Item = 0;
			int32 Grade = 0;
			int32 Place = -1;
			bool bThere = false;
		};

		int32 RowCount() const { return static_cast<int32>(Recipes.size()); }
		const Mixing::FRecipe& RecipeAt(int32 Index) const { return Recipes[static_cast<std::size_t>(Index)]; }
		/** A recipe's items looked for in her bag. */
		std::array<FCell, 4> Cells(const FPlayerInventory& Bag, int32 Index) const;
		/** The grade a recipe's result had as the recipes were shown. */
		int32 ResultGrade(int32 Index) const { return ResultGrades[static_cast<std::size_t>(Index)]; }
		/** The cell the cursor is on along the recipe at the cursor, and whether it goes along the items. */
		int32 Cell() const { return CellOf[static_cast<std::size_t>(Row)]; }
		bool LooksAtItems() const;

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void InStep(FScreenFrame& Frame, uint16 Step) override;

	private:
		/** The recipe laid on the mixing's pallet. */
		void LayRecipe(FScreenFrame& Frame);
		/** Asked whether to mix it. */
		void Ask(FScreenFrame& Frame);
		void Move(FScreenFrame& Frame, int32 Step);
		/** The cursor moved along the recipe's items, round their ends. */
		void MoveAlong(int32 Step);

		std::vector<Mixing::FRecipe> Recipes;
		std::array<int32, MostRows> ResultGrades{}, CellOf{};
	};

	/**
	 * The mixing: an item of her bag's mixed into with up to twelve others, whose result and grade are shown as they are
	 * laid. Mixed, each item flies into the base, the result goes into her bag and what it took is used up.
	 */
	class PSYPHERCORE_API FMagicMix final : public FItemPallet
	{
	public:
		FMagicMix() : FItemPallet(12) {}

		/** What it shows: the pallet, or the recipes over it. */
		enum class EPage : int32 { Pallet = 0, List = 1, Recipe = 2 };

		EPage Page = EPage::Pallet;
		FRecipeList List;
		FRecipeChoice Recipe;
		/** The result's details shown in place of its name. */
		bool bDetails = false;

		/** The record mixed into (its place in her bag, -1 none), and what it makes as things are. */
		int32 BasePlace() const { return Base; }
		const FInventoryItem& Result() const { return Made; }
		/** The base's record as it was taken. */
		const FInventoryItem& BaseTaken() const { return BaseRecord; }
		/** An item laid has been sent off into the base; the flash there has begun. */
		bool ItemSent(int32 Index) const { return Step() == Mixes && Index < Sent; }
		bool Flashes() const;

		/** A record of her bag mixed into. */
		void SetBase(FPlayerInventory& Bag, int32 Place);
		/** The record mixed into let go of. */
		void ReleaseBase(FPlayerInventory& Bag);
		/** The item at the front of the bag's view, which the result is shown with while nothing is laid. */
		void Consider(const FPlayerInventory& Bag, int32 Place);
		/** Whether there is something to mix: something laid, or the item at the view's front, which she does not wear;
		 * a message tells her otherwise. */
		bool MayMix(FScreenFrame& Frame) const;
		/** What is laid is mixed. */
		void Mix() { Sequence.SetStep(0, Mixes); }
		/** The recipes opened over the pallet, which is kept meanwhile. */
		void OpenList();
		/** What the things laid (or the item considered) make of the base. */
		void Reckon(const FRefinedPlayer& Player);

		/** The place on the interface of an item laid, and the base's. */
		std::array<float, 2> PlaceOfItem(int32 Index, const FRefinedParameters& Parameters) const;
		std::array<float, 2> PlaceOfBase(const FRefinedParameters& Parameters) const;

		void SetAnimations(const FSpriteAnimationSet* Set) override;

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void InStep(FScreenFrame& Frame, uint16 Step) override;
		void Carry(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		/** Its own step: the mixing under way. */
		static constexpr uint16 Mixes = 5;

		void ReadList(FScreenFrame& Frame);
		void ReadRecipe(FScreenFrame& Frame);
		/** Of the items that lie together, those laid and the base set aside anew. */
		void CountTogether(FPlayerInventory& Bag) const;
		/** The result put in her bag and what it took used up. */
		void Finish(FScreenFrame& Frame);
		/** An item laid flies into the base. */
		void SendItem(FScreenFrame& Frame, int32 Index);

		int32 Base = -1, Considered = -1;
		/** The base's record as it was taken, and what it becomes. */
		FInventoryItem BaseRecord, Made;
		/** The pallet and the base kept while the recipes are up. */
		std::vector<FPalletItem> KeptItems;
		int32 KeptBase = -1;
		/** The items sent off so far; a mixing of the one item considered, laid as it begins. */
		int32 Sent = 0;
		bool bLaidAtOnce = false;
		/** The flash as it is made. */
		FScreenSprite Flash;
	};
}
