#pragma once

#include "App/ProgramSettings.h"
#include "Simulation/Interface/GameWindow.h"

#include <filesystem>

namespace SdlKit
{
	class FWindow;
	class FWindowGpu;
}

namespace Psypher::Sdl
{
	/** The game's window as the options show and change it, kept in the program's settings, by which it opens the next time too. */
	class FPlayWindow final : public IGameWindow
	{
	public:
		/** All of them outlast it. The window stands as the settings have it from now on. The dialogs over it may be none. */
		FPlayWindow(SdlKit::FWindow& InWindow, SdlKit::FWindowGpu& InGpu, FProgramSettings& InSettings, std::filesystem::path InFile,
			IDeviceFiles* InDialogs);
		/** The size the player has drawn the window to is kept. */
		virtual ~FPlayWindow() override;

		virtual FWindowShape Shape() const override;
		virtual int32 Displays() const override;
		virtual std::vector<FWindowSize> Sizes(EWindowMode Mode, int32 Display) const override;
		virtual FWindowSize Free(int32 Display) const override;
		virtual void Take(const FWindowShape& Shape) override;
		virtual FWindowPace Pace() const override { return Settings.Pace; }
		virtual void Take(const FWindowPace& Pace) override;
		virtual FWindowPace PaceAsNew() const override { return FProgramSettings::PaceAsNew(); }
		virtual bool Enlarges() const override { return true; }
		virtual bool HasFrame() const override;
		virtual bool IsTouched() const override;
		virtual IDeviceFiles* Files() override { return Dialogs; }

		/** The other of the window and the whole display. */
		void Toggle();

	private:
		void Stand() const;
		void FollowPace() const;

		SdlKit::FWindow& Window;
		SdlKit::FWindowGpu& Gpu;
		FProgramSettings& Settings;
		const std::filesystem::path File;
		IDeviceFiles* const Dialogs;
	};
}
