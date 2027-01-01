#include "Play/PlayWindow.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "Misc/App.h"
#include "RHI.h"
#include "Shell/GraphicsStart.h"
#include "Text/PortLines.h"
#include "UnrealClient.h"

namespace
{
	Psypher::FWindowSize SizeOf(const FPlatformRect& Rect) { return {Rect.Right - Rect.Left, Rect.Bottom - Rect.Top}; }

	const TArray<FMonitorInfo>& Monitors() { return FSlateApplication::Get().GetCachedDisplayMetricsByRef().MonitorInfo; }
}

FPlayWindow::FPlayWindow(const UGameInstance& InGame) : Game(InGame)
{
	FScreenResolutionArray Found;
	if (FApp::CanEverRender() && RHIGetAvailableResolutions(Found, true))
	{
		for (const FScreenResolutionRHI& Each : Found) { Modes.push_back({static_cast<int32>(Each.Width), static_cast<int32>(Each.Height)}); }
	}
}

const FViewport* FPlayWindow::Viewport() const
{
	const UGameViewportClient* Client = Game.GetGameViewportClient();
	return Client != nullptr ? Client->Viewport : nullptr;
}

Psypher::FWindowShape FPlayWindow::Shape() const
{
	const FViewport* Shown = Viewport();
	if (Shown == nullptr)
	{
		return {};
	}
	const FIntPoint Size = Shown->GetSizeXY();
	const bool bFramed = Shown->GetWindowMode() == EWindowMode::Windowed;
	int32 Display = Shown->GetCurrentMonitorIndex();
	if (!Monitors().IsValidIndex(Display))
	{
		Display = FMath::Max(Monitors().IndexOfByPredicate([](const FMonitorInfo& Each) { return Each.bIsPrimary; }), 0);
	}
	return {bFramed ? Psypher::EWindowMode::Windowed : Psypher::EWindowMode::FullScreen, {Size.X, Size.Y}, Display};
}

int32 FPlayWindow::Displays() const { return Monitors().Num(); }

std::vector<Psypher::FWindowSize> FPlayWindow::Sizes(Psypher::EWindowMode Mode, int32 Display) const
{
	if (!Monitors().IsValidIndex(Display))
	{
		return {};
	}
	const FMonitorInfo& On = Monitors()[Display];
	const Psypher::FWindowSize Whole = SizeOf(On.DisplayRect);
	return Mode == Psypher::EWindowMode::Windowed ? Psypher::WindowSizes(Whole, Modes) : std::vector{Whole};
}

Psypher::FWindowSize FPlayWindow::Free(int32 Display) const
{
	return Monitors().IsValidIndex(Display) ? SizeOf(Monitors()[Display].WorkArea) : Psypher::FWindowSize{};
}

void FPlayWindow::Take(const Psypher::FWindowShape& Shape)
{
	UGameUserSettings* Settings = GEngine->GetGameUserSettings();
	if (Monitors().IsValidIndex(Shape.Display))
	{
		Settings->SetDisplayProperties(Monitors()[Shape.Display].ID, Shape.Display);
	}
	Settings->SetFullscreenMode(Shape.Mode == Psypher::EWindowMode::Windowed ? EWindowMode::Windowed : EWindowMode::WindowedFullscreen);
	Settings->SetScreenResolution(FIntPoint(Shape.Size.Width, Shape.Size.Height));
	Settings->ApplyResolutionSettings(false);
	Settings->ConfirmVideoMode();
	Settings->SaveSettings();
}

Psypher::FWindowPace FPlayWindow::Pace() const
{
	const UGameUserSettings* Settings = GEngine->GetGameUserSettings();
	return {Settings->IsVSyncEnabled(), FMath::Clamp(FMath::RoundToInt32(Settings->GetFrameRateLimit()), 0, Psypher::NumberLine::Most)};
}

void FPlayWindow::Take(const Psypher::FWindowPace& Pace)
{
	UGameUserSettings* Settings = GEngine->GetGameUserSettings();
	Settings->SetVSyncEnabled(Pace.bVerticalSync);
	Settings->SetFrameRateLimit(static_cast<float>(Pace.Most));
	Settings->ApplyNonResolutionSettings();
	Settings->SaveSettings();
}

std::optional<Psypher::EGraphicsApi> FPlayWindow::Graphics() const { return GraphicsStart::Chosen(); }

void FPlayWindow::DrawBy(Psypher::EGraphicsApi Api) { GraphicsStart::Keep(Api); }
