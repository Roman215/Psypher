#pragma once

#include "Foundation/Types.h"

#include <memory>
#include <string_view>
#include <vector>

namespace Psypher::Simulation
{
	class FClassicActor;
	class FClassicWorld;

	/** The ways the cast of the Classic game's stories play: most do only what a scene's keys ask. */
	enum class EClassicPart : uint8
	{
		Plain,
		Berserker,
		Blom,
		Bugbear,
		Butterfly,
		Cauldron,
		CoinBearer,
		Cornelius,
		Dragon,
		Dwarf,
		Effect,
		Egg,
		Elfaria,
		ElfHunter,
		ElfKnight,
		Figure,
		Frogger,
		Galon,
		Geist,
		Goblin,
		Gwendolyn,
		GwendolynDress,
		GwendolynSecond,
		Hindel,
		Mercedes,
		Odette,
		Onyx,
		Ordyne,
		Oswald,
		OswaldWalk,
		PhozonWell,
		PookaPair,
		PressStart,
		Ring,
		Robin,
		UnicornKnight,
		ValentineKing,
		Valkyrie,
		Velvet,
		Vendor,
		Verdo,
		Vulcan,
		Wagner,
		Warrior,
		Word,
	};

	/** The art an actor is drawn from, by the names the game first had for its files. */
	struct FClassicArtFiles
	{
		std::string_view Animations;
		std::string_view Picture;

		friend bool operator==(const FClassicArtFiles&, const FClassicArtFiles&) = default;
	};

	/** One of the cast, by the name a stage script makes it under. */
	struct FClassicCastEntry
	{
		std::string_view Name;
		EClassicPart Part = EClassicPart::Plain;
		/** Its layer over the ground's, or (when not 0) a view of its own. */
		uint8 Layer = 0;
		uint8 View = 0;
		/** Its art is drawn facing the other way. */
		bool bOtherWay = false;
		FClassicArtFiles Art;
		/** The art of the second variant a script can ask for, when it has one. */
		FClassicArtFiles SecondArt{};
	};

	/** Whether two names are the same, whatever their case. */
	bool HasClassicName(std::string_view One, std::string_view Other);
	/** One of the cast by its name, whatever its case (none: null). */
	PSYPHERCORE_API const FClassicCastEntry* FindClassicCast(std::string_view Name);
	PSYPHERCORE_API FClassicArtFiles ClassicCastArt(const FClassicCastEntry& Entry, int32 Variant);
	/** Every art one of the cast draws from: its own first, then what its way of playing takes from others. */
	PSYPHERCORE_API std::vector<FClassicArtFiles> ClassicCastArts(const FClassicCastEntry& Entry, int32 Variant);
	PSYPHERCORE_API std::unique_ptr<FClassicActor> MakeClassicActor(FClassicWorld& World, const FClassicCastEntry& Entry,
		int32 Variant);
}
