#include "Simulation/Interface/ButtonsScreen.h"

#include "Simulation/Interface/MenuSounds.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/LogicalInputs.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		constexpr int32 ListRows = 6, ListTitle = 0x280;
		/** The actions' lines and helps, the default's after them. */
		constexpr int32 FirstLine = 0x281, FirstHelp = 0x28D;
		/** The buttons' lines: alone, then two together and held. */
		constexpr int32 AloneLine = 0x299, TogetherLine = 0x2A9;
		constexpr uint8 Together = 8;
		/** Asked whether what was changed is taken; and of the first clash, the others after it. */
		constexpr int32 AsksToTake = 0x2BB, AsksOfClash = 0x2BD;

		/** Its steps as it runs. */
		constexpr uint16 Choosing = 0, AsksChange = 1, AsksClash = 2, Leaving = 3;

		/** The codes that are another action's button, held with the attack. */
		constexpr uint8 AttackHeld = 0x16, ReleaseWithAttack = 0x17, AbsorbWithAttack = 0x18;
		/** The codes that press one button: the eight alone, the same held, and the touch pad. */
		constexpr uint8 AloneCodes = 8, FirstHeld = 13, TouchPad = 0x15;
		std::optional<uint8> OwnButton(uint8 Code)
		{
			if (Code < AloneCodes || Code == TouchPad)
			{
				return Code;
			}
			return FirstHeld <= Code && Code < FirstHeld + AloneCodes ? std::optional<uint8>(static_cast<uint8>(Code - FirstHeld))
				: std::nullopt;
		}
	}

	FButtonsScreen::FButtonsScreen() : FListScreen(ListRows, ListTitle) {}

	void FButtonsScreen::SetUp(const FScreenFrame& Frame)
	{
		Wanted = Given = Frame.Objects.Settings.Options.Buttons;
		Actions.clear();
		for (std::size_t Each = 0; Each < ButtonAction::Count; ++Each)
		{
			// Only Oswald goes berserk.
			if (Each != ButtonAction::Berserk || Frame.Player.Character == PlayerCharacter::Oswald)
			{
				Actions.push_back(Each);
			}
		}
		List(static_cast<int32>(Actions.size()) + 1);
	}

	std::optional<std::size_t> FButtonsScreen::Action(int32 Place) const
	{
		return static_cast<std::size_t>(Place) < Actions.size() ? std::optional(Actions[static_cast<std::size_t>(Place)]) : std::nullopt;
	}

	int32 FButtonsScreen::LineOf(int32 Place) const
	{
		return FirstLine + static_cast<int32>(Action(Place).value_or(ButtonAction::Count));
	}

	int32 FButtonsScreen::Help() const { return FirstHelp + static_cast<int32>(Action(Choice()).value_or(ButtonAction::Count)); }

	FListValue FButtonsScreen::Value(int32 Place) const
	{
		const std::optional<std::size_t> Of = Action(Place);
		if (!Of)
		{
			return {};
		}
		const uint8 Code = Wanted[*Of];
		return {.Shown = FListValue::EShown::Button, .Value = Code, .Count = ButtonCodes,
			.Line = Code < Together ? AloneLine + Code : TogetherLine + Code - Together,
			.bClashes = Clash(Wanted, Actions, *Of).has_value()};
	}

	std::optional<int32> FButtonsScreen::Clash(const FButtonCodes& Codes, std::span<const std::size_t> Among, std::size_t Action)
	{
		using namespace ButtonAction;
		struct FPair { std::size_t One, Other; };
		// Told by these numbers, and these two.
		constexpr std::array<FPair, 5> Pairs{{{Guard, Jump}, {Jump, Absorb}, {Jump, Release}, {Attack, Absorb}, {Attack, Release}}};
		constexpr int32 AbsorbAndAttack = 3, ReleaseAndAttack = 4, GuardsAttack = 5, SameButton = 6, EachTheOthers = 7;
		const auto SameAs = [&Codes](std::size_t One, std::size_t Other)
		{
			const std::optional<uint8> Button = OwnButton(Codes[One]);
			return Button && Button == OwnButton(Codes[Other]);
		};
		const uint8 Own = Codes[Action];
		for (std::size_t Other : Among)
		{
			if (Other == Action)
			{
				continue;
			}
			for (std::size_t Pair = 0; Pair < Pairs.size(); ++Pair)
			{
				const auto [One, Two] = Pairs[Pair];
				if (((Action == One && Other == Two) || (Action == Two && Other == One)) && SameAs(Action, Other))
				{
					return static_cast<int32>(Pair);
				}
			}
			if (Own == AbsorbWithAttack && Other == Absorb && SameAs(Absorb, Attack))
			{
				return AbsorbAndAttack;
			}
			if (Own == ReleaseWithAttack && Other == Release && SameAs(Release, Attack))
			{
				return ReleaseAndAttack;
			}
			if (Action != Attack && Codes[Guard] == AttackHeld && SameAs(Action, Attack))
			{
				return GuardsAttack;
			}
			if (Action == Guard && Own == AttackHeld && Other != Attack && SameAs(Other, Attack))
			{
				return GuardsAttack;
			}
			if (Own == Codes[Other])
			{
				return SameButton;
			}
			if ((Own == AbsorbWithAttack && Codes[Other] == ReleaseWithAttack)
				|| (Own == ReleaseWithAttack && Codes[Other] == AbsorbWithAttack))
			{
				return EachTheOthers;
			}
		}
		return std::nullopt;
	}

	void FButtonsScreen::WhileRunning(FScreenFrame& Frame)
	{
		if (Sequence.OnEntry(0, true))
		{
			Frame.Inputs.Suppress(ELogicalInput::Pause);
		}
		FQuestionDialog& Question = Frame.Screens.Question;
		switch (Sequence.Steps()[1])
		{
		case Choosing:
			Choose(Frame);
			break;
		case AsksChange:
			if (Sequence.OnEntry(1, true))
			{
				Question.Ask(AsksToTake);
			}
			else if (Question.Closed())
			{
				if (Question.Answer() == FQuestionDialog::EAnswer::Yes)
				{
					Frame.Objects.Settings.Options.Buttons = Wanted;
				}
				Sequence.SetStep(1, Leaving);
			}
			break;
		case AsksClash:
			if (Sequence.OnEntry(1, true))
			{
				Question.Ask(AsksOfClash + Clashing);
			}
			else if (Question.Closed())
			{
				Sequence.SetStep(1, Question.Answer() == FQuestionDialog::EAnswer::Yes ? Leaving : Choosing);
			}
			break;
		case Leaving:
			if (Sequence.OnEntry(1, true))
			{
				Close();
			}
			break;
		default:
			break;
		}
	}

	void FButtonsScreen::Choose(FScreenFrame& Frame)
	{
		const bool bConfirmed = Frame.Pressed(ELogicalInput::MenuConfirm);
		const bool bLeft = Frame.Repeated(ELogicalInput::MenuLeft), bRight = Frame.Repeated(ELogicalInput::MenuRight);
		if (bConfirmed || bLeft || bRight)
		{
			if (!AtLast())
			{
				if (bLeft || bRight)
				{
					Change(Frame, bLeft ? -1 : 1);
				}
			}
			else if (bConfirmed)
			{
				Frame.PlaySound(MenuSound::Decided);
				Wanted = DefaultButtons;
			}
		}
		else if (Frame.Repeated(ELogicalInput::MenuUp))
		{
			Frame.PlaySound(MenuSound::Cursor);
			Select(Choice() - 1);
		}
		else if (Frame.Repeated(ELogicalInput::MenuDown))
		{
			Frame.PlaySound(MenuSound::Cursor);
			Select(Choice() + 1);
		}
		else if (Frame.Pressed(ELogicalInput::MenuCancel) || Frame.Pressed(ELogicalInput::Pause))
		{
			Frame.PlaySound(MenuSound::Cancelled);
			Leave(Frame);
		}
	}

	void FButtonsScreen::Change(FScreenFrame& Frame, int32 By)
	{
		const std::size_t Of = *Action(Choice());
		int32 Code = Wanted[Of];
		do
		{
			Code = (Code + By + ButtonCodes) % ButtonCodes;
		}
		while (!MayPress(Of, static_cast<uint8>(Code)));
		Wanted[Of] = static_cast<uint8>(Code);
		Frame.PlaySound(MenuSound::Cursor);
	}

	void FButtonsScreen::Leave(FScreenFrame&)
	{
		for (std::size_t Each : Actions)
		{
			if (const std::optional<int32> Found = Clash(Wanted, Actions, Each))
			{
				Clashing = *Found;
				Sequence.SetStep(1, AsksClash);
				return;
			}
		}
		Sequence.SetStep(1, Wanted == Given ? Leaving : AsksChange);
	}
}
