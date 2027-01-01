#include "Presentation/HiddenParts.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <cmath>
#include <functional>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

using namespace Psypher;
using namespace Psypher::Presentation;

namespace
{
	constexpr FTextureReference Picture{3, 0}, Unknown{4, 0};
	constexpr FNumbers4 WholeScreen{0.0f, 0.0f, 1920.0f, 1080.0f}, WholePicture{0.0f, 0.0f, 64.0f, 64.0f};

	/** A plan whose parts are laid by the screen's pixels, each told from the others by its grey rate or its blend. */
	struct FDraft
	{
		FFramePlan Plan;

		FDraft()
		{
			Plan.ScreenWidth = Plan.ShownWidth = 1920.0f;
			Plan.ScreenHeight = 1080.0f;
		}

		FPlanStep& Step(EPlanStep Kind)
		{
			FPlanStep& Made = Plan.Steps.emplace_back();
			Made.Kind = Kind;
			Made.Viewport = Made.Scissor = {0, 0, 1920, 1080};
			return Made;
		}

		static std::array<FNumbers4, 4> ByPixels()
		{
			return {FNumbers4{1.0f / 960.0f, 0.0f, 0.0f, -1.0f}, FNumbers4{0.0f, -1.0f / 540.0f, 0.0f, 1.0f}, FNumbers4{0.0f, 0.0f, 0.0f, 0.5f}, FNumbers4{0.0f, 0.0f, 0.0f, 1.0f}};
		}

		/** A part between the edges, a picture's between its own. */
		FPlannedSprite Part(float Name, const FNumbers4& At, float Alpha = 255.0f, std::optional<FTextureReference> Texture = {}, const FNumbers4& Texels = WholePicture)
		{
			FPlannedSprite Made;
			Made.FirstVertex = static_cast<uint32>(Plan.SpriteVertices.size() / FPlannedSprite::VertexNumbers);
			Made.Transform = ByPixels();
			Made.GreyRate = Name;
			Made.bTextured = Texture.has_value();
			Made.Texture = Texture.value_or(FTextureReference());
			Made.InverseTextureSize = {1.0f / 64.0f, 1.0f / 64.0f};
			const auto Vertex = [&](float Across, float Down)
			{
				Plan.SpriteVertices.push_back({std::lerp(At[0], At[2], Across), std::lerp(At[1], At[3], Down), 0.0f, 0.0f});
				Plan.SpriteVertices.push_back({});
				Plan.SpriteVertices.insert(Plan.SpriteVertices.end(), 4, FNumbers4{255.0f, 255.0f, 255.0f, Alpha});
				Plan.SpriteVertices.push_back({std::lerp(Texels[0], Texels[2], Across), std::lerp(Texels[1], Texels[3], Down), 0.0f, 0.0f});
			};
			Vertex(0.5f, 0.5f);
			for (const auto& [Across, Down] : {std::pair{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}, {0.0f, 0.0f}}) { Vertex(Across, Down); }
			return Made;
		}

		FPlannedMesh Triangle(const FNumbers4& At)
		{
			FPlannedMesh Made;
			Made.FirstVertex = static_cast<uint32>(Plan.MeshVertices.size() / FPlannedMesh::VertexNumbers);
			Made.VertexCount = 3;
			Made.Transform = ByPixels();
			for (const auto& [X, Y] : {std::pair{At[0], At[1]}, {At[2], At[1]}, {At[2], At[3]}}) { Plan.MeshVertices.insert(Plan.MeshVertices.end(), {{X, Y, 0.0f, 0.0f}, {}, {}}); }
			return Made;
		}

		/** The names of the sprites' parts left, and how many meshes. */
		std::vector<float> Left(const FPictureOpacity& Opacity)
		{
			LeaveOutHidden(Plan, [&Opacity](const FTextureReference& Reference) { return Reference == Picture ? &Opacity : nullptr; });
			std::vector<float> Names;
			for (const FPlanStep& Each : Plan.Steps)
			{
				for (const FPlannedSprite& Sprite : Each.Sprites) { Names.push_back(Sprite.GreyRate); }
				Names.insert(Names.end(), Each.Meshes.size(), -1.0f);
			}
			return Names;
		}
	};

	/** 64 by 64 pixels, the quarter at its upper right clear. */
	FPictureOpacity Holed()
	{
		FTexture Made;
		Made.Format = ETextureFormat::Rgba8;
		Made.Width = Made.Height = 64;
		Made.Levels = {std::vector<uint8>(std::size_t{64} * 64 * 4, uint8{0xFF})};
		for (std::size_t Pixel = 0; Pixel < std::size_t{32} * 64; ++Pixel)
		{
			if (32 <= Pixel % 64) { Made.Levels[0][Pixel * 4 + 3] = 0; }
		}
		return FPictureOpacity(Made);
	}

	/** Two parts, a triangle, and what lies over them. */
	FDraft Under(const std::function<void(FDraft&, std::vector<FPlannedSprite>&)>& Cover)
	{
		FDraft Draft;
		const FPlannedSprite One = Draft.Part(1.0f, {100.0f, 100.0f, 300.0f, 300.0f}), Two = Draft.Part(2.0f, {1500.0f, 100.0f, 1950.0f, 400.0f});
		Draft.Step(EPlanStep::Sprites).Sprites = {One, Two};
		const FPlannedMesh Mesh = Draft.Triangle({200.0f, 800.0f, 700.0f, 1000.0f});
		Draft.Step(EPlanStep::Meshes).Meshes = {Mesh};
		std::vector<FPlannedSprite> Parts;
		Cover(Draft, Parts);
		Draft.Step(EPlanStep::Sprites).Sprites = std::move(Parts);
		return Draft;
	}
}

TEST_CASE("What a later sprite hides altogether is left out of a frame", "[Presentation]")
{
	const FPictureOpacity Opacity = Holed();
	const auto LeftUnder = [&](const std::function<void(FPlannedSprite&)>& Change, const FNumbers4& At = WholeScreen, float Alpha = 255.0f)
	{
		return Under([&](FDraft& Draft, std::vector<FPlannedSprite>& Parts)
		{
			FPlannedSprite Cover = Draft.Part(9.0f, At, Alpha);
			Change(Cover);
			Parts.push_back(Cover);
		}).Left(Opacity);
	};
	const auto AsItIs = [](FPlannedSprite&) {};
	const std::vector<float> All{1.0f, 2.0f, -1.0f, 9.0f};
	CHECK(LeftUnder(AsItIs) == std::vector{9.0f});
	CHECK(LeftUnder(AsItIs, {-50.0f, -50.0f, 1400.0f, 1200.0f}) == std::vector{2.0f, 9.0f});
	CHECK(LeftUnder(AsItIs, {0.0f, 0.0f, 299.0f, 1080.0f}) == All);
	// It hides nothing that is seen through, or cut, or not known to be opaque, or seen at a slant, or left out itself by a GPU, or small.
	CHECK(LeftUnder(AsItIs, WholeScreen, 254.0f) == All);
	CHECK(LeftUnder([](FPlannedSprite& Part) { Part.MaterialColour[3] = 0.5f; }) == All);
	CHECK(LeftUnder([](FPlannedSprite& Part) { Part.Blend = 1; }) == All);
	CHECK(LeftUnder([](FPlannedSprite& Part) { Part.bMasked = true; }) == All);
	CHECK(LeftUnder([](FPlannedSprite& Part) { Part.bTextured = true; Part.Texture = Unknown; }) == All);
	CHECK(LeftUnder([](FPlannedSprite& Part) { Part.Transform[3][0] = 0.0001f; }) == All);
	CHECK(LeftUnder([](FPlannedSprite& Part) { Part.Transform[2][3] = 1.5f; }) == All);
	CHECK(LeftUnder(AsItIs, {80.0f, 80.0f, 320.0f, 320.0f}) == All);

	// It may be sheared or turned.
	CHECK(LeftUnder([](FPlannedSprite& Part) { Part.Transform[0][1] = 0.0001f; }) == std::vector{9.0f});
	const auto Turned = [](FPlannedSprite& Part)
	{
		const float Half = std::sqrt(0.5f);
		Part.Transform[0] = {Half / 960.0f, -Half / 960.0f, 0.0f, 0.0f};
		Part.Transform[1] = {-Half / 540.0f, -Half / 540.0f, 0.0f, 0.0f};
	};
	CHECK(LeftUnder(Turned, {-1200.0f, -1200.0f, 1200.0f, 1200.0f}) == std::vector{9.0f});
	CHECK(LeftUnder(Turned, {-950.0f, -950.0f, 950.0f, 950.0f}) == std::vector{2.0f, 9.0f});
	CHECK(LeftUnder(Turned, {-600.0f, -600.0f, 600.0f, 600.0f}) == All);

	// Two hide between them what neither does alone, though not what shows between them; a step goes with all that was in it.
	for (const auto& [End, Names, Steps] : {std::tuple{222.5f, std::vector{8.0f, 9.0f}, std::size_t{1}}, {215.0f, std::vector{1.0f, -1.0f, 8.0f, 9.0f}, std::size_t{3}}})
	{
		FDraft Draft = Under([End](FDraft& Made, std::vector<FPlannedSprite>& Parts)
		{
			Parts = {Made.Part(8.0f, {0.0f, 0.0f, End, 1080.0f}), Made.Part(9.0f, {221.5f, 0.0f, 1920.0f, 1080.0f})};
		});
		CHECK(Draft.Left(Opacity) == Names);
		CHECK(Draft.Plan.Steps.size() == Steps);
	}
}

TEST_CASE("A picture hides what lies under it where it is opaque", "[Presentation]")
{
	const FPictureOpacity Opacity = Holed();
	const auto LeftUnder = [&](const FNumbers4& Texels)
	{
		return Under([&](FDraft& Draft, std::vector<FPlannedSprite>& Parts) { Parts = {Draft.Part(9.0f, WholeScreen, 255.0f, Picture, Texels)}; }).Left(Opacity);
	};
	CHECK(LeftUnder(WholePicture) == std::vector{2.0f, 9.0f});
	CHECK(LeftUnder({62.0f, 0.0f, 2.0f, 64.0f}) == std::vector{1.0f, 9.0f});
	// At the screen's edge a pixel reads around the picture's, where it is clear.
	CHECK(LeftUnder({64.0f, 0.0f, 0.0f, 64.0f}) == std::vector{1.0f, 2.0f, 9.0f});
	CHECK(LeftUnder({0.0f, 64.0f, 64.0f, 0.0f}) == std::vector{9.0f});
	CHECK(LeftUnder({2.0f, 2.0f, 30.0f, 62.0f}) == std::vector{9.0f});
	CHECK(LeftUnder({34.0f, 2.0f, 62.0f, 30.0f}) == std::vector{1.0f, 2.0f, -1.0f, 9.0f});
}

TEST_CASE("What is read again or drawn elsewhere is not hidden by what comes after", "[Presentation]")
{
	const FPictureOpacity Opacity = Holed();
	for (const EPlanStep Kind : {EPlanStep::Keep, EPlanStep::StageTarget, EPlanStep::FrameTarget, EPlanStep::TakeScreen, EPlanStep::GiveScreenBack, EPlanStep::TakeBlank, EPlanStep::SubtractScreen})
	{
		FDraft Draft = Under([&](FDraft& Made, std::vector<FPlannedSprite>& Parts)
		{
			Made.Step(Kind);
			Parts = {Made.Part(9.0f, WholeScreen)};
		});
		CHECK(Draft.Left(Opacity) == std::vector{1.0f, 2.0f, -1.0f, 9.0f});
		CHECK(Draft.Plan.Steps.size() == 4);
	}

	// A group goes whole with its box, and hides nothing itself.
	for (const auto& [Box, Expected] : {std::pair{FPixelBox{100, 100, 300, 300}, std::vector{9.0f}}, {FPixelBox{100, 100, 1500, 300}, std::vector{2.0f, 5.0f, 9.0f}}})
	{
		FDraft Draft = Under([&](FDraft& Made, std::vector<FPlannedSprite>& Parts)
		{
			const FPlannedSprite Inside = Made.Part(5.0f, WholeScreen);
			FPlanStep& Group = Made.Step(EPlanStep::Group);
			Group.Box = Box;
			Group.Sprites = {Inside};
			Parts = {Made.Part(9.0f, {0.0f, 0.0f, 1450.0f, 1080.0f})};
		});
		const std::vector<float> Names = Draft.Left(Opacity);
		CHECK(Names == (Expected.size() == 1 ? std::vector{2.0f, 9.0f} : Expected));
	}
}

TEST_CASE("A sprite's parts of no alpha are left out where the blend goes by it", "[Presentation]")
{
	const FPictureOpacity Opacity = Holed();
	FDraft Draft;
	std::vector<FPlannedSprite> Parts;
	for (int32 Blend = 0; Blend <= 6; ++Blend)
	{
		Parts.push_back(Draft.Part(static_cast<float>(Blend), {100.0f, 100.0f, 300.0f, 300.0f}, 0.0f));
		Parts.back().Blend = Blend;
	}
	// One of the poses it is blended of shows.
	Parts.push_back(Draft.Part(7.0f, {100.0f, 100.0f, 300.0f, 300.0f}, 0.0f));
	Parts.back().Poses = 2;
	Draft.Plan.SpriteVertices[Parts.back().FirstVertex * FPlannedSprite::VertexNumbers + 3][3] = 1.0f;
	Draft.Step(EPlanStep::Sprites).Sprites = std::move(Parts);
	CHECK(Draft.Left(Opacity) == std::vector{3.0f, 4.0f, 5.0f, 7.0f});
}
