#include "Presentation/ViewDraw.h"

#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <numeric>

namespace Psypher::Presentation
{
	namespace
	{
		void UpdateMatrices(FViewSettings& Settings)
		{
			Settings.Clip = Simulation::Multiply(Settings.View, Settings.Projection);
			Settings.Pixels = Simulation::Multiply(Settings.Clip, Settings.Viewport);
		}

		int32 WholePixels(float Value) { return static_cast<int32>(Simulation::TruncateToInt64(Value)); }

		int32 ViewportField(float Value)
		{
			return static_cast<int32>(std::min(static_cast<uint32>(Simulation::TruncateToInt32(Value)), 4095u));
		}
	}

	void SetProjection(FViewSettings& Settings, const Simulation::FMatrix44& Projection)
	{
		Settings.Projection = Projection;
		UpdateMatrices(Settings);
	}

	void SetView(FViewSettings& Settings, const Simulation::FMatrix44& View)
	{
		Settings.View = View;
		UpdateMatrices(Settings);
	}

	Simulation::FMatrix44 ViewportMatrix(float X, float Y, float Width, float Height)
	{
		Simulation::FMatrix44 Matrix = Simulation::FMatrix44::Identity();
		Matrix.Rows[0][0] = Width * 0.5f;
		Matrix.Rows[1][1] = Height * -0.5f;
		Matrix.Rows[3][0] = Width * 0.5f + X;
		Matrix.Rows[3][1] = Height * 0.5f + Y;
		return Matrix;
	}

	void SetViewport(FViewSettings& Settings, float X, float Y, float Width, float Height)
	{
		Settings.Rectangle = {X, Y, Width, Height};
		Settings.Viewport = ViewportMatrix(X, Y, Width, Height);
		UpdateMatrices(Settings);
	}

	FDrawView DrawViewOf(const FViewSettings& Settings, float ScreenWidth, float ScreenHeight)
	{
		return {Settings.Clip, Settings.Pixels, ScreenWidth, ScreenHeight};
	}

	std::array<float, 2> ConvertViewPoint(std::array<float, 2> Point, const Simulation::FMatrix44& SourcePixels,
		const Simulation::FMatrix44& DestinationInversePixels, Simulation::EMultiplyAdd Arithmetic)
	{
		const auto Product = [Arithmetic](const std::array<float, 4>& P, const Simulation::FMatrix44& Matrix, std::size_t Axis) {
			const auto& M = Matrix.Rows;
			const float XY = Simulation::MultiplyAdd(P[0], M[0][Axis], P[1] * M[1][Axis], Arithmetic);
			const float XYZ = Simulation::MultiplyAdd(P[2], M[2][Axis], XY, Arithmetic);
			return Simulation::MultiplyAdd(P[3], M[3][Axis], XYZ, Arithmetic);
		};
		const std::array<float, 4> Plane{Point[0], Point[1], 0, 1};
		std::array<float, 4> Pixel{};
		for (std::size_t I = 0; I < Pixel.size(); ++I) { Pixel[I] = Product(Plane, SourcePixels, I); }
		return {Product(Pixel, DestinationInversePixels, 0), Product(Pixel, DestinationInversePixels, 1)};
	}

	FViewBegin BeginView(const FViewSettings& Settings, EViewportRule Viewport, EViewClearRule Clear)
	{
		FViewBegin Begin;
		if ((Settings.Flags & ViewFlags::Viewport) != 0)
		{
			const auto [X, Y, Width, Height] = Settings.Rectangle;
			if (Viewport == EViewportRule::OffsetAndExtent)
			{
				const int32 Left = ViewportField(X);
				const int32 Top = ViewportField(Y);
				Begin.Viewport = std::array<int32, 4>{Left, Top, Left + ViewportField(Width), Top + ViewportField(Height)};
			}
			else
			{
				Begin.Viewport = std::array<int32, 4>{WholePixels(X), WholePixels(Y), WholePixels(Width), WholePixels(Height)};
			}
		}
		Begin.ClearScreen = (Settings.Flags & ViewFlags::ClearScreen) != 0;
		if (Begin.ClearScreen)
		{
			Begin.ClearDepth = Clear == EViewClearRule::BlackAndDepth;
			Begin.ClearColour = Begin.ClearDepth ? ScreenClearColour : Settings.ClearColour;
		}
		return Begin;
	}

	std::vector<uint32> LayerOrder(std::span<const int32> Priorities, uint32 Order)
	{
		std::vector<uint32> Indices(Priorities.size());
		std::iota(Indices.begin(), Indices.end(), 0u);
		if (Order == static_cast<uint32>(ELayerOrder::Ascending))
		{
			std::stable_sort(Indices.begin(), Indices.end(),
				[Priorities](uint32 A, uint32 B) { return Priorities[A] < Priorities[B]; });
		}
		else if (Order == static_cast<uint32>(ELayerOrder::Descending))
		{
			std::stable_sort(Indices.begin(), Indices.end(),
				[Priorities](uint32 A, uint32 B) { return Priorities[A] > Priorities[B]; });
		}
		return Indices;
	}
}
