#include "Presentation/CircularShadow.h"

#include "Presentation/DisplayList.h"
#include "Presentation/RefinedSpritePlacement.h"
#include "Simulation/Math/SingleFloat.h"

#include <cmath>

namespace Psypher::Presentation
{
	namespace
	{
		struct FShadowFootprint
		{
			float Left, Right, Top, Bottom;
			uint8 Alpha;
		};

		FShadowFootprint Footprint(const FCircularShadow& Shadow, const FCircularShadowStyle& Style, float CenterX)
		{
			using Simulation::MaximumOf;
			using Simulation::MinimumOf;
			const float Height = Shadow.GroundY - Shadow.SpriteY;
			const float Fraction = MinimumOf(1.0f, MaximumOf(0.0f, Height / Style.ScaleHeight));
			const float Scale = (1.0f - Fraction) + Fraction * Style.MinimumScale;
			const float Radius = MaximumOf(Scale * Shadow.RadiusX, 16.0f);
			const float Depth = Scale * Shadow.RadiusY;
			float Left = CenterX - Radius;
			float Right = CenterX + Radius;
			if (Shadow.HorizontalBounds)
			{
				const auto [A, B] = *Shadow.HorizontalBounds;
				Left = CenterX + Scale * MinimumOf(A, B);
				Right = CenterX + Scale * MaximumOf(A, B);
			}
			const float Fade = MaximumOf(0.0f, Height / Style.FadeHeight);
			const float Opacity = (Fade > 1.0f ? 0.0f : 1.0f - Fade) * (static_cast<float>(Shadow.Alpha) / 255.0f);
			return {Left, Right, MinimumOf(-Depth, Depth), MaximumOf(-Depth, Depth),
				static_cast<uint8>(Simulation::TruncateToInt32(Opacity * 255.0f))};
		}

		struct FShadowProjection
		{
			FDisplayList& List;
			const FCircularShadowStyle& Style;
			const FCircularShadowView& View;
			FShadowFootprint Box;
			float FloorOffset;
			Simulation::FMatrix44 World;

			void Quad(float Left, float Right, float TopLeft, float TopRight, float BottomRight, float BottomLeft,
				float U0, float U1, bool bOnFloor) const
			{
				const float V = static_cast<float>(View.TextureSize.Height);
				const std::array<uint8, 4> Colour{255, 255, 255, Box.Alpha};
				const std::array<FShapeVertex, 4> Vertices{{
					{{Left, TopLeft, 0}, Colour, {U0, 0}}, {{Right, TopRight, 0}, Colour, {U1, 0}},
					{{Right, BottomRight, 0}, Colour, {U1, V}}, {{Left, BottomLeft, 0}, Colour, {U0, V}}
				}};
				FShapeDrawItem Item;
				Item.World = World;
				Item.Kind = static_cast<uint32>(EShapeKind::TriangleFan);
				Item.Flags = bOnFloor ? ShapeDrawFlags::Bilinear : 0;
				Item.Vertices = Vertices;
				Item.Texture = FTextureReference{View.Picture, 1};
				Item.Mask = View.Mask;
				List.Queue(0, 3, 0, Item);
			}

			void OnFloor(const FShadowFloor& Floor, float Shift, bool bIncludeNeighbours) const
			{
				const float Start = (Shift + Floor.Start.X) + FloorOffset;
				const float End = (Shift + Floor.End.X) + FloorOffset;
				const float Width = End - Start;
				float A = (Box.Left - Start) / Width;
				float B = (Box.Right - Start) / Width;
				if (!((A >= 0 || B >= 0) && (A <= 1 || B <= 1)))
				{
					return;
				}
				if (bIncludeNeighbours && A < 0 && Floor.Previous && Floor.Previous != &Floor)
				{
					const float Gap = Start - ((Shift + Floor.Previous->End.X) + FloorOffset);
					OnFloor(*Floor.Previous, std::abs(Gap) >= 1.0f ? Gap : 0.0f, false);
				}
				if (bIncludeNeighbours && B > 1 && Floor.Next && Floor.Next != &Floor)
				{
					const float Gap = End - ((Shift + Floor.Next->Start.X) + FloorOffset);
					OnFloor(*Floor.Next, std::abs(Gap) >= 1.0f ? Gap : 0.0f, false);
				}

				const float TextureWidth = static_cast<float>(View.TextureSize.Width);
				float U0 = 0, U1 = TextureWidth;
				if (A < 0)
				{
					A = 0;
					U0 = TextureWidth * ((Start - Box.Left) / (Box.Right - Box.Left));
				}
				if (B > 1)
				{
					B = 1;
					U1 = TextureWidth * ((End - Box.Left) / (Box.Right - Box.Left));
				}
				float Left = Start + Width * A;
				float Right = Start + Width * B;
				if (View.CameraZoom)
				{
					Left = View.Placement.NearerX(Left);
					Right = View.Placement.NearerX(Right);
					const float CameraLeft = View.Edges ? (*View.Edges)[0] : -400.0f / *View.CameraZoom + View.Placement.X;
					const float CameraRight = View.Edges ? (*View.Edges)[1] : 400.0f / *View.CameraZoom + View.Placement.X;
					if (!(CameraLeft <= Right && Left <= CameraRight))
					{
						return;
					}
				}
				if (!(Left < Right))
				{
					return;
				}
				const float Rise = Floor.End.Y - Floor.Start.Y;
				const float LeftY = (Floor.Start.Y + Rise * A) + Box.Bottom;
				const float RightY = (Floor.Start.Y + Rise * B) + Box.Bottom;
				const float LeftDepth = Floor.Start.ShadowScale * Floor.Start.ShadowLength;
				const float RightDepth = Floor.End.ShadowScale * Floor.End.ShadowLength;
				if (std::abs(Floor.AngleDegrees) <= 90.0f)
				{
					Quad(Left, Right, LeftY - LeftDepth, RightY - RightDepth, RightY + Style.FloorHeight,
						LeftY + Style.FloorHeight, U0, U1, true);
				}
				else
				{
					Quad(Left, Right, LeftY - Style.ReversedFloorHeight, RightY - Style.ReversedFloorHeight,
						RightY + RightDepth, LeftY + LeftDepth, U0, U1, true);
				}
			}
		};
	}

	void QueueCircularShadow(FDisplayList& List, const FCircularShadow& Shadow,
		const FCircularShadowStyle& Style, const FCircularShadowView& View)
	{
		const auto Box = Footprint(Shadow, Style, View.Placement.WrappedX(Shadow.StageX));
		const FShadowProjection Projection{List, Style, View, Box, Shadow.FloorOffsetX,
			ShadowViewMatrix(View.StageView, Style.RenderScale)};
		if (Shadow.Floor)
		{
			Projection.OnFloor(*Shadow.Floor, 0, true);
		}
		else
		{
			Projection.Quad(Box.Left, Box.Right, Box.Top, Box.Top, Box.Bottom, Box.Bottom, 0,
				static_cast<float>(View.TextureSize.Width), false);
		}
	}
}
