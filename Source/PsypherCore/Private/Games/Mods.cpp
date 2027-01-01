#include "Games/Mods.h"

#include "Formats/ZipArchive.h"
#include "Foundation/PathText.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <map>
#include <system_error>

namespace Psypher
{
	namespace
	{
		constexpr std::array<std::string_view, ReleaseCount> ReleaseFolders{"PS3", "PS4", "PS4 Japan", "PS4 USA", "PS4 Hong Kong"};
		constexpr std::array<std::string_view, LanguageCount> LanguageFolders{"English", "French", "German", "Italian", "Spanish", "Japanese", "Chinese"};
		constexpr std::string_view ZipEnding = ".ZIP", TextName = "TEXT.TXT";

		template <std::size_t Count>
		std::optional<std::size_t> PlaceIn(const std::array<std::string_view, Count>& Folders, std::string_view Name)
		{
			for (std::size_t At = 0; At < Count; ++At)
			{
				if (FoldedPath(Folders[At]) == Name) { return At; }
			}
			return std::nullopt;
		}

		/** The number a part's name begins with, "12 Title.wav". */
		std::optional<uint32> NumberOf(std::string_view Name)
		{
			uint32 Number = 0;
			const auto [Past, Failed] = std::from_chars(Name.data(), Name.data() + Name.size(), Number);
			const bool bAlone = Failed == std::errc() && (Past == Name.data() + Name.size() || *Past < '0' || '9' < *Past);
			return bAlone ? std::optional(Number) : std::nullopt;
		}
	}

	namespace
	{
		/** Made of each file's path, its size and when it was last written. */
		uint64 StampOf(const std::filesystem::path& Path)
		{
			constexpr uint64 Start = 0xCBF29CE484222325, Factor = 0x100000001B3;
			uint64 Stamp = 0;
			const auto Add = [&Stamp](const std::filesystem::directory_entry& File)
			{
				std::error_code Unknown;
				uint64 Own = Start;
				const auto Mix = [&Own](uint64 Value) { Own = (Own ^ Value) * Factor; };
				for (const char Letter : PathText(File.path())) { Mix(static_cast<unsigned char>(Letter)); }
				Mix(File.file_size(Unknown));
				Mix(static_cast<uint64>(File.last_write_time(Unknown).time_since_epoch().count()));
				// In whatever order the folder tells of them.
				Stamp += Own;
			};
			std::error_code Error;
			if (!std::filesystem::is_directory(Path, Error))
			{
				Add(std::filesystem::directory_entry(Path, Error));
				return Stamp;
			}
			for (std::filesystem::recursive_directory_iterator Each(Path, Error), End; !Error && Each != End; Each.increment(Error))
			{
				std::error_code Unknown;
				if (Each->is_regular_file(Unknown)) { Add(*Each); }
			}
			return Stamp;
		}
	}

	std::string_view FolderOf(EReleaseId Release) { return ReleaseFolders[static_cast<std::size_t>(Release)]; }
	std::string_view FolderOf(ELanguage Language) { return LanguageFolders[static_cast<std::size_t>(Language)]; }

	std::string FoldedPath(std::string_view Path)
	{
		if (!Path.empty() && (Path.front() == '/' || Path.front() == '\\')) { Path.remove_prefix(1); }
		std::string Key(Path);
		for (char& Letter : Key)
		{
			Letter = 'a' <= Letter && Letter <= 'z' ? static_cast<char>(Letter - 'a' + 'A') : Letter == '\\' ? '/' : Letter;
		}
		return Key;
	}

	std::vector<FMod> FindMods(const std::filesystem::path& Folder)
	{
		std::vector<FMod> Mods;
		std::error_code Error;
		for (std::filesystem::directory_iterator Each(Folder, Error), End; !Error && Each != End; Each.increment(Error))
		{
			std::error_code Unknown;
			const bool bFolder = Each->is_directory(Unknown);
			const std::string Name = NameText(Each->path());
			if (Name.starts_with('.')) { continue; }
			if (bFolder) { Mods.push_back({Name, Each->path(), 0}); }
			else if (FoldedPath(Name).ends_with(ZipEnding)) { Mods.push_back({Name.substr(0, Name.size() - ZipEnding.size()), Each->path(), 0}); }
		}
		std::ranges::sort(Mods, [](const FMod& A, const FMod& B)
		{
			const std::string First = FoldedPath(A.Name), Second = FoldedPath(B.Name);
			return First != Second ? First < Second : A.Path < B.Path;
		});
		// A mod's zip file left beside the folder it was unpacked into is the same mod.
		const auto Twins = std::ranges::unique(Mods, [](const FMod& A, const FMod& B) { return FoldedPath(A.Name) == FoldedPath(B.Name); });
		Mods.erase(Twins.begin(), Twins.end());
		for (FMod& Mod : Mods) { Mod.Stamp = StampOf(Mod.Path); }
		return Mods;
	}

	/** A file of a mod's: one on the disk, or in its zip file. */
	struct FModFiles::FFile
	{
		std::filesystem::path Path;
		std::shared_ptr<const FZipArchive> Zip;
		const FZipEntry* Entry = nullptr;
	};

	std::shared_ptr<const FModFiles> FModFiles::Open(std::span<const FMod> Mods, EReleaseId Release, ELanguage Language, FReport Report)
	{
		const std::shared_ptr<FModFiles> Made(new FModFiles());
		Made->Report = std::move(Report);
		for (std::size_t Mod = 0; Mod < Mods.size(); ++Mod)
		{
			const auto Take = [&](std::string_view Path, FFile File)
			{ Made->Take(Path, {std::make_shared<const FFile>(std::move(File)), Mod, 0}, Release, Language); };
			std::error_code Error;
			if (std::filesystem::is_directory(Mods[Mod].Path, Error))
			{
				for (std::filesystem::recursive_directory_iterator Each(Mods[Mod].Path, Error), End; !Error && Each != End; Each.increment(Error))
				{
					std::error_code Unknown;
					if (Each->is_regular_file(Unknown)) { Take(PathText(Each->path().lexically_relative(Mods[Mod].Path)), {Each->path(), nullptr, nullptr}); }
				}
				if (Error) { Made->Tell(Mods[Mod].Name + ": " + Error.message()); }
				continue;
			}
			auto Bytes = OpenLentSource(Mods[Mod].Path);
			auto Opened = Bytes ? FZipArchive::Open(*Bytes) : TResult<FZipArchive>(Bytes.Error());
			if (!Opened)
			{
				Made->Tell(Mods[Mod].Name + ": " + Opened.Error().Message);
				continue;
			}
			const auto Zip = std::make_shared<const FZipArchive>(std::move(*Opened));
			// Packed with the mod's own folder about them, as archivers do it, or without.
			const std::string About = FoldedPath(Mods[Mod].Name) + '/';
			const bool bAbout = std::ranges::all_of(Zip->Entries(), [&About](const FZipEntry& Entry) { return FoldedPath(Entry.Path).starts_with(About); });
			for (const FZipEntry& Entry : Zip->Entries())
			{
				Take(std::string_view(Entry.Path).substr(bAbout ? About.size() : 0), {{}, Zip, &Entry});
			}
		}
		return Made;
	}

	void FModFiles::Take(std::string_view Path, FHeld File, EReleaseId Release, ELanguage Language)
	{
		std::string Rest = FoldedPath(Path);
		for (std::size_t Slash = Rest.find('/'); Slash != std::string::npos; Slash = Rest.find('/'))
		{
			const std::string_view First = std::string_view(Rest).substr(0, Slash);
			const std::optional<std::size_t> OfRelease = PlaceIn(ReleaseFolders, First), OfLanguage = PlaceIn(LanguageFolders, First);
			if (!OfRelease && !OfLanguage) { break; }
			if ((OfRelease && *OfRelease != static_cast<std::size_t>(Release)) || (OfLanguage && *OfLanguage != static_cast<std::size_t>(Language))) { return; }
			File.Closeness += OfRelease ? 1 : 2;
			Rest.erase(0, Slash + 1);
		}
		const auto Put = [&File](auto& Into, const std::string& Key)
		{
			const auto [There, bNew] = Into.try_emplace(Key, File);
			if (!bNew && ComesBefore(File, There->second)) { There->second = File; }
		};
		Put(Whole, Rest);
		if (const std::size_t Slash = Rest.rfind('/'); Slash != std::string::npos) { Put(Parts[Rest.substr(0, Slash)], Rest.substr(Slash + 1)); }
	}

	FByteSourcePtr FModFiles::Opened(const FHeld& Held) const
	{
		if (Held.File->Zip == nullptr)
		{
			auto Bytes = OpenLentSource(Held.File->Path);
			if (Bytes) { return std::move(*Bytes); }
			Tell(Bytes.Error().Message);
			return nullptr;
		}
		auto Bytes = Held.File->Zip->Read(*Held.File->Entry);
		if (Bytes) { return MakeHeldSource(std::move(*Bytes)); }
		Tell(Bytes.Error().Message);
		return nullptr;
	}

	FByteSourcePtr FModFiles::Find(std::string_view GamePath) const
	{
		const auto Found = Whole.find(FoldedPath(GamePath));
		return Found == Whole.end() ? nullptr : Opened(Found->second);
	}

	FModFiles::FParts FModFiles::PartsOf(std::string_view GamePath, std::string_view Ending) const
	{
		FParts Found;
		const auto Of = Parts.find(FoldedPath(GamePath));
		if (Of == Parts.end()) { return Found; }
		// Of two with one number the one that comes before.
		std::map<uint32, const FHeld*> ByNumber;
		for (const auto& [Name, Held] : Of->second)
		{
			const std::optional<uint32> Number = NumberOf(Name);
			if (!Number || !Name.ends_with(FoldedPath(Ending))) { continue; }
			const auto [There, bNew] = ByNumber.try_emplace(*Number, &Held);
			if (!bNew && ComesBefore(Held, *There->second)) { There->second = &Held; }
		}
		for (const auto& [Number, Held] : ByNumber)
		{
			if (FByteSourcePtr Bytes = Opened(*Held)) { Found.emplace_back(Number, std::move(Bytes)); }
		}
		return Found;
	}

	std::optional<std::string> FModFiles::TextOf(std::string_view GamePath) const
	{
		const auto Of = Parts.find(FoldedPath(GamePath));
		if (Of == Parts.end()) { return std::nullopt; }
		const auto Text = Of->second.find(std::string(TextName));
		const FByteSourcePtr Source = Text == Of->second.end() ? nullptr : Opened(Text->second);
		const auto Bytes = Source ? ReadBytes(*Source, 0, Source->Size()) : TResult<std::vector<uint8>>(FError{});
		return Bytes ? std::optional(std::string(Bytes->begin(), Bytes->end())) : std::nullopt;
	}

	void FModFiles::Tell(const std::string& Trouble) const
	{
		if (Report) { Report(Trouble); }
	}
}
