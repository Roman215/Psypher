#include "Input/GamepadEvents.h"

#include "Misc/ConfigCacheIni.h"

namespace
{
	using Psypher::EGamepadControl;

	/** A stick's or trigger's value, with the dead zone outside which it is sent though it did not move. */
	struct FAnalog
	{
		FGamepadKeyNames::Type Key;
		float Psypher::FGamepadReading::*Value;
		float DeadZone;
	};
}

FGamepadEvents::FGamepadEvents()
{
	GConfig->GetFloat(TEXT("/Script/Engine.InputSettings"), TEXT("InitialButtonRepeatDelay"), InitialRepeatDelay, GInputIni);
	GConfig->GetFloat(TEXT("/Script/Engine.InputSettings"), TEXT("ButtonRepeatDelay"), RepeatDelay, GInputIni);
}

const std::array<FGamepadKeyNames::Type, Psypher::GamepadControlCount>& FGamepadEvents::Keys()
{
	static const std::array<FGamepadKeyNames::Type, Psypher::GamepadControlCount> Names = {FGamepadKeyNames::FaceButtonBottom,
		FGamepadKeyNames::FaceButtonRight, FGamepadKeyNames::FaceButtonLeft, FGamepadKeyNames::FaceButtonTop, FGamepadKeyNames::LeftShoulder,
		FGamepadKeyNames::RightShoulder, FGamepadKeyNames::SpecialRight, FGamepadKeyNames::SpecialLeft, FGamepadKeyNames::LeftThumb,
		FGamepadKeyNames::RightThumb, FGamepadKeyNames::LeftTriggerThreshold, FGamepadKeyNames::RightTriggerThreshold, FGamepadKeyNames::DPadUp,
		FGamepadKeyNames::DPadDown, FGamepadKeyNames::DPadLeft, FGamepadKeyNames::DPadRight, FGamepadKeyNames::LeftStickUp,
		FGamepadKeyNames::LeftStickDown, FGamepadKeyNames::LeftStickLeft, FGamepadKeyNames::LeftStickRight, FGamepadKeyNames::RightStickUp,
		FGamepadKeyNames::RightStickDown, FGamepadKeyNames::RightStickLeft, FGamepadKeyNames::RightStickRight};
	return Names;
}

void FGamepadEvents::Send(FGenericApplicationMessageHandler& Handler, FPlatformUserId User, FInputDeviceId Device, const Psypher::FGamepadReading& Reading, double Now)
{
	using Psypher::FGamepadReading;
	static const FAnalog Analogs[] = {
		{FGamepadKeyNames::LeftAnalogX, &FGamepadReading::LeftX, Psypher::GamepadLeftStickDeadZone},
		{FGamepadKeyNames::LeftAnalogY, &FGamepadReading::LeftY, Psypher::GamepadLeftStickDeadZone},
		{FGamepadKeyNames::RightAnalogX, &FGamepadReading::RightX, Psypher::GamepadRightStickDeadZone},
		{FGamepadKeyNames::RightAnalogY, &FGamepadReading::RightY, Psypher::GamepadRightStickDeadZone},
		{FGamepadKeyNames::LeftTriggerAnalog, &FGamepadReading::LeftTrigger, Psypher::GamepadTriggerThreshold},
		{FGamepadKeyNames::RightTriggerAnalog, &FGamepadReading::RightTrigger, Psypher::GamepadTriggerThreshold},
	};
	for (const FAnalog& Analog : Analogs)
	{
		const float Value = Reading.*Analog.Value;
		if (Value != Last.*Analog.Value || FMath::Abs(Value) > Analog.DeadZone)
		{
			Handler.OnControllerAnalog(Analog.Key, User, Device, Value);
		}
	}
	Last = Reading;
	const uint32 NowHeld = Psypher::HeldGamepadControls(Reading);
	for (int32 Control = 0; Control < Psypher::GamepadControlCount; ++Control)
	{
		const uint32 Bit = 1u << Control;
		const FGamepadKeyNames::Type& Key = Keys()[static_cast<std::size_t>(Control)];
		double& Repeat = NextRepeat[static_cast<std::size_t>(Control)];
		if ((NowHeld & Bit) != 0 && (Held & Bit) == 0)
		{
			Handler.OnControllerButtonPressed(Key, User, Device, false);
			Repeat = Now + InitialRepeatDelay;
		}
		else if ((NowHeld & Bit) == 0 && (Held & Bit) != 0)
		{
			Handler.OnControllerButtonReleased(Key, User, Device, false);
		}
		else if ((NowHeld & Bit) != 0 && Repeat <= Now)
		{
			Handler.OnControllerButtonPressed(Key, User, Device, true);
			Repeat = Now + RepeatDelay;
		}
	}
	Held = NowHeld;
}

void FGamepadEvents::Release(FGenericApplicationMessageHandler& Handler, FPlatformUserId User, FInputDeviceId Device)
{
	Send(Handler, User, Device, Psypher::FGamepadReading{}, 0.0);
}
