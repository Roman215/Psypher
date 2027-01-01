#pragma once

#include "Foundation/Types.h"

#include <array>

namespace Psypher::Simulation
{
	/**
	 * A 4 x 4 matrix as the game's framework keeps one, row by row, transforming row vectors: a point is a row times the
	 * matrix, the translation the last row.
	 */
	struct FMatrix44
	{
		std::array<std::array<float, 4>, 4> Rows{};

		static constexpr FMatrix44 Identity()
		{
			FMatrix44 Matrix;
			for (std::size_t Index = 0; Index < 4; ++Index)
			{
				Matrix.Rows[Index][Index] = 1.0f;
			}
			return Matrix;
		}
	};

	/** A times B, each element's four products summed in pairs, (a0 b0 + a2 b2) + (a1 b1 + a3 b3), as the game sums them. */
	PSYPHERCORE_API FMatrix44 Multiply(const FMatrix44& A, const FMatrix44& B);

	/** Scale in the sprite plane, then rotate about z, x and y. Angles are indexed by axis in radians. */
	PSYPHERCORE_API FMatrix44 ScaleRotateZXY(const std::array<float, 2>& Scale, const std::array<float, 3>& Angles);

	/** The inverse by cofactors, the determinant's reciprocal refined twice from its quotient as the framework refines
	 * its estimate; a singular matrix gives the identity. */
	PSYPHERCORE_API FMatrix44 Invert(const FMatrix44& Matrix);

	/** A point (x, y, 0, 1) times the matrix: its x and y. */
	PSYPHERCORE_API std::array<float, 2> TransformPoint(const FMatrix44& Matrix, float X, float Y);
}
