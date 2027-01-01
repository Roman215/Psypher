#pragma once

#include "Formats/SpriteAnimation.h"
#include "Foundation/Types.h"
#include "Simulation/Sprites/Sprite.h"
#include "Support/XorShift32.h"

#include <array>
#include <vector>

namespace Psypher::Tests
{
	/**
	 * A sprite test's case: an animation set of its own and a sprite to play it, drawn from the case's numbers in the
	 * order the oracle's script draws them, so both sides build the same case.
	 */
	struct FSpriteCase
	{
		FSpriteAnimationSet Set;
		int32 Animation = 0;
		float StartTime = 0.0f;
		uint32 Steps = 0;
		Simulation::FSprite Sprite;
	};

	namespace SpriteCaseDetail
	{
		constexpr uint32 Seed = 0x53505254u;
		constexpr uint8 MostBoxes = 3;

		inline int32 Signed(FXorShift32& Random, uint32 Span)
		{
			return static_cast<int32>(Random.Below(Span)) - static_cast<int32>(Span / 2);
		}

		inline float Scaled(FXorShift32& Random, uint32 Span, float Divisor)
		{
			return static_cast<float>(Signed(Random, Span)) / Divisor;
		}

		inline FSpriteKey MakeKey(FXorShift32& Random, uint32 Keys, uint32 Frames, uint32 Transforms, bool bLast)
		{
			constexpr std::array<std::array<uint32, 2>, 8> Odds = {{{4, 3}, {8, 8}, {0x100, 16}, {0x80, 4}, {0x2000, 8}, {0x40, 10},
				{0x20, 2}, {0x400, 10}}};
			uint32 Flags = 0;
			for (const std::array<uint32, 2>& Bit : Odds)
			{
				if (Random.Below(Bit[1]) == 0)
				{
					Flags |= Bit[0];
				}
			}
			if (Random.Below(6) == 0)
			{
				Flags |= Random.Below(2) != 0 ? 0x800u : 0x1000u;
			}
			Flags |= Random.Below(4);
			if (bLast && (Flags & 0x190Cu) == 0)
			{
				Flags |= SpriteKeyFlags::Stop;
			}
			const uint8 Step = Random.Below(2) != 0 ? uint8{1} : static_cast<uint8>(1 + Random.Below(4));
			FSpriteKey Key;
			Key.Flags = Flags;
			Key.Step = Step;
			Key.Frame = static_cast<uint16>(Random.Below(Frames));
			Key.Transform = static_cast<uint16>(Random.Below(Transforms));
			Key.Duration = static_cast<uint16>(1 + Random.Below(6));
			Key.Jump = static_cast<uint16>(Random.Below(Keys + 2));
			Key.BoxInterpolation = static_cast<uint8>(Random.Below(3));
			Key.TransformInterpolation = static_cast<uint8>(Random.Below(3));
			Key.FrameInterpolation = static_cast<uint8>(Random.Below(3));
			Key.Blend = static_cast<uint8>(Random.Below(6));
			Key.Layer = static_cast<int8>(Signed(Random, 16));
			Key.Event[0] = Random.Next();
			Key.Event[1] = Random.Below(0x10000);
			Key.Event[2] = Random.Below(0x10000);
			Key.Event[3] = Random.Next();
			return Key;
		}

		inline void MakeSet(FXorShift32& Random, FSpriteAnimationSet& Set)
		{
			Set.MostBoxes = MostBoxes;
			for (uint32 Count = 1 + Random.Below(4), Index = 0; Index < Count; ++Index)
			{
				FSpriteBoxShape Shape;
				for (FSpritePoint& Corner : Shape.Corners)
				{
					Corner.X = Scaled(Random, 1024, 8.0f);
					Corner.Y = Scaled(Random, 1024, 8.0f);
				}
				for (std::array<float, 3>& Edge : Shape.Edges)
				{
					for (float& Value : Edge)
					{
						Value = Scaled(Random, 1024, 8.0f);
					}
				}
				Set.BoxShapes.push_back(Shape);
			}
			for (uint32 Count = 4 + Random.Below(8), Index = 0; Index < Count; ++Index)
			{
				FSpriteBox Box;
				Box.Shape = static_cast<uint16>(Random.Below(static_cast<uint32>(Set.BoxShapes.size())));
				Box.Group = static_cast<uint8>(Random.Below(4));
				Box.Flags = static_cast<uint8>(Random.Below(4));
				Box.Kind = Random.Next();
				Set.Boxes.push_back(Box);
			}
			for (uint32 Count = 2 + Random.Below(6), Index = 0; Index < Count; ++Index)
			{
				FSpriteFrame Frame;
				const float X0 = Scaled(Random, 1024, 8.0f);
				const float Y0 = Scaled(Random, 1024, 8.0f);
				const float X1 = X0 + static_cast<float>(Random.Below(256)) / 4.0f;
				const float Y1 = Y0 + static_cast<float>(Random.Below(256)) / 4.0f;
				Frame.Bounds = {X0, Y0, X1, Y1};
				Frame.Parts = static_cast<uint16>(Random.Below(3));
				Frame.Boxes = static_cast<uint8>(Random.Below(MostBoxes + 1));
				Frame.FirstBox = static_cast<uint16>(Random.Below(static_cast<uint32>(Set.Boxes.size()) - Frame.Boxes + 1));
				Set.Frames.push_back(Frame);
			}
			for (uint32 Count = 2 + Random.Below(8), Index = 0; Index < Count; ++Index)
			{
				FSpriteTransform Transform;
				Transform.Position[0] = Scaled(Random, 4096, 8.0f);
				Transform.Position[1] = Scaled(Random, 4096, 8.0f);
				Transform.Position[2] = Random.Below(2) != 0 ? 0.0f : Scaled(Random, 64, 8.0f);
				for (float& Rotation : Transform.Rotation)
				{
					Rotation = Random.Below(3) == 0 ? 0.0f : Scaled(Random, 4096, 256.0f);
				}
				for (float& Scale : Transform.Scale)
				{
					Scale = Scaled(Random, 512, 128.0f) + 1.0f;
				}
				if (Random.Below(4) == 0)
				{
					Transform.Colour = FSpriteColour{255, 255, 255, 255};
				}
				else
				{
					Transform.Colour.R = static_cast<uint8>(Random.Below(256));
					Transform.Colour.G = static_cast<uint8>(Random.Below(256));
					Transform.Colour.B = static_cast<uint8>(Random.Below(256));
					Transform.Colour.A = static_cast<uint8>(Random.Below(256));
				}
				Set.Transforms.push_back(Transform);
			}
			for (uint32 Count = 1 + Random.Below(3), Index = 0; Index < Count; ++Index)
			{
				FSpriteAnimation Animation;
				Animation.FirstSequence = static_cast<uint16>(Set.Sequences.size());
				Animation.Tracks = static_cast<uint8>(1 + Random.Below(4));
				Animation.MainTrack = static_cast<uint8>(Random.Below(Animation.Tracks));
				Animation.Flags = Random.Below(8) == 0 ? uint8{1} : uint8{0};
				Set.Animations.push_back(Animation);
				for (uint32 Track = 0; Track < Animation.Tracks; ++Track)
				{
					FSpriteSequence Sequence;
					Sequence.Keys = static_cast<uint16>(1 + Random.Below(6));
					Sequence.Start = Random.Below(4) == 0 ? static_cast<int8>(Random.Below(Sequence.Keys + 1u)) : int8{0};
					Sequence.FirstKey = static_cast<uint16>(Set.Keys.size());
					Sequence.Duration = static_cast<int32>(Random.Below(64));
					Set.Sequences.push_back(Sequence);
					for (uint32 Key = 0; Key < Sequence.Keys; ++Key)
					{
						Set.Keys.push_back(MakeKey(Random, Sequence.Keys, static_cast<uint32>(Set.Frames.size()),
							static_cast<uint32>(Set.Transforms.size()), Key + 1 == Sequence.Keys));
					}
				}
			}
			// A keyframe no sequence owns, so that an empty track's start keyframe (one past its sequence) is in the table.
			FSpriteKey Pad;
			Pad.Duration = 1;
			Set.Keys.push_back(Pad);
		}

		inline void MakeSprite(FXorShift32& Random, FSpriteCase& Case)
		{
			using namespace Simulation;
			FSprite& Sprite = Case.Sprite;
			constexpr std::array<int32, 6> Speeds = {1000, 1000, 1000, 500, 2000, 0};
			Sprite.Speed = Random.Below(4) != 0 ? Speeds[Random.Below(6)] : static_cast<int32>(1 + Random.Below(3000));
			const uint32 Animations = static_cast<uint32>(Case.Set.Animations.size());
			Case.Animation = static_cast<int32>(Random.Below(8) == 0 ? Animations : Random.Below(Animations));
			Case.StartTime = Random.Below(3) == 0 ? static_cast<float>(Random.Below(64)) / 4.0f : 0.0f;
			Case.Steps = 1 + Random.Below(48);
			Sprite.Flags = SpriteFlags::Playing;
			for (const uint32 Bit : {0x800000u, 0x4000000u, 0x2000000u, 0x20000000u, 0x80000u, 0x400000u, 0x100000u})
			{
				if (Random.Below(4) == 0)
				{
					Sprite.Flags |= Bit;
				}
			}
			const auto Bytes = [&](std::array<FSpriteColour, 3>& Colours, bool bOftenWhite) {
				for (FSpriteColour& Colour : Colours)
				{
					for (uint8* Channel : {&Colour.R, &Colour.G, &Colour.B, &Colour.A})
					{
						*Channel = bOftenWhite && Random.Below(2) != 0 ? uint8{255} : static_cast<uint8>(Random.Below(256));
					}
				}
			};
			Bytes(Sprite.Colours, true);
			Bytes(Sprite.ColourTargets, false);
			for (int16& Fade : Sprite.ColourFades)
			{
				Fade = static_cast<int16>(Random.Below(12));
			}
			Sprite.Priority = Signed(Random, 256);
			Sprite.DisplayList = static_cast<int16>(Signed(Random, 256));
			Sprite.Depth = Signed(Random, 256);
			Sprite.FrameOffset = Random.Below(2) != 0 ? int16{-1} : static_cast<int16>(static_cast<int32>(Random.Below(3)) - 1);
			for (uint32 Count = Random.Below(4), Index = 0; Index < Count; ++Index)
			{
				Sprite.TrackFrameOffsets.push_back(static_cast<int16>(static_cast<int32>(Random.Below(3)) - 1));
			}
			FMatrix44 Matrix;
			Matrix.Rows[0][0] = Scaled(Random, 512, 128.0f);
			Matrix.Rows[0][1] = Scaled(Random, 512, 128.0f);
			Matrix.Rows[1][0] = Scaled(Random, 512, 128.0f);
			Matrix.Rows[1][1] = Scaled(Random, 512, 128.0f);
			Matrix.Rows[2][2] = 1.0f;
			Matrix.Rows[3][3] = 1.0f;
			Matrix.Rows[3][0] = Scaled(Random, 4096, 4.0f);
			Matrix.Rows[3][1] = Scaled(Random, 4096, 4.0f);
			Matrix.Rows[3][2] = Scaled(Random, 64, 4.0f);
			Sprite.Matrix = Matrix;
		}
	}

	/** Case INDEX, its sprite holding its own set (the case is not to be copied once made). */
	inline void MakeSpriteCase(uint32 Index, FSpriteCase& Case)
	{
		FXorShift32 Random(SpriteCaseDetail::Seed + Index);
		SpriteCaseDetail::MakeSet(Random, Case.Set);
		SpriteCaseDetail::MakeSprite(Random, Case);
		Case.Sprite.Set = &Case.Set;
	}
}
