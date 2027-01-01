#pragma once

#include "Foundation/Types.h"

#include <compare>
#include <optional>
#include <vector>

namespace Psypher
{
	class IDeviceFiles;

	/** How the game's window stands on the display: in a frame, or without one over all of it. */
	enum class EWindowMode : uint8 { Windowed, FullScreen, Count };

	struct FWindowSize
	{
		int32 Width = 0, Height = 0;

		auto operator<=>(const FWindowSize&) const = default;
		bool FitsIn(const FWindowSize& Other) const { return Width <= Other.Width && Height <= Other.Height; }
	};

	struct FWindowShape
	{
		EWindowMode Mode = EWindowMode::FullScreen;
		FWindowSize Size;
		/** The display it stands on, by its place among them. */
		int32 Display = 0;

		bool operator==(const FWindowShape&) const = default;
	};

	/** How often the window has a new picture, and how fine a one. */
	struct FWindowPace
	{
		/** One is shown as the display comes to its next, whole. */
		bool bVerticalSync = true;
		/** So many a second at most (none: 0). */
		int32 Most = 0;
		/** In full screen it is drawn with so many lines at most, and then enlarged to the display (all of the display's: 0). */
		int32 MostLines = 0;

		bool operator==(const FWindowPace&) const = default;
	};

	/** Which of the system's graphics interfaces draws the game. */
	enum class EGraphicsApi : uint8 { DirectX12, DirectX11, Count };

	/** The game's window, as the screens know and change it. */
	class IGameWindow
	{
	public:
		virtual ~IGameWindow() = default;
		/** As it stands now, however it has come to; it may take some frames to stand as it was last asked. */
		virtual FWindowShape Shape() const = 0;
		/** How many displays there are. */
		virtual int32 Displays() const = 0;
		/** The sizes it may have in a mode on one of them, the smaller first: in full screen the display's alone. */
		virtual std::vector<FWindowSize> Sizes(EWindowMode Mode, int32 Display) const = 0;
		/** What the desktop leaves free of a display, beside its bars. */
		virtual FWindowSize Free(int32 Display) const = 0;
		/** It is to stand so, the next time it opens as well. */
		virtual void Take(const FWindowShape& Shape) = 0;
		virtual FWindowPace Pace() const = 0;
		virtual void Take(const FWindowPace& Pace) = 0;
		/** As it is until the player changes it. */
		virtual FWindowPace PaceAsNew() const { return {}; }
		/** What draws the game from its next start on, where there is a choice (else none). */
		virtual std::optional<EGraphicsApi> Graphics() const { return std::nullopt; }
		virtual void DrawBy(EGraphicsApi) {}
		/** Whether it draws with fewer lines than the display has (`FWindowPace::MostLines`). */
		virtual bool Enlarges() const { return false; }
		/** Whether it may stand in a frame, beside others: else it is always the whole display, and alone. */
		virtual bool HasFrame() const { return true; }
		/** The screen it is on takes fingers, by which the game may be played. */
		virtual bool IsTouched() const { return false; }
		/** The dialogs over it by which files come and go, where the player cannot reach the device's folders (else none). */
		virtual IDeviceFiles* Files() { return nullptr; }
	};

	/** The sizes a window in a frame may have on a display, the smaller first: the usual ones, and those the display can be set to, among
	 * which are any the player has given it. */
	PSYPHERCORE_API std::vector<FWindowSize> WindowSizes(const FWindowSize& Display, std::vector<FWindowSize> Modes);
	/** The sizes a picture may be drawn in for a display, the smaller first: those of the usual numbers of lines, the one it has now
	 * (`MostLines`), and the display's own. */
	PSYPHERCORE_API std::vector<FWindowSize> PictureSizes(const FWindowSize& Display, int32 MostLines);
}
