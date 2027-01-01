#pragma once

#include "Simulation/Classic/ClassicCook.h"

#include <array>
#include <optional>

namespace Psypher::Simulation
{
	class FClassicItem;
	class FClassicPad;
	class FClassicPlayer;

	/** What only the drawing of a kitchen's menu knows. */
	class IClassicKitchenLooks
	{
	public:
		/** The pointer's animation of that number has come to its end. */
		virtual bool IsPointerOver(int32 Animation) const = 0;

	protected:
		~IClassicKitchenLooks() = default;
	};

	/**
	 * A kitchen's menu: its recipes six to a page, the one pointed at, what it takes and whether she has that, the question
	 * whether she will have it, and how the dish of the one chosen is eaten. It slides in from the right, and out again.
	 */
	class PSYPHERCORE_API FClassicKitchen
	{
	public:
		static constexpr int32 Rows = 6;
		/** It comes in, she chooses, it goes out, and it has gone. */
		enum class EPart : uint8 { Comes, Chooses, Goes, Gone };
		/** While she chooses: among the rows, one taken, the question whether she will have it. */
		enum class EChoosing : uint8 { Rows, Takes, Asks };
		/** What is shown of an ingredient: nothing, that she has it, that she has not. */
		enum class EMark : uint8 { None, Has, Lacks };
		/** The pointer's animations: off the rows, on one, taken, asking. */
		static constexpr int32 PointerAway = 0xB;
		static constexpr int32 PointerOn = 0xC;
		static constexpr int32 PointerTakes = 0xD;
		static constexpr int32 PointerAsks = 0xE;
		/** What it says when she has not all a recipe takes, and when she does not know it; and for how long. */
		static constexpr int32 SaysLacks = 0x545;
		static constexpr int32 SaysUnknown = 0x546;
		static constexpr int32 SaysFor = 120;
		/** Whether she will have it. */
		static constexpr int32 Asks = 0x53F;
		/** How far out it is when it is out. */
		static constexpr float Out = 300.0f;

		struct FIngredient
		{
			uint16 Item = 0;
			EMark Mark = EMark::None;
			/** The item shown on the menu (none: null). */
			FClassicItem* Shown = nullptr;
			std::array<float, 2> At{};
		};

		/** `Kept` outlasts it: where it was left the last time, and where it is left this time. */
		FClassicKitchen(EClassicKitchen InKitchen, FClassicKitchenKept& InKept, const IClassicKitchenLooks* InLooks = nullptr);
		void Watch(const IClassicKitchenLooks* By) { Looks = By; }

		/** A step of it, in the area she is in; what it shows of the ingredients is of the area's actors. */
		void Step(const FClassicPad& Pad, FClassicWorld& World, FClassicPlayer& Her, FClassicFlags& Flags);
		/** What it shows of the ingredients goes. */
		void Clear() { ClearIngredients(); }

		EClassicKitchen Kitchen() const { return Own; }
		EPart Part() const { return Now; }
		EChoosing Choosing() const { return Line; }
		bool IsGone() const { return Now == EPart::Gone; }
		/** The recipes there are, and the pages. */
		int32 Count() const { return static_cast<int32>(ClassicRecipes(Own).size()); }
		int32 Pages() const { return Count() / Rows + 1; }
		int32 Page() const { return Kept.Page; }
		int32 Row() const { return Kept.Row; }
		/** The first on the page, and the one of a row (none: null). */
		int32 First() const { return Kept.Page * Rows; }
		const FClassicRecipe* RecipeOf(int32 OfRow) const;
		/** The one she chose (none: null). */
		const FClassicRecipe* Chosen() const;
		std::optional<int32> ChosenIndex() const { return Taken; }
		/** How her dish is: served, half eaten, eaten. */
		int32 DishPhase = 0;

		int32 Pointer() const { return PointerAnimation; }
		const std::array<FIngredient, Rows>& Ingredients() const { return Needs; }
		/** What it says in this step (nothing: 0), and the name of the row pointed at (none: nothing; one not known: 0). */
		int32 Says() const { return Said; }
		std::optional<int32> Names() const { return Named; }
		/** How far out it is: 0 all in. */
		float Slide() const { return Slid; }
		/** Where the camera stands as it slides. */
		float CameraX() const;

	private:
		void Come();
		void Choose(const FClassicPad& Pad, FClassicWorld& World, FClassicPlayer& Her, FClassicFlags& Flags);
		void ChooseRow(const FClassicPad& Pad, FClassicWorld& World, FClassicPlayer& Her, const FClassicFlags& Flags);
		/** What she chose is hers: it is counted, and what it takes is paid and taken. */
		void Orders(FClassicPlayer& Her, FClassicFlags& Flags, bool bSpendsCoins);
		void Go();
		void Enter(EPart Part);
		void EnterLine(EChoosing Choosing);
		/** Each row's: whether there is a recipe in it. */
		void Fill();
		void TurnPage(int32 By, FClassicWorld& World);
		/** The pointed row's ingredients are shown, held up by her so that nothing else moves them. */
		void ShowIngredients(FClassicWorld& World, FClassicPlayer& Her, const FClassicFlags& Flags);
		void ClearIngredients();
		bool HasAll() const;
		bool Knows(const FClassicFlags& Flags, int32 OfRow) const;
		void SetPointer(int32 Animation);
		bool PointerOver() const;
		void Play(FClassicWorld& World, int32 Sound) const;

		EClassicKitchen Own;
		FClassicKitchenKept& Kept;
		const IClassicKitchenLooks* Looks;
		EPart Now = EPart::Comes;
		EChoosing Line = EChoosing::Rows;
		bool bBegins = true;
		bool bLineBegins = true;
		std::array<bool, Rows> Filled{};
		std::optional<int32> Taken;
		std::array<FIngredient, Rows> Needs{};
		int32 PointerAnimation = PointerAway;
		int32 SaysLeft = 0;
		int32 Said = 0;
		std::optional<int32> Named;
		/** It is to be in; how far out it is, and how far it went in the last step. */
		bool bIn = false;
		float Slid = Out;
		float Moved = 0.0f;
	};

	/** What a cook asks of the game around it: the kitchen's menu kept, the pad, a line, whether her growth is told, the way out. */
	class IClassicKitchens
	{
	public:
		/** The menu opened for a kitchen, an older one gone; the one there is (none: null); it is gone. */
		virtual FClassicKitchen& OpenKitchen(EClassicKitchen Kitchen, FClassicKitchenKept& Kept) = 0;
		virtual FClassicKitchen* Kitchen() = 0;
		virtual void CloseKitchen() = 0;
		/** The pad she plays with. */
		virtual const FClassicPad& Pad() const = 0;
		/** For as long as each step asks: a line in the middle of the screen. */
		virtual void Say(int32 Message) = 0;
		/** That she has grown is still being told. */
		virtual bool TellsGrowth() const = 0;
		/** The area is left by its first way (it has none: false). */
		virtual bool LeaveByFirstWay() = 0;

	protected:
		~IClassicKitchens() = default;
	};
}
