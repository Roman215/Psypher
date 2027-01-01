#pragma once

#include "Formats/MessageSheet.h"
#include "Games/RefinedStageScene.h"
#include "Support/GameFiles.h"
#include "Support/InterfaceTexts.h"
#include "Support/TipsTold.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <functional>
#include <optional>

namespace Psypher::Tests
{
	/** A stage played by taps of the pad, until what is waited for has come. */
	struct FPlay
	{
		EReleaseId Release;
		std::unique_ptr<FRefinedStageScene> Scene;
		/** The items' names, and the game's own lines. */
		std::vector<std::string> ItemNames, Lines;
		Presentation::FDisplayFrame Frame;

		/** A rest stage with Gwendolyn in it at a place across: a merchant stands there, an item box behind him, and the
		 * travelling restaurant's bell hangs before them. */
		static FPlay AtRest(const FFoundRelease& Found, EReleaseId Release, float X)
		{
			FStageRound Round;
			Round.Character = PlayerCharacter::Gwendolyn;
			Round.Number = 2;
			return On(Found, Release, "Round/GWE/2_Elrit.orb", "MAPSTAGE00", Round, std::array{X, 240.0f});
		}

		/** A round's stage with the round's character on it at a place (none: at its left end). */
		static FPlay On(const FFoundRelease& Found, EReleaseId Release, std::string_view RoundFile, std::string_view Stage,
			const FStageRound& Round, std::optional<std::array<float, 2>> Place = {})
		{
			auto Files = FGameFiles::Open(Found, ELanguage::English);
			REQUIRE(Files);
			REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
			const EPlatform Platform = ReleasePlatform(Release);
			const auto Sheet = [&](std::string_view Path)
			{
				const auto File = Files->Read(Path);
				REQUIRE(File);
				auto Read = ReadMessageSheet(*File, Platform);
				REQUIRE(Read);
				return std::move(Read->Messages);
			};
			FPlay Play{Release, {}, Sheet("msgsheet/ItemList.fms"), Sheet("msgsheet/SystemMsg.fms"), {}};
			auto Loaded = FRefinedStageScene::LoadMapStage(*Files, Platform, RoundFile, Stage, Round);
			REQUIRE(Loaded);
			Play.Scene = std::move(*Loaded);
			const FStageCameraBounds& Bounds = Play.Scene->Layout().Bounds;
			const std::array<float, 2> At = Place.value_or(std::array{Bounds.Left + 300.0f, Bounds.Bottom});
			REQUIRE_FALSE(Play.Scene->AddPlayer(*Files, Platform, Round.Character, At[0], At[1], 1.0f));
			TellEveryTip(Play.Player());
			Play.Run(1);
			return Play;
		}

		FRefinedPlayer& Player() const { return *Scene->Player(); }
		const FStageScreens& Screens() const { return Scene->Objects()->Objects().Screens; }

		void Run(int32 Frames, std::initializer_list<ELogicalInput> Inputs = {})
		{
			FLogicalInputs::FHeld Held;
			for (const ELogicalInput Input : Inputs)
			{
				Held.set(static_cast<std::size_t>(Input));
			}
			for (int32 Tick = 0; Tick < Frames; ++Tick)
			{
				Frame = Scene->Tick({}, Held);
			}
		}
		/** The button, then the frames a screen takes to answer it whole. */
		void Tap(ELogicalInput Input)
		{
			Run(1, {Input});
			Run(40);
		}
		bool Until(const std::function<bool()>& Come, std::optional<ELogicalInput> Tapped = {})
		{
			for (int32 Tries = 0; Tries < 20 && !Come(); ++Tries)
			{
				if (Tapped)
				{
					Run(1, {*Tapped});
				}
				Run(40);
			}
			return Come();
		}

		std::size_t Shown(int32 View, std::string_view Words, EGameFont Font) const { return CountTexts(Frame, View, Words, Font, Release); }
		/** How often an item's name stands in a view. */
		std::size_t Named(int32 View, int32 Item, EGameFont Font = EGameFont::A) const
		{
			return Shown(View, ItemNames[static_cast<std::size_t>(Item)], Font);
		}
	};
}
