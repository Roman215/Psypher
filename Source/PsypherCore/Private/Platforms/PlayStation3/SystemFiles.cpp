#include "Platforms/PlayStation3/SystemFiles.h"

#include "Formats/DiscImage.h"
#include "Foundation/ByteSource.h"
#include "Foundation/PathText.h"
#include "Platforms/PlayStation3/SystemUpdate.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <string_view>
#include <system_error>

namespace Psypher::PlayStation3
{
	namespace
	{
		constexpr std::array<std::string_view, 3> Paths{"dev_flash/vsh/resource/system_plugin.rco",
			"dev_flash/data/font/SCE-PS3-RD-R-LATIN.TTF", "dev_flash/data/font/SCE-PS3-RD-R-LATIN2.TTF"};
		constexpr std::string_view UpdateExtension = ".pup", ImageExtension = ".iso";
		using FFileBytes = std::vector<std::vector<uint8>>;

		std::string LowerCase(std::string_view Name)
		{
			std::string Lower(Name);
			std::ranges::transform(Lower, Lower.begin(), [](unsigned char Letter) { return static_cast<char>(std::tolower(Letter)); });
			return Lower;
		}

		std::optional<FFileBytes> ReadAll(const std::array<std::filesystem::path, Paths.size()>& Files)
		{
			FFileBytes Read;
			for (const std::filesystem::path& File : Files)
			{
				const auto Source = OpenFileSource(File);
				if (!Source)
				{
					return std::nullopt;
				}
				auto Bytes = ReadBytes(**Source, 0, (*Source)->Size());
				if (!Bytes)
				{
					return std::nullopt;
				}
				Read.push_back(std::move(*Bytes));
			}
			return Read;
		}

		/** The system's updates a file is or, a disc's image, holds. */
		std::vector<FByteSourcePtr> UpdatesIn(const std::filesystem::path& File)
		{
			TResult<FByteSourcePtr> Source = OpenFileSource(File);
			if (!Source)
			{
				return {};
			}
			const std::string Name = LowerCase(NameText(File));
			if (Name.ends_with(UpdateExtension))
			{
				return {std::move(*Source)};
			}
			std::vector<FByteSourcePtr> Updates;
			if (const TResult<FDiscImage> Image = FDiscImage::Open(std::move(*Source), Name))
			{
				for (const FDiscFile& Each : Image->Files())
				{
					if (LowerCase(Each.Path).ends_with(UpdateExtension))
					{
						Updates.push_back(Image->OpenFile(Each));
					}
				}
			}
			return Updates;
		}
	}

	std::optional<FSystemFiles> FindSystemFiles(const std::filesystem::path& Folder)
	{
		std::error_code Error;
		std::array<std::filesystem::path, Paths.size()> Files;
		std::vector<std::filesystem::path> HoldUpdates;
		for (auto It = std::filesystem::recursive_directory_iterator(Folder, std::filesystem::directory_options::skip_permission_denied, Error);
			!Error && It != std::filesystem::recursive_directory_iterator(); It.increment(Error))
		{
			const std::string Name = LowerCase(NameText(It->path()));
			if (Name.ends_with(UpdateExtension) || Name.ends_with(ImageExtension))
			{
				HoldUpdates.push_back(It->path());
			}
			for (std::size_t Index = 0; Index < Paths.size(); ++Index)
			{
				// The console keeps the typeface in more than one place: the whole path is taken before a name alone.
				const std::string Path = LowerCase(Paths[Index]);
				if (Name == Path.substr(Path.rfind('/') + 1)
					&& (Files[Index].empty() || LowerCase(PathText(It->path())).ends_with(Path)))
				{
					Files[Index] = It->path();
				}
			}
		}
		std::optional<FFileBytes> Read = ReadAll(Files);
		std::ranges::sort(HoldUpdates);
		for (std::size_t Index = 0; Index < HoldUpdates.size() && !Read; ++Index)
		{
			for (const FByteSourcePtr& Update : UpdatesIn(HoldUpdates[Index]))
			{
				if (auto Found = ReadSystemUpdate(*Update, Paths))
				{
					Read = std::move(*Found);
					break;
				}
			}
		}
		if (!Read)
		{
			return std::nullopt;
		}
		return FSystemFiles{std::move((*Read)[0]), std::move((*Read)[1]), std::move((*Read)[2])};
	}
}
