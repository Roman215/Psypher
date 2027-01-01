#pragma once

#include "Games/GameSaves.h"
#include "Simulation/Interface/SavesScreen.h"
#include "Simulation/Interface/TitleScreen.h"
#include "Support/RoundWalk.h"

#include <filesystem>
#include <string>

namespace Psypher::Tests
{
	/** A folder for saved games, empty, and gone with it. */
	struct FSavesFolder
	{
		explicit FSavesFolder(const std::string& Name)
			: Path(std::filesystem::temp_directory_path() / ("PsypherTests-" + Name)) { std::filesystem::remove_all(Path); }
		~FSavesFolder() { std::filesystem::remove_all(Path); }
		std::filesystem::path Path;
	};

	/** The title opened over saved games. */
	inline FRoundWalk AtTitle(const FFoundRelease& Found, FGameSaves& Saves, bool bHeard = false, ELanguage Language = ELanguage::English)
	{
		auto Opened = FGameFiles::Open(Found, Language);
		REQUIRE(Opened);
		FRoundWalk Walk{std::make_unique<FGameFiles>(std::move(*Opened)), ReleasePlatform(Found.Release), {}, {}, true};
		REQUIRE_FALSE(Walk.Files->BindMode(EArchiveSet::Refined));
		auto Loaded = FRefinedStageScene::LoadTitle(*Walk.Files, Walk.Platform, {}, Saves, bHeard);
		INFO((Loaded ? std::string() : Loaded.Error().Message));
		REQUIRE(Loaded);
		Walk.Scene = std::move(*Loaded);
		return Walk;
	}

	inline const FTitleScreen& Title(const FRoundWalk& Walk) { return *Walk.Screens().Title; }

	/** The picture passed over and left: the menu stands. */
	inline void ToMenu(FRoundWalk& Walk)
	{
		Walk.Run(20);
		Walk.Run(3, {ELogicalInput::MenuConfirm});
		CHECK(Title(Walk).Items().empty());
		Walk.Run(5);
		Walk.Run(1, {ELogicalInput::MenuSquare});
		REQUIRE(Walk.Until([&] { return !Title(Walk).Items().empty(); }, 60));
		Walk.Run(2);
	}

	/** An item of its menu taken. */
	inline void Take(FRoundWalk& Walk, ETitleItem Item)
	{
		for (int32 Presses = 0; Presses < 12 && Title(Walk).Items()[Title(Walk).Choice()] != Item; ++Presses)
		{
			Walk.Run(1, {Presses < 6 ? ELogicalInput::MenuDown : ELogicalInput::MenuUp});
			Walk.Run(3);
		}
		REQUIRE(Title(Walk).Items()[Title(Walk).Choice()] == Item);
		Walk.Run(1, {ELogicalInput::MenuConfirm});
		CHECK(Title(Walk).IsTaken());
	}

	/** The saves' screen up, its list to be chosen from. */
	inline const FSavesScreen& ToSaves(FRoundWalk& Walk)
	{
		REQUIRE(Walk.Until([&] { return Walk.Screens().Saves != nullptr && Walk.Screens().Saves->Chooses(); }, 200));
		return *Walk.Screens().Saves;
	}

	/** The title's first item taken, then the first of what it lists: the game saved last. */
	inline void GoOnWithLast(FRoundWalk& Walk)
	{
		Take(Walk, ETitleItem::Continue);
		CHECK(ToSaves(Walk).Kind() == FSavesScreen::EKind::Latest);
		CHECK(Walk.Screens().Saves->Choice() == 0);
		Walk.Run(1, {ELogicalInput::MenuConfirm});
	}
}
