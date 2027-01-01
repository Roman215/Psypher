#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/GameModeBase.h"
#include "Input/Reply.h"

#include "PsypherGameMode.generated.h"

class STextBlock;
class SWidget;

/**
 * The game draws its own screens, so the player has a controller but never a pawn in a world. The release the player
 * brought begins at once; without one a notice says what Psypher plays and where it looks, and lets them choose another folder,
 * and it looks again every two seconds until one is there.
 */
UCLASS()
class PSYPHER_API APsypherGameMode final : public AGameModeBase
{
	GENERATED_BODY()

public:
	APsypherGameMode();

	virtual bool PlayerCanRestart_Implementation(APlayerController* Player) override { return false; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void LookForGames();
	/** The notice goes when a game plays, else it says what stands in its way now. */
	void TellOf(bool bPlays);
	FReply ChooseFolder();
	void ShowNotice();
	void HideNotice();

	FTimerHandle LookAgain;
	TSharedPtr<SWidget> Notice;
	TSharedPtr<STextBlock> Words;
};
