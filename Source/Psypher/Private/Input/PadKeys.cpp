#include "Input/PadKeys.h"

#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "GenericPlatform/InputDeviceRegistry.h"

namespace
{
	using Psypher::EPadAxis;
	using Psypher::EPadButton;

	/** The buttons a gamepad's keys stand for, by their places. */
	const TMap<FKey, EPadButton>& Buttons()
	{
		static const TMap<FKey, EPadButton> Known = {
			{EKeys::Gamepad_DPad_Up, EPadButton::Up},
			{EKeys::Gamepad_DPad_Down, EPadButton::Down},
			{EKeys::Gamepad_DPad_Left, EPadButton::Left},
			{EKeys::Gamepad_DPad_Right, EPadButton::Right},
			{EKeys::Gamepad_FaceButton_Top, EPadButton::Triangle},
			{EKeys::Gamepad_FaceButton_Right, EPadButton::Circle},
			{EKeys::Gamepad_FaceButton_Bottom, EPadButton::Cross},
			{EKeys::Gamepad_FaceButton_Left, EPadButton::Square},
			{EKeys::Gamepad_Special_Right, EPadButton::Options},
			{EKeys::Gamepad_Special_Left, EPadButton::TouchPad},
			{EKeys::Gamepad_LeftShoulder, EPadButton::L1},
			{EKeys::Gamepad_RightShoulder, EPadButton::R1},
			{EKeys::Gamepad_LeftThumbstick, EPadButton::L3},
			{EKeys::Gamepad_RightThumbstick, EPadButton::R3},
			{EKeys::Gamepad_LeftTrigger, EPadButton::L2},
			{EKeys::Gamepad_RightTrigger, EPadButton::R2},
		};
		return Known;
	}

	struct FStickAxis
	{
		EPadAxis Axis;
		/** 1, or -1 where the engine's axis grows the other way. */
		float Way;
	};

	const TMap<FKey, FStickAxis>& Sticks()
	{
		static const TMap<FKey, FStickAxis> Known = {
			{EKeys::Gamepad_LeftX, {EPadAxis::LeftX, 1.0f}},
			{EKeys::Gamepad_LeftY, {EPadAxis::LeftY, -1.0f}},
			{EKeys::Gamepad_RightX, {EPadAxis::RightX, 1.0f}},
			// The engine's viewport has turned this one over already.
			{EKeys::Gamepad_RightY, {EPadAxis::RightY, 1.0f}},
		};
		return Known;
	}

	/** The keyboard's keys and the mouse's buttons by the engine's keys. */
	Psypher::FKeyNumber NumberOf(const FKey& Key)
	{
		static const TMap<FKey, Psypher::FKeyNumber> Known = []
		{
			TMap<FKey, Psypher::FKeyNumber> Made;
			for (Psypher::FKeyNumber Number = 1; Number < Psypher::KeyNumbersEnd(); ++Number)
			{
				const std::string_view Name = Psypher::KeyName(Number);
				Made.Add(FKey(FName(static_cast<int32>(Name.size()), Name.data())), Number);
			}
			return Made;
		}();
		const Psypher::FKeyNumber* Number = Known.Find(Key);
		return Number != nullptr ? *Number : Psypher::NoKey;
	}

	/** The family of the pad a device is (none: it is no pad, or one the engine has no name for). */
	std::optional<Psypher::EButtonStyle> StyleOf(FInputDeviceId Device)
	{
		const TOptional<FInputDeviceDescriptor> Found = FInputDeviceRegistry::FindDescriptor(Device);
		if (!Found.IsSet() || Found->HardwareDeviceIdentifier.IsNone())
		{
			return std::nullopt;
		}
		return Psypher::StyleOfPad(TCHAR_TO_UTF8(*Found->HardwareDeviceIdentifier.ToString()));
	}

	Psypher::EButtonStyle ShownBy(FInputDeviceId Pad) { return StyleOf(Pad).value_or(Psypher::EButtonStyle::Xbox); }
}

bool FPadKeys::Knows(const FKey& Key)
{
	return Buttons().Contains(Key) || Sticks().Contains(Key) || NumberOf(Key) != Psypher::NoKey;
}

void FPadKeys::LookForPads()
{
	if (IsPlayed())
	{
		return;
	}
	Psypher::EButtonStyle PluggedIn = Psypher::EButtonStyle::Keyboard;
	TArray<FInputDeviceId> Connected;
	IPlatformInputDeviceMapper::Get().GetAllConnectedInputDevices(Connected);
	for (const FInputDeviceId Each : Connected)
	{
		// The first is the one the keyboard and the mouse are the engine's input from.
		if (const std::optional<Psypher::EButtonStyle> Style = StyleOf(Each); Style && Each != IPlatformInputDeviceMapper::Get().GetDefaultInputDevice())
		{
			PluggedIn = *Style;
		}
	}
	Expect(PluggedIn);
}

void FPadKeys::Press(const FKey& Key, FInputDeviceId From)
{
	if (const EPadButton* Button = Buttons().Find(Key))
	{
		FPlayersPad::Press(*Button, ShownBy(From));
	}
	else
	{
		FPlayersPad::Press(NumberOf(Key));
	}
}

void FPadKeys::Release(const FKey& Key)
{
	if (const EPadButton* Button = Buttons().Find(Key))
	{
		FPlayersPad::Release(*Button);
	}
	else
	{
		FPlayersPad::Release(NumberOf(Key));
	}
}

void FPadKeys::Push(const FKey& Axis, float Value, FInputDeviceId From)
{
	if (const FStickAxis* Stick = Sticks().Find(Axis))
	{
		FPlayersPad::Push(Stick->Axis, Value * Stick->Way, ShownBy(From));
	}
}
