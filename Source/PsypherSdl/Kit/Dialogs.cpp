#include "Kit/Dialogs.h"

#include "Kit/AndroidActivity.h"
#include "Kit/Window.h"

#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_messagebox.h>

#include <mutex>
#include <utility>

namespace SdlKit
{
	int ShowMessage(SDL_Window* Window, const char* Title, const std::string& Text, const std::vector<std::string>& Buttons)
	{
		if (IsUnattended())
		{
			SDL_Log("%s: %s", Title, Text.c_str());
			return -1;
		}
		std::vector<SDL_MessageBoxButtonData> Shown;
		for (std::size_t Index = 0; Index < Buttons.size(); ++Index)
		{
			const SDL_MessageBoxButtonFlags First = Index == 0 ? SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT : 0;
			const SDL_MessageBoxButtonFlags Last = Index + 1 == Buttons.size() ? SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT : 0;
			Shown.push_back({First | Last, static_cast<int>(Index), Buttons[Index].c_str()});
		}
		SDL_MessageBoxData Message{};
		Message.flags = SDL_MESSAGEBOX_INFORMATION | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT;
		Message.window = Window;
		Message.title = Title;
		Message.message = Text.c_str();
		Message.numbuttons = static_cast<int>(Shown.size());
		Message.buttons = Shown.data();
		int Pressed = -1;
		if (!SDL_ShowMessageBox(&Message, &Pressed))
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "The system shows no message (%s): %s", SDL_GetError(), Text.c_str());
			return -1;
		}
		return Pressed >= 0 ? Pressed : static_cast<int>(Buttons.size()) - 1;
	}

	struct FFileDialog::FState
	{
		std::mutex Access;
		bool bOpen = false;
		std::optional<std::vector<std::string>> Chosen;

		static void SDLCALL Told(void* Data, const char* const* Paths, int)
		{
			const std::unique_ptr<std::shared_ptr<FState>> State(static_cast<std::shared_ptr<FState>*>(Data));
			const std::lock_guard Lock((*State)->Access);
			(*State)->bOpen = false;
			if (Paths == nullptr)
			{
				SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "The system's file dialog cannot open: %s", SDL_GetError());
			}
			else if (Paths[0] != nullptr)
			{
				std::vector<std::string>& Chosen = (*State)->Chosen.emplace();
				for (; *Paths != nullptr; ++Paths) { Chosen.emplace_back(*Paths); }
			}
		}
	};

	FFileDialog::FFileDialog() : State(std::make_shared<FState>())
	{
	}

	FFileDialog::~FFileDialog() = default;

	bool FFileDialog::IsAvailable(EKind Kind)
	{
#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
		return Kind != EKind::Folder;
#else
		return Kind <= EKind::Save && !IsUnattended();
#endif
	}

	bool FFileDialog::Open(EKind Kind, SDL_Window* Window, const std::string& Shown)
	{
		{
			const std::lock_guard Lock(State->Access);
			if (State->bOpen)
			{
				return false;
			}
			State->bOpen = true;
			State->Chosen.reset();
		}
		auto* const Told = new std::shared_ptr<FState>(State);
		const char* const Stands = Shown.empty() ? nullptr : Shown.c_str();
		// It stays for the dialog, which opens later.
		static constexpr SDL_DialogFileFilter Zip{"Zip", "zip"};
		switch (Kind)
		{
		case EKind::Files: SDL_ShowOpenFileDialog(&FState::Told, Told, Window, nullptr, 0, Stands, true); break;
		case EKind::Save:
#if defined(SDL_PLATFORM_ANDROID)
			// SDL has no way to tell Android the name.
			AskActivity("nameFileToSave", Shown);
#endif
			SDL_ShowSaveFileDialog(&FState::Told, Told, Window, &Zip, 1, Stands);
			break;
		default: SDL_ShowOpenFolderDialog(&FState::Told, Told, Window, Stands, false); break;
		}
		return true;
	}

	bool FFileDialog::IsOpen() const
	{
		const std::lock_guard Lock(State->Access);
		return State->bOpen;
	}

	std::optional<std::vector<std::string>> FFileDialog::TakeChosen()
	{
		const std::lock_guard Lock(State->Access);
		return std::exchange(State->Chosen, std::nullopt);
	}
}
