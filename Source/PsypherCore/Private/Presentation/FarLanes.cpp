#include "Presentation/FarLanes.h"

#include "Presentation/DisplayList.h"
#include "Simulation/StageCamera.h"
#include "Simulation/StageLayers.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace Psypher::Presentation
{
	namespace
	{
		/** The stages are painted for a camera this far off, whatever they let it do. */
		constexpr float Farthest = 0.8f;
		/** A piece may fall so far short and still fill the view, and a whole row of them, which something nearer hides there. */
		constexpr float Short = 6.0f, RowShort = 40.0f;
		/** How far apart two may stand side by side, and how much of one fades at its edge. */
		constexpr float Apart = 1.0f, Fades = 6.0f;
		constexpr float BetweenRows = 16.0f;
		/** The moments of its animation a picture is looked at. */
		constexpr int32 Moments = 12;

		using FRun = std::array<float, 2>;

		/** What a piece covers of a row. */
		std::optional<FRun> RunOf(const FPaintedPiece& Piece, float Row)
		{
			std::optional<FRun> Run;
			for (std::size_t Corner = 0; Corner < Piece.size(); ++Corner)
			{
				const auto& [X0, Y0] = Piece[Corner];
				const auto& [X1, Y1] = Piece[(Corner + 1) % Piece.size()];
				if ((Y0 <= Row) == (Y1 <= Row)) { continue; }
				const float At = X0 + (Row - Y0) / (Y1 - Y0) * (X1 - X0);
				Run = Run ? FRun{std::min((*Run)[0], At), std::max((*Run)[1], At)} : FRun{At, At};
			}
			return Run;
		}

		/** The pieces of a picture as it looks at a time of its animation. */
		void AddPieces(const FPaintedPicture& Picture, float Time, std::vector<FPaintedPiece>& Pieces)
		{
			using namespace Simulation;
			FSprite Sprite = *Picture.Sprite;
			if (Sprite.Set == nullptr || !Sprite.SetAnimation(Sprite.Animation, Time, nullptr)) { return; }
			Sprite.Update(false, nullptr);
			Sprite.Matrix = Picture.World;
			Sprite.Pose();
			constexpr uint8 Corners[] = {1, 2, 3, 4};
			for (const FSpriteTrack& Track : Sprite.Tracks)
			{
				const FSpriteFrame* Frame = Track.Frames[1];
				if (Frame == nullptr || (Track.Flags & (SpriteTrackFlags::Stopped | SpriteTrackFlags::Hidden)) != 0 || Track.Colour.A == 0
					|| (Track.KeyFlags & SpriteKeyFlags::NoDisplayItem) != 0)
				{
					continue;
				}
				for (uint32 Index = 0; Index < Frame->Parts; ++Index)
				{
					const FSpritePart& Part = Sprite.Set->Parts[Frame->FirstPart + Index];
					if ((Part.Flags & SpritePartFlags::Hidden) != 0) { continue; }
					const FSpritePointFan& Fan = Sprite.Set->PositionFans[Part.Positions];
					FPaintedPiece& Piece = Pieces.emplace_back();
					for (std::size_t Corner = 0; Corner < Piece.size(); ++Corner)
					{
						const FSpritePoint& Point = Fan[Corners[Corner]];
						Piece[Corner] = TransformPoint(Track.World, Point.X, Point.Y);
					}
				}
			}
		}

		/** How long the longest of its tracks goes on. */
		int32 LengthOf(const Simulation::FSprite& Sprite)
		{
			if (Sprite.Set == nullptr || Sprite.Animation < 0) { return 0; }
			const FSpriteAnimation& Animation = Sprite.Set->Animations[static_cast<std::size_t>(Sprite.Animation)];
			int32 Lasts = 0;
			for (std::size_t Track = 0; Track < Animation.Tracks; ++Track)
			{
				Lasts = std::max(Lasts, Sprite.Set->Sequences[Animation.FirstSequence + Track].Duration);
			}
			return Lasts;
		}
	}

	FPaintedSpan PaintedSpan(const FStageCameraLayout& Layout, const FLaneFields& Lane, std::span<const FPaintedPiece> Pieces)
	{
		FPaintedSpan Span;
		const bool bStands = Lane.ScrollX == 0.0f;
		if (Lane.LoopLane || Lane.AttachPlayer || Lane.AttachSpotTarget || (Layout.Loop && !bStands))
		{
			return Span;
		}
		const float Zoom = Lane.InvGameZoom ? 1.0f : std::max(Layout.MinimumZoom, Farthest);
		const float HalfWidth = 400.0f / Zoom, HalfHeight = 224.0f / Zoom;
		const FStageCameraBounds& Bounds = Layout.Bounds;
		const float Middle = (Bounds.Left + Bounds.Right) * 0.5f, MiddleDown = (Bounds.Top + Bounds.Bottom) * 0.5f;
		const float AtLeft = bStands ? 0.0f : Lane.ScrollX * std::min(Bounds.Left + 16.0f + HalfWidth, Middle);
		const float AtRight = bStands ? 0.0f : Lane.ScrollX * std::max(Bounds.Right - 16.0f - HalfWidth, Middle);
		const float Top = Lane.ScrollY * std::min(Bounds.Top + HalfHeight, MiddleDown) - HalfHeight;
		const float Bottom = Lane.ScrollY * std::max(Bounds.Bottom - HalfHeight, MiddleDown) + HalfHeight;

		const auto Take = [&](const FRun& Run, float MayLack, float Inward)
		{
			if (Run[0] <= AtLeft - HalfWidth + MayLack && AtLeft + Inward <= Run[1]) { Span.Left = std::max(Span.Left, Run[0] + Fades); }
			if (Run[0] <= AtRight - Inward && AtRight + HalfWidth - MayLack <= Run[1]) { Span.Right = std::min(Span.Right, Run[1] - Fades); }
		};
		std::vector<std::vector<FRun>> Rows(static_cast<std::size_t>(std::max(0.0f, (Bottom - Top) / BetweenRows)));
		const auto RowAt = [&](std::size_t Row) { return Top + (static_cast<float>(Row) + 0.5f) * BetweenRows; };
		for (const FPaintedPiece& Piece : Pieces)
		{
			const auto [Highest, Lowest] = std::ranges::minmax(std::array{Piece[0][1], Piece[1][1], Piece[2][1], Piece[3][1]});
			const float First = std::max(0.0f, std::floor((Highest - Top) / BetweenRows - 0.5f));
			for (std::size_t Row = static_cast<std::size_t>(std::min(First, static_cast<float>(Rows.size()))); Row < Rows.size() && RowAt(Row) <= Lowest; ++Row)
			{
				if (const std::optional<FRun> Run = RunOf(Piece, RowAt(Row)))
				{
					Rows[Row].push_back(*Run);
					Take(*Run, Short, HalfWidth - Short);
				}
			}
		}
		// Several side by side; what lies on the far side of its middle may be hidden by the stage.
		bool bAtLeft = false, bAtRight = false;
		for (std::vector<FRun>& Row : Rows)
		{
			std::ranges::sort(Row);
			for (std::size_t First = 0, Next = 0; First < Row.size(); First = Next)
			{
				FRun Whole = Row[First];
				for (Next = First + 1; Next < Row.size() && Row[Next][0] <= Whole[1] + Apart; ++Next)
				{
					Whole[1] = std::max(Whole[1], Row[Next][1]);
				}
				Take(Whole, RowShort, 0.0f);
				bAtLeft |= Whole[0] <= Short - HalfWidth && Whole[1] < 0.0f;
				bAtRight |= HalfWidth - Short <= Whole[1] && 0.0f < Whole[0];
			}
		}
		Span.bAtSides = bStands && bAtLeft && bAtRight && Span.Left == -FPaintedSpan::Endless && Span.Right == FPaintedSpan::Endless;
		return Span;
	}

	FPaintedSpan PaintedSpan(const FStageCameraLayout& Layout, const FLaneFields& Lane, std::span<const FPaintedPicture> Pictures, bool bBefore)
	{
		FPaintedSpan Span;
		std::vector<FPaintedPiece> Pieces;
		for (int32 Moment = 0; Moment < Moments; ++Moment)
		{
			Pieces.clear();
			for (const FPaintedPicture& Each : Pictures)
			{
				AddPieces(Each, static_cast<float>(LengthOf(*Each.Sprite) * Moment / Moments), Pieces);
			}
			const FPaintedSpan Then = PaintedSpan(Layout, Lane, Pieces);
			Span = {std::max(Span.Left, Then.Left), std::min(Span.Right, Then.Right), bBefore && Then.bAtSides && (Moment == 0 || Span.bAtSides)};
		}
		return Span;
	}

	void FFarLanes::Follow(const FStageCameraLayout& Layout, const FStageLayers& Layers, std::span<const FStageScenerySprite* const> Scenery)
	{
		std::vector<std::vector<FPaintedPicture>> Far(Layout.Lanes.size());
		std::vector<int32> Now;
		for (const FStageScenerySprite* Item : Scenery)
		{
			const FStageItemState* State = Layers.Item(Item->Item.ItemIndex);
			const std::size_t Lane = static_cast<std::size_t>(Item->Item.View - 1);
			if (State != nullptr && State->Active() && Lane < Layout.Lanes.size() && !Layout.Lanes[Lane].LoopLane
				&& static_cast<uint32>(Item->Item.View) != Layout.CharacterView)
			{
				Far[Lane].push_back({&Item->Sprite, Item->DrawMatrix});
				Now.push_back(Item->Item.ItemIndex);
			}
		}
		if (Now == Shown && Spans.size() == Layout.Lanes.size())
		{
			return;
		}
		Shown = std::move(Now);
		Spans.clear();
		for (std::size_t Lane = 0; Lane < Far.size(); ++Lane)
		{
			Spans.push_back(PaintedSpan(Layout, Layout.Lanes[Lane], Far[Lane], Layout.CharacterView.value_or(0) < Lane + 1));
		}
	}

	void FFarLanes::Extend(FDisplayFrame& Frame) const
	{
		for (std::size_t Lane = 0; Lane < Spans.size(); ++Lane)
		{
			if (Spans[Lane].bAtSides)
			{
				Frame.MoveToSides(static_cast<uint32>(Lane + 1));
				continue;
			}
			Frame.MirrorBeyond(static_cast<uint32>(Lane + 1), Spans[Lane].Left, Spans[Lane].Right);
		}
	}
}
