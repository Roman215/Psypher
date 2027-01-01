#pragma once

#include "Simulation/Interface/InterfaceScreen.h"
#include "Simulation/Items/RestaurantTable.h"

#include <array>
#include <span>
#include <vector>

namespace Psypher
{
	namespace RestaurantData { struct FDish; }

	/** A panel another screen brings up: its picture opening, shown and closing. */
	class PSYPHERCORE_API FPanelScreen : public FInterfaceScreen
	{
	public:
		FPanelScreen(int32 InOpens, int32 InShown, int32 InCloses) : Opens(InOpens), Shown(InShown), Closes(InCloses) {}

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;

		const int32 Opens, Shown, Closes;
	};

	/** The ingredients a dish lacks, listed until a button closes them. */
	class PSYPHERCORE_API FMissingIngredients final : public FPanelScreen
	{
	public:
		FMissingIngredients() : FPanelScreen(0x381, 0x382, 0x383) {}
		std::vector<int32> Items;

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
	};

	/** Where each of a dish's ingredients is taken from, chosen in turn: the player's bag or her box. */
	class PSYPHERCORE_API FIngredientChoice final : public FInterfaceScreen
	{
	public:
		enum class EAnswer : int32 { None = 0, Chosen = 1, Left = 2, Incomplete = 3 };
		enum class ESource : int32 { Bag = 0, Box = 1, Unset = 2 };

		/** The dish to choose for, its ingredients in order (0 past its last). */
		void Choose(std::span<const int32, 6> InIngredients);
		EAnswer Answer = EAnswer::None;
		const std::array<ESource, 6>& Sources() const { return From; }
		const std::array<int32, 6>& Wanted() const { return Ingredients; }
		/** The ingredient chosen for now, and the row it is looked for in. */
		int32 Place() const { return At; }
		ESource Row() const { return Looking; }
		/** All are chosen, and wait for a button to take them. */
		bool Confirms() const;
		/** The band over it that says what to do. */
		const FPanelScreen& Band() const { return Title; }

		void SetAnimations(const FSpriteAnimationSet* Set) override;

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void Carry(FScreenFrame& Frame) override { Title.Logic(Frame); }
		void FinishPictures() override;

	private:
		void ChooseSource(FScreenFrame& Frame);
		void ConfirmAll(FScreenFrame& Frame);

		std::array<int32, 6> Ingredients{};
		std::array<ESource, 6> From{};
		int32 Count = 0, At = 0;
		ESource Looking = ESource::Bag;
		FPanelScreen Title{0x36F, 0x370, 0x371};
	};

	/** A table's menu, eight dishes to a page: the travelling cook's, of the recipes the player knows, paid in their
	 * ingredients; a town's kitchen's or café's, of what it serves by the story's chapter, paid in coins. */
	class PSYPHERCORE_API FCookMenu final : public FInterfaceScreen
	{
	public:
		enum class EResult : int32 { None = 0, Ordered = 1, Left = 2 };
		static constexpr int32 PageLength = 8;

		/** Asked up at a table: anew once she has left it, else as her last order left it. */
		void Ask(Restaurant::ETable At);
		Restaurant::ETable Table() const { return Kept; }
		/** She has the coins a dish costs at a town's table (any parameter's gift of every dish counted). */
		static bool CanPay(const RestaurantData::FDish& Dish, const FRefinedPlayer& Player);
		EResult Result = EResult::None;
		/** What came of it once it is shut (until then nothing), told but once: it opens a few steps after it is asked up, and the last
		 * visit's must not be taken for this one's. */
		EResult TakeResult();
		/** The dish ordered and its recipe. */
		int32 Dish = 0, Recipe = 0;

		/** The recipes listed, by their places among the restaurant's dishes. */
		std::span<const std::size_t> Listed() const { return Rows; }
		int32 Pages() const { return PageCount; }
		int32 Page() const { return PageNumber; }
		/** The line chosen on the page. */
		int32 Line() const { return Chosen; }
		/** How far across it stands from its place, as it slides in and out. */
		float SlideAcross() const { return Across; }
		/** The animation of the picture over the chosen line. */
		int32 CursorAnimation() const { return Cursor.Playing(); }
		const FIngredientChoice& Ingredients() const { return Choice; }
		const FMissingIngredients& Missing() const { return Lacking; }

		void SetAnimations(const FSpriteAnimationSet* Set) override;
		/** The kitchen's own sprites, which the menu and its cursor are of. */
		void SetKitchen(const FSpriteAnimationSet* Set) { Cursor.SetAnimations(Set); }

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void InStep(FScreenFrame& Frame, uint16 Current) override;
		void Carry(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		void ListRecipes(const FRefinedPlayer& Player, int32 StoryLevel);
		/** The page shown anew, the chosen line kept within it. */
		void ShowPage(FScreenFrame& Frame);
		int32 LinesOnPage() const;
		const RestaurantData::FDish* ChosenDish() const;
		void ChooseDish(FScreenFrame& Frame);
		/** The chosen dish may be ordered; what forbids it is shown. */
		bool MayOrder(FScreenFrame& Frame);
		/** A dish to take away finds room in her bag; when none, that is shown. */
		bool TakesAwayInto(const RestaurantData::FDish& Order, FScreenFrame& Frame) const;
		void Pay(FRefinedPlayer& Player) const;
		/** The slide toward where it is bound, a tenth of the way a frame. */
		void Slide();

		std::vector<std::size_t> Rows;
		Restaurant::ETable Kept{};
		int32 PageCount = 1, PageNumber = 0, Chosen = 0;
		/** Where it stands, where it is bound, and the last frame's step there. */
		float Across = 310.0f, Bound = 310.0f, SlideStep = 0.0f;
		/** The picture over the chosen line. */
		FScreenSprite Cursor;
		FIngredientChoice Choice;
		FMissingIngredients Lacking;
	};
}
