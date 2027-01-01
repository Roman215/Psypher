#pragma once

#include <SDL3/SDL_video.h>

#include <compare>
#include <memory>
#include <span>
#include <vector>

namespace SdlKit
{
	/** Whether SDL draws to no screen (its offscreen and dummy video drivers, for runs nobody attends): no message is shown, no window comes into use. */
	bool IsUnattended();

	/** The game's window: its size, or the whole of a display without a border. */
	class FWindow
	{
	public:
		/** A size in the units the desktop gives windows. */
		struct FSize
		{
			int Width = 0;
			int Height = 0;

			auto operator<=>(const FSize&) const = default;
		};

		/** A hidden window, which Show shows; null when there can be none (SDL_GetError). */
		static std::unique_ptr<FWindow> Create(const char* Title);
		~FWindow();
		FWindow(const FWindow&) = delete;
		FWindow& operator=(const FWindow&) = delete;

		SDL_Window* Get() const { return Window; }

		void Show() { SDL_ShowWindow(Window); }
		/** Its icon, from a PNG file's bytes, where the program's file has none of its own for the desktop. */
		void SetIcon(std::span<const unsigned char> Png);

		/** A window of Size, or one of three quarters of its display for an empty one, in the middle of a display (by its place among them); or
		 * the whole of that. */
		void SetMode(bool bFullScreen, FSize Size, int Display);
		FSize Size() const;
		/** In the display's own pixels. */
		FSize PixelSize() const;
		bool IsFullScreen() const;
		/** The display it stands on, by its place among them. */
		int Display() const;

		/** Whether the system shows windows in frames: a phone gives the game its whole screen. */
		static bool HasFrames();
		/** Whether there is a screen that takes fingers. */
		static bool IsTouched();
		/** A phone's screen may be asked for so many pictures a second (0: as it likes), which spares its battery; no other is. */
		static void AskDisplayRate(int Most);
		static int Displays();
		/** A display's size, and that of what the desktop leaves free of it for windows (none there: empty). */
		static FSize DisplaySize(int Display);
		static FSize FreeSize(int Display);
		/** The sizes a display can be set to, some more than once, for each has several rates. */
		static std::vector<FSize> DisplayModes(int Display);

		/** Whether the player has the window in use; a run nobody attends counts as in use. */
		bool HasFocus() const;

	private:
		explicit FWindow(SDL_Window* InWindow) : Window(InWindow) {}

		SDL_Window* Window;
	};
}
