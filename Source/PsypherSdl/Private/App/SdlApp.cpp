#include "App/SdlApp.h"

#include "Foundation/PathText.h"
#include "Foundation/WholeFiles.h"
#include "Games/RefinedStageScene.h"
#include "Kit/CrashReport.h"

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_locale.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <numeric>
#include <string_view>
#include <utility>

#if defined(SDL_PLATFORM_LINUX)
#include "WindowIcon.h"
#endif

namespace Psypher::Sdl
{
	namespace
	{
		constexpr const char* Title = "Psypher";

		/** How often the copies are looked for again where nobody is there to say when. */
		constexpr double LookAgainSeconds = 2.0;
		/** The frame counter is told anew so often: seldom enough to be read. */
		constexpr double CountedSeconds = 0.5;
		/** The pointer goes when the mouse has lain still so long. */
		constexpr double PointerSeconds = 2.0;
		/** What a game that stands still behind another window waits between its frames. */
		constexpr Uint32 StandingMilliseconds = 10;
		/** Unattended, how it runs is told so often. */
		constexpr double PaceSeconds = 10.0;

		/** How long the program plays when nobody attends it, for a check of it (-Seconds=n; none: until it is left). */
		std::optional<double> SecondsGiven(int ArgumentCount, const char* const* Arguments)
		{
			constexpr std::string_view Name = "-Seconds=";
			for (int Each = 1; Each < ArgumentCount; ++Each)
			{
				const std::string_view Argument = Arguments[Each];
				int Seconds = 0;
				if (Argument.starts_with(Name) && std::from_chars(Argument.data() + Name.size(), Argument.data() + Argument.size(), Seconds).ec == std::errc())
				{
					return Seconds;
				}
			}
			return std::nullopt;
		}

		std::string CrashedText(const std::filesystem::path& Log)
		{
			std::string Text = std::string("Psypher ") + PSYPHER_VERSION + " has crashed. What you saved is safe.\n\nTo report it, send these files along:\n" + PathText(Log);
#if defined(SDL_PLATFORM_WINDOWS)
			Text += "\n" + PathText(SdlKit::CrashDumpOf(Log));
#endif
			return Text;
		}

		double SecondsSince(Uint64 Counter)
		{
			return static_cast<double>(SDL_GetPerformanceCounter() - Counter) / static_cast<double>(SDL_GetPerformanceFrequency());
		}

		/** How evenly it was played, from how long each frame took. */
		std::string PaceText(std::vector<float> Seconds)
		{
			if (Seconds.empty()) { return "no frames"; }
			std::ranges::sort(Seconds);
			const double All = std::accumulate(Seconds.begin(), Seconds.end(), 0.0);
			const auto At = [&Seconds](std::size_t InHundred) { return static_cast<double>(Seconds[(Seconds.size() - 1) * InHundred / 100]) * 1000.0; };
			char Text[160];
			SDL_snprintf(Text, sizeof(Text), "%d frames, %.1f a second, half of them within %.1f ms, 99 of 100 within %.1f ms, the longest %.1f ms",
				static_cast<int>(Seconds.size()), static_cast<double>(Seconds.size()) / All, At(50), At(99), At(100));
			return Text;
		}
	}

	std::unique_ptr<FSdlApp> FSdlApp::Start(int ArgumentCount, const char* const* Arguments)
	{
		if (std::any_of(Arguments, Arguments + ArgumentCount, [](std::string_view Argument) { return Argument == "-Silent"; }))
		{
			// Mixed and played as ever, and heard by nobody.
			SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
		}
		SDL_SetAppMetadata(Title, PSYPHER_VERSION, "io.github.roman215.psypher");
		if (!SDL_Init(SDL_INIT_VIDEO))
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL cannot start: %s", SDL_GetError());
			return nullptr;
		}
		std::unique_ptr<FSdlApp> App(new FSdlApp(FProgramFiles::Of(ArgumentCount, Arguments)));
		SDL_Log("%s %s", Title, PSYPHER_VERSION);
		if (const FProfile& Profile = App->Files.Profile; !Profile.Unmoved.empty()) { App->Tell(ETold::Warning, Profile.Unmoved); }
		else if (!Profile.Moved.empty()) { App->Tell(ETold::Note, Profile.Moved); }
		SdlKit::ReportCrashes(App->Files.Log(), Title, CrashedText(App->Files.Log()));
		// The game is played without sound or gamepads all the same.
		for (const SDL_InitFlags Devices : {SDL_INIT_AUDIO, SDL_INIT_GAMEPAD})
		{
			if (!SDL_InitSubSystem(Devices))
			{
				SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "No %s here: %s", Devices == SDL_INIT_AUDIO ? "sound" : "gamepads", SDL_GetError());
			}
		}
		if (!App->OpenWindow())
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The game's window cannot be drawn: %s", SDL_GetError());
			SdlKit::ShowMessage(App->Shown ? App->Shown->Get() : nullptr, Title,
				"Psypher cannot draw on this computer: its graphics need a driver for Vulkan (Metal on a Mac).\n\nA newer driver from the maker of your graphics card may help.", {"Exit"});
			return nullptr;
		}
		App->OpenSound();
		App->Unattended = SecondsGiven(ArgumentCount, Arguments);
		App->bAsks = !App->Unattended;
		App->TellOfCrash();
		App->NewPlay();
		App->LookForGames();
		App->LastCounter = SDL_GetPerformanceCounter();
		return App;
	}

	FSdlApp::FSdlApp(FProgramFiles InFiles) : Files(std::move(InFiles)), Log(Files.Log()), Settings(FProgramSettings::Read(Files.Settings())),
		Picked(Files.Picked()) {}

	FSdlApp::~FSdlApp()
	{
		Play.reset();
		Sound.reset();
	}

	bool FSdlApp::OpenWindow()
	{
		Shown = SdlKit::FWindow::Create(Title);
#if defined(SDL_PLATFORM_LINUX)
		if (Shown)
		{
			Shown->SetIcon(WindowIcon);
		}
#endif
		Gpu = Shown ? SdlKit::FWindowGpu::Create(Shown->Get()) : nullptr;
		if (!Gpu)
		{
			return false;
		}
		SDL_Log("Drawing through %s", SDL_GetGPUDeviceDriver(Gpu->Device()));
		Renderer = FPlanRenderer::Create(Gpu->Device(), Gpu->Format());
		TouchRenderer = FTouchPadRenderer::Create(Gpu->Device(), Gpu->Format());
		if (!Renderer || !TouchRenderer)
		{
			return false;
		}
		if (FDeviceFiles::AreNeeded())
		{
			Device = std::make_unique<FDeviceFiles>(Shown->Get(), Files.Log().parent_path());
		}
		PlayWindow = std::make_unique<FPlayWindow>(*Shown, *Gpu, Settings, Files.Settings(), Device.get());
		Shown->Show();
		return true;
	}

	void FSdlApp::OpenSound()
	{
		Sound = SdlKit::FSoundOutput::Open(FRefinedStageScene::MixRate, [this](std::span<std::int16_t> Samples)
		{
			std::shared_ptr<FSoundQueue> From;
			{
				const std::lock_guard Lock(Hearing);
				From = Heard;
			}
			std::ranges::fill(Samples, std::int16_t{0});
			if (From)
			{
				From->Take(Samples);
			}
		});
		if (Sound)
		{
			SDL_Log("Heard through %s", Sound->Told().c_str());
			Sound->SetHeld(false);
		}
		else
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "The game is not heard: %s", SDL_GetError());
		}
	}

	void FSdlApp::NewPlay()
	{
		// The last goes before the next: both would keep the player's options.
		Play.reset();
		FPlayersFolders Folders = Files.Folders;
		if (!Settings.GamesFolder.empty() && !Files.bGamesGiven)
		{
			Folders.Games = TextPath(Settings.GamesFolder);
		}
		Play = std::make_unique<FGamePlay>(std::move(Folders), static_cast<IGameProgram&>(*this));
	}

	bool FSdlApp::LookForGames()
	{
		const bool bFound = Play->Begin();
		if (!bFound)
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "No release Psypher plays is in the games' folder");
		}
		else
		{
			TellOfGone();
		}
		return bFound;
	}

	std::optional<std::vector<FGivenFile>> FSdlApp::PickedFiles()
	{
		return Device != nullptr ? std::optional(Picked.Open()) : std::nullopt;
	}

	IPictureShelf& FSdlApp::NewShelf()
	{
		Pictures = std::make_unique<FGamePictures>(Gpu->Device());
		return *Pictures;
	}

	void FSdlApp::Hear(std::shared_ptr<FSoundQueue> Queue)
	{
		const std::lock_guard Lock(Hearing);
		Heard = std::move(Queue);
	}

	std::string FSdlApp::ComputersLanguage() const
	{
		int Count = 0;
		SDL_Locale** const Preferred = SDL_GetPreferredLocales(&Count);
		std::string First;
		if (Preferred != nullptr && 0 < Count)
		{
			First = Preferred[0]->language;
			if (Preferred[0]->country != nullptr)
			{
				First += std::string("-") + Preferred[0]->country;
			}
		}
		SDL_free(Preferred);
		return First;
	}

	void FSdlApp::Tell(ETold What, const std::string& Line)
	{
		const SDL_LogPriority Priority = What == ETold::Trouble ? SDL_LOG_PRIORITY_ERROR : What == ETold::Warning ? SDL_LOG_PRIORITY_WARN : SDL_LOG_PRIORITY_INFO;
		SDL_LogMessage(SDL_LOG_CATEGORY_APPLICATION, Priority, "%s", Line.c_str());
	}

	SDL_AppResult FSdlApp::Iterate()
	{
		const Uint64 Now = SDL_GetPerformanceCounter();
		const double Seconds = static_cast<double>(Now - LastCounter) / static_cast<double>(SDL_GetPerformanceFrequency());
		LastCounter = Now;
		if (const std::optional<std::vector<std::string>> Chosen = Device != nullptr ? Device->TakeGames() : Dialog.TakeChosen())
		{
			if (Device != nullptr) { TakeFiles(*Chosen); }
			else { TakeFolder(Chosen->front()); }
		}
		if (bPutsLog && Device->TakePut())
		{
			bPutsLog = false;
		}

		const bool bInUse = Shown->HasFocus();
		Play->SetInBackground(!bInUse);
		const SdlKit::FWindow::FSize Size = Shown->PixelSize();
		const float Shape = 0 < Size.Height ? static_cast<float>(Size.Width) / static_cast<float>(Size.Height) : 0.0f;
		Input.SetScreen(Shape, static_cast<float>(Size.Height) / std::max(SDL_GetWindowDisplayScale(Shown->Get()), 1.0f));
		const FGameRun* const Playing = Play->Playing();
		Input.SetTouchCross(Playing == nullptr || Playing->Options().Port.TouchWays == ETouchWays::DirectionalPad);
		Input.SetTouchTriggers(Playing != nullptr && Playing->Uses(EPadButton::L2), Playing != nullptr && Playing->Uses(EPadButton::R2));
		Play->Advance(Seconds, Pad, Shape);
		TextTyping.Follow(Shown->Get());
		if (Sound)
		{
			Sound->SetMuted(!Play->IsHeard());
			Sound->KeepUp();
		}
		Input.Shake(Play->Shakes());
		Input.Watch(Play->Playing() != nullptr && Play->Playing()->TellsStory(), Seconds);

		MouseStill += Seconds;
		if (const bool bWanted = !Play->IsPlaying() || MouseStill < PointerSeconds; bWanted != bPointer)
		{
			bWanted ? SDL_ShowCursor() : SDL_HideCursor();
			bPointer = bWanted;
		}
		if (!Draw(Seconds))
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The GPU takes no commands: %s", SDL_GetError());
			SdlKit::ShowMessage(Shown->Get(), Title, "Psypher lost the graphics card and cannot go on. What you saved is safe.", {"Exit"});
			return SDL_APP_FAILURE;
		}
		if (!Play->IsPlaying())
		{
			AwaitGames(Seconds);
		}
		else if (const FGameRun* const Run = Play->Playing(); !bInUse && Run != nullptr && Run->Options().Port.bPausesInBackground)
		{
			SDL_Delay(StandingMilliseconds);
		}
		if (Unattended)
		{
			CountUnattended(Seconds, SecondsSince(Now) - WaitedSeconds);
		}
		KeepPace();
		if (Unattended)
		{
			if ((*Unattended -= Seconds) <= 0.0)
			{
				SDL_Log("Played for as long as it was to: %s", PaceText(FrameSeconds).c_str());
				bQuit = true;
			}
		}
		return bQuit ? SDL_APP_SUCCESS : SDL_APP_CONTINUE;
	}

	bool FSdlApp::Draw(double Seconds)
	{
		const FGameRun* const Run = Play->Playing();
		const bool bCounted = Run != nullptr && Run->Options().Port.bFrameCounter;
		++Frames;
		FramesTime += Seconds;
		if (!bCounted || CountedSeconds <= FramesTime)
		{
			Rate = bCounted ? static_cast<int32>(static_cast<double>(Frames) / FramesTime + 0.5) : -1;
			Frames = 0;
			FramesTime = 0.0;
		}
		const Uint64 Asked = SDL_GetPerformanceCounter();
		return Gpu->Draw([&](SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Target, int Width, int Height)
		{
			WaitedSeconds = SecondsSince(Asked);
			const FDrawnInto Output{Target, Width, Height};
			if (Run != nullptr && Run->Shown() != nullptr)
			{
				Renderer->Draw(Commands, *Run->Shown(), *Pictures, Run->Options().Port.bSharpArt, Output,
					Shown->IsFullScreen() ? Settings.Pace.MostLines : 0);
				if (const FTouchPad* const Touch = Input.ShownTouchPad())
				{
					TouchRenderer->Draw(Commands, *Touch, Input.TouchShows() * static_cast<float>(Run->Options().Port.TouchStrength) / 100.0f, Output);
				}
			}
			else
			{
				Renderer->DrawNothing(Commands, Output);
			}
			if (0 <= Rate)
			{
				Renderer->DrawNumber(Commands, Rate, Output);
			}
		});
	}

	void FSdlApp::CountUnattended(double Seconds, double OwnSeconds)
	{
		FrameSeconds.push_back(static_cast<float>(Seconds));
		Lately.push_back(static_cast<float>(Seconds));
		LatelyOwn += OwnSeconds;
		if ((LatelyTime += Seconds) < PaceSeconds)
		{
			return;
		}
		const FGameRun* const Run = Play->Playing();
		SDL_Log("%s; %.1f ms of each the program's own; the sound ran dry %d times so far", PaceText(Lately).c_str(),
			LatelyOwn / static_cast<double>(Lately.size()) * 1000.0, Run != nullptr ? Run->Sound()->TimesDry() : 0);
		Lately.clear();
		LatelyTime = LatelyOwn = 0.0;
	}

	void FSdlApp::KeepPace()
	{
		if (Settings.Pace.Most <= 0)
		{
			return;
		}
		const Uint64 Each = SDL_NS_PER_SECOND / static_cast<Uint64>(Settings.Pace.Most), Now = SDL_GetTicksNS();
		// A frame that came late does not hasten those after it.
		Due = std::max(Due, Now - std::min(Now, Each)) + Each;
		if (Now < Due)
		{
			SDL_DelayPrecise(Due - Now);
		}
	}

	void FSdlApp::AwaitGames(double Seconds)
	{
		SinceLooked += Seconds;
		if (Dialog.IsOpen() || (Device != nullptr && Device->IsOpen()))
		{
			return;
		}
		if (bAsks)
		{
			AskForGames();
		}
		else if (LookAgainSeconds <= SinceLooked)
		{
			SinceLooked = 0.0;
			Play->Begin();
		}
	}

	void FSdlApp::OpenDialog()
	{
		if (Device != nullptr) { Device->PickGames(); }
		else { Dialog.Open(SdlKit::FFileDialog::EKind::Folder, Shown->Get(), Settings.GamesFolder.empty() ? PathText(Files.Folders.Games) : Settings.GamesFolder); }
	}

	void FSdlApp::TakeFolder(const std::string& Folder)
	{
		SDL_Log("The games' folder chosen: %s", Folder.c_str());
		Settings.GamesFolder = Folder;
		Settings.Keep(Files.Settings());
		PlayAnew();
	}

	void FSdlApp::TakeFiles(const std::vector<std::string>& Addresses)
	{
		Picked.Add(Addresses);
		if (Play->IsPlaying() && SdlKit::ShowMessage(Shown->Get(), Title, "The files are used from the title screen on.\n\nGo to the title screen now? "
			"What you did since you last saved is lost.", {"Go to the title screen", "Later"}) != 0)
		{
			LastCounter = SDL_GetPerformanceCounter();
			return;
		}
		PlayAnew();
	}

	void FSdlApp::TellOfGone()
	{
		const std::vector<std::string> Gone = Device != nullptr ? Picked.Gone() : std::vector<std::string>();
		if (Gone.empty() || Unattended)
		{
			return;
		}
		std::string Text = "Psypher plays, but without files you once chose. They have been moved or deleted:\n\n";
		for (const std::string& Name : Gone) { Text += Name + "\n"; }
		if (SdlKit::ShowMessage(Shown->Get(), Title, Text + "\nIf one of them was the game's update, the game is played as it was before it.", {"Choose files", "Play without them"}) == 0)
		{
			OpenDialog();
		}
		else
		{
			Picked.ForgetGone();
		}
	}

	void FSdlApp::TellOfCrash()
	{
#if !defined(SDL_PLATFORM_WINDOWS)
		const auto Before = ReadWholeFile(Log.Before());
		const std::string Text = Before && Before->has_value() ? std::string((*Before)->begin(), (*Before)->end()) : std::string();
		if (Text.find(SdlKit::CrashedLine) == std::string::npos || Unattended)
		{
			return;
		}
		if (Device == nullptr)
		{
			SdlKit::ShowMessage(Shown->Get(), Title, CrashedText(Log.Before()), {"OK"});
		}
		else if (SdlKit::ShowMessage(Shown->Get(), Title, "Psypher crashed the last time. What you saved is safe.\n\nTo report it, save its log to a file and send that along. "
			"You can also save it later, in the options.", {"Save the log", "Play"}) == 0)
		{
			Device->PutLog();
			bPutsLog = true;
		}
#endif
	}

	void FSdlApp::PlayAnew()
	{
		NewPlay();
		bAsks = !LookForGames();
		LastCounter = SDL_GetPerformanceCounter();
	}

	void FSdlApp::AskForGames()
	{
		const bool bFiles = Device != nullptr, bChooses = SdlKit::FFileDialog::IsAvailable(bFiles ? SdlKit::FFileDialog::EKind::Files : SdlKit::FFileDialog::EKind::Folder);
		std::vector<std::string> Buttons;
		if (bChooses)
		{
			Buttons.emplace_back(bFiles ? "Choose files" : "Choose folder...");
		}
		Buttons.emplace_back("Look again");
		Buttons.emplace_back("Exit");
		const int Pressed = SdlKit::ShowMessage(Shown->Get(), Title, Play->Notice(), Buttons);
		// The time the player took is not the game's.
		LastCounter = SDL_GetPerformanceCounter();
		if (Pressed < 0)
		{
			bAsks = false;
		}
		else if (Pressed == static_cast<int>(Buttons.size()) - 1)
		{
			bQuit = true;
		}
		else if (bChooses && Pressed == 0)
		{
			OpenDialog();
		}
		else
		{
			LookForGames();
		}
	}

	SDL_AppResult FSdlApp::HandleEvent(const SDL_Event& Event)
	{
		switch (Event.type)
		{
		case SDL_EVENT_QUIT: return SDL_APP_SUCCESS;
		case SDL_EVENT_KEY_DOWN:
			// F11, or Alt and Enter, as in the Unreal version.
			if (Event.key.scancode == SDL_SCANCODE_F11 || (Event.key.scancode == SDL_SCANCODE_RETURN && (Event.key.mod & SDL_KMOD_ALT) != 0))
			{
				if (!Event.key.repeat)
				{
					PlayWindow->Toggle();
				}
				return SDL_APP_CONTINUE;
			}
			break;
		case SDL_EVENT_MOUSE_MOTION: MouseStill = 0.0; break;
		default: break;
		}
		if (!TextTyping.HandleEvent(Event))
		{
			Input.HandleEvent(Event);
		}
		return SDL_APP_CONTINUE;
	}
}
