#include "Simulation/Interface/CookMenu.h"

#include "Simulation/Data/RestaurantData.h"
#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Items/Restaurant.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace Psypher
{
	namespace
	{
		/** The cursor's pictures: on a line, and taking it. */
		constexpr int32 CursorRests = 0x11, CursorTakes = 0x12;
		/** Its steps as it runs: a dish chosen, taken, its ingredients, the order asked, her leaving asked. */
		constexpr uint16 Choosing = 0, Taken = 1, ChoosingIngredients = 2, AskingOrder = 3, AskingLeave = 4;
		/** Its own step, what is missing shown. */
		constexpr uint16 ShowingMissing = 6;
		/** Where it stands shut and open, across from its place; the rate it slides at, and where it is taken for there. */
		constexpr float Shut = 310.0f, Opened = -10.0f, SlideRate = 0.1f, SlideEnd = 0.5f;

		constexpr int32 IsThisOkay = 0x3D6, LeaveRestaurant = 0x3DB, NoRecipe = 0x3E0, NotSelected = 0x3DE, BagFull = 0x2E7,
			TooFewCoins = 0x3DF;
		namespace Parameter
		{
			/** Not 0, every town's dish is had for nothing. */
			constexpr std::size_t FreeDishes = 6140;
		}
		/** Whether a parameter makes every town's dish free; the parameters of the player's objects. */
		bool FreeDishes(const FRefinedPlayer& Player)
		{
			return Player.Objects != nullptr && Player.Objects->Parameters().Float(Parameter::FreeDishes) != 0.0f;
		}
	}

	bool FCookMenu::CanPay(const RestaurantData::FDish& Dish, const FRefinedPlayer& Player)
	{
		if (FreeDishes(Player))
		{
			return true;
		}
		for (std::size_t Index = 0; Index < std::size(Restaurant::Coins); ++Index)
		{
			if (Player.Inventory.CountItem(Restaurant::Coins[Index]) < Dish.Coins[Index])
			{
				return false;
			}
		}
		return true;
	}

	void FCookMenu::SetAnimations(const FSpriteAnimationSet* Set)
	{
		FInterfaceScreen::SetAnimations(Set);
		Choice.SetAnimations(Set);
		Lacking.SetAnimations(Set);
	}

	void FCookMenu::Ask(Restaurant::ETable At)
	{
		Kept = At;
		Result = EResult::None;
		Open();
	}

	FCookMenu::EResult FCookMenu::TakeResult()
	{
		const EResult Told = Closed() ? std::exchange(Result, EResult::None) : EResult::None;
		if (Told == EResult::Left)
		{
			PageNumber = Chosen = 0;
			Across = Shut;
		}
		return Told;
	}

	void FCookMenu::FinishPictures()
	{
		Panel.Step();
		Cursor.Step();
		Choice.Finish();
		Lacking.Finish();
	}

	void FCookMenu::Carry(FScreenFrame& Frame)
	{
		Choice.Logic(Frame);
		Lacking.Logic(Frame);
	}

	int32 FCookMenu::LinesOnPage() const
	{
		return std::min(PageLength, static_cast<int32>(Rows.size()) - PageNumber * PageLength);
	}

	const RestaurantData::FDish* FCookMenu::ChosenDish() const
	{
		const auto Row = static_cast<std::size_t>(PageNumber * PageLength + Chosen);
		return Row < Rows.size() ? &RestaurantData::Dishes[Rows[Row]] : nullptr;
	}

	void FCookMenu::ListRecipes(const FRefinedPlayer& Player, int32 StoryLevel)
	{
		Rows.clear();
		for (std::size_t Index = 0; Index < std::size(RestaurantData::Dishes); ++Index)
		{
			const RestaurantData::FDish& Each = RestaurantData::Dishes[Index];
			if (Restaurant::PaidInCoins(Kept) ? Restaurant::Serves(Kept, Each, StoryLevel)
				: Player.Progress.Acquired.Contains(Each.Recipe))
			{
				Rows.push_back(Index);
			}
		}
		PageCount = std::max(1, (static_cast<int32>(Rows.size()) + PageLength - 1) / PageLength);
	}

	void FCookMenu::ShowPage(FScreenFrame& Frame)
	{
		ListRecipes(Frame.Player, Frame.Objects.Settings.StageLevel);
		// The line last chosen is kept, counted round a shorter page.
		if (const int32 Lines = LinesOnPage(); 0 < Lines)
		{
			Chosen %= Lines;
		}
	}

	void FCookMenu::WhileOpening(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			ShowPage(Frame);
			Bound = Opened;
			SlideStep = Bound - Across;
		}
		if (std::fabs(SlideStep) <= SlideEnd)
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FCookMenu::WhileClosing(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			Bound = Shut;
			SlideStep = Bound - Across;
		}
		if (std::fabs(SlideStep) <= SlideEnd)
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	void FCookMenu::Slide()
	{
		SlideStep = (Bound - Across) * SlideRate;
		Across = Across + SlideStep;
	}

	void FCookMenu::InStep(FScreenFrame&, uint16 Current)
	{
		if (Current == ScreenStep::Opening || Current == ScreenStep::Closing)
		{
			Slide();
		}
		else if (Current == ShowingMissing)
		{
			if (Sequence.OnEntry(0, true))
			{
				Lacking.Open();
			}
			else if (Lacking.Step() == ScreenStep::Closed)
			{
				Sequence.SetStep(0, ScreenStep::Running);
			}
		}
	}

	void FCookMenu::WhileRunning(FScreenFrame& Frame)
	{
		FQuestionDialog& Question = Frame.Screens.Question;
		switch (Sequence.Steps()[1])
		{
		case Choosing:
			ChooseDish(Frame);
			return;
		case Taken:
			if (Sequence.OnEntry(1, true))
			{
				Cursor.Restart(CursorTakes, 1.0f);
			}
			if (Cursor.Marked() || Cursor.TurnedBack())
			{
				// A town's dish is paid in coins: none of its ingredients are chosen.
				Sequence.SetStep(1, Restaurant::PaidInCoins(Kept) ? AskingOrder : ChoosingIngredients);
			}
			return;
		case ChoosingIngredients:
			if (Sequence.OnEntry(1, true))
			{
				if (const RestaurantData::FDish* Order = ChosenDish())
				{
					Choice.Choose(Order->Ingredients);
				}
				if (Choice.Step() == ScreenStep::Closed)
				{
					Choice.Open();
				}
			}
			switch (Choice.Answer)
			{
			case FIngredientChoice::EAnswer::Chosen:
				Choice.Answer = FIngredientChoice::EAnswer::None;
				Sequence.SetStep(1, AskingOrder);
				return;
			case FIngredientChoice::EAnswer::Left:
				Choice.Close();
				Sequence.SetStep(1, Choosing);
				return;
			case FIngredientChoice::EAnswer::Incomplete:
				Choice.Answer = FIngredientChoice::EAnswer::None;
				Frame.Refuse(NotSelected);
				return;
			default:
				return;
			}
		case AskingOrder:
			if (Sequence.OnEntry(1, true))
			{
				Question.Ask(IsThisOkay);
				return;
			}
			if (!Question.Closed())
			{
				return;
			}
			if (Question.Answer() != FQuestionDialog::EAnswer::Yes)
			{
				Sequence.SetStep(1, Restaurant::PaidInCoins(Kept) ? Choosing : ChoosingIngredients);
				return;
			}
			if (!Restaurant::PaidInCoins(Kept))
			{
				Choice.Close();
			}
			if (const RestaurantData::FDish* Order = ChosenDish())
			{
				Dish = Order->Dish;
				Recipe = Order->Recipe;
			}
			Pay(Frame.Player);
			Result = EResult::Ordered;
			Sequence.SetStep(0, ScreenStep::Closing);
			return;
		case AskingLeave:
			if (Sequence.OnEntry(1, true))
			{
				Question.Ask(LeaveRestaurant);
			}
			if (!Question.Closed())
			{
				return;
			}
			// Let go unanswered, she leaves as well.
			if (Question.Answer() == FQuestionDialog::EAnswer::No)
			{
				Sequence.SetStep(1, Choosing);
				return;
			}
			Result = EResult::Left;
			Sequence.SetStep(0, ScreenStep::Closing);
			return;
		default:
			return;
		}
	}

	void FCookMenu::ChooseDish(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(1, true))
		{
			Cursor.Change(CursorRests);
		}
		if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			if (MayOrder(Frame))
			{
				Sequence.SetStep(1, Taken);
			}
			return;
		}
		if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Frame.PlaySound(MenuSound::Cancelled);
			Sequence.SetStep(1, AskingLeave);
			return;
		}
		const int32 Lines = LinesOnPage();
		if (Frame.Repeated(ELogicalInput::MenuRight) || Frame.Repeated(ELogicalInput::MenuLeft))
		{
			const int32 Way = Frame.Repeated(ELogicalInput::MenuRight) ? 1 : PageCount - 1;
			PageNumber = (PageNumber + Way) % PageCount;
			ShowPage(Frame);
		}
		else if (Frame.Repeated(ELogicalInput::MenuUp))
		{
			Chosen = 1 < Lines ? (Chosen + Lines - 1) % Lines : 0;
		}
		else if (Frame.Repeated(ELogicalInput::MenuDown))
		{
			Chosen = 1 < Lines ? (Chosen + 1) % Lines : 0;
		}
		else
		{
			return;
		}
		Cursor.Restart(CursorRests, 1.0f);
	}

	bool FCookMenu::MayOrder(FScreenFrame& Frame)
	{
		const RestaurantData::FDish* Order = ChosenDish();
		if (Order == nullptr)
		{
			return false;
		}
		const FRefinedPlayer& Player = Frame.Player;
		if (Restaurant::PaidInCoins(Kept))
		{
			if (!CanPay(*Order, Player))
			{
				Frame.Refuse(TooFewCoins);
				return false;
			}
			return TakesAwayInto(*Order, Frame);
		}
		if (!Player.Progress.Acquired.Contains(Order->Recipe))
		{
			Frame.Refuse(NoRecipe);
			return false;
		}
		Lacking.Items.clear();
		for (const int32 Ingredient : Order->Ingredients)
		{
			if (Ingredient != 0 && Player.Inventory.CountItem(Ingredient) == 0 && Player.ItemBox().CountItem(Ingredient) == 0)
			{
				Lacking.Items.push_back(Ingredient);
			}
		}
		if (!Lacking.Items.empty())
		{
			Sequence.SetStep(0, ShowingMissing);
			return false;
		}
		return TakesAwayInto(*Order, Frame);
	}

	bool FCookMenu::TakesAwayInto(const RestaurantData::FDish& Order, FScreenFrame& Frame) const
	{
		const FRefinedPlayer& Player = Frame.Player;
		if (Restaurant::IsTakenAway(Order.Dish) && !Player.Inventory.HasRoomFor(Order.Dish, Player.Progress))
		{
			Frame.Refuse(BagFull);
			return false;
		}
		return true;
	}

	void FCookMenu::Pay(FRefinedPlayer& Player) const
	{
		const RestaurantData::FDish* Order = ChosenDish();
		if (Order == nullptr)
		{
			return;
		}
		if (Restaurant::PaidInCoins(Kept))
		{
			if (FreeDishes(Player))
			{
				return;
			}
			for (std::size_t Index = 0; Index < std::size(Restaurant::Coins); ++Index)
			{
				for (uint8 Paid = 0; Paid < Order->Coins[Index]; ++Paid)
				{
					Player.Inventory.TakeOneAt(Player.Inventory.PlaceOf(Restaurant::Coins[Index]));
				}
			}
			return;
		}
		for (std::size_t Index = 0; Index < std::size(Order->Ingredients); ++Index)
		{
			if (Order->Ingredients[Index] == 0)
			{
				continue;
			}
			FPlayerInventory& From = Choice.Sources()[Index] == FIngredientChoice::ESource::Bag ? Player.Inventory : Player.ItemBox();
			if (const int32 Place = From.PlaceOf(Order->Ingredients[Index]); Place != -1)
			{
				From.TakeOneAt(Place);
			}
		}
	}
}
