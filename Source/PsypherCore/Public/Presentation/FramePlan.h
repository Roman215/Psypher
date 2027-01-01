#pragma once

#include "Presentation/DisplayList.h"
#include "Presentation/DrawTypes.h"
#include "Presentation/GpuState.h"
#include "Presentation/SpriteDraw.h"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace Psypher::Presentation
{
	/** Four numbers as a shader reads them. */
	using FNumbers4 = std::array<float, 4>;

	/** Whole pixels: the left and top edges, and those past the right and the bottom. */
	struct FPixelBox
	{
		int32 Left = 0, Top = 0, Right = 0, Bottom = 0;

		int32 Width() const { return Right - Left; }
		int32 Height() const { return Bottom - Top; }
		bool IsEmpty() const { return Width() <= 0 || Height() <= 0; }
		/** What both have (empty: nothing). */
		PSYPHERCORE_API FPixelBox CutTo(const FPixelBox& Other) const;

		friend bool operator==(const FPixelBox&, const FPixelBox&) = default;
	};

	/** A sprite's part ready to draw: its fan's six vertices in the plan, its shaders' features and constants. */
	struct FPlannedSprite
	{
		/** So many of the plan's numbers make a vertex: the places of poses 0 and 1, of 2 and 3, the colours of the four, the texel. */
		static constexpr std::size_t VertexNumbers = 7;
		/** It is drawn as four triangles, whose corners the shader finds in the fan. */
		static constexpr uint32 DrawnVertices = 12;

		uint32 FirstVertex = 0;
		/** Blended of one, two or four. */
		int32 Poses = 1;
		bool bTextured = false, bMasked = false, bFog = false, bColourMatrix = false, bGrey = false, bTone = false, bBilinear = false;
		/** The framework's blend mode (BlendForMode). */
		int32 Blend = 0;
		std::array<FNumbers4, 4> Transform{};
		FNumbers4 Weights{};
		FNumbers4 MaterialColour = {1.0f, 1.0f, 1.0f, 1.0f};
		std::array<float, 2> InverseTextureSize = {1.0f, 1.0f};
		FNumbers4 MaskRectangle = {0.0f, 0.0f, 1.0f, 1.0f};
		FNumbers4 FogColour{};
		std::array<FNumbers4, 3> ColourMatrix{};
		float GreyRate = 0.0f;
		std::array<FNumbers4, 16> ToneCurves{};
		FTextureReference Texture;
		FTextureReference MaskTexture;
	};

	/** A run of a text's letters on one page of its font, or a shape, or several that differ in nothing else, ready to draw: its vertices in the plan as a list of triangles,
	 * lines or points, its constants, pictures and blend. */
	struct FPlannedMesh
	{
		enum class EPrimitive : uint8
		{
			Triangles,
			Lines,
			Points,
		};
		/** So many of the plan's numbers make a vertex: its place, its colour, its texel. */
		static constexpr std::size_t VertexNumbers = 3;

		uint32 FirstVertex = 0;
		uint32 VertexCount = 0;
		EPrimitive Primitive = EPrimitive::Triangles;
		std::array<FNumbers4, 4> Transform{};
		/** A shape, else a text's letters: which rule its blend mode goes by (BlendForShape, BlendForText). */
		bool bShape = false;
		int32 Blend = 0;
		std::optional<FTextureReference> Texture;
		FSampler Sampler;
		bool bOpaqueTexture = false;
		std::array<float, 2> TexelScale = {1.0f, 1.0f};
		std::optional<FTextureReference> MaskTexture;
		FNumbers4 MaskRectangle = {0.0f, 0.0f, 1.0f, 1.0f};

		friend bool operator==(const FPlannedMesh&, const FPlannedMesh&) = default;
	};

	enum class EPlanStep : uint8
	{
		Clear,
		Sprites,
		Meshes,
		Group,
		/** A picture kept of all drawn so far. */
		Keep,
		/** What follows is drawn into a target, cleared first: the stage's, or the screen again. */
		StageTarget,
		FrameTarget,
		/** What follows is drawn into a copy of the screen; the copy is laid over the screen again. */
		TakeScreen,
		GiveScreenBack,
		/** What follows is drawn into the copy begun black; the copy's colour is taken off the screen's. */
		TakeBlank,
		SubtractScreen,
	};

	struct FPlanStep
	{
		EPlanStep Kind = EPlanStep::Sprites;
		/** In the game's screen pixels. */
		FPixelBox Viewport, Scissor;
		FNumbers4 Colour = {0.0f, 0.0f, 0.0f, 1.0f};
		std::vector<FPlannedSprite> Sprites;
		std::vector<FPlannedMesh> Meshes;
		/** A group's box in the game's screen pixels, whether its buffer starts clear (the adding blends), its alpha, blend. */
		FPixelBox Box;
		bool bAdding = false;
		uint8 Alpha = 255;
		int32 Blend = 0;
		/** The curves the screen is given back through. */
		std::optional<std::array<FNumbers4, 16>> ToneCurves;
	};

	/**
	 * A display list's frame made ready for a GPU, whichever draws it: each view's viewport and clear, each sprite's parts as the
	 * framework's draw makes them (shaders' features, constants, texture, blend, vertices from the animation's own records) and its
	 * group buffer. It owns everything it is drawn from, so the frame it came from may go.
	 */
	struct FFramePlan
	{
		/** The frame's views in order, by the sizes of the pictures it names. */
		PSYPHERCORE_API static FFramePlan Of(const FDisplayFrame& Frame, const FTextureSizes& Sizes);

		std::vector<FPlanStep> Steps;
		std::vector<FNumbers4> SpriteVertices;
		std::vector<FNumbers4> MeshVertices;
		/** The game's screen in its own pixels, and how much of its width is shown. */
		float ScreenWidth = 0.0f, ScreenHeight = 0.0f, ShownWidth = 0.0f;
		/** Items no GPU step is made of (snapshots of a part of the screen and a shape that culls or tests depth). */
		int32 Undrawn = 0;

		/** The game's screen as large as a window holds it, in its middle. */
		PSYPHERCORE_API FPixelBox PlaceIn(int32 WindowWidth, int32 WindowHeight) const;
	};

	/** From the game's screen pixels to those of a target the screen fills. */
	struct FPlanScale
	{
		float X = 1.0f, Y = 1.0f;

		FPlanScale(const FFramePlan& Plan, int32 Width, int32 Height)
			: X(static_cast<float>(Width) / Plan.ScreenWidth), Y(static_cast<float>(Height) / Plan.ScreenHeight) {}

		/** Every pixel a box touches. */
		PSYPHERCORE_API FPixelBox Of(const FPixelBox& Box) const;
		/** A scissor's: two that meet do so here too, and neither leaves nor shares a pixel. */
		PSYPHERCORE_API FPixelBox Cut(const FPixelBox& Box) const;
	};
}
