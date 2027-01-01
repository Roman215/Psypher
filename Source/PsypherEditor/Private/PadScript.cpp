#include "PadScript.h"

namespace
{
	TOptional<Psypher::ELogicalInput> InputNamed(const FString& Name)
	{
		using Psypher::ELogicalInput;
		static const TPair<const TCHAR*, ELogicalInput> Names[] = {
			{TEXT("Left"), ELogicalInput::Left}, {TEXT("Right"), ELogicalInput::Right}, {TEXT("Up"), ELogicalInput::Up},
			{TEXT("Down"), ELogicalInput::Down}, {TEXT("DownOnly"), ELogicalInput::DownOnly},
			{TEXT("Jump"), ELogicalInput::Jump}, {TEXT("Cross"), ELogicalInput::Cross},
			{TEXT("Square"), ELogicalInput::Square}, {TEXT("Guard"), ELogicalInput::Guard},
			{TEXT("Tap"), ELogicalInput::Tap}, {TEXT("Charge"), ELogicalInput::Charge},
			{TEXT("DownSquare"), ELogicalInput::DownSquare}, {TEXT("Dash"), ELogicalInput::Dash},
			{TEXT("Absorb"), ELogicalInput::Absorb}, {TEXT("DashTap"), ELogicalInput::DashTap},
			{TEXT("Shortcut"), CaptureShortcut}, {TEXT("Triangle"), ELogicalInput::Triangle},
			{TEXT("Talk"), ELogicalInput::Talk}, {TEXT("Interact"), ELogicalInput::Interact},
			{TEXT("Circle"), ELogicalInput::Circle}, {TEXT("LookUp"), ELogicalInput::LookUp},
			{TEXT("LookDown"), ELogicalInput::LookDown},
			{TEXT("MenuConfirm"), ELogicalInput::MenuConfirm},
			{TEXT("MenuCancel"), ELogicalInput::MenuCancel}, {TEXT("MenuTriangle"), ELogicalInput::MenuTriangle},
			{TEXT("MenuUp"), ELogicalInput::MenuUp}, {TEXT("MenuDown"), ELogicalInput::MenuDown},
			{TEXT("MenuLeft"), ELogicalInput::MenuLeft}, {TEXT("MenuRight"), ELogicalInput::MenuRight},
			{TEXT("MenuBack"), ELogicalInput::MenuBack}, {TEXT("MenuNext"), ELogicalInput::MenuNext},
			{TEXT("MenuDiscard"), ELogicalInput::MenuDiscard}, {TEXT("MenuSquare"), ELogicalInput::MenuSquare},
			{TEXT("MenuView"), ELogicalInput::MenuView}, {TEXT("MenuEquip"), ELogicalInput::MenuEquip},
			{TEXT("MenuOther"), ELogicalInput::MenuOther}, {TEXT("MenuOption"), ELogicalInput::MenuOption},
			{TEXT("PadUp"), ELogicalInput::PadUp}, {TEXT("PadDown"), ELogicalInput::PadDown},
			{TEXT("PadLeft"), ELogicalInput::PadLeft}, {TEXT("PadRight"), ELogicalInput::PadRight},
			{TEXT("Map"), ELogicalInput::Map}, {TEXT("Pause"), ELogicalInput::Pause},
			{TEXT("SkillMenu"), ELogicalInput::L1Held}};
		for (const auto& Entry : Names)
		{
			if (Name.Equals(Entry.Key, ESearchCase::IgnoreCase))
			{
				return Entry.Value;
			}
		}
		return {};
	}
}

TOptional<FPadScript> FPadScript::Parse(const FString& Text)
{
	FPadScript Script;
	TArray<FString> Written;
	Text.ParseIntoArray(Written, TEXT(","));
	for (const FString& Each : Written)
	{
		FString Count;
		FString What;
		if (!Each.Split(TEXT(":"), &Count, &What) || !Count.TrimStartAndEnd().IsNumeric())
		{
			return {};
		}
		FStep Step;
		Step.Frames = FCString::Atoi(*Count);
		What.TrimStartAndEndInline();
		if (What.StartsWith(TEXT("+")) || What.StartsWith(TEXT("-")))
		{
			Step.bHold = What.StartsWith(TEXT("+"));
			Step.bLetGo = !Step.bHold;
			What = What.Mid(1);
		}
		const TOptional<Psypher::ELogicalInput> Input = InputNamed(What);
		if (!Input)
		{
			return {};
		}
		Step.Input = *Input;
		Script.Steps.Add(Step);
	}
	return Script;
}

Psypher::FLogicalInputs::FHeld FPadScript::Frame()
{
	Tapped.reset();
	++Waited;
	while (Current < Steps.Num() && Waited >= Steps[Current].Frames)
	{
		const FStep& Step = Steps[Current];
		const std::size_t Bit = static_cast<std::size_t>(Step.Input);
		if (Step.bHold)
		{
			Held.set(Bit);
		}
		else if (Step.bLetGo)
		{
			Held.reset(Bit);
		}
		else
		{
			Tapped.set(Bit);
		}
		Waited = 0;
		++Current;
	}
	return Held | Tapped;
}
