#pragma once

#include "CoreMinimal.h"
#include "Simulation/Player/LogicalInputs.h"

/**
 * What a capture's pad does, one step after another, each a count of frames after the one before: "30:Jump" taps the
 * jump for one frame; "5:+Right" holds right down until "40:-Right" lets it go. The inputs are the game's logical
 * inputs by name: Left, Right, Up, Down, DownOnly, Jump, Cross, Square, Guard, Tap, Charge, DownSquare, Dash, Absorb,
 * DashTap (what the pad's buttons make through the game's bindings: square held is Square and Guard, its short press
 * let go a Tap; R1 is Dash and Absorb, its short press let go a DashTap), Shortcut (the two-button combination the
 * skill menu binds a capture's skill to), Triangle (the item ring), Circle (which a battle's results read), LookUp and
 * LookDown (the right stick) and the menus' own: MenuConfirm (with Talk and Circle, circle's three), MenuCancel,
 * MenuTriangle, MenuUp, MenuDown, MenuLeft, MenuRight, MenuBack, MenuNext, MenuDiscard; PadUp, PadDown, PadLeft and PadRight
 * (over her tree of skills); Pause, and SkillMenu (L1 held).
 */
/** The logical input a capture's skill is bound to: one of the default configuration's two-button combinations. */
constexpr Psypher::ELogicalInput CaptureShortcut = static_cast<Psypher::ELogicalInput>(0x44);

class FPadScript
{
public:
	/** The script written in Text; unset when it does not read. */
	static TOptional<FPadScript> Parse(const FString& Text);

	/** A frame has passed: the steps whose time has come change what is held; what the frame holds. */
	Psypher::FLogicalInputs::FHeld Frame();

private:
	struct FStep
	{
		int32 Frames = 0;
		Psypher::ELogicalInput Input = Psypher::ELogicalInput::Jump;
		bool bHold = false;
		bool bLetGo = false;
	};

	TArray<FStep> Steps;
	int32 Current = 0;
	int32 Waited = 0;
	Psypher::FLogicalInputs::FHeld Held;
	Psypher::FLogicalInputs::FHeld Tapped;
};
