#include "Platforms/PlayStation4/GpuTiling.h"

#include <catch_amalgamated.hpp>

#include <numeric>

using namespace Psypher;
using namespace Psypher::PlayStation4;

TEST_CASE("Thin 1D places each element by its micro tile and the interleaved bits of its place there", "[PlayStation4][Tiling]")
{
	// Ten elements across in a pitch of sixteen (two micro tiles), three down (one row of tiles); each tiled byte holds
	// its own offset, so an untiled element shows where the layout kept it.
	const FTiledSurface Surface{ETileMode::Thin1d, 1, 10, 3, 16};
	REQUIRE(TiledSize(Surface) == 2 * 64);
	std::vector<uint8> Tiled(TiledSize(Surface));
	std::iota(Tiled.begin(), Tiled.end(), uint8{0});

	const TResult<std::vector<uint8>> Rows = Untile(Surface, Tiled);
	REQUIRE(Rows);
	REQUIRE(Rows->size() == 30);
	const auto At = [&](uint32 X, uint32 Y) { return (*Rows)[Y * 10 + X]; };
	CHECK(At(0, 0) == 0);
	CHECK(At(1, 0) == 1);
	CHECK(At(0, 1) == 2);
	CHECK(At(2, 0) == 4);
	CHECK(At(0, 2) == 8);
	CHECK(At(7, 0) == 1 + 4 + 16);
	CHECK(At(5, 2) == 1 + 8 + 16);
	CHECK(At(8, 0) == 64);
	CHECK(At(9, 2) == 64 + 1 + 8);
}

TEST_CASE("Thin 1D moves whole elements, whatever their size", "[PlayStation4][Tiling]")
{
	const FTiledSurface Surface{ETileMode::Thin1d, 16, 8, 8, 8};
	std::vector<uint8> Tiled(TiledSize(Surface));
	for (std::size_t Index = 0; Index < Tiled.size(); ++Index)
	{
		Tiled[Index] = static_cast<uint8>(Index / 16);
	}
	const TResult<std::vector<uint8>> Rows = Untile(Surface, Tiled);
	REQUIRE(Rows);
	// The element at x 3, y 5 is the 39th of its tile, all sixteen of its bytes.
	for (std::size_t Byte = 0; Byte < 16; ++Byte)
	{
		CHECK((*Rows)[(5 * 8 + 3) * 16 + Byte] == 39);
	}
}

TEST_CASE("A tiled surface shorter than its layout is refused", "[PlayStation4][Tiling]")
{
	const FTiledSurface Surface{ETileMode::Thin1d, 8, 4, 4, 4};
	CHECK(TiledSize(Surface) == 64 * 8);
	CHECK_FALSE(Untile(Surface, std::vector<uint8>(64 * 8 - 1)));
	CHECK_FALSE(Untile(FTiledSurface{ETileMode::Thin1d, 8, 9, 4, 8}, std::vector<uint8>(4096)));
}
