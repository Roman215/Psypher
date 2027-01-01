#include "Foundation/WholeFiles.h"

#include "Foundation/PathText.h"

#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

namespace Psypher
{
	TResult<std::optional<std::vector<uint8>>> ReadWholeFile(const std::filesystem::path& Path)
	{
		std::error_code Error;
		if (!std::filesystem::exists(Path, Error))
		{
			return std::optional<std::vector<uint8>>();
		}
		std::ifstream File(Path, std::ios::binary);
		if (!File)
		{
			return MakeError("the file " + PathText(Path) + " cannot be opened");
		}
		std::vector<uint8> Bytes{std::istreambuf_iterator<char>(File), std::istreambuf_iterator<char>()};
		if (!File.good() && !File.eof())
		{
			return MakeError("the file " + PathText(Path) + " cannot be read");
		}
		return std::optional<std::vector<uint8>>(std::move(Bytes));
	}

	std::optional<FError> ReplaceWholeFile(const std::filesystem::path& Path, std::span<const uint8> Bytes)
	{
		std::error_code Error;
		std::filesystem::create_directories(Path.parent_path(), Error);
		if (Error)
		{
			return MakeError("the folder " + PathText(Path.parent_path()) + " cannot be made: " + Error.message());
		}
		std::filesystem::path Written = Path;
		Written += ".new";
		{
			std::ofstream File(Written, std::ios::binary | std::ios::trunc);
			File.write(reinterpret_cast<const char*>(Bytes.data()), static_cast<std::streamsize>(Bytes.size()));
			File.close();
			if (!File)
			{
				return MakeError("the file " + PathText(Written) + " cannot be written");
			}
		}
		// Renaming over the old file replaces it in one step on every platform.
		std::filesystem::rename(Written, Path, Error);
		if (Error)
		{
			// Windows alone does not where the old one is marked read-only, as a copy back from a disc may be.
			std::error_code Unmarked;
			std::filesystem::permissions(Path, std::filesystem::perms::owner_write, std::filesystem::perm_options::add, Unmarked);
			if (!Unmarked) { std::filesystem::rename(Written, Path, Error); }
		}
		if (Error)
		{
			return MakeError("the file " + PathText(Path) + " cannot be put in place: " + Error.message());
		}
		return std::nullopt;
	}
}
