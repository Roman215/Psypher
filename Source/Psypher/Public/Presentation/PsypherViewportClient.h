#pragma once

#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"

#include "PsypherViewportClient.generated.h"

/**
 * The game's window: it draws the game's own frame instead of a world, as large as the window holds it, over black. The
 * keys and the pad's buttons go to the game.
 */
UCLASS()
class PSYPHER_API UPsypherViewportClient final : public UGameViewportClient
{
	GENERATED_BODY()

public:
	virtual void Init(FWorldContext& WorldContext, UGameInstance* OwningGameInstance, bool bCreateNewAudioDevice = true) override;
	virtual void Draw(FViewport* InViewport, FCanvas* SceneCanvas) override;
	virtual bool InputKey(const FInputKeyEventArgs& EventArgs) override;
	virtual bool InputChar(FViewport* InViewport, int32 ControllerId, TCHAR Character) override;
	virtual bool InputAxis(const FInputKeyEventArgs& EventArgs) override;
	virtual void LostFocus(FViewport* InViewport) override;
	virtual bool ShouldDPIScaleSceneCanvas() const override { return false; }
};
