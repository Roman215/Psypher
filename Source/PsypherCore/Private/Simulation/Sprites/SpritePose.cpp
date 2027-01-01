#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Sprites/Sprite.h"
#include "Simulation/Sprites/SpriteBoxes.h"
#include "Simulation/Sprites/SpriteKeyframes.h"

#include <algorithm>
#include <atomic>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr uint32 SignBit = 0x80000000u;
		/** 255 cubed: three colours of bytes multiplied in, divided out. */
		constexpr uint32 ColourScale = 255u * 255u * 255u;

		void Mirror(FMatrix44& Matrix, std::size_t Column)
		{
			for (std::array<float, 4>& Row : Matrix.Rows)
			{
				Row[Column] = FloatFromBits(FloatBits(Row[Column]) ^ SignBit);
			}
		}

		/** The frame's extent placed by the world matrix (its four corners' least and greatest), less the sprite's place. */
		void PlaceBounds(FSpriteTrack& Track, const FSpriteFrame& Frame, const FMatrix44& SpriteMatrix)
		{
			if (Frame.Parts == 0)
			{
				Track.Flags &= static_cast<uint16>(~SpriteTrackFlags::Bounded);
				return;
			}
			const std::array<float, 4>& Extent = Track.FrameBounds;
			const std::array<std::array<float, 2>, 4> Corners = {TransformPoint(Track.World, Extent[0], Extent[1]),
				TransformPoint(Track.World, Extent[0], Extent[3]), TransformPoint(Track.World, Extent[2], Extent[1]),
				TransformPoint(Track.World, Extent[2], Extent[3])};
			std::array<float, 2> Least = Corners[0];
			std::array<float, 2> Greatest = Corners[0];
			for (std::size_t Corner = 1; Corner < 4; ++Corner)
			{
				for (std::size_t Axis = 0; Axis < 2; ++Axis)
				{
					Least[Axis] = MinimumOf(Least[Axis], Corners[Corner][Axis]);
					Greatest[Axis] = MaximumOf(Greatest[Axis], Corners[Corner][Axis]);
				}
			}
			const std::array<float, 4>& Place = SpriteMatrix.Rows[3];
			Track.Bounds = {Least[0] - Place[0], Least[1] - Place[1], Greatest[0] - Place[0], Greatest[1] - Place[1]};
			Track.Flags |= SpriteTrackFlags::Bounded;
		}

		uint8 TintedChannel(const FSprite& Sprite, uint8 FSpriteColour::*Member, uint8 Key)
		{
			const uint32 Product = static_cast<uint32>(Sprite.Colours[0].*Member) * Key * (Sprite.Colours[1].*Member) * (Sprite.Colours[2].*Member);
			return Product < ColourScale * 255u ? static_cast<uint8>(Product / ColourScale) : uint8{255};
		}

		void PlaceLayers(FSpriteTrack& Track, const FSprite& Sprite, int8 Offset)
		{
			Track.LayerOffset = Offset;
			Track.Priority = Sprite.Priority;
			Track.DisplayList = Sprite.DisplayList;
			Track.Depth = Sprite.Depth;
			if ((Sprite.Flags & SpriteFlags::OffsetPriority) != 0)
			{
				Track.Priority = Sprite.Priority + Offset;
			}
			else if ((Sprite.Flags & SpriteFlags::OffsetDepth) != 0)
			{
				Track.Depth = Offset + Sprite.Depth;
			}
			else
			{
				Track.DisplayList = static_cast<int16>(Sprite.DisplayList + Offset);
			}
		}

		int32 FrameOffsetOf(const FSprite& Sprite, const FSpriteTrack& Track)
		{
			if (Sprite.FrameOffset != -1)
			{
				return Sprite.FrameOffset;
			}
			return Track.Index < Sprite.TrackFrameOffsets.size() ? Sprite.TrackFrameOffsets[Track.Index] : 0;
		}

		/** The keyframe's frames, offset as the sprite asks; none when any of the four is outside the set. */
		bool FindFrames(const FSprite& Sprite, const FSpriteTrack& Track, const FSpriteKeyNeighbours& Keys, FSpriteFrameNeighbours& Frames)
		{
			const int64 Offset = FrameOffsetOf(Sprite, Track);
			const uint32 Count = static_cast<uint32>(Sprite.Set->Frames.size());
			const int64 Previous = Keys.Previous->Frame + Offset;
			const int64 Current = Keys.Current->Frame + Offset;
			const int64 Next = Keys.Next->Frame + Offset;
			const int64 After = Keys.After->Frame + Offset;
			// Compared as the game compares them: the first as a signed index, the others as unsigned 32-bit ones.
			if (static_cast<int32>(Previous) < 0 || static_cast<uint32>(After) >= Count || static_cast<uint32>(Next) >= Count
				|| static_cast<int32>(Previous) >= static_cast<int32>(Count) || static_cast<uint32>(Current) >= Count)
			{
				return false;
			}
			const std::vector<FSpriteFrame>& Table = Sprite.Set->Frames;
			Frames = FSpriteFrameNeighbours{&Table[static_cast<uint32>(Previous)], &Table[static_cast<uint32>(Current)],
				&Table[static_cast<uint32>(Next)], &Table[static_cast<uint32>(After)]};
			return true;
		}

		void PoseTrack(FSprite& Sprite, FSpriteTrack& Track)
		{
			Track.Frames = {};
			if ((Track.Flags & SpriteTrackFlags::Hidden) != 0)
			{
				return;
			}
			const FSpriteAnimationSet& Set = *Sprite.Set;
			const FSpriteSequence& Sequence = Set.Sequences[Track.Sequence];
			const int32 Place = Track.Start + Track.Key;
			const auto KeyAt = [&](int32 At) -> const FSpriteKey* {
				const int64 Index = static_cast<int64>(Sequence.FirstKey) + At;
				return Index >= 0 && Index < static_cast<int64>(Set.Keys.size()) ? &Set.Keys[static_cast<std::size_t>(Index)] : nullptr;
			};
			const FSpriteKey* Current = KeyAt(Place);
			if (Current == nullptr || (Current->Flags & SpriteKeyFlags::NotDrawn) != 0)
			{
				return;
			}
			const int32 Keys = Sequence.Keys;
			const int32 Next = Place + 1 < Keys ? Place + 1 : Place;
			const int32 After = Next + 1 < Keys ? Next + 1 : Next;
			FSpriteKeyNeighbours Neighbours{KeyAt(Place > 0 ? Place - 1 : Place), Current, KeyAt(Next), KeyAt(After)};
			if (Neighbours.Previous == nullptr || Neighbours.Next == nullptr || Neighbours.After == nullptr)
			{
				return;
			}
			UpdateKeyTime(Track, *Current);

			FSpriteFrameNeighbours Frames;
			if (!FindFrames(Sprite, Track, Neighbours, Frames))
			{
				return;
			}
			const FSpriteTransform Transform = InterpolateTransform(Set, Neighbours, Track);
			if ((Sprite.Flags & SpriteFlags::KeepFrameBounds) == 0)
			{
				Track.FrameBounds = InterpolateFrameBounds(Frames, *Current, Track);
			}

			Track.Local = ScaleRotateZXY(Transform.Scale, Transform.Rotation);
			std::copy(Transform.Position.begin(), Transform.Position.end(), Track.Local.Rows[3].begin());
			if ((Current->Flags & SpriteKeyFlags::MirrorX) != 0)
			{
				Mirror(Track.Local, 0);
			}
			if ((Current->Flags & SpriteKeyFlags::MirrorY) != 0)
			{
				Mirror(Track.Local, 1);
			}
			Track.World = Multiply(Track.Local, Sprite.Matrix);
			if ((Sprite.Flags & SpriteFlags::KeepDepth) == 0)
			{
				for (std::array<float, 4>& Row : Track.World.Rows)
				{
					Row[2] = Row[2] * 0.0f;
				}
			}
			Track.Flags |= SpriteTrackFlags::Posed;
			Track.Frames = {Frames.Previous, Frames.Current, Frames.Next, Frames.After};
			Track.FrameMode = Current->FrameInterpolation;
			Track.MoveMode = Current->TransformInterpolation;
			Track.KeyBlend = Current->Blend;
			Track.KeyFlags = Current->Flags;

			if (Frames.Current->Boxes != 0 && (Sprite.Flags & SpriteFlags::KeepBoxes) == 0)
			{
				WriteSpriteBoxes(Sprite, Track, *Current, Frames);
			}
			if ((Sprite.Flags & SpriteFlags::NoBounds) != SpriteFlags::NoBounds)
			{
				PlaceBounds(Track, *Frames.Current, Sprite.Matrix);
			}
			Track.KeyColour = Transform.Colour;
			Track.Colour = FSpriteColour{TintedChannel(Sprite, &FSpriteColour::R, Transform.Colour.R),
				TintedChannel(Sprite, &FSpriteColour::G, Transform.Colour.G), TintedChannel(Sprite, &FSpriteColour::B, Transform.Colour.B),
				TintedChannel(Sprite, &FSpriteColour::A, Transform.Colour.A)};
			PlaceLayers(Track, Sprite, Current->Layer);
		}
	}

	uint32 NextSpriteNumber()
	{
		static std::atomic<uint32> Last{0};
		return ++Last;
	}

	void FSprite::Pose()
	{
		if (Set == nullptr || Animation < 0 || (Flags & SpriteFlags::NotPlayable) != 0)
		{
			return;
		}
		if ((Flags & SpriteFlags::KeepBoxes) == 0)
		{
			BoxesUsed = 0;
		}
		for (FSpriteTrack& Track : Tracks)
		{
			if ((Track.Flags & SpriteTrackFlags::Stopped) == 0)
			{
				PoseTrack(*this, Track);
			}
		}
	}

	void FSprite::Update(bool bStep, ISpriteEvents* Events)
	{
		if (Animation < 0 || (Flags & SpriteFlags::NotPlayable) != 0)
		{
			return;
		}
		Pose();
		if (bStep)
		{
			Step(Events);
		}
		if (Colours[0].A != 0)
		{
			Flags |= SpriteFlags::Shown;
		}
	}
}
