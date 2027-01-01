#pragma once

#include "Commandlets/Commandlet.h"
#include "CoreMinimal.h"

#include "CaptureStageCommandlet.generated.h"

/**
 * Draws a Refined stage without a window and saves its frames into PNGs, the camera moved across it as asked.
 *
 *   UnrealEditor-Cmd Psypher.uproject -run=CaptureStage -Stage=Stage/Valentine/Area54_18.osb -Out=folder
 *       [-Style=refined|classic] [-Release=ps3|ps4] [-Size=WxH] [-Frames=n] [-Every=k] [-FromX=x] [-ToX=x] [-Y=y] [-Zoom=z]
 *       -AllowCommandletRendering -RenderOffscreen -unattended
 *
 * The release is the first found in the Games folder, or the one named; its English Refined archives are read. The
 * camera's target moves evenly from FromX to ToX over the frames, at height Y and zoom Z, and the stage confines it as
 * the game does. Every k-th frame is saved, frame-00000.png on.
 */
UCLASS()
class UCaptureStageCommandlet final : public UCommandlet
{
	GENERATED_BODY()

public:
	UCaptureStageCommandlet();

	virtual int32 Main(const FString& Params) override;
};
