#include "Simulation/Combat/StrikeBoxes.h"

#include "Simulation/Math/Matrix44.h"
#include "Simulation/Sprites/PosedBox.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		/** The box records' kind word for each kind an object keeps; the fourth is not taken from the sprites. */
		constexpr std::array<uint32, 3> KindWords = {1, 2, 7};

		struct FPoint
		{
			float X = 0, Y = 0;
		};

		/** A polygon's edge: its end points and its unit normal (the edge turned a quarter, toward the inside). */
		struct FEdge
		{
			FPoint Start, End, Normal;
		};

		/** A box's polygon: its four corners joined in order. */
		using FPolygon = std::array<FEdge, 4>;

		FPolygon MakePolygon(const std::array<FPoint, 4>& Corners)
		{
			FPolygon Polygon;
			for (std::size_t Index = 0; Index < 4; ++Index)
			{
				FEdge& Edge = Polygon[Index];
				Edge.Start = Corners[Index];
				Edge.End = Corners[(Index + 1) % 4];
				const float DX = Edge.End.X - Edge.Start.X, DY = Edge.End.Y - Edge.Start.Y;
				const float Length = std::sqrt(DX * DX + DY * DY);
				if (Length >= 1.1920929e-07f)
				{
					const float Inverse = 1.0f / Length;
					Edge.Normal = {Inverse * -DY, DX * Inverse};
				}
			}
			return Polygon;
		}

		/** Which side of each other each pair of edges lies on, counted over the sixteen pairs of two polygons. */
		struct FSides
		{
			int32 First = 0, Second = 0;
		};

		/**
		 * Whether the first edge, followed from its start, crosses the second edge's line inward within the second
		 * edge; each pair also counts the sides its ends are on.
		 */
		bool EdgesCross(const FEdge& A, const FEdge& B, FSides& Sides)
		{
			const float AX = A.End.X - A.Start.X, AY = A.End.Y - A.Start.Y;
			const float FX = B.Start.X - A.Start.X, FY = B.Start.Y - A.Start.Y;
			const float BX = B.End.X - B.Start.X, BY = B.End.Y - B.Start.Y;
			const float NX = -B.Normal.X, NY = -B.Normal.Y;
			const float Denominator = AX * NX + AY * NY;
			Sides.First += AX * FY - AY * FX < 0.0f ? 1 : -1;
			Sides.Second += FX * BY - FY * BX < 0.0f ? 1 : -1;
			if (Denominator == 0.0f)
			{
				return false;
			}
			const float Near = FX * NX + FY * NY;
			const float Far = (B.Start.X - A.End.X) * NX + (B.Start.Y - A.End.Y) * NY;
			if (!(0.0f < Near && Far < 0.0f))
			{
				return false;
			}
			const float T = Near / Denominator;
			const float PX = A.Start.X + AX * T, PY = A.Start.Y + AY * T;
			const float Along = std::fabs(B.Start.Y - B.End.Y) <= std::fabs(B.Start.X - B.End.X)
				? (PX - B.Start.X) / BX : (PY - B.Start.Y) / BY;
			return 0.0f <= Along && Along <= 1.0f;
		}

		/** Two polygons overlap where an edge of the first crosses one of the second, or one lies inside the other. */
		bool PolygonsOverlap(const FPolygon& A, const FPolygon& B)
		{
			FSides Sides;
			for (const FEdge& First : A)
			{
				for (const FEdge& Second : B)
				{
					if (EdgesCross(First, Second, Sides))
					{
						return true;
					}
				}
			}
			return Sides.Second == -16 || Sides.Second == 16 || Sides.First == -16 || Sides.First == 16;
		}

		/** Each posed box of a kind word: its corners placed by its track's world matrix. */
		template <typename TVisit>
		void ForEachBox(const Simulation::FSprite& Sprite, uint32 Kind, TVisit&& Visit,
			const Simulation::FMatrix44* Placement = nullptr)
		{
			const auto Count = std::min<std::size_t>(Sprite.BoxesUsed, Sprite.Boxes.size());
			for (std::size_t Index = 0; Index < Count; ++Index)
			{
				const Simulation::FSpriteBoxResult& Box = Sprite.Boxes[Index];
				if (Box.Box.Kind != Kind || Box.Track >= Sprite.Tracks.size())
				{
					continue;
				}
				// The track's world matrix, or its own through another placement of the sprite.
				const Simulation::FSpriteTrack& Track = Sprite.Tracks[Box.Track];
				const Simulation::FMatrix44 Matrix = Placement != nullptr ? Simulation::Multiply(Track.Local, *Placement)
					: Track.World;
				const Simulation::FPosedBox Posed{Box, Matrix};
				std::array<FPoint, 4> Corners;
				for (std::size_t Corner = 0; Corner < 4; ++Corner)
				{
					const auto [X, Y] = Posed.Corner(Corner, Simulation::EMultiplyAdd::Rounded);
					Corners[Corner] = {X, Y};
				}
				Visit(Corners);
			}
		}

		void Join(FStrikeBox& Into, const FStrikeBox& Box)
		{
			Into.X0 = std::min(Into.X0, Box.X0);
			Into.Y0 = std::min(Into.Y0, Box.Y0);
			Into.X1 = std::max(Into.X1, Box.X1);
			Into.Y1 = std::max(Into.Y1, Box.Y1);
		}
	}

	FStrikeBox FStrikeBox::At(float X, float Y) const
	{
		if (Empty())
		{
			return *this;
		}
		return {X0 + X, Y0 + Y, X1 + X, Y1 + Y, Depth};
	}

	FStrikeBox FStrikeBox::Centred(float X, float Y, float Width, float Height)
	{
		const float Right = Width * 0.5f + X, Left = X - Width * 0.5f;
		const float Bottom = Height * 0.5f + Y, Top = Y - Height * 0.5f;
		return {std::min(Left, Right), std::min(Top, Bottom), std::max(Left, Right), std::max(Top, Bottom), 0.0f};
	}

	bool FStrikeBox::Overlap(const FStrikeBox& A, const FStrikeBox& B, FStrikeBox& Result)
	{
		if (A.X1 < B.X0 || B.X1 < A.X0 || A.Y1 < B.Y0 || B.Y1 < A.Y0)
		{
			return false;
		}
		FStrikeBox Joined;
		if (B.X0 < A.X0 || A.X1 < B.X1 || B.Y0 < A.Y0 || A.Y1 < B.Y1)
		{
			// The second is not inside the first: the overlap itself, without a depth.
			const float Left = std::max(A.X0, B.X0), Right = std::min(A.X1, B.X1);
			const float Top = std::max(A.Y0, B.Y0), Bottom = std::min(A.Y1, B.Y1);
			Joined = {std::min(Left, Right), std::min(Top, Bottom), std::max(Left, Right), std::max(Top, Bottom), 0.0f};
		}
		else
		{
			// The first holds the second: the second, with its depth.
			Joined = B;
		}
		if (Joined.Empty())
		{
			return false;
		}
		Result = Joined;
		return true;
	}

	FStrikeBoxes FStrikeBoxes::Measure(std::span<const Simulation::FSprite* const> Sprites)
	{
		FStrikeBoxes Boxes;
		for (const Simulation::FSprite* Sprite : Sprites)
		{
			// Each box's corners through its track's own matrix and the sprite's placement, less where it stands.
			Simulation::FMatrix44 Placement = Sprite->Matrix;
			Placement.Rows[3] = {0.0f, 0.0f, 0.0f, Placement.Rows[3][3]};
			for (std::size_t Kind = 0; Kind < KindWords.size(); ++Kind)
			{
				ForEachBox(*Sprite, KindWords[Kind], [&](const std::array<FPoint, 4>& Corners)
				{
					FStrikeBox Box;
					for (const FPoint& Corner : Corners)
					{
						Join(Box, {Corner.X, Corner.Y, Corner.X, Corner.Y, 0.0f});
					}
					Join(Boxes.Kinds[Kind], Box);
					Join(Boxes.Kinds[StrikeKind::Bounds], Box);
				}, &Placement);
			}
			// The playing animation's own extent joins the bounds, mirrored with the sprite.
			if (Sprite->Set != nullptr && 0 <= Sprite->Animation)
			{
				const std::array<float, 4>& Extent = Sprite->Set->Animations[Sprite->Animation].Bounds;
				float Left = std::min(Extent[0], Extent[2]), Right = std::max(Extent[0], Extent[2]);
				if ((Sprite->Flags & Simulation::SpriteFlags::MirrorX) != 0)
				{
					const float Mirrored = -Right;
					Right = -Left;
					Left = Mirrored;
				}
				FStrikeBox& Bounds = Boxes.Kinds[StrikeKind::Bounds];
				Bounds.X0 = std::min(Bounds.X0, Left);
				Bounds.Y0 = std::min(Bounds.Y0, std::min(Extent[1], Extent[3]));
				Bounds.X1 = std::max(Bounds.X1, Right);
				Bounds.Y1 = std::max(Bounds.Y1, std::max(Extent[1], Extent[3]));
			}
		}
		return Boxes;
	}

	bool SpriteHasBox(const Simulation::FSprite& Sprite, uint32 Kind)
	{
		bool bFound = false;
		ForEachBox(Sprite, Kind, [&](const std::array<FPoint, 4>&) { bFound = true; });
		return bFound;
	}

	uint32 SpriteBoxCount(const Simulation::FSprite& Sprite, uint32 Kind)
	{
		uint32 Count = 0;
		ForEachBox(Sprite, Kind, [&](const std::array<FPoint, 4>&) { ++Count; });
		return Count;
	}

	bool SpriteBoxesOverlap(const Simulation::FSprite& A, uint32 KindA, const Simulation::FSprite& B, uint32 KindB,
		float OffsetX)
	{
		bool bOverlap = false;
		ForEachBox(A, KindA, [&](const std::array<FPoint, 4>& First)
		{
			if (bOverlap)
			{
				return;
			}
			std::array<FPoint, 4> Moved = First;
			for (FPoint& Corner : Moved)
			{
				Corner.X += OffsetX;
			}
			const FPolygon Polygon = MakePolygon(Moved);
			ForEachBox(B, KindB, [&](const std::array<FPoint, 4>& Second)
			{
				if (!bOverlap && PolygonsOverlap(Polygon, MakePolygon(Second)))
				{
					bOverlap = true;
				}
			});
		});
		return bOverlap;
	}
}
