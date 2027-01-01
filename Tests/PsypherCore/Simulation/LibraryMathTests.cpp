#include "Simulation/Math/LibraryMath.h"

#include "Simulation/Math/SingleFloat.h"
#include "Support/LibraryMathDigests.h"
#include "Support/Outcome.h"
#include "Support/XorShift32.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace Psypher;
using namespace Psypher::Simulation;
using namespace Psypher::Tests;

namespace
{
	constexpr uint32 CaseSeed = 0x4C49424Du;
	constexpr uint32 Inputs = 256;

	/** Zeros, ones, infinities, quiet and signalling NaNs, subnormals, the largest and smallest normals, halves, twos. */
	constexpr std::array<uint64, 19> Floats = {0x00000000u, 0x80000000u, 0x3F800000u, 0xBF800000u, 0x7F800000u,
		0xFF800000u, 0x7FC00000u, 0xFFC00001u, 0x7F800001u, 0xFF800001u, 0x00000001u, 0x807FFFFFu, 0x00800000u,
		0x7F7FFFFFu, 0xFF7FFFFFu, 0x3F000000u, 0xBF000000u, 0x40000000u, 0xC0000000u};

	/** The same for doubles, with the integers' edges. */
	constexpr std::array<uint64, 19> Doubles = {0x0000000000000000u, 0x8000000000000000u, 0x3FF0000000000000u,
		0xBFF0000000000000u, 0x7FF0000000000000u, 0xFFF0000000000000u, 0x7FF8000000000000u, 0xFFF8000000000001u,
		0x7FF0000000000001u, 0x0000000000000001u, 0x800FFFFFFFFFFFFFu, 0x0010000000000000u, 0x7FEFFFFFFFFFFFFFu,
		0x3FE0000000000000u, 0xBFF8000000000000u, 0x4330000000000000u, 0x4340000000000000u, 0x4320000000000001u,
		0xC32FFFFFFFFFFFFFu};

	/** sinf's and cosf's edges. */
	constexpr std::initializer_list<uint64> Trigonometry = {0x3F490FDAu, 0x3F490FDBu, 0x407B53D1u, 0x407B53D2u,
		0x4016CBE3u, 0x4016CBE4u, 0x40E231D5u, 0x40E231D6u, 0x40AFEDDFu, 0x40AFEDE0u, 0x4DC90FDAu, 0x4DC90FDBu,
		0x39800000u, 0x397FFFFFu, 0x3FC90FDBu, 0xC0490FDBu, 0x40C90FDBu, 0x4B800000u, 0x5A000000u, 0xCF000000u};

	/** How one argument is drawn: any bits, one of two ranges, or a special value. */
	struct FArgument
	{
		bool Double = false;
		std::array<std::array<double, 2>, 2> Ranges{};
		std::vector<uint64> Special;
	};

	FArgument FloatArgument(std::array<std::array<double, 2>, 2> Ranges, std::initializer_list<uint64> Edges = {})
	{
		FArgument Argument{false, Ranges, {Floats.begin(), Floats.end()}};
		Argument.Special.insert(Argument.Special.end(), Edges.begin(), Edges.end());
		return Argument;
	}

	FArgument DoubleArgument(std::array<std::array<double, 2>, 2> Ranges, std::initializer_list<uint64> Edges = {})
	{
		FArgument Argument{true, Ranges, {Doubles.begin(), Doubles.end()}};
		Argument.Special.insert(Argument.Special.end(), Edges.begin(), Edges.end());
		return Argument;
	}

	uint64 Draw(FXorShift32& Random, const FArgument& Argument)
	{
		const uint32 Pick = Random.Below(4);
		if (Pick == 0)
		{
			if (Argument.Double)
			{
				const uint64 High = Random.Next();
				return High << 32 | Random.Next();
			}
			return Random.Next();
		}
		if (Pick == 3)
		{
			return Argument.Special[Random.Below(static_cast<uint32>(Argument.Special.size()))];
		}
		const auto& [Low, High] = Argument.Ranges[Pick - 1];
		const double Value = Low + (High - Low) * static_cast<double>(Random.Below(1u << 24)) / 16777216.0;
		return Argument.Double ? DoubleBits(Value) : FloatBits(static_cast<float>(Value));
	}

	void WriteDouble(FOutcome& Out, double Value)
	{
		const uint64 Bits = DoubleBits(Value);
		Out.U32(static_cast<uint32>(Bits));
		Out.U32(static_cast<uint32>(Bits >> 32));
	}

	/** A case's arguments drawn and the function run on them, as the oracle's script draws and runs them. */
	template <typename FCall>
	std::string DigestCase(uint32 Function, uint32 Index, std::span<const FArgument> Arguments, FCall Call)
	{
		FXorShift32 Random(CaseSeed + Function * 0x100u + Index);
		FOutcome Out;
		for (uint32 Input = 0; Input < Inputs; ++Input)
		{
			std::array<uint64, 2> Bits{};
			for (std::size_t Argument = 0; Argument < Arguments.size(); ++Argument)
			{
				Bits[Argument] = Draw(Random, Arguments[Argument]);
			}
			Call(Bits, Out);
		}
		return Out.Digest();
	}

	template <typename FCall>
	void CheckFunction(uint32 Function, std::span<const std::string_view, 16> Digests,
		std::initializer_list<FArgument> Arguments, FCall Call)
	{
		const std::vector<FArgument> Drawn(Arguments);
		for (uint32 Index = 0; Index < Digests.size(); ++Index)
		{
			INFO("case " << Index);
			CHECK(DigestCase(Function, Index, Drawn, Call) == Digests[Index]);
		}
	}

	float FloatAt(const std::array<uint64, 2>& Bits, std::size_t Index)
	{
		return FloatFromBits(static_cast<uint32>(Bits[Index]));
	}

	/** A float function of one float argument, as a case's call. */
	auto Unary(float (*Function)(float))
	{
		return [Function](const std::array<uint64, 2>& Bits, FOutcome& Out) {
			Out.U32(FloatBits(Function(FloatAt(Bits, 0))));
		};
	}

	/** A float function of two float arguments, as a case's call. */
	auto Binary(float (*Function)(float, float))
	{
		return [Function](const std::array<uint64, 2>& Bits, FOutcome& Out) {
			Out.U32(FloatBits(Function(FloatAt(Bits, 0), FloatAt(Bits, 1))));
		};
	}
}

TEST_CASE("exp2f gives the PS4's C library's results to the bit", "[Simulation][LibraryMath]")
{
	CheckFunction(0, LibraryMathDigests::Exp2f, {FloatArgument({{{-2.0, 2.0}, {-160.0, 160.0}}}, {0x43000000u,
		0x42FFFFFFu, 0xC3160000u, 0xC3160001u, 0xC315FFFFu, 0x33000000u, 0x33000001u, 0xB3000000u, 0x3D000000u,
		0x3D800000u, 0xC3000000u, 0xC3010000u})}, Unary(Exp2f));
}

TEST_CASE("expf gives the PS4's C library's results to the bit", "[Simulation][LibraryMath]")
{
	CheckFunction(1, LibraryMathDigests::Expf, {FloatArgument({{{-10.0, 10.0}, {-110.0, 100.0}}}, {0x42B17218u,
		0x42B17217u, 0x42B17180u, 0x42B17181u, 0xC2CFF1B5u, 0xC2CFF1B6u, 0x3EB17218u, 0x3EB17219u, 0xBEB17219u,
		0x3F851591u, 0x3F851592u, 0xBF851592u, 0x39000000u, 0x38FFFFFFu, 0xC2AEAC50u, 0xC2AEAC4Fu})}, Unary(Expf));
}

TEST_CASE("logf gives the PS4's C library's results to the bit", "[Simulation][LibraryMath]")
{
	CheckFunction(2, LibraryMathDigests::Logf, {FloatArgument({{{0.0, 2.0}, {0.0, 65536.0}}}, {0x3F7FFFFFu,
		0x3F800001u, 0x3F7FC000u, 0x3F804000u, 0x3FB504F3u, 0x3F3504F3u, 0x00400000u, 0x3E99999Au})}, Unary(Logf));
}

TEST_CASE("powf gives the PS4's C library's results to the bit", "[Simulation][LibraryMath]")
{
	CheckFunction(3, LibraryMathDigests::Powf,
		{FloatArgument({{{0.0, 2.0}, {-1000.0, 1000.0}}}, {0x3F7FFFF7u, 0x3F7FFFF8u, 0x3F800007u, 0x3F800008u,
			 0x3FC00000u, 0xC0400000u}),
			FloatArgument({{{-4.0, 4.0}, {-200.0, 200.0}}}, {0x4B800000u, 0x4B7FFFFFu, 0x4D000000u, 0x4D000001u,
				0x40400000u, 0x43000000u, 0xC3160000u})},
		Binary(Powf));
}

TEST_CASE("sinf and cosf give the PS4's C library's results to the bit", "[Simulation][LibraryMath]")
{
	CheckFunction(4, LibraryMathDigests::Sinf, {FloatArgument({{{-8.0, 8.0}, {-1.0e6, 1.0e6}}}, Trigonometry)},
		Unary(Sinf));
	CheckFunction(5, LibraryMathDigests::Cosf, {FloatArgument({{{-8.0, 8.0}, {-1.0e6, 1.0e6}}}, Trigonometry)},
		Unary(Cosf));
}

TEST_CASE("tan gives the PS4's C library's results to the bit", "[Simulation][LibraryMath]")
{
	CheckFunction(6, LibraryMathDigests::Tan,
		{DoubleArgument({{{0.0, 1.6}, {-40.0, 40.0}}}, {0x3FE921FB54442D18u, 0x3FE921FB60000000u, 0x3E40000000000000u,
			0x3E3FFFFFFFFFFFFFu, 0x3FF921FB54442D18u, 0x400921FB54442D18u, 0x4012D97C7F3321D2u, 0x401921FB54442D18u,
			0x400F6A7A2955385Eu, 0x4002D97C7F3321D2u, 0x4015FDBBE9BBA775u, 0x401C463ABECCB2BBu, 0x413921FB54442D18u,
			0x413921FA00000000u, 0x3FE5942800000000u, 0x4FF0000000000000u, 0xC1D0000000000000u})},
		[](const std::array<uint64, 2>& Bits, FOutcome& Out) { WriteDouble(Out, Tan(DoubleFromBits(Bits[0]))); });
}

TEST_CASE("tanf gives the PS4's C library's results to the bit", "[Simulation][LibraryMath]")
{
	CheckFunction(12, LibraryMathDigests::Tanf, {FloatArgument({{{-8.0, 8.0}, {-1.0e6, 1.0e6}}}, Trigonometry)},
		Unary(Tanf));
}

TEST_CASE("atanf, atan2f and acosf give the PS4's C library's results to the bit", "[Simulation][LibraryMath]")
{
	CheckFunction(7, LibraryMathDigests::Atanf, {FloatArgument({{{-4.0, 4.0}, {-1.0e4, 1.0e4}}}, {0x4C800000u,
		0x4C7FFFFFu, 0x3EE00000u, 0x3EDFFFFFu, 0x39800000u, 0x397FFFFFu, 0x3F980000u, 0x3F97FFFFu, 0x3F300000u,
		0x3F2FFFFFu, 0x401C0000u, 0x401BFFFFu})}, Unary(Atanf));
	const FArgument Coordinate = FloatArgument({{{-2.0, 2.0}, {-1.0e3, 1.0e3}}}, {0x4D000000u, 0x33000000u});
	CheckFunction(8, LibraryMathDigests::Atan2f, {Coordinate, Coordinate}, Binary(Atan2f));
	CheckFunction(9, LibraryMathDigests::Acosf, {FloatArgument({{{-1.0, 1.0}, {-1.5, 1.5}}}, {0x3F800001u,
		0x3EFFFFFFu, 0x32800000u, 0x32800001u, 0x3F7FFFFFu, 0xBF7FFFFFu})}, Unary(Acosf));
}

TEST_CASE("fmodf and modf give the PS4's C library's results to the bit", "[Simulation][LibraryMath]")
{
	CheckFunction(10, LibraryMathDigests::Fmodf,
		{FloatArgument({{{-1000.0, 1000.0}, {-1.0e7, 1.0e7}}}, {0x00400000u, 0x007FFFFFu, 0x4B800001u}),
			FloatArgument({{{-10.0, 10.0}, {-1.0e3, 1.0e3}}}, {0x00400000u, 0x007FFFFFu, 0x00000003u})},
		Binary(Fmodf));
	CheckFunction(11, LibraryMathDigests::Modf, {DoubleArgument({{{-1000.0, 1000.0}, {-1.0e16, 1.0e16}}})},
		[](const std::array<uint64, 2>& Bits, FOutcome& Out) {
			double Integral = 0.0;
			WriteDouble(Out, Modf(DoubleFromBits(Bits[0]), Integral));
			WriteDouble(Out, Integral);
		});
}
