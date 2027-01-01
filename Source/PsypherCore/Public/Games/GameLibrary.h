#pragma once

#include "Formats/Cri/CpkArchive.h"
#include "Foundation/ByteSource.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Games/GameId.h"
#include "Text/GameTables.h"

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher
{
	/** What one of a release's archives is: which set of files, in which language, from the game or an update. */
	struct FArchiveRole
	{
		EReleaseId Release = EReleaseId::PlayStation3America;
		EArchiveSet Set = EArchiveSet::Shared;
		ELanguage Language = ELanguage::English;
		/** 0 for the game's own archive, 1 for its first update's. */
		uint8 Update = 0;
		/** Where a release keeps a set in two archives, which of them. */
		uint8 Part = 0;

		bool operator==(const FArchiveRole&) const = default;
	};

	struct FFoundArchive
	{
		FArchiveRole Role;
		/** The file it was found in: the archive itself, or the package or disc image holding it. */
		std::filesystem::path Path;
		/** Within a package or an image, the archive's path there; empty for an archive that is a file of its own. */
		std::string PathInPackage;
		/** The archive's bytes, wherever they lie. */
		FByteSourcePtr Bytes;
	};

	/** A release whose archives were found: those of all three sets in its first language at least, then any others. */
	struct FFoundRelease
	{
		EReleaseId Release = EReleaseId::PlayStation3America;
		std::vector<FFoundArchive> Archives;
		/** The pack of its trophies, where the player's copy has it: the other release's when it has none of its own. */
		FByteSourcePtr Trophies;
		/** What its text is drawn with. */
		FLettering Letters;
		/** Cross takes in its menus and circle cancels, as in all the western ones; in the Japanese one they are the other way round. */
		bool bCrossTakes = true;
		/** The languages the player's copies of other releases have and it has not. */
		std::vector<ELanguage> Elsewhere;
	};

	PSYPHERCORE_API EPlatform ReleasePlatform(EReleaseId Release);

	/** The name a release is shown under. */
	PSYPHERCORE_API std::string_view ReleaseName(EReleaseId Release);
	/** The one a tool's command line calls so: "ps3", "ps4", "ps4jp" or "ps4us"; the first found for an empty name, null for one that is not there. */
	PSYPHERCORE_API const FFoundRelease* FindNamed(std::span<const FFoundRelease> Releases, std::string_view Name);

	/** The languages a release's text comes in; the first is the one every copy has, under all the others. */
	PSYPHERCORE_API std::span<const ELanguage> ReleaseLanguages(EReleaseId Release);
	inline ELanguage FirstLanguage(EReleaseId Release) { return ReleaseLanguages(Release).front(); }
	/** Those the player's copy of it has whole. */
	PSYPHERCORE_API std::vector<ELanguage> FoundLanguages(const FFoundRelease& Release);
	/** The one the player wants: their choice, or while they have made none the computer's own ("de-AT"); English where the game has
	 * never had it. */
	PSYPHERCORE_API ELanguage WantedLanguage(std::optional<ELanguage> Chosen, std::string_view Computers);
	/** The one it is played in: the one wanted, or its first where the copy has not got that. */
	PSYPHERCORE_API ELanguage LanguageToPlay(const FFoundRelease& Release, std::optional<ELanguage> Chosen, std::string_view Computers);
	/** The player's copies in the order they are to be tried in: those with the language wanted, then the PS4's, the later. */
	PSYPHERCORE_API std::vector<const FFoundRelease*> OrderToPlay(std::span<const FFoundRelease> Releases, ELanguage Wanted);

	/**
	 * Finds the supported releases under a folder, at any depth, whatever form the player keeps them in (a PS3 game's
	 * folder or disc image, a PS4 game's packages or their unpacked folders): each archive by its table of contents, the same
	 * in every copy. A release is found once its first language's archives of every set are there, and its program where the letters
	 * it draws with are read from that. One entry per release, in the
	 * releases' order; of several copies of an archive, the first by path.
	 */
	PSYPHERCORE_API std::vector<FFoundRelease> FindReleases(const std::filesystem::path& GamesFolder);

	/** What a look through a folder found: the releases, and a sentence for each thing that looks like a game and is none
	 * Psypher can play (a package it cannot open, another release's archive, a release that is not whole). */
	struct FGameSearch
	{
		std::vector<FFoundRelease> Releases;
		std::vector<std::string> Remarks;
	};
	PSYPHERCORE_API FGameSearch SearchGames(const std::filesystem::path& GamesFolder, std::span<const FGivenFile> Given = {});

	/** A found archive opened. */
	PSYPHERCORE_API TResult<Cri::FCpkArchive> OpenArchive(const FFoundArchive& Archive);
}
