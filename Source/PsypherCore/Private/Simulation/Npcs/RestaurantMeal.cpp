#include "Simulation/Npcs/RestaurantCook.h"

#include "Presentation/StageConversations.h"
#include "Simulation/Data/ItemUseData.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Items/Restaurant.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>
#include <iterator>
#include <utility>

// The meal's end and what it gives, the dishes taken away, and the recipes put on his menu.
namespace Psypher
{
	namespace
	{
		namespace Parameter
		{
			/** He says nothing of new recipes. */
			constexpr std::size_t KeepsRecipesQuiet = 6142;
		}

		/** His lines' occasions: his asking whether she will have more, his handing over of what she takes away. */
		constexpr int32 AsksMoreOn = 8, HandsOverOn = 7;

		/** His poses' requests: standing by, and his praise. */
		constexpr int32 WaitsBy = 13, Praises = 14;

		/** The frames the stage grows light again over after a skipped meal, and those he lets pass before he speaks. */
		constexpr int32 SkippedFade = 60;
		constexpr uint32 AfterMeal = 60;

		constexpr int32 Received = 994, ReceivedToo = 995, OnTheMenu = 979;
		/** What comes with the dishes she takes away whole. */
		constexpr int32 Beside = 20;
		constexpr bool ComesWithMore(int32 Dish) { return Dish == 21 || (25 <= Dish && Dish <= 28); }

		/** How far the eatings of a dish are counted. */
		constexpr int32 TimesCounted = 4;
	}

	bool FRestaurantCook::KnowsEveryRecipe() const
	{
		const FEncounterAcquisitions& Known = Guest()->Progress.Acquired;
		return std::ranges::all_of(RestaurantData::Dishes,
			[&Known](const RestaurantData::FDish& Each) { return Known.Contains(Each.Recipe); });
	}

	bool FRestaurantCook::LightAgain()
	{
		FScreenFade& Fade = Objects->Screens.Fade;
		if (Sequence.OnEntry(1, true))
		{
			bSkips = false;
			Fade.Begin(FScreenFade::EWay::In, SkippedFade);
			return false;
		}
		return Fade.Over(FScreenFade::EWay::In);
	}

	bool FRestaurantCook::ExperienceSeen() const
	{
		return Objects == nullptr || !Objects->Screens.Experience.FullyShown() || Cancels() || Confirms()
			|| Objects->Settings.Options.bNoExperience;
	}

	void FRestaurantCook::FinishAction()
	{
		enum : uint16 { AnySkip, GrowingLight, Meal, Gauges, TaughtRecipe, AsksAgain };
		switch (Sequence.Steps()[1])
		{
		case AnySkip:
			Sequence.SetStep(1, bSkips ? GrowingLight : Meal);
			return;
		case GrowingLight:
			if (LightAgain())
			{
				Sequence.SetStep(1, Meal);
			}
			return;
		case Meal:
			if (Sequence.OnEntry(1, true))
			{
				FinishMeal();
			}
			if (AfterMeal < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, Gauges);
			}
			return;
		case Gauges:
			if (ExperienceSeen())
			{
				Sequence.SetStep(1, NewRecipes.empty() ? AsksAgain : TaughtRecipe);
			}
			return;
		case TaughtRecipe:
			if (Sequence.Steps()[2] == 0)
			{
				if (SayPosed(KeptLine(2, 3)))
				{
					Sequence.NextStep(2);
				}
			}
			else if (ShowNewRecipes())
			{
				Sequence.NextStep(1);
			}
			return;
		case AsksAgain:
			if (Sequence.OnEntry(1, true))
			{
				ChangeAnimation(PoseOf(Praises));
				SayOf(AsksMoreOn);
			}
			if (LineDone())
			{
				ChangeAnimation(PoseOf(WaitsBy));
				Request(CookAction::TakingOrder);
			}
			return;
		default:
			return;
		}
	}

	void FRestaurantCook::BringAwayAction()
	{
		if (Sequence.Steps()[1] == 0)
		{
			if (Sequence.OnEntry(1, true))
			{
				bCarries = false;
			}
			if (CarryDish())
			{
				Sequence.SetStep(1, 1);
			}
			return;
		}
		if (Sequence.Steps()[1] != 1)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			ChangeAnimation(PoseOf(7));
			SayOf(HandsOverOn);
		}
		if (LineDone())
		{
			ChangeAnimation(PoseOf(6));
			Request(CookAction::HandingAway);
		}
	}

	void FRestaurantCook::HandAwayAction()
	{
		enum : uint16 { AnySkip, GrowingLight, Giving, GivingMore, Done };
		if (Sequence.Steps()[1] == Giving || Sequence.Steps()[1] == GivingMore)
		{
			Objects->Screens.bCockpitAwayNow = true;
		}
		switch (Sequence.Steps()[1])
		{
		case AnySkip:
			Sequence.SetStep(1, bSkips ? GrowingLight : Giving);
			return;
		case GrowingLight:
			if (LightAgain())
			{
				Sequence.SetStep(1, Giving);
			}
			return;
		case Giving:
			if (Sequence.OnEntry(1, true))
			{
				VelocityX = 0.0f;
				FacingX = 1.0f;
				ChangeAnimation(PoseOf(6));
				GiveItem(Dish, Received);
				const FRefinedPlayer* Player = Guest();
				Sequence.SetStep(1, ComesWithMore(Dish) && Player->Inventory.HasRoomFor(Beside, Player->Progress) ? GivingMore : Done);
			}
			return;
		case GivingMore:
			GiveItem(Beside, ReceivedToo);
			Sequence.SetStep(1, Done);
			return;
		case Done:
			Request(CookAction::TakingOrder);
			return;
		default:
			return;
		}
	}

	void FRestaurantCook::GiveItem(int32 Item, int32 Message)
	{
		FRefinedPlayer* Player = Guest();
		FInventoryItem Given;
		Given.Item = Item;
		Player->Inventory.Receive(Given, Player->Progress, {}, Parameters);
		Objects->Screens.Message.Show(Message, Item);
		Sequence.StopRepeating = true;
	}

	void FRestaurantCook::TurnDish()
	{
		const int32 Left = ItemUseData::Uses[DishInBag].Emptied;
		if (Left == 0 || HeldDish == nullptr)
		{
			return;
		}
		DishInBag = Left;
		HeldDish->TakeRecord(DishInBag, 0, 0);
	}

	void FRestaurantCook::FinishMeal()
	{
		FRefinedPlayer* Player = Guest();
		const int32 Eaten = HeldDish != nullptr ? HeldDish->Item() : Dish;
		// A host's dish gives by its own measures, and counts for nothing.
		if (Hosts())
		{
			if (const std::optional<Restaurant::FMealGift> Gift = Restaurant::MealOf(Eaten, 1, Settings().bSecondGame,
				Parameters, true))
			{
				Player->GainExperience(Gift->Experience);
				Player->RaiseMostHitPoints(Gift->MostHitPoints);
				Player->Heal(Gift->Healed);
			}
			return;
		}
		uint8& Times = Player->Progress.DishesEaten[static_cast<std::size_t>(Recipe - Restaurant::FirstRecipe)];
		const std::optional<Restaurant::FMealGift> Gift = Restaurant::MealOf(Eaten, std::min(Times + 1, TimesCounted),
			Settings().bSecondGame, Parameters);
		if (!Gift)
		{
			return;
		}
		Times = static_cast<uint8>(std::min(Times + 1, TimesCounted));
		const RestaurantData::FDish* Cooked = Restaurant::DishOf(Recipe);
		if (3 <= Times && Cooked != nullptr && Cooked->LeadsTo != 0
			&& !Player->Progress.Acquired.Contains(Cooked->LeadsTo))
		{
			FInventoryItem Taught;
			Taught.Item = Cooked->LeadsTo;
			Player->Inventory.Receive(Taught, Player->Progress, {}, Parameters);
			NewRecipes.push_back(Cooked->LeadsTo);
			RecipeTaught = Cooked->LeadsTo;
		}
		Objects->Trophies.Eat(Player->Progress);
		Player->GainExperience(Gift->Added + Gift->Experience);
		Player->RaiseMostHitPoints(Gift->MostHitPoints);
		Player->Heal(Gift->Healed);
	}

	void FRestaurantCook::QueueNewRecipes()
	{
		NewRecipes.clear();
		const FRefinedPlayer* Player = Guest();
		for (const RestaurantData::FDish& Each : RestaurantData::Dishes)
		{
			if (Player->Progress.Acquired.Counts[Restaurant::CountOf(Each.Recipe)] == Restaurant::Known)
			{
				NewRecipes.push_back(Each.Recipe);
			}
		}
	}

	bool FRestaurantCook::ShowNewRecipes()
	{
		constexpr uint32 Level = 3;
		enum : uint16 { Waiting, Showing, Page };
		FMessageDialog& Message = Objects->Screens.Message;
		switch (Sequence.Steps()[Level])
		{
		case Waiting:
			if (Sequence.OnEntry(Level, true)
				&& (Parameters.Float(Parameter::KeepsRecipesQuiet) != 0.0f || NewRecipes.empty()))
			{
				return true;
			}
			break;
		case Showing:
			if (Sequence.OnEntry(Level, true))
			{
				for (const int32 Each : NewRecipes)
				{
					const RestaurantData::FDish* Cooked = Restaurant::DishOf(Each);
					if (Cooked == nullptr)
					{
						continue;
					}
					if (Message.Closed())
					{
						Message.Show(OnTheMenu, Cooked->Dish);
					}
					else
					{
						Message.Follow(OnTheMenu, Cooked->Dish);
					}
					Guest()->Progress.Acquired.Counts[Restaurant::CountOf(Each)] = Restaurant::OnMenu;
				}
				NewRecipes.clear();
			}
			break;
		case Page:
		{
			// The recipe a meal has taught her is read at once.
			if (!Sequence.OnEntry(Level, true))
			{
				return !Objects->MenuAsked();
			}
			const std::optional<int32> Text = FInventoryProgress::TextPlace(std::exchange(RecipeTaught, 0));
			return !Text || !Objects->AskTextPage(FBookshelfScreen::EntryOf(Guest()->Progress, *Text));
		}
		default:
			return false;
		}
		if (Message.Closed())
		{
			Sequence.NextStep(Level);
		}
		return false;
	}
}
