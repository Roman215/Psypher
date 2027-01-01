#include "Presentation/ScissorDraw.h"

#include "Simulation/Math/SingleFloat.h"

namespace Psypher::Presentation
{
	namespace
	{
		struct FRectangle
		{
			float X = 0.0f;
			float Y = 0.0f;
			float Width = 0.0f;
			float Height = 0.0f;
		};

		/** The screen's units to its pixels: its size truncated to whole pixels over its size. */
		float PixelScale(float Size)
		{
			return static_cast<float>(Simulation::TruncateToInt64(Size)) / Size;
		}

		/** A value held between two edges as the framework holds it: below the first (or no number), the first. */
		float Between(float Value, float Low, float High)
		{
			if (!(Low <= Value))
			{
				return Low;
			}
			return High < Value ? High : Value;
		}

		/** The rectangle cut to the view's, in pixels. */
		FRectangle CutToView(const FRectangle& Rectangle, const FViewSettings& Settings, float ScreenWidth,
			float ScreenHeight)
		{
			const float AcrossScale = PixelScale(ScreenWidth);
			const float DownScale = PixelScale(ScreenHeight);
			const auto [ViewX, ViewY, ViewWidth, ViewHeight] = Settings.Rectangle;
			const float Right = Rectangle.X + Rectangle.Width;
			const float Bottom = Rectangle.Y + Rectangle.Height;
			const float ViewTop = DownScale * ViewY;
			const float ViewLeft = AcrossScale * ViewX;
			const float ViewRight = ViewLeft + AcrossScale * ViewWidth;
			const float ViewBottom = ViewTop + DownScale * ViewHeight;
			FRectangle Cut;
			Cut.X = Between(Rectangle.X, ViewLeft, ViewRight);
			Cut.Y = Between(Rectangle.Y, ViewTop, ViewBottom);
			Cut.Width = Between(Right, ViewLeft, ViewRight) - Cut.X;
			Cut.Height = Between(Bottom, ViewTop, ViewBottom) - Cut.Y;
			return Cut;
		}

		std::array<int32, 4> Edges(const FRectangle& Rectangle)
		{
			const auto Whole = [](float Value) { return static_cast<int32>(Simulation::TruncateToInt64(Value)); };
			const int32 Left = Whole(Rectangle.X);
			const int32 Top = Whole(Rectangle.Y);
			return {Left, Top, Whole(Rectangle.Width) + Left, Whole(Rectangle.Height) + Top};
		}

		float Minimum(float A, float B) { return A < B ? A : B; }
		float Magnitude(float Value) { return Value < 0.0f ? -Value : Value; }
	}

	std::array<int32, 4> ScissorRectangle(const FScissorItem& Item, const FViewSettings& Settings, float ScreenWidth,
		float ScreenHeight)
	{
		const FRectangle Given = {Item.X, Item.Y, Item.Width, Item.Height};
		if (Item.Kind == static_cast<uint32>(EScissorKind::Pixels))
		{
			return Edges(CutToView(Given, Settings, ScreenWidth, ScreenHeight));
		}
		if (Item.Kind == static_cast<uint32>(EScissorKind::Units))
		{
			const auto [ViewX, ViewY, ViewWidth, ViewHeight] = Settings.Rectangle;
			const Simulation::FMatrix44 ToPixels = Simulation::Multiply(Simulation::Multiply(Settings.View, Settings.Projection),
				ViewportMatrix(ViewX, ViewY, ViewWidth, ViewHeight));
			const std::array<float, 2> First = Simulation::TransformPoint(ToPixels, Item.X, Item.Y);
			const std::array<float, 2> Second =
				Simulation::TransformPoint(ToPixels, Item.X + Item.Width, Item.Y + Item.Height);
			const FRectangle Rectangle = {Minimum(First[0], Second[0]), Minimum(First[1], Second[1]),
				Magnitude(Second[0] - First[0]), Magnitude(Second[1] - First[1])};
			return Edges(CutToView(Rectangle, Settings, ScreenWidth, ScreenHeight));
		}
		const float AcrossScale = PixelScale(ScreenWidth);
		const float DownScale = PixelScale(ScreenHeight);
		const auto [ViewX, ViewY, ViewWidth, ViewHeight] = Settings.Rectangle;
		return Edges({AcrossScale * ViewX, DownScale * ViewY, AcrossScale * ViewWidth, DownScale * ViewHeight});
	}
}
