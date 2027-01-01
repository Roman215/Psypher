#include "Simulation/Sprites/SpriteBoxes.h"

#include "Simulation/Sprites/SpriteInterpolation.h"

#include <array>

namespace Psypher::Simulation
{
	namespace
	{
		using FOrder = std::array<uint8, 4>;

		/** Where each corner and each edge goes when a keyframe mirrors in x, in y, or both, so the winding holds. */
		constexpr std::array<FOrder, 4> CornerOrders = {FOrder{0, 1, 2, 3}, FOrder{3, 2, 1, 0}, FOrder{0, 1, 2, 3}, FOrder{3, 2, 1, 0}};
		constexpr std::array<FOrder, 4> EdgeOrders = {FOrder{0, 1, 2, 3}, FOrder{2, 1, 0, 3}, FOrder{0, 3, 2, 1}, FOrder{2, 3, 0, 1}};

		namespace BoxFlags
		{
			constexpr uint8 NoShape = 0x01;
			constexpr uint8 Unmirrored = 0x02;
		}

		enum class EBoxInterpolation : uint8
		{
			None = 0,
			Linear = 1,
			Cubic = 2,
		};

		FSpriteBoxResult* NextResult(FSprite& Sprite)
		{
			if (Sprite.BoxesUsed >= Sprite.Boxes.size())
			{
				return nullptr;
			}
			return &Sprite.Boxes[Sprite.BoxesUsed++];
		}

		const FSpriteBoxShape& ShapeOf(const FSpriteAnimationSet& Set, const FSpriteFrame& Frame, std::size_t Box)
		{
			return Set.BoxShapes[Set.Boxes[Frame.FirstBox + Box].Shape];
		}

		void CopyShape(FSpriteBoxResult& Result, const FSpriteBoxShape& Shape, const FOrder& Corners, const FOrder& Edges)
		{
			for (std::size_t Index = 0; Index < 4; ++Index)
			{
				Result.Corners[Index] = Shape.Corners[Corners[Index]];
				Result.Edges[Index] = Shape.Edges[Edges[Index]];
			}
		}

		/** Each corner and edge value by a blend of the same-numbered ones of the shapes given, placed as mirrored. */
		template <typename TBlend>
		void BlendShape(FSpriteBoxResult& Result, const FOrder& Corners, const FOrder& Edges, TBlend Blend)
		{
			for (std::size_t Index = 0; Index < 4; ++Index)
			{
				FSpritePoint& Corner = Result.Corners[Corners[Index]];
				Corner.X = Blend([Index](const FSpriteBoxShape& Shape) { return Shape.Corners[Index].X; });
				Corner.Y = Blend([Index](const FSpriteBoxShape& Shape) { return Shape.Corners[Index].Y; });
				std::array<float, 3>& Edge = Result.Edges[Edges[Index]];
				for (std::size_t Value = 0; Value < 3; ++Value)
				{
					Edge[Value] = Blend([Index, Value](const FSpriteBoxShape& Shape) { return Shape.Edges[Index][Value]; });
				}
			}
		}
	}

	void WriteSpriteBoxes(FSprite& Sprite, const FSpriteTrack& Track, const FSpriteKey& Key, const FSpriteFrameNeighbours& Frames)
	{
		const FSpriteAnimationSet& Set = *Sprite.Set;
		const auto Mode = static_cast<EBoxInterpolation>(Key.BoxInterpolation);
		if (Mode != EBoxInterpolation::None && Mode != EBoxInterpolation::Linear && Mode != EBoxInterpolation::Cubic)
		{
			return;
		}
		const std::size_t Mirror = (Sprite.Flags & SpriteFlags::BoxesUnmirrored) != 0 ? 0 : (Key.Flags & 3u);
		const FSpriteFrame& Current = *Frames.Current;
		const FCubicWeights Weights = CubicWeights(Track);
		for (std::size_t Index = 0; Index < Current.Boxes; ++Index)
		{
			FSpriteBoxResult* Result = NextResult(Sprite);
			if (Result == nullptr)
			{
				return;
			}
			const FSpriteBox& Box = Set.Boxes[Current.FirstBox + Index];
			Result->Track = Track.Index;
			Result->Box = Box;
			if ((Box.Flags & BoxFlags::NoShape) != 0)
			{
				// The reused result retains its previous corners and edges.
				continue;
			}
			const bool bUnmirrored = (Box.Flags & BoxFlags::Unmirrored) != 0;
			const FOrder& Corners = CornerOrders[bUnmirrored ? 0 : Mirror];
			const FOrder& Edges = EdgeOrders[bUnmirrored ? 0 : Mirror];
			const FSpriteBoxShape& Shape = Set.BoxShapes[Box.Shape];
			if (Mode == EBoxInterpolation::Linear && Index < Frames.Next->Boxes)
			{
				const FSpriteBoxShape& Next = ShapeOf(Set, *Frames.Next, Index);
				BlendShape(*Result, Corners, Edges, [&](auto Value) { return Linear(Value(Shape), Value(Next), Track.Time); });
			}
			else if (Mode == EBoxInterpolation::Cubic && Index < Frames.Previous->Boxes && Index < Frames.Next->Boxes
				&& Index < Frames.After->Boxes)
			{
				const FSpriteBoxShape& Previous = ShapeOf(Set, *Frames.Previous, Index);
				const FSpriteBoxShape& Next = ShapeOf(Set, *Frames.Next, Index);
				const FSpriteBoxShape& After = ShapeOf(Set, *Frames.After, Index);
				BlendShape(*Result, Corners, Edges,
					[&](auto Value) { return Cubic(Weights, Value(Previous), Value(Shape), Value(Next), Value(After)); });
			}
			else
			{
				CopyShape(*Result, Shape, Corners, Edges);
			}
		}
	}
}
