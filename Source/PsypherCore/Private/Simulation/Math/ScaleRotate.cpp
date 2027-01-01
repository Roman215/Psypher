#include "Simulation/Math/Matrix44.h"
#include "Simulation/Math/SineCosine.h"

namespace Psypher::Simulation
{
	FMatrix44 ScaleRotateZXY(const std::array<float, 2>& Scale, const std::array<float, 3>& Angles)
	{
		FMatrix44 Matrix;
		Matrix.Rows[0][0] = Scale[0];
		Matrix.Rows[1][1] = Scale[1];
		Matrix.Rows[2][2] = 1.0f;
		Matrix.Rows[3][3] = 1.0f;
		if (Angles[2] != 0.0f)
		{
			const FSineCosine Z = SineCosine(Angles[2]);
			FMatrix44 Rotation = FMatrix44::Identity();
			Rotation.Rows[0] = {Z.Cosine, Z.Sine, 0.0f, 0.0f};
			Rotation.Rows[1] = {-Z.Sine, Z.Cosine, 0.0f, 0.0f};
			Matrix = Multiply(Matrix, Rotation);
		}
		if (Angles[0] != 0.0f)
		{
			const FSineCosine X = SineCosine(Angles[0]);
			FMatrix44 Rotation = FMatrix44::Identity();
			Rotation.Rows[1] = {0.0f, X.Cosine, X.Sine, 0.0f};
			Rotation.Rows[2] = {0.0f, -X.Sine, X.Cosine, 0.0f};
			Matrix = Multiply(Matrix, Rotation);
		}
		if (Angles[1] != 0.0f)
		{
			const FSineCosine Y = SineCosine(Angles[1]);
			FMatrix44 Rotation = FMatrix44::Identity();
			Rotation.Rows[0] = {Y.Cosine, 0.0f, -Y.Sine, 0.0f};
			Rotation.Rows[2] = {Y.Sine, 0.0f, Y.Cosine, 0.0f};
			Matrix = Multiply(Matrix, Rotation);
		}
		return Matrix;
	}
}
