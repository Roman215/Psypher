#include "App/PlayWindow.h"

#include "Kit/Gpu/WindowGpu.h"
#include "Kit/Window.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace Psypher::Sdl
{
	namespace
	{
		FWindowSize SizeOf(const SdlKit::FWindow::FSize& Size) { return {Size.Width, Size.Height}; }
	}

	FPlayWindow::FPlayWindow(SdlKit::FWindow& InWindow, SdlKit::FWindowGpu& InGpu, FProgramSettings& InSettings, std::filesystem::path InFile,
		IDeviceFiles* InDialogs)
		: Window(InWindow), Gpu(InGpu), Settings(InSettings), File(std::move(InFile)), Dialogs(InDialogs)
	{
		Stand();
		FollowPace();
	}

	FPlayWindow::~FPlayWindow()
	{
		if (!Window.IsFullScreen() && (Settings.Size != SizeOf(Window.Size()) || Settings.Display != Window.Display()))
		{
			Settings.Size = SizeOf(Window.Size());
			Settings.Display = Window.Display();
			Settings.Keep(File);
		}
	}

	void FPlayWindow::Stand() const { Window.SetMode(Settings.Mode == EWindowMode::FullScreen, {Settings.Size.Width, Settings.Size.Height}, Settings.Display); }

	void FPlayWindow::FollowPace() const
	{
		Gpu.SetVerticalSync(Settings.Pace.bVerticalSync);
		SdlKit::FWindow::AskDisplayRate(Settings.Pace.Most);
	}

	FWindowShape FPlayWindow::Shape() const
	{
		return {Window.IsFullScreen() ? EWindowMode::FullScreen : EWindowMode::Windowed, SizeOf(Window.Size()), Window.Display()};
	}

	bool FPlayWindow::HasFrame() const { return SdlKit::FWindow::HasFrames(); }

	bool FPlayWindow::IsTouched() const { return SdlKit::FWindow::IsTouched(); }

	int32 FPlayWindow::Displays() const { return SdlKit::FWindow::Displays(); }

	std::vector<FWindowSize> FPlayWindow::Sizes(EWindowMode Mode, int32 Display) const
	{
		const FWindowSize Whole = SizeOf(SdlKit::FWindow::DisplaySize(Display));
		if (Mode != EWindowMode::Windowed) { return {Whole}; }
		std::vector<FWindowSize> Modes;
		std::ranges::transform(SdlKit::FWindow::DisplayModes(Display), std::back_inserter(Modes), SizeOf);
		return WindowSizes(Whole, std::move(Modes));
	}

	FWindowSize FPlayWindow::Free(int32 Display) const { return SizeOf(SdlKit::FWindow::FreeSize(Display)); }

	void FPlayWindow::Take(const FWindowShape& Shape)
	{
		Settings.Mode = Shape.Mode;
		Settings.Display = Shape.Display;
		if (Shape.Mode == EWindowMode::Windowed)
		{
			Settings.Size = Shape.Size;
		}
		Stand();
		Settings.Keep(File);
	}

	void FPlayWindow::Take(const FWindowPace& Pace)
	{
		Settings.Pace = Pace;
		FollowPace();
		Settings.Keep(File);
	}

	void FPlayWindow::Toggle()
	{
		FWindowShape Now = Shape();
		if (Now.Mode == EWindowMode::Windowed)
		{
			Settings.Size = Now.Size;
			Now.Mode = EWindowMode::FullScreen;
		}
		else
		{
			Now.Mode = EWindowMode::Windowed;
			Now.Size = Settings.Size;
		}
		Take(Now);
	}
}
