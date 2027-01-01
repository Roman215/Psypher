#pragma once

#include "Simulation/Items/RestaurantTable.h"
#include "Simulation/Npcs/RefinedNpc.h"

#include <deque>
#include <span>

namespace Psypher
{
	class FRefinedPlayer;
	class FWorldItem;

	namespace CookAction
	{
		/** The player speaks to him: he greets her and seats her. A town's host greets her as she comes to sit. */
		constexpr uint16 Greeting = 95, Hosting = 135;
		/** He takes her order, serves the dish, fetches it, stands by while she eats, and closes the meal. */
		constexpr uint16 TakingOrder = 137, Serving = 138, Fetching = 139, StandingBy = 140, Finishing = 141;
		/** A dish to take with her, brought and handed over. */
		constexpr uint16 BringingAway = 142, HandingAway = 143;
		constexpr uint16 Farewell = 146;
	}

	/** One of the cook's lines: its number in the game's sheet, its voice (-1 none), the steps it takes and those gone. */
	struct FCookLine
	{
		int32 Line = 0, Voice = 0, Length = 0, Shown = 0;
		/** Its voice is being made ready; it has not yet been said to its end. */
		bool bWaits = false, bStands = false;
	};

	/**
	 * Maury, whose restaurant travels to the rest stages: rung for, he sets it up, seats the player who speaks to him,
	 * puts her new recipes on the menu, cooks what she orders of them and bids her farewell. The hosts of a town's kitchen
	 * and of its café serve as he does, but greet her as she comes in to sit, take coins for what their own lists offer,
	 * and see her out.
	 */
	class FRestaurantCook final : public FRefinedNpc
	{
	public:
		/** His number among the stage's speakers; the hosts'. */
		static constexpr int32 NpcNumber = 41, HostNumber = 40;

		PSYPHERCORE_API FRestaurantCook(const FSpriteAnimationSet& Animations, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, const FCharacterFields& Row, const FNpcInteraction& Interaction,
			Restaurant::ETable Table);

		/** He comes where a bell was rung, in its own sprite, facing as given. */
		static void Bring(FRefinedObject& Bell, const FSpriteAnimationSet& Animations, std::array<float, 2> Place,
			float Facing);
		/** The row a town's host is made from, by his table: his sprite and his interaction. */
		PSYPHERCORE_API static FCharacterFields HostRow(Restaurant::ETable Table);
		/** A town's host waits at his table as its stage begins, in his own sprite; its chair is the player's. */
		PSYPHERCORE_API static void Open(FRefinedObjects& Objects, const FSpriteAnimationSet& Animations,
			Restaurant::ETable Table, int32 Character);
		Restaurant::ETable Table() const { return At; }

		// The dish before her, as she eats it.
		/** What is left of it (0 once it is eaten up). */
		int32 DishLeft() const { return DishInBag; }
		/** It turns to what a bite leaves of it; it is eaten up. */
		void TurnDish();
		void DishEaten() { DishInBag = 0; }
		/** The meal is being skipped, under a fade; or hurried through, this frame. */
		bool Skips() const { return bSkips; }
		bool Hurries() const { return bHurries; }

		int32 ChosenDish() const { return Dish; }
		int32 ChosenRecipe() const { return Recipe; }
		const FCookLine& Spoken() const { return Line; }
		/** His state as the original keeps it, a bit each: an order taken, the tray carried, the meal skipped, hurried. */
		uint32 StateBits() const
		{
			return (bOrdered ? 1u << 1 : 0u) | (bCarries ? 1u << 2 : 0u) | (bSkips ? 1u << 3 : 0u) | (bHurries ? 1u << 4 : 0u);
		}

		float ShadowWidth() const override { return 71.0f; }
		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		void Dispatch(uint16 Number) override;

	private:
		/** He is a town's host. */
		bool Hosts() const;
		/** His poses by what he does (Poses.Requests), the tray's while he carries one. */
		int32 PoseOf(int32 Request) const;
		/** The pose put on at the key its neighbour stood at, when both only stand or speak. */
		void ChangeStance(int32 Pose);
		bool PoseTurnsOver() const { return AnimationEnded() || BodySprite.MainTrackTurnedBack(); }

		// His lines (RestaurantCookLines.cpp).
		void Say(int32 Number);
		void Say(int32 Number, int32 Voice);
		/** One of the lines an occasion draws said: a host's own, with its voice. */
		void SayOf(int32 Occasion);
		/** A frame of his line: its balloon opened once its voice is ready, its steps counted, ended by a press. */
		void StepLine();
		/** The line is over, by itself or by her press. */
		bool LineDone();
		/** A line said with the pose that goes with it, his stance changed first where it must; true once it is over. */
		bool SayPosed(int32 Number);
		int32 DrawLine(int32 Occasion);
		/** The line an occasion draws as a step begins, the same until the next. */
		int32 KeptLine(uint32 Level, int32 Occasion);
		bool Confirms() const;
		bool Cancels() const;

		// What he does.
		void ReadyAction();
		/** Its furniture set out about him. */
		void SetOutKitchen();
		void GreetingAction();
		/** A host's greeting and his farewell. */
		void HostingAction();
		void SeeOutAction();
		void OrderAction();
		void FetchAction();
		void ServeAction();
		void StandByAction();
		void FinishAction();
		void BringAwayAction();
		void HandAwayAction();
		void FarewellAction();
		/** The dish brought to her on the tray; true once there and presented. */
		bool CarryDish();
		bool CarryHostsDish(bool bAway, int32 Walking, int32 Stopped);
		/** Where he lets the dish down from her table. */
		float ServingAcross() const;
		/** He walks to a place from her table and stops there; true once he has. */
		bool WalkUp(int32 Pose, float Across);
		/** The dish let down before her; true once its pose has played. */
		bool HandDish();
		/** He steps back from the table he has served. */
		void StepBackFromTable();
		/** The stage light again after a meal he was hurried through in the dark; true once it is. */
		bool LightAgain();
		/** Her experience has been shown for long enough: its display goes, or a button is pressed. */
		bool ExperienceSeen() const;
		/** Her new recipes, put on the menu; true once she has read of them. */
		bool ShowNewRecipes();
		void QueueNewRecipes();
		void ReadSkipAndHurry();
		/** His walk: its gain and its most, by the pace he goes at. */
		void ReadWalk(uint16 Number);
		void GainWalk();
		void StopAt(float X);

		/** The dish chosen is one she takes with her. */
		bool TakesAway() const;
		bool KnowsEveryRecipe() const;
		/** The dish in his hands; out of them, and set on the table. */
		void PrepareDish();
		void ReleaseDish();
		void PlaceDish();
		void FinishMeal();
		void GiveItem(int32 Item, int32 Message);
		FRefinedPlayer* Guest() const;

		Restaurant::ETable At{};
		FCookLine Line;
		int32 Kept = 0;
		/** The lines of a first visit. */
		std::span<const int32> FirstLines;
		/** The dish chosen and its recipe; the recipes she has that are new to his menu. */
		int32 Dish = 0, Recipe = 0;
		std::deque<int32> NewRecipes;
		/** The one the meal has just taught her (0: none). */
		int32 RecipeTaught = 0;
		/** Where her table stands across the stage, as her order began. */
		float TablePlace = 0.0f;
		float WalkGained = 0.0f, WalkMost = 0.0f;
		/** He has been given an order; he carries the tray. */
		bool bOrdered = false, bCarries = false;
		bool bSkips = false, bHurries = false;
		/** What is in his hands or before her, the dish as his bag holds it. */
		FWorldItem* HeldDish = nullptr;
		FWorldItem* ServedDish = nullptr;
		int32 DishInBag = 0;
	};
}
