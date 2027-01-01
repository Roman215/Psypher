#include "Presentation/StageShadowBands.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>

namespace Psypher::Presentation::StageShadow
{
	namespace
	{
		uint8 WeightedByte(uint8 Value, float Weight)
		{
			const float Scaled = ((Weight * static_cast<float>(Value)) * (1.0f / 255.0f)) * 255.0f;
			return static_cast<uint8>(std::clamp(Simulation::TruncateToInt32(Scaled), 0, 255));
		}

		FShapeVertex Midpoint(const FShapeVertex& A, const FShapeVertex& B)
		{
			FShapeVertex Mid{};
			for (std::size_t Axis = 0; Axis < 2; ++Axis)
			{
				Mid.Position[Axis] = (A.Position[Axis] + B.Position[Axis]) * 0.5f;
				Mid.Texel[Axis] = (A.Texel[Axis] + B.Texel[Axis]) * 0.5f;
			}
			for (std::size_t I = 0; I < 4; ++I)
			{
				const int Sum = A.Colour[I] + B.Colour[I];
				// The framework saturates the sum before halving the component.
				Mid.Colour[I] = static_cast<uint8>(std::min(Sum, 255) / 2);
			}
			return Mid;
		}

		void TransformTexels(FColumn& Side, const Simulation::FMatrix44& M)
		{
			for (auto& Vertex : Side)
			{
				const auto [X, Y] = Vertex.Texel;
				for (std::size_t Axis = 0; Axis < 2; ++Axis)
				{
					const float U = X * M.Rows[0][Axis], V = Y * M.Rows[1][Axis];
					Vertex.Texel[Axis] = M.Rows[3][Axis] + (U + V);
				}
			}
		}
	}

	void QueueBands(FDisplayList& List, std::span<FColumn> Columns, const Simulation::FMatrix44& Matrix,
		const FStageShadowMaterial& Material, bool Fade)
	{
		for (auto& Side : Columns)
		{
			TransformTexels(Side, Matrix);
		}
		FShapeDrawItem Item;
		Item.Kind = static_cast<uint32>(EShapeKind::TriangleFan);
		Item.Blend = 2;
		Item.Flags = ShapeDrawFlags::Bilinear;
		Item.Texture = Material.Surface;
		Item.Mask = Material.Mask;
		for (std::size_t Row = 0; Row < 3; ++Row)
		{
			for (std::size_t I = 1; I < Columns.size(); ++I)
			{
				const auto& L = Columns[I - 1];
				const auto& R = Columns[I];
				const bool Base = Row == 0 && !Fade;
				const auto& A = Base ? R[Row] : L[Row + 1];
				const auto& B = Base ? L[Row] : R[Row + 1];
				const auto& C = Base ? L[Row + 1] : R[Row];
				const auto& D = Base ? R[Row + 1] : L[Row];
				const std::array Vertices{Midpoint(C, D), D, A, Midpoint(A, B), B, C};
				Item.Vertices = Vertices;
				List.Queue(Material.View, 2, 0, Item);
			}
		}
	}

	namespace
	{
		FColumn Middle(const FColumn& Left, const FColumn& Right, float LeftWeight)
		{
			FColumn Mid{};
			const float RightWeight = 1.0f - LeftWeight;
			for (std::size_t Row = 0; Row < Mid.size(); ++Row)
			{
				for (std::size_t Axis = 0; Axis < 2; ++Axis)
				{
					Mid[Row].Texel[Axis] = LeftWeight * Left[Row].Texel[Axis] + RightWeight * Right[Row].Texel[Axis];
					Mid[Row].Position[Axis] =
						LeftWeight * Left[Row].Position[Axis] + RightWeight * Right[Row].Position[Axis];
				}
				for (std::size_t Channel = 0; Channel < 4; ++Channel)
				{
					const int Sum = WeightedByte(Left[Row].Colour[Channel], LeftWeight)
						+ WeightedByte(Right[Row].Colour[Channel], RightWeight);
					Mid[Row].Colour[Channel] = static_cast<uint8>(std::min(Sum, 255));
				}
			}
			return Mid;
		}

		void QueueEdge(FDisplayList& List, FColumn Outer, const FColumn& Mid, float LinkX, bool LeftEdge,
			const Simulation::FMatrix44& Matrix, const FStageShadowMaterial& Material)
		{
			const float Width = LeftEdge ? Mid[0].Position[0] - Outer[0].Position[0]
				: Outer[0].Position[0] - Mid[0].Position[0];
			const float Ratio = Material.EdgeLength / Width;
			// The right-end subdivision retains a negative fraction when opposite cuts cross.
			const float T = LeftEdge ? (Ratio >= 0 ? Simulation::MinimumOf(1.0f, Ratio) : 0.0f)
				: Simulation::MinimumOf(Ratio, 1.0f);
			const float Alpha = LinkX == 0 ? 0 : std::clamp((LinkX - Material.Cut) / Material.EdgeLength, 0.0f, 1.0f);
			FColumn Inner = Mid;
			for (std::size_t Row = 0; Row < Mid.size(); ++Row)
			{
				Outer[Row].Colour[3] = static_cast<uint8>(Simulation::TruncateToInt32(Alpha * Outer[Row].Colour[3]));
				for (std::size_t Axis = 0; Axis < 2; ++Axis)
				{
					const float From = Outer[Row].Position[Axis];
					Inner[Row].Position[Axis] = From + T * (Mid[Row].Position[Axis] - From);
					const float Texel = Outer[Row].Texel[Axis];
					Inner[Row].Texel[Axis] = Texel + T * (Mid[Row].Texel[Axis] - Texel);
				}
			}
			auto Columns = LeftEdge ? std::array{Outer, Inner, Mid} : std::array{Mid, Inner, Outer};
			QueueBands(List, Columns, Matrix, Material, false);
		}
	}

	void QueueJoinedBands(FDisplayList& List, const FColumn& Left, const FColumn& Right, const FStageShadowFloor& Floor,
		const Simulation::FMatrix44& Matrix, const FStageShadowMaterial& Material)
	{
		const auto& L = Floor.Left;
		const auto& R = Floor.Right;
		if (!L.Open && !R.Open)
		{
			std::array Columns{Left, Right};
			QueueBands(List, Columns, Matrix, Material, false);
			return;
		}
		const float LeftWeight = L.Open && R.Open ? 0.5f : (L.Open ? 0.0f : 1.0f);
		const auto Mid = Middle(Left, Right, LeftWeight);
		if (L.Open)
		{
			QueueEdge(List, Left, Mid, L.LinkX, true, Matrix, Material);
		}
		if (R.Open)
		{
			QueueEdge(List, Right, Mid, R.LinkX, false, Matrix, Material);
		}
	}
}
