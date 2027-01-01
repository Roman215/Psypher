#pragma once

#include "Formats/SpriteAnimation.h"
#include "Foundation/Types.h"
#include "Presentation/DrawTypes.h"
#include "Simulation/Math/Matrix44.h"

#include <array>
#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace Psypher::Presentation
{
	/** A two-segment curve on each colour channel: from the source's minimum to its anchor, then on to its maximum. */
	struct FSpriteToneCurve
	{
		/** The source's minimum, anchor and maximum, then the destination's: RGBA bytes. */
		std::array<std::array<uint8, 4>, 6> Points{};
		float Strength = 0.0f;
		/** Bits 1, 2 and 4: the curve acts on red, green and blue. */
		uint8 Channels = 0;
	};

	using FToneCurves = std::array<FSpriteToneCurve, 2>;
	/** Two curves as the pixel shader takes them: for each, the source's minimum, anchor, and the spans below and above
	 * it; the destination's minimum and its spans; the channels it acts on and its strength. */
	PSYPHERCORE_API std::array<float, 64> ToneCurveConstants(const FToneCurves& Curves);

	namespace SpriteDrawFlags
	{
		/** The parts are blended one by one rather than through a group buffer (the keyframe's own choice). */
		constexpr uint8 Separate = 0x01;
		constexpr uint8 SeparateAlso = 0x02;
		/** Parts of the adding and subtracting blends take the fog's colour too (else black). */
		constexpr uint8 FogOnAdding = 0x04;
		/** The parts' textures come from a second picture (`SecondPicture`). */
		constexpr uint8 SecondPicture = 0x10;
		/** A group buffer however opaque the sprite. */
		constexpr uint8 AlwaysGroup = 0x20;
		/** The colour matrix applies. */
		constexpr uint8 ColourMatrix = 0x40;
	}

	/** Which sprite's which track a draw is of, and how far along it is: what carries it on toward the next step's
	 * (`FFrameMotion`). */
	struct FSpriteSource
	{
		/** `FSprite::Number`; 0 none. */
		uint32 Sprite = 0;
		uint16 Track = 0;
		uint16 Sequence = 0;
		int32 Key = 0;
		/** Its keyframe's transform goes over into the next one's; and its time goes on with every step. */
		bool bMovesOn = false;
		bool bEveryStep = false;
		/** The sprite's own matrix. */
		Simulation::FMatrix44 Placed = Simulation::FMatrix44::Identity();
	};

	/** A sprite's keyframe as the display list holds it: what its draw reads. */
	struct FSpriteDrawItem
	{
		/** The animation whose tables the parts' vertex streams name, and the set of textures its parts' texture
		 * numbers index (a `FTextureReference`'s set). */
		const FSpriteAnimationSet* Animation = nullptr;
		uint32 Picture = 0;
		Simulation::FMatrix44 World = Simulation::FMatrix44::Identity();
		/** RGBA bytes; parts of `SpritePartFlags::KeyColourOnly` take `OtherColour` (its alpha `Colour`'s). */
		std::array<uint8, 4> Colour{};
		std::array<uint8, 3> OtherColour{};
		/** The frame's extent, x0, y0, x1, y1. */
		std::array<float, 4> Extent{};
		/** The frames blended: the keyframe's before this one, this one's, the next's and the one after. */
		std::array<const FSpriteFrame*, 4> Frames{};
		/** The keyframe's progress t, t² and t³. */
		std::array<float, 3> Progress{};
		/** Part layers not drawn (`FSpritePart::Mask`). */
		uint16 HiddenLayers = 0;
		/** 1 the fog is computed from the values below; any other value but 0 a fog of no colour and no amount. */
		uint8 FogSwitch = 0;
		uint8 FogAmount = 0;
		uint8 FogBlend = 0;
		std::array<std::array<uint8, 4>, 2> FogColours{};
		float FogScale = 0.0f;
		/** 0 one pose, 1 two blended linearly, 2 four by Catmull-Rom. */
		uint32 FrameMode = 0;
		int32 Blend = 0;
		uint8 Flags = 0;
		/** 1 the tone curves apply. */
		uint8 ToneSwitch = 0;
		FToneCurves ToneCurves{};
		uint8 Grey = 0;
		/** 1-5 a permutation of the channels; any other value the matrix below. */
		uint8 ColourPreset = 0;
		std::array<std::array<float, 3>, 3> ColourMatrix{};
		std::array<float, 3> ColourScales{};
		std::optional<FScreenMask> Mask;
		/** With `SpriteDrawFlags::SecondPicture`, the textures a part's texture number names. */
		std::array<FTextureReference, 8> SecondPicture{};
		/** Cut off by an edge of the original's screen, it goes on to a wider one's. */
		bool bRunsOn = false;
		/** A picture moved across the screen, every part of it seen in turn: none is cut at the original's edges, and it goes on only from
		 * the ends of the whole of it. */
		bool bWhole = false;
		FSpriteSource Source;
	};

	enum class ESpriteStream : uint8
	{
		Positions,
		Colours,
		TextureCoordinates,
	};

	/** A vertex stream: a fan of six vertices of the animation's tables, by its record there. */
	struct FSpriteStream
	{
		ESpriteStream Table = ESpriteStream::Positions;
		uint16 Record = 0;
	};

	struct FSpriteTextureBinding
	{
		uint32 Slot = 0;
		FTextureReference Texture;
		bool Bilinear = false;
	};

	/** One part's draw: its shaders, textures, the constants its shaders read, its blend and its vertex streams. */
	struct FSpritePartDraw
	{
		uint32 VertexShader = 0;
		uint32 PixelShader = 0;
		std::vector<FSpriteTextureBinding> Textures;
		/** WVP transposed, then t (two poses) or the four Catmull-Rom weights (four poses). */
		std::vector<float> Transform;
		std::array<float, 4> MaterialColour{};
		std::optional<std::array<float, 2>> TextureSize;
		std::optional<std::array<float, 4>> MaskRectangle;
		std::optional<std::array<float, 4>> Fog;
		std::optional<std::array<float, 12>> ColourMatrix;
		std::optional<float> Grey;
		std::optional<std::array<float, 64>> ToneCurves;
		int32 Blend = 0;
		std::vector<FSpriteStream> Streams;
	};

	/** The sprite's parts drawn into a buffer of the box's size, then laid over the scene with its alpha and blend. */
	struct FSpriteGroup
	{
		/** The buffer for the adding and subtracting blends (1-5), else for the plain ones (0, 6). */
		bool Adding = false;
		std::array<int16, 4> Box{};
		uint8 Alpha = 0;
		int32 Blend = 0;
	};

	struct FSpriteDraw
	{
		/** The sprite is on the screen and drawn (its parts may still all be hidden). */
		bool Visible = false;
		std::optional<FSpriteGroup> Group;
		std::vector<FSpritePartDraw> Parts;
	};

	using FTextureSizes = std::function<FTextureSize(const FTextureReference&)>;

	/**
	 * A sprite's keyframe drawn as the game's framework draws one: nothing when it is off the screen; else, part by part
	 * of its frame, the shaders its features choose, the constants they read, its textures, blend and the animation's
	 * own records as vertex streams; through a group buffer where the sprite is translucent.
	 */
	PSYPHERCORE_API FSpriteDraw DrawSprite(const FSpriteDrawItem& Item, const FDrawView& View,
		std::span<const FSpritePart> Parts, const FTextureSizes& TextureSizes);
}
