#include "Formats/BlockPixels.h"
#include "Formats/PictureOpacity.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <memory>
#include <utility>
#include <vector>

using namespace Psypher;

TEST_CASE("An element of a picture is known to be opaque in each of its formats", "[Formats]")
{
	using FElement = std::pair<ETextureFormat, std::vector<uint8>>;
	const std::vector<uint8> Colours{0xFF, 0xFF, 0, 0, 0xE4, 0xE4, 0xE4, 0xE4};
	const auto WithAlpha = [&Colours](std::vector<uint8> Alpha)
	{
		Alpha.insert(Alpha.end(), Colours.begin(), Colours.end());
		return Alpha;
	};
	for (const auto& [Format, Bytes] : {FElement{ETextureFormat::Rgba8, {1, 2, 3, 0xFF}}, FElement{ETextureFormat::Bc1, Colours},
		// Its first colour not the greater, but no pixel the clear one.
		FElement{ETextureFormat::Bc1, {0, 0, 0xFF, 0xFF, 0xA4, 0xA4, 0xA4, 0xA4}},
		FElement{ETextureFormat::Bc2, WithAlpha({0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF})},
		FElement{ETextureFormat::Bc3, WithAlpha({0xFF, 0, 0, 0, 0, 0, 0, 0})}, FElement{ETextureFormat::Bc3, WithAlpha({0xFF, 0xFF, 1, 0, 0, 0, 0, 0})},
		// None and the whole beside the four between: every pixel takes the whole.
		FElement{ETextureFormat::Bc3, WithAlpha({0, 1, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF})}})
	{
		CAPTURE(static_cast<int32>(Format));
		CHECK(IsElementOpaque(Format, Bytes));
	}
	for (const auto& [Format, Bytes] : {FElement{ETextureFormat::Rgba8, {1, 2, 3, 0xFE}}, FElement{ETextureFormat::Bc1, {0, 0, 0xFF, 0xFF, 0xA4, 0xA4, 0xE4, 0xA4}},
		FElement{ETextureFormat::Bc2, WithAlpha({0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xEF, 0xFF})},
		FElement{ETextureFormat::Bc3, WithAlpha({0xFE, 0, 0, 0, 0, 0, 0, 0})}, FElement{ETextureFormat::Bc3, WithAlpha({0xFF, 0, 1, 0, 0, 0, 0, 0})},
		FElement{ETextureFormat::Bc3, WithAlpha({0xFF, 0xFF, 6, 0, 0, 0, 0, 0})}})
	{
		CAPTURE(static_cast<int32>(Format));
		CHECK_FALSE(IsElementOpaque(Format, Bytes));
	}
}

TEST_CASE("Where a picture is opaque is known by its squares, around its edges too", "[Formats]")
{
	// One pixel of 40 by 32 lets something through.
	FTexture Picture;
	Picture.Format = ETextureFormat::Rgba8;
	Picture.Width = 40;
	Picture.Height = 32;
	Picture.Levels = {std::vector<uint8>(std::size_t{40} * 32 * 4, uint8{0xFF})};
	CHECK(FPictureOpacity(Picture).IsOpaque({-3.0f, 0.0f, 3.0f, 1.0f}));
	Picture.Levels[0][(5 * 40 + 38) * 4 + 3] = 0x80;
	const FPictureOpacity Opacity(Picture);
	CHECK(Opacity.IsOpaque({0.1f, 0.0f, 0.7f, 0.9f}));
	CHECK(Opacity.IsOpaque({0.1f, 0.6f, 1.0f, 0.9f}));
	CHECK_FALSE(Opacity.IsOpaque({0.1f, 0.1f, 1.0f, 0.4f}));
	// It is known by squares of four pixels, and a pixel further is read as well; past an edge comes the other.
	CHECK(Opacity.IsOpaque({0.1f, 0.1f, 0.87f, 0.4f}));
	CHECK_FALSE(Opacity.IsOpaque({0.1f, 0.1f, 0.89f, 0.4f}));
	CHECK_FALSE(Opacity.IsOpaque({0.0f, 0.1f, 0.5f, 0.4f}));
	CHECK_FALSE(Opacity.IsOpaque({1.5f, 0.1f, 1.9f, 0.4f}));
	CHECK(Opacity.IsOpaque({1.1f, 0.1f, 1.5f, 0.4f}));
	CHECK_FALSE(Opacity.IsOpaque({0.1f, 0.1f, 1.0e9f, 0.4f}));

	// The player's own picture in its place counts; and one without anything to it is not opaque.
	FTexture Own;
	Own.Format = ETextureFormat::Rgba8;
	Own.Width = Own.Height = 1;
	Own.Levels = {{1, 2, 3, 0xFF}};
	Picture.Instead = std::make_shared<const FTexture>(Own);
	CHECK(FPictureOpacity(Picture).IsOpaque({0.0f, 0.0f, 1.0f, 1.0f}));
	CHECK_FALSE(FPictureOpacity(FTexture()).IsOpaque({0.0f, 0.0f, 1.0f, 1.0f}));
}
