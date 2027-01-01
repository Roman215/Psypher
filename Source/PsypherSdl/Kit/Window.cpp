#include "Kit/Window.h"

#include "Kit/AndroidActivity.h"

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_touch.h>

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <vector>

namespace SdlKit
{
	namespace
	{
		/** The displays, the first the desktop's own. */
		std::vector<SDL_DisplayID> AllDisplays()
		{
			int Count = 0;
			SDL_DisplayID* const Found = SDL_GetDisplays(&Count);
			std::vector<SDL_DisplayID> All(Found, Found + (Found != nullptr ? Count : 0));
			SDL_free(Found);
			return All;
		}

		/** One by its place among them; the first in place of one that is not there. */
		SDL_DisplayID DisplayAt(int Place)
		{
			const std::vector<SDL_DisplayID> All = AllDisplays();
			return All.empty() ? 0 : All[0 <= Place && Place < static_cast<int>(All.size()) ? static_cast<std::size_t>(Place) : 0];
		}
	}

	bool IsUnattended()
	{
		const char* Driver = SDL_GetCurrentVideoDriver();
		const std::string_view Name = Driver != nullptr ? Driver : "";
		return Name.empty() || Name == "offscreen" || Name == "dummy";
	}

	std::unique_ptr<FWindow> FWindow::Create(const char* Title)
	{
		// A phone is held either way up, but not on end.
		SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
		// Its way back is a key of the game's, and does not leave it.
		SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
		SDL_Window* Window = SDL_CreateWindow(Title, 1280, 720, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
		return std::unique_ptr<FWindow>(Window != nullptr ? new FWindow(Window) : nullptr);
	}

	FWindow::~FWindow()
	{
		SDL_DestroyWindow(Window);
	}

	void FWindow::SetIcon(std::span<const unsigned char> Png)
	{
		SDL_IOStream* const Bytes = SDL_IOFromConstMem(Png.data(), Png.size());
		SDL_Surface* const Icon = Bytes != nullptr ? SDL_LoadPNG_IO(Bytes, true) : nullptr;
		if (Icon != nullptr)
		{
			SDL_SetWindowIcon(Window, Icon);
			SDL_DestroySurface(Icon);
		}
	}

	void FWindow::SetMode(bool bFullScreen, FSize Size, int Display)
	{
		// Without the system's bars over it.
		bFullScreen = bFullScreen || !HasFrames();
		const SDL_DisplayID On = DisplayAt(Display);
		if (IsFullScreen() && (!bFullScreen || SDL_GetDisplayForWindow(Window) != On))
		{
			SDL_SetWindowFullscreen(Window, false);
			SDL_SyncWindow(Window);
		}
		if (bFullScreen)
		{
			if (SDL_GetDisplayForWindow(Window) != On)
			{
				SDL_SetWindowPosition(Window, static_cast<int>(SDL_WINDOWPOS_CENTERED_DISPLAY(On)), static_cast<int>(SDL_WINDOWPOS_CENTERED_DISPLAY(On)));
				SDL_SyncWindow(Window);
			}
			// Without a display mode of its own, a full-screen window takes the desktop's and has no border.
			SDL_SetWindowFullscreenMode(Window, nullptr);
			SDL_SetWindowFullscreen(Window, true);
			return;
		}
		if (Size == FSize{})
		{
			const FSize Whole = DisplaySize(Display);
			Size = {Whole.Width * 3 / 4, Whole.Height * 3 / 4};
		}
		if (Size != FSize{})
		{
			SDL_SetWindowSize(Window, Size.Width, Size.Height);
			SDL_SetWindowPosition(Window, static_cast<int>(SDL_WINDOWPOS_CENTERED_DISPLAY(On)), static_cast<int>(SDL_WINDOWPOS_CENTERED_DISPLAY(On)));
		}
	}

	FWindow::FSize FWindow::Size() const
	{
		FSize Size;
		SDL_GetWindowSize(Window, &Size.Width, &Size.Height);
		return Size;
	}

	FWindow::FSize FWindow::PixelSize() const
	{
		FSize Size;
		SDL_GetWindowSizeInPixels(Window, &Size.Width, &Size.Height);
		return Size;
	}

	bool FWindow::IsFullScreen() const { return (SDL_GetWindowFlags(Window) & SDL_WINDOW_FULLSCREEN) != 0; }

	int FWindow::Display() const
	{
		const std::vector<SDL_DisplayID> All = AllDisplays();
		const auto At = std::find(All.begin(), All.end(), SDL_GetDisplayForWindow(Window));
		return At != All.end() ? static_cast<int>(At - All.begin()) : 0;
	}

	bool FWindow::HasFrames()
	{
#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
		return false;
#else
		return true;
#endif
	}

	bool FWindow::IsTouched()
	{
		int Count = 0;
		SDL_TouchID* const Found = SDL_GetTouchDevices(&Count);
		const bool bScreen = Found != nullptr && std::any_of(Found, Found + Count, [](SDL_TouchID Each) { return SDL_GetTouchDeviceType(Each) == SDL_TOUCH_DEVICE_DIRECT; });
		SDL_free(Found);
		return bScreen;
	}

#if defined(SDL_PLATFORM_ANDROID)
	void FWindow::AskDisplayRate(int Most) { TellActivity("askDisplayRate", Most); }
#else
	void FWindow::AskDisplayRate(int) {}
#endif

	int FWindow::Displays() { return static_cast<int>(AllDisplays().size()); }

	FWindow::FSize FWindow::DisplaySize(int Display)
	{
		SDL_Rect Whole{};
		return SDL_GetDisplayBounds(DisplayAt(Display), &Whole) ? FSize{Whole.w, Whole.h} : FSize{};
	}

	FWindow::FSize FWindow::FreeSize(int Display)
	{
		SDL_Rect Free{};
		return SDL_GetDisplayUsableBounds(DisplayAt(Display), &Free) ? FSize{Free.w, Free.h} : DisplaySize(Display);
	}

	std::vector<FWindow::FSize> FWindow::DisplayModes(int Display)
	{
		int Count = 0;
		SDL_DisplayMode** const Found = SDL_GetFullscreenDisplayModes(DisplayAt(Display), &Count);
		std::vector<FSize> Modes;
		for (int Each = 0; Found != nullptr && Each < Count; ++Each) { Modes.push_back({Found[Each]->w, Found[Each]->h}); }
		SDL_free(Found);
		return Modes;
	}

	bool FWindow::HasFocus() const
	{
		return IsUnattended() || (SDL_GetWindowFlags(Window) & SDL_WINDOW_INPUT_FOCUS) != 0;
	}
}
