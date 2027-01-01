#include "Foundation/FolderMove.h"

#include "Foundation/PathText.h"

#include <ranges>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace Psypher
{
	namespace
	{
		using FPath = std::filesystem::path;
		/** Each rename that was made: from where, to where. */
		using FMoved = std::vector<std::pair<FPath, FPath>>;

		bool IsRelativeLink(const FPath& Path)
		{
			std::error_code Error;
			return std::filesystem::is_symlink(std::filesystem::symlink_status(Path, Error)) && std::filesystem::read_symlink(Path, Error).is_relative();
		}

		std::optional<FPath> FindRelativeLink(const FPath& Folder)
		{
			if (IsRelativeLink(Folder)) { return Folder; }
			std::error_code Error;
			for (std::filesystem::recursive_directory_iterator Each(Folder, Error), End; !Error && Each != End; Each.increment(Error))
			{
				if (IsRelativeLink(Each->path())) { return Each->path(); }
			}
			return std::nullopt;
		}

		/** From becomes To, or what is in it joins To where both are folders. */
		std::error_code Move(const FPath& From, const FPath& To, FMoved& Moved)
		{
			std::error_code Error;
			if (!std::filesystem::exists(std::filesystem::symlink_status(To, Error)))
			{
				std::filesystem::rename(From, To, Error);
				if (!Error) { Moved.emplace_back(From, To); }
				return Error;
			}
			if (!std::filesystem::is_directory(From, Error) || !std::filesystem::is_directory(To, Error)) { return {}; }
			// Listed before any of them goes.
			std::vector<FPath> Names;
			for (std::filesystem::directory_iterator Each(From, Error), End; !Error && Each != End; Each.increment(Error))
			{
				Names.push_back(Each->path().filename());
			}
			for (std::size_t Index = 0; !Error && Index < Names.size(); ++Index) { Error = Move(From / Names[Index], To / Names[Index], Moved); }
			if (!Error)
			{
				// Gone where nothing stayed in it.
				std::error_code Stays;
				std::filesystem::remove(From, Stays);
			}
			return Error;
		}

		void PutBack(const FMoved& Moved)
		{
			std::error_code Error;
			for (const auto& [From, To] : Moved | std::views::reverse)
			{
				std::filesystem::create_directories(From.parent_path(), Error);
				std::filesystem::rename(To, From, Error);
			}
		}
	}

	std::optional<FError> MoveFolder(const std::filesystem::path& From, const std::filesystem::path& To)
	{
		if (const std::optional<FPath> Link = FindRelativeLink(From)) { return MakeError(PathText(*Link) + " is a relative link"); }
		std::error_code Error;
		std::filesystem::create_directories(To.parent_path(), Error);
		if (!Error)
		{
			FMoved Moved;
			Error = Move(From, To, Moved);
			if (!Error) { return std::nullopt; }
			PutBack(Moved);
		}
		const std::string Why = Error.message();
		// The folder it was to be in goes again, where it holds nothing.
		if (std::filesystem::is_directory(To.parent_path(), Error)) { std::filesystem::remove(To.parent_path(), Error); }
		return MakeError(Why);
	}
}
