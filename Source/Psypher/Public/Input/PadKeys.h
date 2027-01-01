#pragma once

#include "CoreMinimal.h"
#include "Input/PlayersPad.h"
#include "InputCoreTypes.h"

/** The player's pad, played with the engine's keys. */
class PSYPHER_API FPadKeys final : public Psypher::FPlayersPad
{
public:
	/** Whether a key is one the pad is played with, or may be. */
	static bool Knows(const FKey& Key);

	void Press(const FKey& Key, FInputDeviceId From = INPUTDEVICEID_NONE);
	void Release(const FKey& Key);
	/** A stick's axis moved, as the engine's viewport hands it on. */
	void Push(const FKey& Axis, float Value, FInputDeviceId From = INPUTDEVICEID_NONE);
	/** Until anything is pressed a pad that is plugged in is the one that is played with, or else the keyboard. */
	void LookForPads();
};
