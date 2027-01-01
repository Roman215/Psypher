#pragma once

#include "Formats/SpriteAnimation.h"
#include "Support/Outcome.h"

#include <bit>
#include <initializer_list>
#include <string>

namespace Psypher::Tests
{
	inline void DigestName(FOutcome& Out, const std::string& Text)
	{
		Out.U8(static_cast<uint32>(Text.size()));
		for (const char Letter : Text)
		{
			Out.U8(static_cast<uint8>(Letter));
		}
	}

	inline void DigestFloats(FOutcome& Out, std::initializer_list<float> Values)
	{
		for (const float Value : Values)
		{
			Out.U32(std::bit_cast<uint32>(Value));
		}
	}

	inline void DigestEvent(FOutcome& Out, const FSpriteEventValues& Values)
	{
		Out.U32(Values[0]);
		Out.U16(Values[1]);
		Out.U16(Values[2]);
		Out.U32(Values[3]);
	}

	/** Every value the animation reader keeps, little-endian table by table (names as a length byte and their bytes),
	 * digested as the expected digests of the game's files were made. */
	inline std::string SpriteAnimationDigest(const FSpriteAnimationSet& Set)
	{
		FOutcome Out;
		DigestName(Out, Set.Name);
		Out.U8(Set.MostTracks);
		Out.U8(Set.MostBoxes);
		for (const FSpriteColourFan& Fan : Set.ColourFans)
		{
			for (const FSpriteColour& Colour : Fan)
			{
				Out.U8(Colour.R);
				Out.U8(Colour.G);
				Out.U8(Colour.B);
				Out.U8(Colour.A);
			}
		}
		for (const std::vector<FSpritePointFan>* Fans : {&Set.TextureFans, &Set.PositionFans})
		{
			for (const FSpritePointFan& Fan : *Fans)
			{
				for (const FSpritePoint& Point : Fan)
				{
					DigestFloats(Out, {Point.X, Point.Y});
				}
			}
		}
		for (const FSpriteBoxShape& Shape : Set.BoxShapes)
		{
			for (const FSpritePoint& Corner : Shape.Corners)
			{
				DigestFloats(Out, {Corner.X, Corner.Y});
			}
			for (const std::array<float, 3>& Edge : Shape.Edges)
			{
				DigestFloats(Out, {Edge[0], Edge[1], Edge[2]});
			}
		}
		for (const FSpritePart& Part : Set.Parts)
		{
			Out.U8(Part.Flags);
			Out.U8(Part.Blend);
			Out.U8(Part.Texture);
			Out.U16(Part.Mask);
			Out.U16(Part.TextureCoordinates);
			Out.U16(Part.Colours);
			Out.U16(Part.Positions);
		}
		for (const FSpriteBox& Box : Set.Boxes)
		{
			Out.U16(Box.Shape);
			Out.U8(Box.Group);
			Out.U8(Box.Flags);
			Out.U32(Box.Kind);
		}
		for (const FSpriteFrame& Frame : Set.Frames)
		{
			DigestFloats(Out, {Frame.Bounds[0], Frame.Bounds[1], Frame.Bounds[2], Frame.Bounds[3]});
			Out.U32(Frame.FirstPart);
			Out.U16(Frame.FirstBox);
			Out.U16(Frame.Parts);
			Out.U8(Frame.Boxes);
			Out.U8(Frame.Flags);
		}
		for (const FSpriteTransform& Transform : Set.Transforms)
		{
			DigestFloats(Out, {Transform.Position[0], Transform.Position[1], Transform.Position[2], Transform.Rotation[0], Transform.Rotation[1],
				Transform.Rotation[2], Transform.Scale[0], Transform.Scale[1]});
			Out.U8(Transform.Colour.R);
			Out.U8(Transform.Colour.G);
			Out.U8(Transform.Colour.B);
			Out.U8(Transform.Colour.A);
		}
		for (const FSpriteKey& Key : Set.Keys)
		{
			Out.U16(Key.Frame);
			Out.U16(Key.Transform);
			Out.U16(Key.Duration);
			Out.U32(Key.Flags);
			Out.U16(Key.Jump);
			for (const uint8 Byte : {Key.BoxInterpolation, Key.Step, Key.TransformInterpolation, Key.FrameInterpolation, Key.Blend})
			{
				Out.U8(Byte);
			}
			Out.U8(static_cast<uint8>(Key.Layer));
			DigestEvent(Out, Key.Event);
		}
		for (const FSpriteAnimation& Animation : Set.Animations)
		{
			DigestName(Out, Animation.Name);
			DigestFloats(Out, {Animation.Bounds[0], Animation.Bounds[1], Animation.Bounds[2], Animation.Bounds[3]});
			Out.U16(Animation.FirstSequence);
			Out.U8(Animation.Tracks);
			Out.U8(Animation.MainTrack);
			Out.U16(Animation.FirstEvent);
			Out.U8(Animation.Events);
			Out.U8(Animation.Flags);
		}
		for (const FSpriteSequence& Sequence : Set.Sequences)
		{
			Out.U16(Sequence.FirstKey);
			Out.U16(Sequence.Keys);
			Out.U32(static_cast<uint32>(Sequence.Duration));
			Out.U32(static_cast<uint32>(Sequence.LoopTime));
			Out.U8(static_cast<uint8>(Sequence.Start));
		}
		for (const FSpriteEvent& SpriteEvent : Set.Events)
		{
			Out.U32(SpriteEvent.Time);
			Out.U16(SpriteEvent.Key);
			DigestEvent(Out, SpriteEvent.Values);
		}
		return Out.Digest();
	}
}
