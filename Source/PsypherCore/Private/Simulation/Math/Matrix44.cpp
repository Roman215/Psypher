#include "Simulation/Math/Matrix44.h"

namespace Psypher::Simulation
{
	FMatrix44 Multiply(const FMatrix44& A, const FMatrix44& B)
	{
		FMatrix44 Product;
		for (std::size_t Row = 0; Row < 4; ++Row)
		{
			const std::array<float, 4>& Left = A.Rows[Row];
			for (std::size_t Column = 0; Column < 4; ++Column)
			{
				const float Even = Left[0] * B.Rows[0][Column] + Left[2] * B.Rows[2][Column];
				const float Odd = Left[1] * B.Rows[1][Column] + Left[3] * B.Rows[3][Column];
				Product.Rows[Row][Column] = Even + Odd;
			}
		}
		return Product;
	}

	std::array<float, 2> TransformPoint(const FMatrix44& Matrix, float X, float Y)
	{
		std::array<float, 2> Point{};
		for (std::size_t Column = 0; Column < 2; ++Column)
		{
			// The point's z (0) and w (1) as the game multiplies them: (x m0 + y m1) + 0 m2, then + 1 m3.
			const float Planar = X * Matrix.Rows[0][Column] + Y * Matrix.Rows[1][Column];
			const float Flat = Planar + 0.0f * Matrix.Rows[2][Column];
			Point[Column] = Flat + 1.0f * Matrix.Rows[3][Column];
		}
		return Point;
	}

	FMatrix44 Invert(const FMatrix44& Matrix)
	{
		const auto& M = Matrix.Rows;
		const auto Minor = [&](int R0, int R1, int R2, int C0, int C1, int C2) {
			return M[R0][C0] * (M[R1][C1] * M[R2][C2] - M[R1][C2] * M[R2][C1])
				- M[R0][C1] * (M[R1][C0] * M[R2][C2] - M[R1][C2] * M[R2][C0])
				+ M[R0][C2] * (M[R1][C0] * M[R2][C1] - M[R1][C1] * M[R2][C0]);
		};
		FMatrix44 Cofactors;
		for (int Row = 0; Row < 4; ++Row)
		{
			for (int Column = 0; Column < 4; ++Column)
			{
				std::array<int, 3> Rs{}, Cs{};
				for (int I = 0, N = 0; I < 4; ++I) { if (I != Row) { Rs[N++] = I; } }
				for (int I = 0, N = 0; I < 4; ++I) { if (I != Column) { Cs[N++] = I; } }
				const float Value = Minor(Rs[0], Rs[1], Rs[2], Cs[0], Cs[1], Cs[2]);
				Cofactors.Rows[Column][Row] = (Row + Column) % 2 == 0 ? Value : -Value;
			}
		}
		const float Determinant = M[0][0] * Cofactors.Rows[0][0] + M[0][1] * Cofactors.Rows[1][0]
			+ M[0][2] * Cofactors.Rows[2][0] + M[0][3] * Cofactors.Rows[3][0];
		if (Determinant == 0.0f)
		{
			return FMatrix44::Identity();
		}
		float Reciprocal = 1.0f / Determinant;
		for (int Step = 0; Step < 2; ++Step)
		{
			Reciprocal = (Reciprocal + Reciprocal) - Reciprocal * (Reciprocal * Determinant);
		}
		for (auto& Row : Cofactors.Rows)
		{
			for (float& Value : Row) { Value *= Reciprocal; }
		}
		return Cofactors;
	}
}
