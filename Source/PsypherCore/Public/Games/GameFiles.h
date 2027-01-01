#pragma once

#include "Formats/Cri/CpkArchive.h"
#include "Formats/Texture.h"
#include "Formats/TrophyPack.h"
#include "Formats/WaveFile.h"
#include "Foundation/ByteSource.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Games/GameId.h"
#include "Games/GameLibrary.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Psypher
{
	class FModFiles;

	/** A file the bound archives hold: the archive it is read from and its entry there. */
	struct FGameFile
	{
		const Cri::FCpkArchive* Archive = nullptr;
		const Cri::FCpkEntry* Entry = nullptr;
	};

	/**
	 * The game's files as the game finds them: a release's archives bound as it binds them, the shared ones first, a
	 * mode's over them, and the mode's update over those, each set in its first language with the chosen one's archive over
	 * it. A path is looked up from the highest archive down, as the game compares paths (the letters' case and the
	 * slashes' direction ignored), and the first holding it is read.
	 */
	class FGameFiles
	{
	public:
		/** Binds the shared archives, in one of the release's languages; the player's mods take the place of files of theirs, where there
		 * are any. */
		PSYPHERCORE_API static TResult<FGameFiles> Open(const FFoundRelease& Release, ELanguage Language, std::shared_ptr<const FModFiles> Mods = nullptr);

		/** Binds a mode's archives (Classic or Refined) and its update's, where the release has the update, in place of the other mode's. */
		PSYPHERCORE_API std::optional<FError> BindMode(EArchiveSet Mode);

		/** The same release's files in the same language with a mode's archives bound, beside these. */
		PSYPHERCORE_API TResult<FGameFiles> OfMode(EArchiveSet Mode) const;

		ELanguage Language() const { return BoundLanguage; }
		/** Those the player's copies have, this release's and any other's, and this one. */
		PSYPHERCORE_API FTextLanguages Languages() const;
		/** The player's copy they are of. */
		const FFoundRelease& Copy() const { return Release; }
		EReleaseId ReleaseId() const { return Release.Release; }
		EPlatform Platform() const { return ReleasePlatform(Release.Release); }
		std::optional<EArchiveSet> Mode() const { return BoundMode; }
		/** What its text is drawn with. */
		const FLettering& Letters() const { return Release.Letters; }
		/** Its voices speak English as well, not Japanese alone. */
		bool HasEnglishVoices() const { return Has("Sound/event_us.acb"); }

		/** Where the game's own archives have a file. */
		PSYPHERCORE_API std::optional<FGameFile> Find(std::string_view Path) const;
		/** There is such a file, the game's or a mod's. */
		PSYPHERCORE_API bool Has(std::string_view Path) const;

		/** Told as something is read and as it has been, whatever becomes of it (none: nobody is). */
		std::function<void(bool)> WhileReading;

		/** A file's bytes, unpacked: a mod's in the place of the game's. */
		PSYPHERCORE_API TResult<std::vector<uint8>> Read(std::string_view Path) const;
		/** A file that is kept unpacked, to be read piece by piece. */
		PSYPHERCORE_API TResult<FByteSourcePtr> OpenStored(std::string_view Path) const;
		/** A picture file's pictures, those of the mods in the place of its own. */
		PSYPHERCORE_API TResult<std::vector<FTexture>> ReadPictures(std::string_view Path) const;
		/** A message sheet's lines, of either mode's kind, those of the mods in the place of its own; each by the number the game asks for
		 * it by, whichever release's it is. */
		PSYPHERCORE_API TResult<std::vector<std::string>> ReadMessages(std::string_view Path) const;
		/** The recordings of the mods for a sound bank's waveforms, by their places in it. */
		using FRecordings = std::vector<std::pair<uint32, std::function<std::optional<FWaveFile>()>>>;
		PSYPHERCORE_API FRecordings Recordings(std::string_view Path) const;

		/** The game's trophies, in the same language; an error when the player's copy came without their pack. */
		PSYPHERCORE_API TResult<std::vector<FTrophy>> ReadTrophies() const;

	private:
		/** An archive bound, and how high it stands: the game's own priority, the higher searched first. */
		struct FBound
		{
			int32 Priority = 0;
			std::unique_ptr<Cri::FCpkArchive> Archive;
		};

		FGameFiles(const FFoundRelease& InRelease, ELanguage InLanguage, std::shared_ptr<const FModFiles> InMods)
			: Release(InRelease), BoundLanguage(InLanguage), Mods(std::move(InMods)) {}

		std::optional<FError> BindSet(EArchiveSet Set, uint8 Update, int32 Priority, std::vector<FBound>& Into) const;
		void Index();

		FFoundRelease Release;
		ELanguage BoundLanguage = ELanguage::English;
		/** Null without any. */
		std::shared_ptr<const FModFiles> Mods;
		std::optional<EArchiveSet> BoundMode;
		std::vector<FBound> Shared;
		std::vector<FBound> ModeArchives;
		/** Each path, folded as the lookup compares it, to the file the highest archive holding it gives. */
		std::unordered_map<std::string, FGameFile> Files;
	};
}
