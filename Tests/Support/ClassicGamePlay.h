#pragma once

#include "Games/ClassicGame.h"
#include "Games/GameSaves.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Support/GameFiles.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <filesystem>
#include <random>
#include <string>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>
#include <variant>

namespace Psypher::Tests
{
	/** A folder of the test's own for the saved games, gone with it. */
	struct FSavesFolder
	{
		FSavesFolder() { std::filesystem::remove_all(Path); }
		~FSavesFolder() { std::filesystem::remove_all(Path); }
		/** One of its own: other tests run beside this one. */
		std::filesystem::path Path = std::filesystem::temp_directory_path() / ("PsypherTests-ClassicGame-" + std::to_string(std::random_device()()));
	};

	/** The Classic game as it is played from Alice's room on, with a pad of the test's. */
	struct FClassicPlayed
	{
		FSavesFolder Folder;
		FGameSaves Saves{Folder.Path};
		FGameFiles Files;
		std::unique_ptr<FClassicGame> Game;
		FPadState Pad;
		std::size_t Drawn = 0;
		/** What the last step drew. */
		Presentation::FDisplayFrame Frame;

		static FGameFiles Open(EReleaseId Id)
		{
			const std::optional<FFoundRelease> Release = FindTestRelease(Id);
			if (!Release) { SkipTest("release not found in Games/"); }
			TResult<FGameFiles> Files = FGameFiles::Open(*Release, FirstLanguage(Id));
			REQUIRE(Files);
			REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
			return std::move(*Files);
		}

		explicit FClassicPlayed(EReleaseId Id, const FPortOptions& Port = {}) : Files(Open(Id))
		{
			FGameOptions Options;
			Options.Port = Port;
			Options.Port.CrossTakes = true;
			REQUIRE_FALSE(Saves.KeepOptions(Options));
			TResult<std::unique_ptr<FClassicGame>> Made = FClassicGame::Load(Files, Saves, true);
			INFO((Made ? "" : Made.Error().Message));
			REQUIRE(Made);
			Game = std::move(*Made);
		}

		void Enter(bool bSign)
		{
			const std::optional<FError> Failed = Game->OpenRoom(Files, bSign);
			INFO((Failed ? Failed->Message : ""));
			REQUIRE_FALSE(Failed);
		}

		void Step()
		{
			const std::optional<FError> Failed = Game->GoOn(Files);
			INFO((Failed ? Failed->Message : ""));
			REQUIRE_FALSE(Failed);
			Frame = Game->Step(Pad);
			Drawn = 0;
			for (const Presentation::FDisplayView& View : Frame.Views()) { Drawn += View.Items.size(); }
		}

		/** How many sprites a view of the last step shows, and whether all its words are white. */
		std::size_t Sprites(uint32 View) const
		{
			return static_cast<std::size_t>(std::ranges::count_if(Frame.Views()[View].Items,
				[](const Presentation::FDisplayItem& Item) { return std::holds_alternative<Presentation::FSpriteDrawItem>(Item); }));
		}
		bool IsWhite(uint32 View) const
		{
			bool bWords = false, bWhite = true;
			for (const Presentation::FDisplayItem& Item : Frame.Views()[View].Items)
			{
				const auto* const Words = std::get_if<Presentation::FTextDrawItem>(&Item);
				if (Words == nullptr) { continue; }
				for (const Presentation::FTextGlyph& Letter : Words->Glyphs)
				{
					bWords = true;
					bWhite = bWhite && Letter.Colour[0] == 255 && Letter.Colour[1] == 255 && Letter.Colour[2] == 255;
				}
			}
			return bWords && bWhite;
		}

		/** Steps until something is so: how many, or -1 when it never is. */
		int32 Until(const std::function<bool()>& bSo, int32 Most = 3000)
		{
			for (int32 Steps = 0; Steps < Most; ++Steps)
			{
				if (bSo()) { return Steps; }
				Step();
			}
			return -1;
		}

		void Press(EPadButton Button)
		{
			Pad.Hold(Button);
			Step();
			Pad.Hold(Button, false);
			Step();
		}

		/** The title until its menu can be chosen from. */
		void OpenMenu()
		{
			Game->OpenTitle();
			ToMenu();
		}
		void ToMenu()
		{
			for (int32 Each = 0; Each < 5; ++Each) { Step(); }
			// The sign goes by a button, and so does the picture after it.
			Press(EPadButton::Cross);
			for (int32 Each = 0; Each < 5; ++Each) { Step(); }
			Press(EPadButton::Options);
			REQUIRE(0 <= Until([&] { return Game->Title()->CanChoose(); }, 200));
		}
		/** One of its items taken; and the list some of them open. */
		void Take(Presentation::FClassicTitle::EItem Item)
		{
			for (int32 Presses = 0; Presses < 6 && Game->Title()->Chosen() < Item; ++Presses) { Press(EPadButton::Down); }
			for (int32 Presses = 0; Presses < 6 && Item < Game->Title()->Chosen(); ++Presses) { Press(EPadButton::Up); }
			REQUIRE(Game->Title()->Chosen() == Item);
			Press(EPadButton::Cross);
		}
		const Presentation::FClassicSavesWindow& ToList(Presentation::FClassicTitle::EItem Item)
		{
			Take(Item);
			REQUIRE(0 <= Until([&] { return Game->Loading() != nullptr; }, 200));
			return *Game->Loading();
		}

		const Simulation::FClassicActor* Find(std::string_view Name) const
		{
			const Simulation::FClassicWorld* const World = Game->Stage().World();
			return World != nullptr ? World->Find(Name) : nullptr;
		}
		const Simulation::FClassicActor* Alice() const { return Find("player"); }
		bool Does(uint8 What) const { return Alice() != nullptr && Alice()->State() == What; }
		const Presentation::FClassicWindows& Windows() const { return Game->Interface(); }
		/** A question is up that stands on yes. */
		bool AsksYes() const { return Windows().Question() != nullptr && Windows().Question()->Chosen() == Presentation::FClassicYesNo::EChoice::Yes; }
	};
}
