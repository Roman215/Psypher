#pragma once

#include "Commandlets/Commandlet.h"
#include "CoreMinimal.h"

#include "CaptureClassicCommandlet.generated.h"

/**
 * Plays the Classic game without a window, by a script of its pad's buttons, and saves its frames into PNGs.
 *
 *   UnrealEditor-Cmd Psypher.uproject -run=CaptureClassic -Out=folder [-Pad=60:Cross,30:Down,5:+Right,40:-Right]
 *       [-Room] [-Zone=file [-Book=n] [-Stage=n] [-Chapter=n] [-Act=n] [-Level=n] [-Stock=n] [-Coins=n]
 *        [-Bag=item:degree,...]] [-Saved=n] [-Told=n] [-Texts] [-Style=refined|classic] [-Release=ps3|ps4] [-Size=WxH] [-Frames=n] [-Every=k]
 *       -AllowCommandletRendering -RenderOffscreen -unattended
 *
 * It begins at the game's title over so many saved games, or (-Room) in Alice's room with the first questions answered; so many
 * books have been told, and with -Texts every text was found; the gauges and the music are of -Style. From the room -Zone opens a book (0, the first, unless -Book is given) at once, in that zone's
 * stage, with the player's level raised to -Level, phozons in her stone, coins and things in her bags. A button of the script, by the pad's own name, is held for two frames,
 * so many after the one before, or from "+" to "-". Every k-th frame is saved, frame-00000.png on.
 */
UCLASS()
class UCaptureClassicCommandlet final : public UCommandlet
{
	GENERATED_BODY()

public:
	UCaptureClassicCommandlet();

	virtual int32 Main(const FString& Params) override;
};
