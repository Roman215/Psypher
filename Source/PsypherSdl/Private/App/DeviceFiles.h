#pragma once

#include "Kit/Dialogs.h"
#include "Simulation/Interface/DeviceFiles.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

struct SDL_Window;

namespace Psypher::Sdl
{
	/** The files the player picks and puts in the system's own dialogs, on a device whose folders they cannot reach. */
	class FDeviceFiles final : public IDeviceFiles
	{
	public:
		/** Whether this system is on such devices. */
		static bool AreNeeded();

		/** Over a window that outlasts it; the program's logs lie in a folder. */
		FDeviceFiles(SDL_Window* InWindow, std::filesystem::path InLogs) : Window(InWindow), Logs(std::move(InLogs)) {}

		virtual void PickGames() override { Open(EFor::Games); }
		virtual void Pick() override { Open(EFor::Screen); }
		virtual std::optional<std::vector<FGivenFile>> TakePicked() override;
		virtual void Put(const std::string& Name, std::vector<uint8> Bytes) override;
		virtual void PutLog() override;
		virtual std::optional<EPutFile> TakePut() override;

		bool IsOpen() const { return Dialog.IsOpen(); }
		/** The addresses of the games' files that were picked, once. */
		std::optional<std::vector<std::string>> TakeGames();

	private:
		/** What the dialog was opened for whose answer nobody has taken yet. */
		enum class EFor { Nothing, Games, Screen, Put };

		void Open(EFor InFor, const std::string& Name = {});
		/** What was chosen, once it has closed after having been opened for this (left: none). */
		std::optional<std::vector<std::string>> Closed(EFor Asked);

		SDL_Window* const Window;
		const std::filesystem::path Logs;
		SdlKit::FFileDialog Dialog;
		EFor Asks = EFor::Nothing;
		std::vector<uint8> Putting;
	};
}
