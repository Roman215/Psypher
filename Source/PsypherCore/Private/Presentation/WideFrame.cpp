#include "Presentation/DisplayList.h"
#include "Presentation/RefinedViews.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace Psypher::Presentation
{
	namespace
	{
		/** What is drawn at an end goes on past it as a mirror there would show it. */
		constexpr float Mirrored = 1.0f;
		/** Past a band's end its last pixels are drawn out so many times: no more of it is seen there than that it goes on. */
		constexpr float DrawnOut = 256.0f;
		/** How near an edge of the original's screen counts as at it, and how much of a picture may fade at its own. */
		constexpr float Near = 4.0f, Fades = 8.0f;

		/** An item turned over at a line across its view, and drawn out from there; false for one that has no place. */
		bool TurnOver(FDisplayItem& Item, float Line, float Times)
		{
			return std::visit([Line, Times](auto& Each)
			{
				if constexpr (requires { Each.World; })
				{
					for (std::array<float, 4>& Row : Each.World.Rows) { Row[0] *= -Times; }
					Each.World.Rows[3][0] += (1.0f + Times) * Line;
					return true;
				}
				else
				{
					return false;
				}
			}, Item);
		}

		FScissorItem CutAcross(const FViewSettings& Settings, float From, float To)
		{
			const auto [Left, Top, Width, Height] = Settings.Rectangle;
			return {static_cast<uint32>(EScissorKind::Pixels), From, Top, To - From, Height};
		}

		/** A part of an item on the screen, in pixels, across them from the picture's middle. */
		struct FBox
		{
			float Left = std::numeric_limits<float>::max(), Top = Left;
			float Right = -Left, Bottom = -Left;
			/** Its sides are upright and level. */
			bool bStraight = true;

			void Take(float Across, float Down)
			{
				Left = std::min(Left, Across);
				Right = std::max(Right, Across);
				Top = std::min(Top, Down);
				Bottom = std::max(Bottom, Down);
			}
			void Take(const FBox& Other)
			{
				Take(Other.Left, Other.Top);
				Take(Other.Right, Other.Bottom);
				bStraight = bStraight && Other.bStraight;
			}
		};

		/** The box of some corners. */
		FBox BoxOf(std::span<const std::array<float, 2>> Corners)
		{
			constexpr float Level = 1.0f;
			FBox Box;
			for (const auto& [Across, Down] : Corners) { Box.Take(Across, Down); }
			for (const auto& [Across, Down] : Corners)
			{
				Box.bStraight = Box.bStraight && std::min(Across - Box.Left, Box.Right - Across) < Level && std::min(Down - Box.Top, Box.Bottom - Down) < Level;
			}
			return Box;
		}

		std::vector<FBox> BoxesOf(const FDisplayItem& Item, const Simulation::FMatrix44& Pixels, float Middle)
		{
			std::vector<FBox> Boxes;
			const auto Place = [&](const Simulation::FMatrix44& World, float X, float Y)
			{
				const std::array<float, 2> Placed = Simulation::TransformPoint(World, X, Y);
				const std::array<float, 2> Pixel = Simulation::TransformPoint(Pixels, Placed[0], Placed[1]);
				return std::array{Pixel[0] - Middle, Pixel[1]};
			};
			if (const auto* Sprite = std::get_if<FSpriteDrawItem>(&Item); Sprite != nullptr && Sprite->Animation != nullptr && Sprite->Frames[1] != nullptr)
			{
				for (uint32 Index = 0; Index < Sprite->Frames[1]->Parts; ++Index)
				{
					const FSpritePart& Part = Sprite->Animation->Parts[Sprite->Frames[1]->FirstPart + Index];
					if ((Part.Flags & SpritePartFlags::Hidden) != 0 || (Part.Mask & Sprite->HiddenLayers) != 0) { continue; }
					const FSpritePointFan& Fan = Sprite->Animation->PositionFans[Part.Positions];
					const auto Corner = [&](std::size_t Number) { return Place(Sprite->World, Fan[Number].X, Fan[Number].Y); };
					Boxes.push_back(BoxOf(std::array{Corner(1), Corner(2), Corner(3), Corner(4)}));
				}
			}
			else if (const auto* Shape = std::get_if<FShapeDrawItem>(&Item);
				Shape != nullptr && Shape->Kind == static_cast<uint32>(EShapeKind::Rectangles))
			{
				const auto Corner = [&](std::size_t Number)
				{
					const std::array<float, 3>& At = Shape->Vertices[Number].Position;
					return Place(Shape->World, At[0], At[1]);
				};
				for (std::size_t First = 0; First + 1 < Shape->Vertices.size(); First += 2)
				{
					Boxes.push_back(BoxOf(std::array{Corner(First), Corner(First + 1)}));
				}
			}
			return Boxes;
		}

		constexpr float Half = FScreenSpan::Usual * 0.5f;

		/** Where an item is cut to go on from, in pixels across the screen from its middle, and how it does. */
		struct FEnds
		{
			static constexpr float None = std::numeric_limits<float>::max();
			float Left = -None, Right = None;
			float Times = DrawnOut;
		};

		bool FillsAcross(const FBox& Box) { return Box.Left <= Near - Half && Half - Near <= Box.Right; }
		bool FillsDown(const FBox& Box) { return Box.Top <= Near && RefinedScreenHeight - Near <= Box.Bottom; }

		/** A picture of the whole screen goes on from its ends; a band from the edges of the original's screen, for what it is past them
		 * was never seen; a picture moved across the screen from its own ends alone, for all of it was. */
		FEnds EndsOf(const std::vector<FBox>& Boxes, bool bRunsOn, bool bWhole, float HalfWidth)
		{
			FEnds Ends;
			FBox Whole;
			bool bFills = false, bPicture = false;
			for (const FBox& Box : Boxes)
			{
				Whole.Take(Box);
				if (!FillsAcross(Box)) { continue; }
				bFills = true;
				bPicture |= FillsDown(Box);
				Ends.Left = std::max(Ends.Left, Box.Left);
				Ends.Right = std::min(Ends.Right, Box.Right);
			}
			if (bWhole)
			{
				return FillsAcross(Whole) && FillsDown(Whole) ? FEnds{Whole.Left + Fades, Whole.Right - Fades, Mirrored} : FEnds{};
			}
			if (!bFills && bRunsOn && FillsAcross(Whole) && FillsDown(Whole))
			{
				// Many pieces: where they lean there is no end to turn it at but the original screen's.
				bPicture = true;
				Ends = {Whole.bStraight ? Whole.Left : -Half - Fades, Whole.bStraight ? Whole.Right : Half + Fades};
			}
			if (bPicture)
			{
				Ends.Times = Mirrored;
				Ends.Left += Fades;
				Ends.Right -= Fades;
				return Ends;
			}
			if (!bFills && bRunsOn)
			{
				// A plate as high as the screen goes on from its own end, so that what stands on it may come over the edge; one of several
				// side by side from the end of the last, however far past the edge that is.
				FBox Plate;
				bool bPlate = false;
				for (const FBox& Box : Boxes)
				{
					if (FillsDown(Box) && (Box.Left < -Half || Half < Box.Right))
					{
						Plate.Take(Box);
						bPlate = true;
					}
				}
				if (bPlate)
				{
					if (Plate.Left < -Half) { Ends.Left = Plate.Left + Fades; }
					if (Half < Plate.Right) { Ends.Right = Plate.Right - Fades; }
					return Ends;
				}
				for (const FBox& Box : Boxes)
				{
					if (Box.Left < -Half && -Half < Box.Right) { Ends.Left = std::max(Ends.Left, Box.Left + Fades); }
					if (Box.Left < Half && Half < Box.Right) { Ends.Right = std::min(Ends.Right, Box.Right - Fades); }
				}
			}
			if (-HalfWidth < Ends.Left) { Ends.Left = std::max(Ends.Left, -Half); }
			if (Ends.Right < HalfWidth) { Ends.Right = std::min(Ends.Right, Half); }
			return Ends;
		}
	}

	void FDisplayFrame::MoveToSides(uint32 View)
	{
		FDisplayView& Shown = OrderedViews[View];
		const Simulation::FMatrix44& Pixels = Shown.Settings.Pixels;
		const float Unit = Simulation::TransformPoint(Pixels, 1.0f, 0.0f)[0] - Simulation::TransformPoint(Pixels, 0.0f, 0.0f)[0];
		const float Out = std::max(0.0f, Span.Shown - FScreenSpan::Usual) * 0.5f / Unit;
		for (FDisplayItem& Item : Shown.Items)
		{
			FSpriteDrawItem* Sprite = std::get_if<FSpriteDrawItem>(&Item);
			if (Sprite == nullptr) { continue; }
			FBox Whole;
			for (const FBox& Box : BoxesOf(Item, Pixels, Span.Width * 0.5f)) { Whole.Take(Box); }
			if (Whole.Right < 0.0f) { Sprite->World.Rows[3][0] -= Out; }
			else if (0.0f < Whole.Left && Whole.Left < Whole.Right) { Sprite->World.Rows[3][0] += Out; }
		}
	}

	void FDisplayFrame::MirrorBeyond(uint32 View, float Left, float Right)
	{
		FDisplayView& Shown = OrderedViews[View];
		const float Start = Shown.Settings.Rectangle[0], End = Start + Shown.Settings.Rectangle[2];
		const auto EdgeAt = [&](float At)
		{
			return std::clamp(std::round(Simulation::TransformPoint(Shown.Settings.Pixels, At, 0.0f)[0]), Start, End);
		};
		const float First = EdgeAt(Left), Last = EdgeAt(Right);
		if (Shown.Items.empty() || (First <= Start && End <= Last))
		{
			return;
		}
		std::vector<FDisplayItem> Items;
		const auto Show = [&](float From, float To, std::optional<float> Line)
		{
			if (To <= From)
			{
				return;
			}
			Items.push_back(CutAcross(Shown.Settings, From, To));
			for (FDisplayItem Item : Shown.Items)
			{
				if (!Line || TurnOver(Item, *Line, Mirrored))
				{
					Items.push_back(std::move(Item));
				}
			}
		};
		Show(Start, First, Left);
		Show(First, Last, std::nullopt);
		Show(Last, End, Right);
		Items.push_back(FScissorItem{});
		Shown.Items = std::move(Items);
	}

	void FDisplayFrame::RunOn(uint32 View)
	{
		FDisplayView& Shown = OrderedViews[View];
		const Simulation::FMatrix44& Pixels = Shown.Settings.Pixels;
		const float Middle = Span.Width * 0.5f;
		const float Origin = Simulation::TransformPoint(Pixels, 0.0f, 0.0f)[0];
		const float Unit = Simulation::TransformPoint(Pixels, 1.0f, 0.0f)[0] - Origin;
		std::vector<FDisplayItem> Items;
		bool bCut = false;
		for (FDisplayItem& Item : Shown.Items)
		{
			if (const FScissorItem* Scissor = std::get_if<FScissorItem>(&Item))
			{
				bCut = Scissor->Kind != static_cast<uint32>(EScissorKind::View);
			}
			const FSpriteDrawItem* Sprite = std::get_if<FSpriteDrawItem>(&Item);
			const FEnds Ends = bCut ? FEnds() : EndsOf(BoxesOf(Item, Pixels, Middle), Sprite != nullptr && Sprite->bRunsOn,
				Sprite != nullptr && Sprite->bWhole, Middle);
			// It is cut between two pixels, but turned over at the end itself: what lies past that, by however little, would be drawn out too.
			const float Left = Middle + Ends.Left, Right = Middle + Ends.Right;
			const float First = std::max(0.0f, std::round(Left)), Last = std::min(Span.Width, std::round(Right));
			if (First <= 0.0f && Span.Width <= Last)
			{
				Items.push_back(std::move(Item));
				continue;
			}
			for (const auto& [From, To, At] : {std::array{0.0f, First, Left}, {Last, Span.Width, Right}})
			{
				FDisplayItem Copy = Item;
				if (From < To && TurnOver(Copy, (At - Origin) / Unit, Ends.Times))
				{
					Items.push_back(CutAcross(Shown.Settings, From, To));
					Items.push_back(std::move(Copy));
				}
			}
			Items.push_back(CutAcross(Shown.Settings, First, Last));
			Items.push_back(std::move(Item));
			Items.push_back(FScissorItem{});
		}
		Shown.Items = std::move(Items);
	}
}
