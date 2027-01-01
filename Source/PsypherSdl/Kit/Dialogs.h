#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

struct SDL_Window;

namespace SdlKit
{
	/**
	 * Shows Text over Window with a button for each of Buttons and waits for the player; the button's number, the first
	 * being what Enter presses and the last what Escape does. -1 where the message is only logged: nobody is there, or the
	 * system has no message to show.
	 */
	int ShowMessage(SDL_Window* Window, const char* Title, const std::string& Text, const std::vector<std::string>& Buttons);

	/** The system's own dialog for a folder, for files or for a place to save one, one at a time, open while the game goes on. */
	class FFileDialog
	{
	public:
		enum class EKind { Folder, Files, Save };

		FFileDialog();
		~FFileDialog();

		/** Whether this system has one a program can open. */
		static bool IsAvailable(EKind Kind);

		/** Opens it over Window, showing the folder Shown (UTF-8), or for a zip file to save its name; false while it is open. */
		bool Open(EKind Kind, SDL_Window* Window, const std::string& Shown);
		bool IsOpen() const;

		/** The folder, the files or the place the player chose since the last call: paths (UTF-8), or what the system names its files by. None while the
		 * dialog is open or where they closed it. */
		std::optional<std::vector<std::string>> TakeChosen();

	private:
		/** What the dialog's thread tells; it may outlive the dialog. */
		struct FState;
		std::shared_ptr<FState> State;
	};
}
