#include "Simulation/Interface/MagicMix.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** Their animations, Gwendolyn's: opening, shown, closing. */
		namespace Lists
		{
			constexpr int32 Opens = 0x1E4, Shown = 0x1E5, Closes = 0x1E6;
		}
		namespace Choices
		{
			constexpr int32 Opens = 0x1E7, Shown = 0x1E8, Closes = 0x1E9;
		}
		/** The question whether to mix a recipe, and the message that something of it is missing. */
		constexpr int32 MixThis = 0x420, SomethingMissing = 0x41C;

		/** The choice's steps as it runs: its recipes, or one's items, gone through. */
		constexpr uint16 ChoosingRecipe = 0, LookingAtItems = 1;
		/** Its own step, the question: looked over, asked, answered. */
		constexpr uint16 Asking = 5;
		constexpr uint16 LookedOver = 0, Asked = 1, Answered = 2;
	}

	int32 FRecipeList::Length(int32 Row)
	{
		return std::min(RowLength, Mixing::PotionCount - Row * RowLength);
	}

	void FRecipeList::WhileOpening(FScreenFrame& Frame)
	{
		Sequence.OnEntry(0, true);
		Panel.Change(CharacterAnimation(Lists::Opens, Frame.Player));
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Running);
			Sequence.StopRepeating = true;
		}
	}

	void FRecipeList::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(CharacterAnimation(Lists::Shown, Frame.Player));
		}
		// Up and down keep the place along the row, counted round a shorter one.
		if (Frame.Repeated(ELogicalInput::MenuUp) || Frame.Repeated(ELogicalInput::MenuDown))
		{
			Row = (Row + (Frame.Repeated(ELogicalInput::MenuUp) ? Rows - 1 : 1)) % Rows;
			Column %= Length(Row);
			Frame.PlaySound(MenuSound::Cursor);
		}
		else if (Frame.Repeated(ELogicalInput::MenuLeft) || Frame.Repeated(ELogicalInput::MenuRight))
		{
			Column = (Column + (Frame.Repeated(ELogicalInput::MenuLeft) ? Length(Row) - 1 : 1)) % Length(Row);
			Frame.PlaySound(MenuSound::Cursor);
		}
	}

	void FRecipeList::WhileClosing(FScreenFrame& Frame)
	{
		Sequence.OnEntry(0, true);
		Panel.Change(CharacterAnimation(Lists::Closes, Frame.Player));
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	bool FRecipeChoice::LooksAtItems() const { return Running() && Sequence.Steps()[1] == LookingAtItems; }

	std::array<FRecipeChoice::FCell, 4> FRecipeChoice::Cells(const FPlayerInventory& Bag, int32 Index) const
	{
		std::array<FCell, 4> Found;
		if (Index < 0 || RowCount() <= Index)
		{
			return Found;
		}
		const Mixing::FRecipe& Recipe = RecipeAt(Index);
		const int32 BasePlace = Mixing::FindFor(Bag, Recipe.Items[0], 0, Recipe);
		const FInventoryItem* BaseRecord = Bag.RecordAt(BasePlace);
		Found[0] = {BaseRecord != nullptr ? BaseRecord->Item : Recipe.Items[0],
			BaseRecord != nullptr ? BaseRecord->Grade : 0, BasePlace, BasePlace != -1};
		// Each item is looked for past the one found for the item before it, or in the same stack while it has more.
		int32 After = -1, FromStack = 0;
		for (std::size_t Number = 1; Number < Found.size(); ++Number)
		{
			FCell& Cell = Found[Number];
			Cell.Item = Recipe.Items[Number];
			const int32 Place = Mixing::FindFor(Bag, Cell.Item, After + 1, Recipe);
			const FInventoryItem* Record = Bag.RecordAt(Place);
			if (Record != nullptr)
			{
				Cell.Item = Record->Item;
				Cell.Grade = Record->Grade;
			}
			const int32 Nth = FromStack + 1, Has = static_cast<int32>(Bag.CountItem(Cell.Item));
			if (Cell.Item != 0 && Record != nullptr && Nth <= Has)
			{
				Cell.bThere = true;
				Cell.Place = Place;
			}
			FromStack = Nth;
			if (Record != nullptr)
			{
				const bool bMore = Nth < FPlayerInventory::Pieces(*Record);
				FromStack = bMore ? Nth : 0;
				After = bMore ? After : Place;
			}
		}
		return Found;
	}

	void FRecipeChoice::LayRecipe(FScreenFrame& Frame)
	{
		if (Recipes.empty())
		{
			return;
		}
		FMagicMix& Mix = Frame.Screens.Mix;
		FPlayerInventory& Bag = Frame.Player.Inventory;
		Mix.Clear();
		Mix.ReleaseBase(Bag);
		const std::array<FCell, 4> Found = Cells(Bag, Row);
		// Without its base in her bag, what the last one laid would make stays shown.
		if (Bag.CountItem(Found[0].Item) != 0)
		{
			Mix.SetBase(Bag, Bag.PlaceOf(Found[0].Item));
		}
		for (std::size_t Index = 1; Index < Found.size(); ++Index)
		{
			if (Found[Index].Item != 0)
			{
				Mix.Show({Found[Index].Place, Found[Index].Item, &Frame.Player.Inventory});
			}
		}
		Mix.Reckon(Frame.Player);
	}

	void FRecipeChoice::Move(FScreenFrame& Frame, int32 Step)
	{
		const int32 Count = static_cast<int32>(Recipes.size());
		if (1 < Count && Running())
		{
			Frame.PlaySound(MenuSound::Cursor);
		}
		if (Count != 0)
		{
			Row = (Row + Count + Step) % Count;
		}
		LayRecipe(Frame);
	}

	void FRecipeChoice::MoveAlong(int32 Step)
	{
		if (Recipes.empty())
		{
			return;
		}
		int32& At = CellOf[static_cast<std::size_t>(Row)];
		const auto Empty = [this](int32 Index)
		{
			return Index < ResultCell && RecipeAt(Row).Items[static_cast<std::size_t>(Index)] == 0;
		};
		do
		{
			At = (At + CellCount + Step) % CellCount;
		} while (Empty(At));
	}

	void FRecipeChoice::WhileOpening(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Recipes = Mixing::RecipesOf(Potion);
			Row = 0;
			Choice = EChoice::None;
			CellOf.fill(0);
			ResultGrades.fill(0);
			LayRecipe(Frame);
			// Each is laid in turn, for the grade its result is shown with.
			for (int32 Index = 0; Index < RowCount(); ++Index)
			{
				const FMagicMix& Mix = Frame.Screens.Mix;
				if (Mix.BasePlace() != -1 && Mix.Count() != 0)
				{
					ResultGrades[static_cast<std::size_t>(Index)] = Mix.Result().Grade;
				}
				Move(Frame, 1);
			}
		}
		Panel.Change(CharacterAnimation(Choices::Opens, Frame.Player));
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FRecipeChoice::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(CharacterAnimation(Choices::Shown, Frame.Player));
		}
		const bool bUp = Frame.Repeated(ELogicalInput::MenuUp);
		if (Sequence.Steps()[1] == LookingAtItems)
		{
			// Another recipe keeps the place along the items; either button goes back to the recipes.
			if (bUp || Frame.Repeated(ELogicalInput::MenuDown))
			{
				const int32 Along = Cell();
				Move(Frame, bUp ? -1 : 1);
				CellOf[static_cast<std::size_t>(Row)] = Along;
			}
			else if (Frame.Repeated(ELogicalInput::MenuLeft) || Frame.Repeated(ELogicalInput::MenuRight))
			{
				MoveAlong(Frame.Repeated(ELogicalInput::MenuLeft) ? -1 : 1);
				Frame.PlaySound(MenuSound::Cursor);
			}
			else if (Frame.Pressed(ELogicalInput::MenuConfirm))
			{
				Sequence.SetStep(1, ChoosingRecipe);
			}
			else if (Frame.Pressed(ELogicalInput::MenuCancel))
			{
				Sequence.SetStep(1, ChoosingRecipe);
				Sequence.StopRepeating = true;
			}
			return;
		}
		Sequence.OnEntry(1, true);
		if (bUp || Frame.Repeated(ELogicalInput::MenuDown))
		{
			Move(Frame, bUp ? -1 : 1);
			Sequence.StopRepeating = true;
		}
		else if (Frame.Repeated(ELogicalInput::MenuLeft) || Frame.Repeated(ELogicalInput::MenuRight))
		{
			Sequence.SetStep(1, LookingAtItems);
			Sequence.StopRepeating = true;
			Frame.PlaySound(MenuSound::Cursor);
		}
		else if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			Sequence.SetStep(0, Asking);
			Sequence.StopRepeating = true;
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Close();
			Choice = EChoice::Back;
		}
	}

	void FRecipeChoice::WhileClosing(FScreenFrame& Frame)
	{
		Sequence.OnEntry(0, true);
		Panel.Change(CharacterAnimation(Choices::Closes, Frame.Player));
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	void FRecipeChoice::InStep(FScreenFrame& Frame, uint16 Step)
	{
		if (Step == Asking)
		{
			Ask(Frame);
		}
	}

	void FRecipeChoice::Ask(FScreenFrame& Frame)
	{
		FQuestionDialog& Question = Frame.Screens.Question;
		switch (Sequence.Steps()[1])
		{
		case LookedOver:
		{
			const std::array<FCell, 4> Found = Cells(Frame.Player.Inventory, Row);
			if (std::ranges::all_of(Found, [](const FCell& Cell) { return Cell.Item == 0 || Cell.bThere; }))
			{
				Sequence.SetStep(1, Asked);
				break;
			}
			Frame.Refuse(SomethingMissing);
			Sequence.SetStep(0, ScreenStep::Running);
			break;
		}
		case Asked:
			if (Sequence.OnEntry(1, true))
			{
				Question.Ask(MixThis);
			}
			if (!Question.Closed())
			{
				break;
			}
			if (Question.Answer() == FQuestionDialog::EAnswer::Yes)
			{
				Sequence.SetStep(1, Answered);
			}
			else
			{
				Sequence.SetStep(0, ScreenStep::Running);
			}
			break;
		case Answered:
			Choice = EChoice::Mix;
			Sequence.SetStep(0, ScreenStep::Running);
			Close();
			break;
		default:
			break;
		}
	}
}
