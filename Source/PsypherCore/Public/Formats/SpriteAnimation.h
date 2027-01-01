#pragma once

#include "Foundation/Types.h"

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace Psypher
{
	struct FSoundTimeline;

	/** A part's polygon is a fan of six vertices: its centre, its four corners, and the first corner again. */
	constexpr std::size_t SpriteFanVertices = 6;

	struct FSpritePoint
	{
		float X = 0.0f;
		float Y = 0.0f;
	};

	struct FSpriteColour
	{
		uint8 R = 0;
		uint8 G = 0;
		uint8 B = 0;
		uint8 A = 0;
	};

	using FSpriteColourFan = std::array<FSpriteColour, SpriteFanVertices>;
	/** A fan's points: positions in the animation's units, or texture coordinates in the texture's pixels. */
	using FSpritePointFan = std::array<FSpritePoint, SpriteFanVertices>;

	/** A collision box's outline: four corners, and for each edge its inward normal and a third value. */
	struct FSpriteBoxShape
	{
		std::array<FSpritePoint, 4> Corners;
		std::array<std::array<float, 3>, 4> Edges;
	};

	namespace SpritePartFlags
	{
		constexpr uint8 Bilinear = 0x01;
		constexpr uint8 Hidden = 0x02;
		constexpr uint8 Untextured = 0x04;
		constexpr uint8 NoTint = 0x08;
		constexpr uint8 WhiteTint = 0x10;
		constexpr uint8 KeyColourOnly = 0x20;
	}

	/** A textured polygon: its fans of positions, texture coordinates and colours, by their indices. */
	struct FSpritePart
	{
		uint8 Flags = 0;
		uint8 Blend = 0;
		/** The texture's index in the sprite's picture. */
		uint8 Texture = 0;
		/** Layer bits: the part is hidden while its sprite hides any of them. */
		uint16 Mask = 0;
		uint16 TextureCoordinates = 0;
		uint16 Colours = 0;
		uint16 Positions = 0;
		/** The part's id, by which a class finds a place on its body (the player's absorb points). */
		uint32 Id = 0;
	};

	struct FSpriteBox
	{
		uint16 Shape = 0;
		uint8 Group = 0;
		uint8 Flags = 0;
		uint32 Kind = 0;
	};

	/** A drawing: its parts and collision boxes, and its extent (x0, y0, x1, y1). */
	struct FSpriteFrame
	{
		std::array<float, 4> Bounds{};
		uint32 FirstPart = 0;
		uint16 FirstBox = 0;
		uint16 Parts = 0;
		uint8 Boxes = 0;
		uint8 Flags = 0;
	};

	struct FSpriteTransform
	{
		std::array<float, 3> Position{};
		/** Radians about x, y and z. */
		std::array<float, 3> Rotation{};
		std::array<float, 2> Scale{};
		FSpriteColour Colour;
	};

	namespace SpriteKeyFlags
	{
		constexpr uint32 MirrorX = 0x0001;
		constexpr uint32 MirrorY = 0x0002;
		constexpr uint32 Jump = 0x0004;
		constexpr uint32 Stop = 0x0008;
		constexpr uint32 DrawPartsStraight = 0x0020;
		constexpr uint32 NotDrawn = 0x0040;
		constexpr uint32 RaisesEvent = 0x0080;
		constexpr uint32 StopAllTracks = 0x0100;
		constexpr uint32 NoDisplayItem = 0x0400;
		constexpr uint32 Hold = 0x1800;
		constexpr uint32 MarksSprite = 0x2000;
	}

	/** The values an event carries to the sprite's owner: 32, 16, 16 and 32 bits wide. */
	using FSpriteEventValues = std::array<uint32, 4>;

	/** A step of a track: what it draws, for how many steps, and how it moves toward the keyframe stored after it. */
	struct FSpriteKey
	{
		uint16 Frame = 0;
		uint16 Transform = 0;
		/** In steps of the game's clock. */
		uint16 Duration = 0;
		uint32 Flags = 0;
		/** The keyframe a jump goes to, counted from its track's start keyframe. */
		uint16 Jump = 0;
		/** The interpolations: 0 none, 1 linear, 2 Catmull-Rom. */
		uint8 BoxInterpolation = 0;
		/** The pose advances every this many steps (1: smoothly). */
		uint8 Step = 1;
		uint8 TransformInterpolation = 0;
		uint8 FrameInterpolation = 0;
		/** 0, or a blend for every part: 1 additive, 2 subtractive, 3 normal, 4 and 5 by the destination's alpha. */
		uint8 Blend = 0;
		int8 Layer = 0;
		FSpriteEventValues Event{};
	};

	struct FSpriteAnimation
	{
		std::string Name;
		std::array<float, 4> Bounds{};
		uint16 FirstSequence = 0;
		uint8 Tracks = 0;
		/** The track whose end is the animation's. */
		uint8 MainTrack = 0;
		uint16 FirstEvent = 0;
		uint8 Events = 0;
		/** Bit 0: not playable. */
		uint8 Flags = 0;
	};

	/** The keyframes one track of an animation follows, from its start keyframe. */
	struct FSpriteSequence
	{
		uint16 FirstKey = 0;
		uint16 Keys = 0;
		/** Its path's length in steps, as authored. */
		int32 Duration = 0;
		/** When its loop returns, in steps from its start; -1 when it does not loop. */
		int32 LoopTime = -1;
		/** The keyframe it starts on; past its last, the track is empty. */
		int8 Start = 0;
		/** A mark naming the part of the body its track draws (a class finds its tracks by it). */
		uint8 Mark = 0;
	};

	/** An animation's index of the keyframes that raise events: when, which, and the event's values. */
	struct FSpriteEvent
	{
		uint32 Time = 0;
		uint16 Key = 0;
		FSpriteEventValues Values{};
	};

	/**
	 * A sprite's animations and everything they draw, as one animation file (.mbs) holds them, whichever console's
	 * form it was read from. Every index one record gives into another table is within it.
	 */
	struct FSpriteAnimationSet
	{
		std::string Name;
		/** The most tracks one animation plays, and the most collision boxes one animation's tracks hold at once. */
		uint8 MostTracks = 0;
		uint8 MostBoxes = 0;
		std::vector<FSpriteColourFan> ColourFans;
		std::vector<FSpritePointFan> TextureFans;
		std::vector<FSpritePointFan> PositionFans;
		std::vector<FSpriteBoxShape> BoxShapes;
		std::vector<FSpritePart> Parts;
		std::vector<FSpriteBox> Boxes;
		std::vector<FSpriteFrame> Frames;
		std::vector<FSpriteTransform> Transforms;
		std::vector<FSpriteKey> Keys;
		std::vector<FSpriteAnimation> Animations;
		std::vector<FSpriteSequence> Sequences;
		std::vector<FSpriteEvent> Events;
		/** The sounds its sequences fire, of the timeline registered with it (none: a silent file's). */
		std::shared_ptr<const FSoundTimeline> Sounds;
	};
}
