#pragma once

#include "CoreMinimal.h"

class STextBlock;
class SWidget;
class UGameViewportClient;

/** How many frames a second the window shows, told in its corner over the game. */
class FFrameCounter
{
public:
	/** A frame of the display's has passed, in so many seconds: it is counted, and told where it is to be. */
	void Pass(double Seconds, bool bShown, UGameViewportClient* Window);
	/** It is taken off the window it stands on. */
	void Hide();

private:
	void Show(UGameViewportClient& Window);

	TSharedPtr<SWidget> Corner;
	TSharedPtr<STextBlock> Words;
	TWeakObjectPtr<UGameViewportClient> On;
	/** Those since it was last told anew. */
	int32 Frames = 0;
	double Time = 0.0;
};
