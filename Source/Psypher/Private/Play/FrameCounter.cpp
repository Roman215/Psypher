#include "Play/FrameCounter.h"

#include "Engine/GameViewportClient.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	/** It is told anew so often: seldom enough to be read. */
	constexpr double ToldEvery = 0.5;
	/** Over whatever else the game puts over its window. */
	constexpr int32 Above = 100;
}

void FFrameCounter::Pass(double Seconds, bool bShown, UGameViewportClient* Window)
{
	if (!bShown || Window == nullptr)
	{
		Hide();
		return;
	}
	if (On != Window)
	{
		Hide();
		Show(*Window);
	}
	++Frames;
	Time += Seconds;
	if (ToldEvery <= Time)
	{
		Words->SetText(FText::AsNumber(FMath::RoundToInt32(Frames / Time), &FNumberFormattingOptions::DefaultNoGrouping()));
		Frames = 0;
		Time = 0.0;
	}
}

void FFrameCounter::Show(UGameViewportClient& Window)
{
	Corner = SNew(SBox)
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(12.0f, 8.0f)
		.Visibility(EVisibility::HitTestInvisible)
		[
			SAssignNew(Words, STextBlock)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 18))
			.ColorAndOpacity(FLinearColor::White)
			.ShadowOffset(FVector2D(1.5, 1.5))
			.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f))
		];
	Window.AddViewportWidgetContent(Corner.ToSharedRef(), Above);
	On = &Window;
	Frames = 0;
	Time = 0.0;
}

void FFrameCounter::Hide()
{
	if (UGameViewportClient* Window = On.Get())
	{
		Window->RemoveViewportWidgetContent(Corner.ToSharedRef());
	}
	Corner.Reset();
	Words.Reset();
	On.Reset();
}
