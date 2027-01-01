#include "Formats/Cri/HcaTransform.h"

#include "Formats/Cri/Data/HcaTableData.h"

#include <array>

namespace Psypher::Cri
{
	namespace
	{
		using FBlock = std::array<float, HcaSubframeSamples>;

		/** Whether the rotating constants change sign after a group: the library's own pattern. */
		constexpr bool Flips(int32 Group)
		{
			return (Group & 1) == 0 || Group % 8 == 3;
		}

		/** Eight-point butterflies over the coefficients, sixteen of them, spread to strides of 16. */
		void FirstStage(std::span<const float, HcaSubframeSamples> In, FBlock& Work)
		{
			for (std::size_t J = 0; J < 16; ++J)
			{
				const float* A = &In[8 * J];
				const float S01 = A[0] + A[1], Dif01 = A[0] - A[1], S23 = A[2] + A[3], Dif23 = A[2] - A[3];
				const float S45 = A[4] + A[5], Dif45 = A[4] - A[5], S67 = A[6] + A[7], Dif67 = A[6] - A[7];
				const float T0 = S01 + S23, T1 = S01 - S23, T2 = S45 + S67, T3 = S45 - S67;
				const float U0 = Dif01 + Dif23, U1 = Dif45 + Dif67, U2 = Dif45 - Dif67, U3 = Dif01 - Dif23;
				Work[J] = T0 + T2;
				Work[16 + J] = T0 - T2;
				Work[32 + J] = T1 + T3;
				Work[48 + J] = T1 - T3;
				Work[64 + J] = U0 + U1;
				Work[80 + J] = U0 - U1;
				Work[96 + J] = U3 + U2;
				Work[112 + J] = U3 - U2;
			}
		}

		/** Sixteen-point butterflies on each run of 16, in place. */
		void SecondStage(FBlock& Work)
		{
			for (std::size_t Run = 0; Run < 8; ++Run)
			{
				float* X = &Work[16 * Run];
				const float A01 = X[0] + X[1], Dif01 = X[0] - X[1], A23 = X[2] + X[3], Dif23 = X[2] - X[3];
				const float A45 = X[4] + X[5], Dif45 = X[4] - X[5], Dif89 = X[8] - X[9], A67 = X[6] + X[7], Dif67 = X[6] - X[7];
				const float A1011 = X[10] + X[11], Dif1011 = X[10] - X[11], A1213 = X[12] + X[13], Dif1213 = X[12] - X[13];
				const float A89 = X[8] + X[9];
				const float E0 = A45 - A67, E1 = A89 - A1011;
				const float A1415 = X[14] + X[15], Dif1415 = X[14] - X[15];
				const float B0 = A01 + A23, B1 = A01 - A23, B2 = A45 + A67, B3 = A89 + A1011;
				const float B4 = A1213 + A1415, B5 = A1213 - A1415;
				const float C0 = Dif01 + Dif23, C1 = Dif01 - Dif23, C2 = Dif45 + Dif67, C3 = Dif45 - Dif67;
				const float F0 = B1 + E0, F1 = B1 - E0, F2 = E1 + B5, F3 = E1 - B5;
				const float G0 = Dif89 + Dif1011, G1 = Dif89 - Dif1011, G2 = Dif1213 + Dif1415;
				const float H0 = C0 + C2, H1 = C0 - C2;
				const float G3 = Dif1213 - Dif1415;
				const float I0 = B0 + B2, I1 = B0 - B2, I2 = B3 + B4, I3 = B3 - B4;
				const float J0 = G0 + G2, J1 = G0 - G2, K0 = C1 + C3, K1 = C1 - C3, L0 = G1 + G3, L1 = G1 - G3;
				const float Results[16] = {I0 + I2, I0 - I2, I1 + I3, I1 - I3, F0 + F2, F0 - F2, F1 + F3, F1 - F3,
					H0 + J0, H0 - J0, H1 + J1, H1 - J1, K0 + L0, K0 - L0, K1 + L1, K1 - L1};
				for (std::size_t Index = 0; Index < 16; ++Index)
				{
					X[Index] = Results[Index];
				}
			}
		}

		/** Rotations within each run of 8, in place, their constants changing sign by the library's pattern. */
		void ThirdStage(FBlock& Work)
		{
			using namespace HcaTableData;
			float R = ThirdStageScalars[0], P = ThirdStageScalars[1], Q = ThirdStageScalars[2];
			const float C = ThirdStageScalars[3], K0 = ThirdStageScalars[4], K1 = ThirdStageScalars[5];
			std::array<float, 4> Turn = {ThirdStageVectors[0][0], ThirdStageVectors[0][1], ThirdStageVectors[0][2],
				ThirdStageVectors[0][3]};
			const float* Scale = ThirdStageVectors[1];
			for (int32 Group = 0; Group < 16; ++Group)
			{
				float* W = &Work[8 * static_cast<std::size_t>(Group)];
				const float A0 = W[0] * C - Q * W[1];
				const float A1 = Q * W[0] + W[1] * C;
				const float A2 = W[2] * C + Q * W[3];
				const float A3 = W[3] * C - W[2] * Q;
				const float A4 = W[4] * C + Q * W[5];
				const float A5 = W[5] * C - W[4] * Q;
				const float A6 = W[6] * C - Q * W[7];
				const float A7 = Q * W[6] + W[7] * C;
				const float B[4] = {P * A0 + A2 * K0, R * A1 + A3 * K1, A1 * K1 - R * A3, A0 * K0 - P * A2};
				const float E[4] = {A4 * K0 + A6 * P, A5 * K1 + A7 * R, A5 * -R + K1 * A7, A4 * -P + K0 * A6};
				for (std::size_t Lane = 0; Lane < 4; ++Lane)
				{
					W[Lane] = B[3 - Lane] * Scale[Lane] - Turn[3 - Lane] * E[Lane];
				}
				for (std::size_t Lane = 0; Lane < 4; ++Lane)
				{
					W[4 + Lane] = Turn[Lane] * B[Lane] + E[3 - Lane] * Scale[3 - Lane];
				}
				if (Flips(Group))
				{
					Q = -Q;
					P = -P;
					R = -R;
					for (float& Value : Turn)
					{
						Value = -Value;
					}
				}
			}
		}

		/** Rotations across each run of 16, written over the coefficients. */
		void FourthStage(const FBlock& Work, std::span<float, HcaSubframeSamples> Out)
		{
			using namespace HcaTableData;
			std::array<float, 4> V0, V1;
			for (std::size_t Lane = 0; Lane < 4; ++Lane)
			{
				V0[Lane] = FourthStageVectors[0][Lane];
				V1[Lane] = FourthStageVectors[1][Lane];
			}
			const float* V2 = FourthStageVectors[2];
			const float* V3 = FourthStageVectors[3];
			for (int32 Run = 0; Run < 8; ++Run)
			{
				const std::size_t Base = 16 * static_cast<std::size_t>(Run);
				for (std::size_t Lane = 0; Lane < 4; ++Lane)
				{
					const float Low = Work[Base + Lane], High = Work[Base + 8 + Lane];
					Out[Base + Lane] = Low * V2[Lane] - V1[Lane] * High;
					Out[Base + 15 - Lane] = V1[Lane] * Low + High * V2[Lane];
					const float Low2 = Work[Base + 4 + Lane], High2 = Work[Base + 12 + Lane];
					Out[Base + 4 + Lane] = Low2 * V3[Lane] - V0[Lane] * High2;
					Out[Base + 11 - Lane] = V0[Lane] * Low2 + High2 * V3[Lane];
				}
				if (Flips(Run))
				{
					for (std::size_t Lane = 0; Lane < 4; ++Lane)
					{
						V0[Lane] = -V0[Lane];
						V1[Lane] = -V1[Lane];
					}
				}
			}
		}

		/** The last rotations and the window: one half kept in Work, the other added to what Previous kept. */
		void LastStage(std::span<const float, HcaSubframeSamples> In, const FBlock& Previous, FBlock& Work,
			std::span<float, HcaSubframeSamples> Out)
		{
			const float* T = HcaTableData::LastStage;
			const float *W0 = T, *W1 = T + 32, *W2 = T + 64, *W3 = T + 96, *Ta = T + 128, *Tb = T + 144;
			const float *Tc = T + 160, *Td = T + 192, *Tg = T + 224, *Tk = T + 256, *Th = T + 288, *Tm = T + 320;
			for (std::size_t I = 0; I < 16; ++I)
			{
				const std::size_t J = 31 - I;
				float X[8];
				for (std::size_t K = 0; K < 8; ++K)
				{
					X[K] = In[16 * K + I];
				}
				const float A = Ta[I], B = Tb[I];
				const float P0 = X[1] * A + X[0] * B, P1 = X[0] * A - X[1] * B;
				const float P2 = X[2] * A + X[3] * B, P3 = X[3] * A - X[2] * B;
				const float P4 = X[4] * A + X[5] * B, P5 = X[5] * A - X[4] * B;
				const float P6 = X[6] * A - X[7] * B, P7 = X[7] * A + X[6] * B;
				const float C = Tc[I], D = Td[I], E = Td[J], F = Tc[J];
				const float Q0 = C * P1 - D * P2, Q1 = D * P1 + C * P2;
				const float Q2 = P0 * F - P3 * E, Q3 = P3 * F + P0 * E;
				const float Q4 = C * P6 - D * P4, Q5 = C * P4 + D * P6;
				const float Q6 = P5 * F + P7 * E, Q7 = P7 * F - P5 * E;
				const float R0 = Q0 * Tg[I] - Q5 * Th[I], R1 = Q5 * Tg[I] + Q0 * Th[I];
				const float R2 = Q2 * Tg[J] - Q6 * Th[J], R3 = Q6 * Tg[J] + Q2 * Th[J];
				const float R4 = Q3 * Tk[I] - Q7 * Tm[I], R5 = Q7 * Tk[I] + Q3 * Tm[I];
				const float R6 = Q1 * Tk[J] - Q4 * Tm[J], R7 = Q4 * Tk[J] + Q1 * Tm[J];
				Work[63 - I] = R0 * W2[I];
				Work[64 + I] = R0 * W1[J];
				Work[32 + I] = R2 * W2[J];
				Work[95 - I] = R2 * W1[I];
				Work[31 - I] = R4 * W3[I];
				Work[96 + I] = R4 * W0[J];
				Work[I] = R6 * W3[J];
				Work[127 - I] = R6 * W0[I];
				Out[I] = R7 * W0[I] + Previous[I];
				Out[127 - I] = R7 * W3[J] - Previous[127 - I];
				Out[31 - I] = R5 * W0[J] + Previous[31 - I];
				Out[96 + I] = R5 * W3[I] - Previous[96 + I];
				Out[32 + I] = R3 * W1[I] + Previous[32 + I];
				Out[95 - I] = R3 * W2[J] - Previous[95 - I];
				Out[63 - I] = R1 * W1[J] + Previous[63 - I];
				Out[64 + I] = R1 * W2[I] - Previous[64 + I];
			}
		}
	}

	void InverseTransform(FHcaOverlap& Overlap, std::span<float, HcaSubframeSamples> Coefficients,
		std::span<float, HcaSubframeSamples> Out)
	{
		FBlock& Work = Overlap.Halves[Overlap.bSecond ? 0 : 1];
		const FBlock& Previous = Overlap.Halves[Overlap.bSecond ? 1 : 0];
		Overlap.bSecond = !Overlap.bSecond;
		FirstStage(Coefficients, Work);
		SecondStage(Work);
		ThirdStage(Work);
		FourthStage(Work, Coefficients);
		LastStage(Coefficients, Previous, Work, Out);
	}
}
