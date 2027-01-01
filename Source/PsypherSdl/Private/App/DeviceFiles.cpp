#include "App/DeviceFiles.h"

#include "App/PickedFiles.h"
#include "Formats/ZipArchive.h"
#include "Foundation/PathText.h"
#include "Foundation/WholeFiles.h"
#include "Kit/SystemFiles.h"

#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_platform_defines.h>
#include <SDL3/SDL_time.h>

#include <algorithm>
#include <iterator>
#include <system_error>
#include <utility>

namespace Psypher::Sdl
{
	bool FDeviceFiles::AreNeeded()
	{
#if defined(SDL_PLATFORM_ANDROID)
		return true;
#else
		return false;
#endif
	}

	void FDeviceFiles::Open(EFor InFor, const std::string& Name)
	{
		using EKind = SdlKit::FFileDialog::EKind;
		if (Dialog.Open(InFor == EFor::Put ? EKind::Save : EKind::Files, Window, Name)) { Asks = InFor; }
	}

	std::optional<std::vector<std::string>> FDeviceFiles::Closed(EFor Asked)
	{
		if (Asks != Asked || Dialog.IsOpen()) { return std::nullopt; }
		Asks = EFor::Nothing;
		return Dialog.TakeChosen().value_or(std::vector<std::string>());
	}

	std::optional<std::vector<std::string>> FDeviceFiles::TakeGames()
	{
		std::optional<std::vector<std::string>> Chosen = Closed(EFor::Games);
		return Chosen && !Chosen->empty() ? std::move(Chosen) : std::nullopt;
	}

	std::optional<std::vector<FGivenFile>> FDeviceFiles::TakePicked()
	{
		const std::optional<std::vector<std::string>> Chosen = Closed(EFor::Screen);
		if (!Chosen) { return std::nullopt; }
		std::vector<FGivenFile> Files;
		std::ranges::transform(*Chosen, std::back_inserter(Files), [](const std::string& Address) { return FPickedFiles::Open(SdlKit::NameOfPickedFile(Address), Address); });
		return Files;
	}

	void FDeviceFiles::Put(const std::string& Name, std::vector<uint8> Bytes)
	{
		if (Dialog.IsOpen()) { return; }
		Putting = std::move(Bytes);
		Open(EFor::Put, Name);
	}

	void FDeviceFiles::PutLog()
	{
		std::vector<FZippedFile> Files;
		std::error_code Error;
		for (const auto& Each : std::filesystem::directory_iterator(Logs, Error))
		{
			if (auto Bytes = ReadWholeFile(Each.path()); Bytes && Bytes->has_value()) { Files.push_back({NameText(Each.path()), std::move(**Bytes)}); }
		}
		char Name[64] = "Psypher log.zip";
		SDL_Time Now = 0;
		if (SDL_DateTime Time{}; SDL_GetCurrentTime(&Now) && SDL_TimeToDateTime(Now, &Time, true))
		{
			SDL_snprintf(Name, sizeof(Name), "Psypher log %04d-%02d-%02d %02d-%02d.zip", Time.year, Time.month, Time.day, Time.hour, Time.minute);
		}
		Put(Name, WriteZip(Files));
	}

	std::optional<EPutFile> FDeviceFiles::TakePut()
	{
		const std::optional<std::vector<std::string>> Chosen = Closed(EFor::Put);
		if (!Chosen) { return std::nullopt; }
		const std::vector<uint8> Bytes = std::exchange(Putting, {});
		if (Chosen->empty()) { return EPutFile::Left; }
		SDL_IOStream* const Into = SDL_IOFromFile(Chosen->front().c_str(), "w");
		const bool bWritten = Into != nullptr && SDL_WriteIO(Into, Bytes.data(), Bytes.size()) == Bytes.size();
		const bool bClosed = Into != nullptr && SDL_CloseIO(Into);
		if (!bWritten || !bClosed)
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "A file could not be saved: %s", SDL_GetError());
			return EPutFile::Failed;
		}
		return EPutFile::Done;
	}
}
