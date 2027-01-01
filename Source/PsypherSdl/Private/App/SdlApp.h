#pragma once

#include "App/DeviceFiles.h"
#include "App/PickedFiles.h"
#include "App/PlayWindow.h"
#include "App/ProgramFiles.h"
#include "App/ProgramLog.h"
#include "App/ProgramSettings.h"
#include "App/SystemWebPages.h"
#include "Games/GameLauncher.h"
#include "Games/GamePlay.h"
#include "Input/DeviceInput.h"
#include "Input/PlayersPad.h"
#include "Input/TextTyping.h"
#include "Kit/Dialogs.h"
#include "Kit/Gpu/WindowGpu.h"
#include "Kit/SoundOutput.h"
#include "Kit/Window.h"
#include "Rendering/GamePictures.h"
#include "Rendering/PlanRenderer.h"
#include "Rendering/TouchPadRenderer.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_stdinc.h>

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace Psypher::Sdl
{
	/** The game in a window, played with the player's own files and devices, and shown as often as they have it; while no copy of theirs is
	 * found they are asked for one. */
	class FSdlApp final : private IGameProgram
	{
	public:
		/** Null when the window or the GPU cannot be had, which the player is told. */
		static std::unique_ptr<FSdlApp> Start(int ArgumentCount, const char* const* Arguments);
		virtual ~FSdlApp() override;

		SDL_AppResult Iterate();
		SDL_AppResult HandleEvent(const SDL_Event& Event);

	private:
		explicit FSdlApp(FProgramFiles InFiles);

		virtual IPictureShelf& NewShelf() override;
		virtual void Hear(std::shared_ptr<FSoundQueue> Sound) override;
		virtual IGameWindow* Window() override { return PlayWindow.get(); }
		/** Nothing is asked where nobody attends. */
		virtual std::optional<std::vector<FGivenFile>> PickedFiles() override;
		virtual IWebPages* Web() override { return Unattended ? nullptr : &WebPages; }
		virtual bool IsKeptUpToDate() const override { return SDL_getenv(LauncherVariable) != nullptr; }
		virtual IGameTyping* Typing() override { return &TextTyping.Typing(); }
		virtual std::string Version() const override { return PSYPHER_VERSION; }
		virtual void Quit() override { bQuit = true; }
		virtual std::string ComputersLanguage() const override;
		virtual void Tell(ETold What, const std::string& Line) override;

		/** The window and what draws in it; false when they cannot be had. */
		bool OpenWindow();
		void OpenSound();
		/** The game from the folder the player has chosen, or the one beside the program. */
		void NewPlay();
		/** A game begun from what lies there; false, and told in the log, when nothing does. */
		bool LookForGames();
		/** No copy was found yet: looked for again, the player told where it goes. */
		void AwaitGames(double Seconds);
		void AskForGames();
		/** The dialog in which the player shows where their copy is: its folder, or its files. */
		void OpenDialog();
		/** What they chose in it is played from. */
		void TakeFolder(const std::string& Folder);
		void TakeFiles(const std::vector<std::string>& Addresses);
		void PlayAnew();
		/** Told of the files they once picked that are gone, where a game is played without them. */
		void TellOfGone();
		/** Told that the run before has crashed, where the system told nothing of it then. */
		void TellOfCrash();
		/** False when the GPU takes no more. */
		bool Draw(double Seconds);
		/** What a frame took, and how much of it the program itself: told in the log now and then. */
		void CountUnattended(double Seconds, double OwnSeconds);
		/** Waits until the next frame is due, where the player has set how many there are. */
		void KeepPace();

		const FProgramFiles Files;
		FProgramLog Log;
		FProgramSettings Settings;
		std::unique_ptr<SdlKit::FWindow> Shown;
		std::unique_ptr<SdlKit::FWindowGpu> Gpu;
		std::unique_ptr<FPlayWindow> PlayWindow;
		std::unique_ptr<FPlanRenderer> Renderer;
		std::unique_ptr<FTouchPadRenderer> TouchRenderer;
		std::unique_ptr<FGamePictures> Pictures;
		FPlayersPad Pad;
		FDeviceInput Input{Pad};
		FTextTyping TextTyping;
		/** The one for a folder; or those for files, where the folders cannot be reached (else null). */
		SdlKit::FFileDialog Dialog;
		std::unique_ptr<FDeviceFiles> Device;
		FPickedFiles Picked;
		/** The log is being saved as the player has asked for before a game was there. */
		bool bPutsLog = false;

		/** What is heard, which the sound's own thread takes. */
		std::mutex Hearing;
		std::shared_ptr<FSoundQueue> Heard;
		/** Null where there is no sound device. */
		std::unique_ptr<SdlKit::FSoundOutput> Sound;

		FSystemWebPages WebPages;

		/** It asks this for all of the above, and goes first. */
		std::unique_ptr<FGamePlay> Play;

		Uint64 LastCounter = 0;
		/** When the next frame is due, by SDL's clock. */
		Uint64 Due = 0;
		/** The frames shown since they were last counted, and in what time; how many a second that made (not known yet: below nothing). */
		int32 Frames = 0;
		double FramesTime = 0.0;
		int32 Rate = -1;
		/** Since the copies were last looked for; the player is to be asked for one, which they are where they can answer. */
		double SinceLooked = 0.0;
		bool bAsks = true;
		/** How long the mouse has lain still, and whether its pointer is seen. */
		double MouseStill = 0.0;
		bool bPointer = true;
		/** The seconds left to play while nobody attends (none: the player leaves). */
		std::optional<double> Unattended;
		/** How long each of its frames took then. */
		std::vector<float> FrameSeconds;
		/** The same since the pace was last told, their time together and the program's part of it. */
		std::vector<float> Lately;
		double LatelyTime = 0.0, LatelyOwn = 0.0;
		/** How long the display kept the last frame waiting. */
		double WaitedSeconds = 0.0;
		bool bQuit = false;
	};
}
