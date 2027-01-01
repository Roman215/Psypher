#pragma once

#include "Foundation/Types.h"

#include <cmath>
#include <cstring>
#include <limits>

namespace Psypher::Simulation
{
	/**
	 * A float truncated toward zero to a 32-bit integer as the game's processors convert one: a NaN, or a value out of
	 * range, gives the most negative integer.
	 */
	inline int32 TruncateToInt32(float Value)
	{
		if (!(Value >= -2147483648.0f && Value < 2147483648.0f))
		{
			return std::numeric_limits<int32>::min();
		}
		return static_cast<int32>(Value);
	}

	/** The same to a 64-bit integer: a NaN, or a value out of range, gives the most negative integer. */
	inline int64 TruncateToInt64(float Value)
	{
		if (!(Value >= -9223372036854775808.0f && Value < 9223372036854775808.0f))
		{
			return std::numeric_limits<int64>::min();
		}
		return static_cast<int64>(Value);
	}

	inline uint32 FloatBits(float Value)
	{
		uint32 Bits = 0;
		std::memcpy(&Bits, &Value, sizeof(Bits));
		return Bits;
	}

	inline float FloatFromBits(uint32 Bits)
	{
		float Value = 0.0f;
		std::memcpy(&Value, &Bits, sizeof(Value));
		return Value;
	}

	inline uint64 DoubleBits(double Value)
	{
		uint64 Bits = 0;
		std::memcpy(&Bits, &Value, sizeof(Bits));
		return Bits;
	}

	inline double DoubleFromBits(uint64 Bits)
	{
		double Value = 0.0;
		std::memcpy(&Value, &Bits, sizeof(Value));
		return Value;
	}

	/**
	 * What an invalid operation on Operand (infinity less infinity, zero by zero) gives on the game's x86: Operand
	 * quieted when it is a NaN, else the processor's own NaN, negative and quiet. Written out so that every processor
	 * gives the console's bits.
	 */
	inline float InvalidOperation(float Operand)
	{
		const uint32 Bits = FloatBits(Operand);
		return FloatFromBits((Bits & 0x7FFFFFFFu) > 0x7F800000u ? Bits | 0x00400000u : 0xFFC00000u);
	}

	inline double InvalidOperation(double Operand)
	{
		const uint64 Bits = DoubleBits(Operand);
		return DoubleFromBits((Bits & 0x7FFFFFFFFFFFFFFFull) > 0x7FF0000000000000ull ? Bits | 0x0008000000000000ull
			: 0xFFF8000000000000ull);
	}

	/** The same for an operation on two operands: the first NaN of them quieted, else the processor's own NaN. */
	inline float InvalidOperation(float First, float Second)
	{
		return (FloatBits(First) & 0x7FFFFFFFu) > 0x7F800000u ? InvalidOperation(First) : InvalidOperation(Second);
	}

	/** The x86's minimum and maximum: the first value when it is less (greater), else the second, NaNs included. */
	inline float MinimumOf(float First, float Second) { return First < Second ? First : Second; }
	inline float MaximumOf(float First, float Second) { return First > Second ? First : Second; }
	/**
	 * A magnitude as the game compares for one: a value below zero negated, any other (a negative zero, a NaN) kept. The
	 * sign is turned by its bit, so no compiler takes the comparison for an absolute value.
	 */
	inline float ComparedMagnitude(float Value)
	{
		return Value < 0.0f ? FloatFromBits(FloatBits(Value) ^ 0x80000000u) : Value;
	}

	/**
	 * How a build adds a product where its compiler chose (a build rule): the product rounded to single precision and
	 * then the sum (the PS4's), or the two fused with one rounding (the PS3's processor's multiply-add).
	 */
	enum class EMultiplyAdd : uint8
	{
		Rounded,
		Fused,
	};

	inline float MultiplyAdd(float First, float Second, float Added, EMultiplyAdd Rule)
	{
		return Rule == EMultiplyAdd::Fused ? std::fma(First, Second, Added) : First * Second + Added;
	}
}
