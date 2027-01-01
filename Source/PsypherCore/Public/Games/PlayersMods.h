#pragma once

#include "Games/GameLibrary.h"
#include "Games/Mods.h"
#include "Simulation/Interface/GameMods.h"

#include <array>
#include <atomic>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace Psypher
{
	/** The mods in the player's folder, which outlast the game they are played in; and the exports, on a thread of their own. */
	class FPlayersMods final : public IGameMods
	{
	public:
		/** What cannot be read of a mod, or written of an export, is told. */
		PSYPHERCORE_API FPlayersMods(std::filesystem::path InMods, std::filesystem::path InExports, FModFiles::FReport InReport = {});
		/** An export that runs ends. */
		PSYPHERCORE_API ~FPlayersMods() override;

		/** The files of those switched on, for a game of this release in this language; the exports are that release's from now on. */
		PSYPHERCORE_API std::shared_ptr<const FModFiles> Open(const FFoundRelease& Release, ELanguage Language, const FPortOptions& Options);

		PSYPHERCORE_API void Look() override;
		PSYPHERCORE_API std::vector<std::string> Names() const override;
		PSYPHERCORE_API bool Changes(const FPortOptions& Options) const override;
		PSYPHERCORE_API EAddedMod Add(const FGivenFile& Zip) override;
		PSYPHERCORE_API bool Delete(const std::string& Name) override;
		PSYPHERCORE_API bool Export(EExport What) override;
		PSYPHERCORE_API void StopExport() override;
		PSYPHERCORE_API FExportState State(EExport What) const override;

	private:
		/** One export, as its thread tells of it. */
		struct FWork
		{
			std::atomic<FExportState::EStage> Stage{FExportState::EStage::Idle};
			std::atomic<int32> Share{0};
		};

		/** Those of them that are switched on. */
		std::vector<FMod> On(const FPortOptions& Options) const;

		std::filesystem::path ModsFolder, ExportsFolder;
		FModFiles::FReport Report;
		std::vector<FMod> There;
		/** Those the game was opened with. */
		std::vector<FMod> Opened;
		std::optional<FFoundRelease> Release;
		std::array<FWork, static_cast<std::size_t>(EExport::Count)> Works;
		std::atomic<bool> bStops{false};
		std::thread Worker;
	};
}
