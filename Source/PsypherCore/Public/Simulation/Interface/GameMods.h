#pragma once

#include "Foundation/ByteSource.h"
#include "Foundation/Types.h"

#include <string>
#include <vector>

namespace Psypher
{
	struct FPortOptions;

	/** What of the game's is written out for those who make mods: its pictures (PNG), its music and its voices and other sounds
	 * (WAV), its texts, or every file as the game has it. */
	enum class EExport : uint8 { Pictures, Music, Sounds, Texts, Files, Count };

	/** How an export stands: it was not asked for, runs, is done, or could not be written. */
	struct FExportState
	{
		enum class EStage : uint8 { Idle, Runs, Done, Failed };
		EStage Stage = EStage::Idle;
		/** How much of it is there, of a hundred. */
		int32 Share = 0;

		bool operator==(const FExportState&) const = default;
	};

	/** What came of a mod that was to be added: it is there, was no zip file, or could not be written. */
	enum class EAddedMod : uint8 { Done, NoMod, Failed };

	/** The player's mods, as the screens know them, and the exports that mods are made from. */
	class IGameMods
	{
	public:
		virtual ~IGameMods() = default;
		/** Looks again for those there are. */
		virtual void Look() = 0;
		/** Their names, in the order they are asked for a file. */
		virtual std::vector<std::string> Names() const = 0;
		/** Others are switched on than the game that is played was opened with, or one of them has changed since, as far as was looked. */
		virtual bool Changes(const FPortOptions& Options) const = 0;
		/** One the player has picked, a zip file, put among them, in the place of any of its name; and one of them deleted, by its name.
		 * Whether it could be. */
		virtual EAddedMod Add(const FGivenFile& Zip) = 0;
		virtual bool Delete(const std::string& Name) = 0;

		/** Written on while the game goes on. False while another is. */
		virtual bool Export(EExport What) = 0;
		/** What is written yet stays. */
		virtual void StopExport() = 0;
		virtual FExportState State(EExport What) const = 0;
	};
}
