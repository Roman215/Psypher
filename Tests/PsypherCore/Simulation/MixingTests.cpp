#include "Simulation/Interface/MagicMix.h"
#include "Support/Outcome.h"

#include <array>
#include <catch_amalgamated.hpp>
#include <vector>

using namespace Psypher;

namespace
{
	constexpr int32 ItemCount = 846, Material = 0xF4, Heal = 0x177, FirstPotion = 0x177, LastPotion = 0x193;
	constexpr int32 Fruit = 8, Accessory = 250;

	FInventoryItem Record(int32 Item, int32 Grade = 0, int32 Points = 0)
	{
		FInventoryItem Made{Item, static_cast<int8>(Grade)};
		Made.SortDetail = static_cast<int16>(Points);
		return Made;
	}
}

TEST_CASE("A mixture becomes what the original makes of it with every item mixed into it", "[Simulation]")
{
	std::vector<int32> Mixtures = {Material};
	for (int32 Potion = FirstPotion; Potion <= LastPotion; ++Potion)
	{
		Mixtures.push_back(Potion);
	}
	Mixtures.push_back(Fruit);
	Mixtures.push_back(Accessory);
	Tests::FOutcome Results;
	for (const int32 Mixture : Mixtures)
	{
		for (int32 Item = 1; Item < ItemCount; ++Item)
		{
			Results.U32(static_cast<uint32>(Mixing::ResultOf(Item, Mixture)));
		}
	}
	CHECK(Results.Digest() == "714a50eb5391c13a");
}

TEST_CASE("An item gives a mixture the original's points by its worth, its grade and the mixture's", "[Simulation]")
{
	Tests::FOutcome Points;
	for (int32 Item = 1; Item < ItemCount; ++Item)
	{
		for (const auto& [Grade, Carried] : {std::pair{-1, 0}, std::pair{0, 0}, std::pair{0, 77}, std::pair{3, 12},
			std::pair{8, 0}})
		{
			for (const int32 MixtureGrade : {0, 2, 5, 7})
			{
				for (const int32 Made : {Item, Heal})
				{
					Points.U32(static_cast<uint32>(Mixing::PointsOf(Record(Item, Grade, Carried), Made, MixtureGrade,
						1.0f)));
				}
			}
		}
	}
	CHECK(Points.Digest() == "fcc772cd3fa12663");
}
