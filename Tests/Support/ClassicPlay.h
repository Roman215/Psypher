#pragma once

#include "Games/ClassicArt.h"
#include "Games/GameFiles.h"
#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Support/XorShift32.h"

#include <catch_amalgamated.hpp>

#include <charconv>
#include <cstdio>
#include <functional>
#include <sstream>

/** What the tests that play Classic's players as the oracle does share: the ground, the scripts, the art, the line told. */
namespace Psypher::Tests
{
	using namespace Psypher::Simulation;

	/** A ground without end, flat, a thousand down unless told. */
	inline FClassicArea FlatGround(float Height = 1000.0f)
	{
		FClassicArea Area;
		Area.Width = 100000.0f;
		Area.Height = 2000.0f;
		Area.Lanes.resize(1);
		Area.Lanes[0].Flags = AreaLaneFlags::Ground;
		FAreaFloor Floor;
		Floor.From = {0.0f, Height};
		Floor.To = {100000.0f, Height};
		Area.Lanes[0].Floors = {Floor};
		return Area;
	}

	/** Pads by chance, each held for some steps: ways, the strike tapped, pressed again and again or held, the jump, the stone. */
	inline std::vector<FPadState> Chance(uint32 Seed, std::size_t Count)
	{
		FXorShift32 Draw(Seed);
		std::vector<FPadState> Steps;
		while (Steps.size() < Count)
		{
			const uint32 Value = Draw.Next();
			const uint32 Length = 1 + (Value & ((Value >> 5 & 3) != 0 ? 31 : 3));
			const uint32 Across = Value >> 8 & 7, Down = Value >> 12 & 7, Button = Value >> 16 & 15;
			const bool bAgain = (Value >> 20 & 3) == 0;
			for (uint32 Step = 0; Step < Length; ++Step)
			{
				FPadState Pad;
				const auto Hold = [&Pad](EPadButton Which, bool bIt) { if (bIt) { Pad.Buttons.set(static_cast<std::size_t>(Which)); } };
				Hold(EPadButton::Right, 3 <= Across && Across <= 5);
				Hold(EPadButton::Left, 6 <= Across);
				Hold(EPadButton::Up, Down == 0);
				Hold(EPadButton::Down, Down == 1 || Down == 2);
				const bool bPressed = !bAgain || Step % 6 < 2;
				Hold(EPadButton::Square, bPressed && (Button < 3 || Button == 7));
				Hold(EPadButton::Cross, bPressed && 3 <= Button && Button != 6 && Button <= 7);
				Hold(EPadButton::R1, bPressed && Button == 6);
				Hold(EPadButton::L1, bPressed && Button == 8);
				Steps.push_back(Pad);
			}
		}
		Steps.resize(Count);
		return Steps;
	}

	/**
	 * "60 10:R 5:R+X": nothing held for sixty steps, then right for ten, then both for five; "#7:900": nine hundred steps
	 * by chance, from 7 on.
	 */
	inline std::vector<FPadState> Script(const std::string& Text)
	{
		if (Text.starts_with('#'))
		{
			const std::size_t Colon = Text.find(':');
			return Chance(static_cast<uint32>(std::stoul(Text.substr(1, Colon - 1))), std::stoul(Text.substr(Colon + 1)));
		}
		static const std::pair<std::string_view, EPadButton> Names[] = {{"U", EPadButton::Up}, {"D", EPadButton::Down}, {"L", EPadButton::Left},
			{"R", EPadButton::Right}, {"T", EPadButton::Triangle}, {"O", EPadButton::Circle}, {"X", EPadButton::Cross}, {"S", EPadButton::Square},
			{"L1", EPadButton::L1}, {"R1", EPadButton::R1}, {"L2", EPadButton::L2}, {"R2", EPadButton::R2}};
		std::vector<FPadState> Steps;
		std::istringstream Parts(Text);
		for (std::string Part; Parts >> Part;)
		{
			const std::size_t Colon = Part.find(':');
			FPadState Pad;
			if (Colon != std::string::npos)
			{
				std::istringstream Held(Part.substr(Colon + 1));
				for (std::string One; std::getline(Held, One, '+');)
				{
					const auto Found = std::find_if(std::begin(Names), std::end(Names), [&](const auto& Each) { return Each.first == One; });
					REQUIRE(Found != std::end(Names));
					Pad.Buttons.set(static_cast<std::size_t>(Found->second));
				}
			}
			int32 Times = 0;
			std::from_chars(Part.data(), Part.data() + Part.size(), Times);
			Steps.insert(Steps.end(), static_cast<std::size_t>(Times), Pad);
		}
		return Steps;
	}

	/** The Classic game's drawings of the release, without their pictures, for as long as it lives. */
	struct FClassicArtOf
	{
		std::optional<FGameFiles> Files;
		FSceneAnimations Sets;

		explicit FClassicArtOf(const FFoundRelease& Release)
		{
			TResult<FGameFiles> Opened = FGameFiles::Open(Release, ReleaseLanguages(Release.Release).front());
			REQUIRE(Opened);
			Files.emplace(std::move(*Opened));
			REQUIRE_FALSE(Files->BindMode(EArchiveSet::Classic));
		}

		std::function<FClassicArt(const FClassicArtFiles&)> Find()
		{
			return [this](const FClassicArtFiles& Asked)
			{
				const auto Set = Sets.Load(*Files, ClassicArtFile(Asked.Animations));
				REQUIRE(Set);
				return FClassicArt{*Set, 1};
			};
		}
	};

	/** Words of the options: "1a8=0 1d0=4". */
	/** The options' words as the oracle's runs have them (the ring of spells on the touch pad, which no script presses), then these. */
	inline void SetWords(FClassicFlags& Flags, const std::string& Words)
	{
		constexpr int32 RingWord = ClassicWord::FirstButton + 5, TouchPad = 8;
		Flags.SetWord(RingWord, TouchPad);
		std::istringstream Parts(Words);
		for (std::string Part; Parts >> Part;)
		{
			Flags.SetWord(std::stoi(Part, nullptr, 16), std::stoi(Part.substr(Part.find('=') + 1)));
		}
	}

	/** The Classic game's world as the oracle has it: the flat ground without end. */
	inline void PlayOnFlatGround(FClassicWorld& World, std::function<FClassicArt(const FClassicArtFiles&)> FindArt, float Height = 1000.0f)
	{
		World.Floors = FClassicFloors(FlatGround(Height));
		World.Width = 100000.0f;
		World.GroundLayer = 0x20;
		World.Random = FLibraryRand(ELibraryRand::Wide);
		World.FindArt = std::move(FindArt);
	}

	using FMakesPlayer = std::unique_ptr<FClassicPlayer> (*)(FClassicWorld& World, FClassicPad& Pad, const FClassicFlags& Flags);

	/** One of Classic's players by the name the oracle's cases have for her (none: Gwendolyn). */
	inline FMakesPlayer MakerOf(std::string_view Who)
	{
		return Who == "cornelius" ? MakeClassicCornelius : Who == "oswald" ? MakeClassicOswald
			: Who == "velvet" ? MakeClassicVelvet : Who == "mercedes" ? MakeClassicMercedes : MakeClassicGwendolyn;
	}

	/** A player as the oracle's runs have her: luck is far from her blows, and what she drew of it as she was made is not missed. */
	inline FClassicPlayer& AddPlayer(FClassicWorld& World, FClassicPad& Pad, const FClassicFlags& Flags, FMakesPlayer Make = MakeClassicGwendolyn)
	{
		constexpr int32 FarOff = 19;
		const FMersenneTwister Kept = World.Luck;
		auto& Made = static_cast<FClassicPlayer&>(World.Add(Make(World, Pad, Flags)));
		World.Luck = Kept;
		Made.SetLuck(FarOff);
		return Made;
	}

	/** What the comparison with the original goes by. */
	inline std::string TellPlayer(const FClassicPlayer& Who)
	{
		char Text[256];
		std::snprintf(Text, sizeof(Text), "x=%.9g y=%.9g dx=%.9g dy=%.9g side=%g anim=%d state=%d pow=%.9g spent=%d stands=%d",
			Who.Place[0], Who.Place[1], Who.Speed[0], Who.Speed[1], Who.Side, Who.Animation(), Who.State(),
			Who.HasShots() ? static_cast<float>(Who.PowToShow().Left) : Who.Pow(), Who.PowToShow().bSpent, Who.bStands);
		return Text;
	}
}
