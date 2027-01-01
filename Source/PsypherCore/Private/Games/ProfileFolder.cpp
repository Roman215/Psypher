#include "Games/ProfileFolder.h"

#include "Foundation/FolderMove.h"
#include "Foundation/PathText.h"

#include <system_error>
#include <vector>

namespace Psypher
{
	namespace
	{
		using FPath = std::filesystem::path;

		constexpr std::string_view SavesName = "SaveGames", SharedName = "Romasters", PortName = "Psypher";
		/** What comes along with the saved games: the settings of the Unreal version's window, and those of the SDL version. */
		constexpr std::string_view SettingsNames[] = {"Config", ProgramSettingsName};

		FPath In(const FPath& Folder, const FPath& Within) { return Within.empty() ? Folder : Folder / Within; }

		/** Under which a file or folder is copied first. */
		FPath Coming(FPath Path) { return Path += ".coming"; }

		/** What a try at filling the folder left in it goes. A name whose copy is still beside it was given by that try, and is not the player's own. */
		std::error_code TakeBack(const FPath& Own)
		{
			std::error_code Error;
			for (const std::string_view Name : SettingsNames)
			{
				const FPath Copy = Coming(Own / Name);
				if (std::filesystem::exists(Copy, Error)) { std::filesystem::remove_all(Own / Name, Error); }
				if (!Error) { std::filesystem::remove_all(Copy, Error); }
				if (Error) { return Error; }
			}
			std::filesystem::remove_all(Coming(Own / SavesName), Error);
			return Error;
		}

		/** The copies are all made before one of them gets its name; the saved games get theirs last, and with it what came along counts. */
		std::error_code CopyAlong(const FPath& Usual, const FPath& Own, const std::vector<std::string_view>& Settings)
		{
			constexpr auto Whole = std::filesystem::copy_options::recursive;
			std::error_code Error;
			for (const std::string_view Name : Settings)
			{
				std::filesystem::copy(Usual / Name, Coming(Own / Name), Whole, Error);
				if (Error) { return Error; }
			}
			const FPath Saves = Coming(Own / SavesName);
			const bool bSaves = std::filesystem::exists(Usual / SavesName, Error);
			if (!Error && bSaves) { std::filesystem::copy(Usual / SavesName, Saves, Whole, Error); }
			else if (!Error) { std::filesystem::create_directory(Saves, Error); }
			for (const std::string_view Name : Settings)
			{
				if (!Error) { std::filesystem::copy(Coming(Own / Name), Own / Name, Whole, Error); }
			}
			if (!Error) { std::filesystem::rename(Saves, Own / SavesName, Error); }
			return Error;
		}

		/** What is in Usual comes into Own, all of it or nothing; what is there already stays. */
		std::error_code Fill(const FPath& Usual, const FPath& Own)
		{
			std::error_code Error;
			std::filesystem::create_directories(Own, Error);
			if (!Error) { Error = TakeBack(Own); }
			// Only a folder of saved games is one; what else has its name is not written over.
			if (!Error && std::filesystem::exists(Own / SavesName, Error)) { Error = std::make_error_code(std::errc::file_exists); }
			if (Error) { return Error; }
			std::vector<std::string_view> Settings;
			for (const std::string_view Name : SettingsNames)
			{
				const bool bOwn = std::filesystem::exists(Own / Name, Error);
				if (!Error && !bOwn && std::filesystem::exists(Usual / Name, Error)) { Settings.push_back(Name); }
				if (Error) { return Error; }
			}
			Error = CopyAlong(Usual, Own, Settings);
			if (Error)
			{
				TakeBack(Own);
				return Error;
			}
			std::error_code Stays;
			for (const std::string_view Name : Settings) { std::filesystem::remove_all(Coming(Own / Name), Stays); }
			return {};
		}

		/** Portable's folder, filled where it was not; else Usual, and why. */
		FProfile InPortable(const FPath& Beside, const FPath& Usual, const FPath& Within)
		{
			const FPath Own = In(Beside / PortableName, Within);
			std::error_code Error;
			if (std::filesystem::is_directory(Own / SavesName, Error)) { return {Own, {}, {}}; }
			Error = Fill(Usual, Own);
			if (!Error) { return {Own, {}, {}}; }
			return {Usual, {}, "Saves and settings stay in " + PathText(Usual) + " this time, they cannot be copied to " + PathText(Own) + ": " + Error.message()};
		}

		bool HasPortable(const FPath& Beside)
		{
			std::error_code Error;
			return std::filesystem::is_directory(Beside / PortableName, Error);
		}
	}

	std::filesystem::path ProfileFolder(const std::filesystem::path& Beside, const std::filesystem::path& Usual, const std::filesystem::path& Within)
	{
		return HasPortable(Beside) ? InPortable(Beside, Usual, Within).Folder : Usual;
	}

	FProfile FindProfile(const std::filesystem::path& Beside, const std::filesystem::path& Programs, const std::filesystem::path& Within,
		const std::filesystem::path& Launchers)
	{
		if (!Launchers.empty()) { return {In(Launchers, Within), {}, {}}; }
		const FPath Before = Programs / PortName, Shared = Programs / SharedName / PortName;
		std::error_code Error;
		// Without saved games the shared one holds at most a log and what the engine keeps.
		const bool bBefore = std::filesystem::is_directory(Before, Error) && !std::filesystem::is_directory(In(Shared, Within) / SavesName, Error);
		if (HasPortable(Beside)) { return InPortable(Beside, In(bBefore ? Before : Shared, Within), Within); }
		if (!bBefore) { return {In(Shared, Within), {}, {}}; }
		if (const std::optional<FError> Why = MoveFolder(Before, Shared))
		{
			return {In(Before, Within), {}, "Saves and settings stay in " + PathText(Before) + " this time, they cannot be moved to " + PathText(Shared) + ": " + Why->Message};
		}
		return {In(Shared, Within), "Saves and settings were moved from " + PathText(Before) + " to " + PathText(Shared), {}};
	}
}
