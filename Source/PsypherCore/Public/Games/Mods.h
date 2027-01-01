#pragma once

#include "Formats/WaveFile.h"
#include "Foundation/ByteSource.h"
#include "Foundation/Result.h"
#include "Games/GameId.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Psypher
{
	/** What a release's and a language's own folders are called, in a mod as in what is exported. */
	PSYPHERCORE_API std::string_view FolderOf(EReleaseId Release);
	PSYPHERCORE_API std::string_view FolderOf(ELanguage Language);

	/** A path as the game compares them: one leading slash dropped, either slash the same, the letters a to z as A to Z. */
	PSYPHERCORE_API std::string FoldedPath(std::string_view Path);

	/** One of the player's mods: its name, that of its folder or zip file, where it lies, and a number that is another one as soon as
	 * any file of it has changed. */
	struct FMod
	{
		std::string Name;
		std::filesystem::path Path;
		uint64 Stamp = 0;
	};

	/** Those in a folder, by their names: each folder in it, and each zip file. */
	PSYPHERCORE_API std::vector<FMod> FindMods(const std::filesystem::path& Folder);

	/**
	 * Files of the player's own that take the place of the game's. A mod holds them by the game's own paths, in either form: under a
	 * file's own name one like it, in the game's format; and in a folder of that name its parts, as anyone can edit them: a
	 * picture file's pictures (0.png, 1.png), a sound bank's waves (12.wav), a message sheet's lines (text.txt). A part's name may
	 * go on after its number. What lies in a folder named for a release (PS3, PS4), a language (French) or both (PS4/French) counts
	 * for those alone, and before what counts for all. Of two mods with the same file the first by name has it.
	 */
	class FModFiles
	{
	public:
		/** Told what cannot be read: the game's own is there in its place. */
		using FReport = std::function<void(const std::string&)>;

		PSYPHERCORE_API static std::shared_ptr<const FModFiles> Open(std::span<const FMod> Mods, EReleaseId Release, ELanguage Language,
			FReport Report = {});

		bool IsEmpty() const { return Whole.empty() && Parts.empty(); }
		/** A file in the place of the game's of this path, or beside them. */
		PSYPHERCORE_API FByteSourcePtr Find(std::string_view GamePath) const;
		bool Has(std::string_view GamePath) const { return Whole.contains(FoldedPath(GamePath)); }
		/** The parts there are for a file of the game's with this ending, by their numbers. */
		using FParts = std::vector<std::pair<uint32, FByteSourcePtr>>;
		PSYPHERCORE_API FParts PartsOf(std::string_view GamePath, std::string_view Ending) const;
		/** The text in the place of a message sheet's lines. */
		PSYPHERCORE_API std::optional<std::string> TextOf(std::string_view GamePath) const;

		PSYPHERCORE_API void Tell(const std::string& Trouble) const;

	private:
		struct FFile;
		/** A file, and which mod's it is and how closely it is meant for this game. */
		struct FHeld
		{
			std::shared_ptr<const FFile> File;
			std::size_t Mod = 0;
			int32 Closeness = 0;
		};
		FModFiles() = default;

		/** Whether a file comes before the one that is there. */
		static bool ComesBefore(const FHeld& New, const FHeld& Old)
		{
			return New.Mod != Old.Mod ? New.Mod < Old.Mod : Old.Closeness < New.Closeness;
		}
		void Take(std::string_view Path, FHeld File, EReleaseId Release, ELanguage Language);
		FByteSourcePtr Opened(const FHeld& Held) const;

		std::unordered_map<std::string, FHeld> Whole;
		/** By their file's path, then their own names. */
		std::unordered_map<std::string, std::unordered_map<std::string, FHeld>> Parts;
		FReport Report;
	};
}
