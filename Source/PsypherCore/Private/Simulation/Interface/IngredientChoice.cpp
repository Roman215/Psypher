#include "Simulation/Interface/CookMenu.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Player/RefinedPlayer.h"

namespace Psypher
{
	namespace
	{
		/** The choice's own pictures: opening, shown, closing. */
		constexpr int32 Opens = 0x307, Shown = 0x308, Closes = 0x309;
		/** Its steps as it runs: the ingredients gone through, then confirmed together. */
		constexpr uint16 GoingThrough = 0, Confirming = 1;
	}

	void FPanelScreen::WhileOpening(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(Opens);
		}
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Running);
		}
	}

	void FPanelScreen::WhileRunning(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(Shown);
		}
	}

	void FPanelScreen::WhileClosing(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(Closes);
		}
		if (Panel.Marked())
		{
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}

	void FMissingIngredients::WhileOpening(FScreenFrame& Frame)
	{
		if (Sequence.Ages()[0] == 0)
		{
			Frame.PlaySound(MenuSound::Refused);
		}
		FPanelScreen::WhileOpening(Frame);
	}

	void FMissingIngredients::WhileRunning(FScreenFrame& Frame)
	{
		FPanelScreen::WhileRunning(Frame);
		if (Frame.Pressed(ELogicalInput::MenuConfirm) || Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Frame.PlaySound(MenuSound::Cancelled);
			Sequence.SetStep(0, ScreenStep::Closing);
		}
	}

	void FIngredientChoice::Choose(std::span<const int32, 6> InIngredients)
	{
		std::ranges::copy(InIngredients, Ingredients.begin());
	}

	bool FIngredientChoice::Confirms() const
	{
		return Running() && Sequence.Steps()[1] == Confirming;
	}

	void FIngredientChoice::SetAnimations(const FSpriteAnimationSet* Set)
	{
		FInterfaceScreen::SetAnimations(Set);
		Title.SetAnimations(Set);
	}

	void FIngredientChoice::FinishPictures()
	{
		Panel.Step();
		Title.Finish();
	}

	void FIngredientChoice::WhileOpening(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(Opens);
			Title.Open();
		}
		if (!Panel.Marked())
		{
			return;
		}
		Count = 0;
		for (const int32 Ingredient : Ingredients)
		{
			Count += Ingredient != 0 ? 1 : 0;
		}
		From.fill(ESource::Unset);
		At = 0;
		Looking = ESource::Bag;
		Sequence.SetStep(0, ScreenStep::Running);
	}

	void FIngredientChoice::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(Shown);
		}
		if (Sequence.Steps()[1] == Confirming)
		{
			ConfirmAll(Frame);
		}
		else if (Sequence.Steps()[1] == GoingThrough)
		{
			ChooseSource(Frame);
		}
	}

	void FIngredientChoice::ChooseSource(FScreenFrame& Frame)
	{
		Sequence.OnEntry(1, true);
		if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			Frame.Inputs.Suppress(ELogicalInput::MenuConfirm);
			const FPlayerInventory& Source = Looking == ESource::Bag ? Frame.Player.Inventory : Frame.Player.ItemBox();
			if (!Frame.Answer(Source.CountItem(Ingredients[static_cast<std::size_t>(At)]) != 0))
			{
				return;
			}
			From[static_cast<std::size_t>(At)] = Looking;
			if (At == Count - 1)
			{
				Sequence.SetStep(1, Confirming);
				return;
			}
			++At;
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Frame.PlaySound(MenuSound::Cancelled);
			if (At == 0)
			{
				Answer = EAnswer::Left;
				return;
			}
			--At;
			Looking = From[static_cast<std::size_t>(At)] == ESource::Bag ? ESource::Bag : ESource::Box;
			From[static_cast<std::size_t>(At)] = ESource::Unset;
		}
		else if (Frame.Repeated(ELogicalInput::MenuUp) || Frame.Repeated(ELogicalInput::MenuDown))
		{
			const ESource Other = Frame.Repeated(ELogicalInput::MenuUp) ? ESource::Bag : ESource::Box;
			if (std::exchange(Looking, Other) != Other)
			{
				Frame.PlaySound(MenuSound::Cursor);
			}
		}
	}

	void FIngredientChoice::ConfirmAll(FScreenFrame& Frame)
	{
		Sequence.OnEntry(1, true);
		// The question of the order stands over it until it is answered.
		if (!Frame.Screens.Question.Closed())
		{
			return;
		}
		if (Frame.Pressed(ELogicalInput::MenuConfirm))
		{
			bool bComplete = true;
			for (int32 Index = 0; Index < Count; ++Index)
			{
				bComplete = bComplete && From[static_cast<std::size_t>(Index)] != ESource::Unset;
			}
			Answer = Frame.Answer(bComplete) ? EAnswer::Chosen : EAnswer::Incomplete;
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel))
		{
			Frame.PlaySound(MenuSound::Cancelled);
			From[static_cast<std::size_t>(Count - 1)] = ESource::Unset;
			Sequence.SetStep(1, GoingThrough);
		}
		else
		{
			return;
		}
		Sequence.StopRepeating = true;
	}

	void FIngredientChoice::WhileClosing(FScreenFrame&)
	{
		if (Sequence.OnEntry(0, true))
		{
			Panel.Change(Closes);
			Title.Close();
		}
		if (Panel.Marked() && Title.Step() == ScreenStep::Closed)
		{
			Answer = EAnswer::None;
			Sequence.SetStep(0, ScreenStep::Closed);
		}
	}
}
