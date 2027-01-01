#include "Input/PlayersPad.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Psypher
{
	namespace
	{
		/** How far a stick goes before the pad counts as the one that is played with. */
		constexpr float Played = 0.5f;

		constexpr std::size_t PlaceOf(EPadButton Button) { return static_cast<std::size_t>(Button); }

		std::optional<FPlayersPad::EQuickKey> QuickKeyOf(FKeyNumber Key)
		{
			static const FKeyNumber Saves = KeyNamed("F5"), Loads = KeyNamed("F9");
			return Key == Saves ? std::optional(FPlayersPad::EQuickKey::Save) : Key == Loads ? std::optional(FPlayersPad::EQuickKey::Load) : std::nullopt;
		}
	}

	void FPlayersPad::SetBindings(const FKeyBindings& Given, const FPadButtons& GivenOnPad)
	{
		if (Bindings != Given || PadButtons != GivenOnPad)
		{
			Bindings = Given;
			PadButtons = GivenOnPad;
			HeldButtons.reset();
			PressedButtons.reset();
			HeldKeys.clear();
			PressedKeys.clear();
		}
	}

	void FPlayersPad::PlayWith(EButtonStyle Style)
	{
		bPlayed = true;
		bByFinger = false;
		Device = Style;
	}

	void FPlayersPad::Expect(EButtonStyle Style)
	{
		if (!bPlayed)
		{
			Device = Style;
		}
	}

	void FPlayersPad::Press(EPadButton Button, EButtonStyle Pad)
	{
		HeldButtons.set(PlaceOf(Button));
		PressedButtons.set(PlaceOf(Button));
		StruckButton = Button;
		PlayWith(Pad);
	}

	void FPlayersPad::Press(FKeyNumber Key)
	{
		if (Key == NoKey)
		{
			return;
		}
		const bool bNew = HeldKeys.insert(Key).second;
		PressedKeys.insert(Key);
		Struck = Key;
		if (const std::optional<EQuickKey> Asked = QuickKeyOf(Key); Asked && !Bindings.Has(Key))
		{
			// Whoever plays with a pad may strike one: the pad's buttons stay those that are shown.
			if (bNew) { Quick = Asked; }
			return;
		}
		PlayWith(EButtonStyle::Keyboard);
	}

	void FPlayersPad::Release(EPadButton Button) { HeldButtons.reset(PlaceOf(Button)); }

	void FPlayersPad::Release(FKeyNumber Key) { HeldKeys.erase(Key); }

	void FPlayersPad::GoBack(bool bDown)
	{
		bHeldBack = bDown;
		bPressedBack = bPressedBack || bDown;
		if (bDown) { PlayWith(EButtonStyle::PlayStation); }
	}

	void FPlayersPad::Push(EPadAxis Axis, float Value, EButtonStyle Pad)
	{
		Axes[static_cast<std::size_t>(Axis)] = PadStickAxis(Axis, std::clamp(Value, -1.0f, 1.0f));
		if (Played < std::abs(Value))
		{
			PlayWith(Pad);
		}
	}

	void FPlayersPad::ReleaseAll()
	{
		HeldButtons.reset();
		PressedButtons.reset();
		HeldKeys.clear();
		PressedKeys.clear();
		Axes.fill(0.0f);
		bByFinger = false;
		Points.reset();
		Pointed.reset();
		Struck = NoKey;
		StruckButton.reset();
		bHeldBack = bPressedBack = false;
		Quick.reset();
	}

	FPadState FPlayersPad::Take()
	{
		FPadState Pad;
		Pad.Axes = Axes;
		Pad.bByFinger = bByFinger;
		const std::optional<EPadButton> Last = std::exchange(Pointed, std::nullopt);
		Pad.Points = Points ? Points : Last;
		// A key held is counted once, however often it was pressed.
		const FButtons Down = HeldButtons | PressedButtons;
		for (std::size_t Button = 0; Button < Down.size(); ++Button)
		{
			if (Down.test(Button)) { PadButtons.Hold(static_cast<EPadButton>(Button), Pad); }
		}
		PressedKeys.insert(HeldKeys.begin(), HeldKeys.end());
		for (const FKeyNumber Key : PressedKeys) { Bindings.Hold(Key, Pad); }
		Pad.bGoesBack = bHeldBack || bPressedBack;
		Pad.Device = Device;
		Pad.Struck = std::exchange(Struck, NoKey);
		Pad.StruckButton = std::exchange(StruckButton, std::nullopt);
		bPressedBack = false;
		PressedButtons.reset();
		PressedKeys.clear();
		const bool bHeldReset = std::exchange(bHoldsReset, Pad.AsksReset());
		bReset |= bHoldsReset && !bHeldReset;
		return Pad;
	}
}
