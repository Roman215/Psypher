#pragma once

#include "Foundation/Types.h"
#include "Presentation/GpuState.h"
#include "Support/Outcome.h"

#include <array>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Psypher::Tests
{
	/**
	 * What a draw asked of the PS4's GPU, as the oracle's record of the original's draws writes it: each event's name,
	 * then its values (numbers in eight bytes, byte strings and lists each after their length), digested with the
	 * events' count first.
	 */
	class FGpuRecord
	{
	public:
		void Event(std::string_view Name)
		{
			for (const char Letter : Name)
			{
				Bytes.push_back(static_cast<uint8>(Letter));
			}
			Bytes.push_back(0);
			++Count;
		}

		void Number(uint64 Value)
		{
			Word(static_cast<uint32>(Value));
			Word(static_cast<uint32>(Value >> 32));
		}

		void SignedNumber(int64 Value) { Number(static_cast<uint64>(Value)); }

		void Word(uint32 Value)
		{
			for (int Shift = 0; Shift < 32; Shift += 8)
			{
				Bytes.push_back(static_cast<uint8>(Value >> Shift));
			}
		}

		void Float(float Value)
		{
			uint32 Bits = 0;
			std::memcpy(&Bits, &Value, sizeof(Bits));
			Word(Bits);
		}

		/** A byte string: its length, then the floats' bytes. */
		void Floats(std::span<const float> Values)
		{
			Word(static_cast<uint32>(4 * Values.size()));
			for (const float Value : Values)
			{
				Float(Value);
			}
		}

		void Raw(std::span<const uint8> Values)
		{
			Bytes.insert(Bytes.end(), Values.begin(), Values.end());
		}

		/** A list of four numbers (a box). */
		void Box(const std::array<int16, 4>& Box)
		{
			Word(4);
			for (const int16 Edge : Box)
			{
				Word(static_cast<uint32>(static_cast<int32>(Edge)));
			}
		}

		std::string Digest() const
		{
			FOutcome Outcome;
			Outcome.U32(Count);
			for (const uint8 Byte : Bytes)
			{
				Outcome.U8(Byte);
			}
			return Outcome.Digest();
		}

		// The original's events, each as its draw records it.

		void Constants(uint32 Stage, uint32 Slot, std::span<const float> Values)
		{
			Event("constants");
			Number(Stage);
			Number(Slot);
			Floats(Values);
		}

		void Texture(uint32 Stage, uint32 Slot, int64 Texture)
		{
			Event("texture");
			Number(Stage);
			Number(Slot);
			SignedNumber(Texture);
		}

		void Sampler(uint32 Stage, uint32 Slot, const Presentation::FSampler& Sampler)
		{
			Event("sampler");
			Number(Stage);
			Number(Slot);
			Word(16);
			Word(SamplerWord(Sampler));
			Word(0x00FFF000);
			Word(Sampler.Bilinear ? 0x01500000u : 0x01000000u);
			Word(0);
		}

		void Blend(const Presentation::FBlendState& State)
		{
			Event("blend");
			Number(BlendWord(State));
		}

		/** The GPU's blend control word: the colour's equation, the alpha's, separate alpha, enabled. */
		static uint32 BlendWord(const Presentation::FBlendState& State)
		{
			const auto Equation = [](const Presentation::FBlendEquation& Equation) {
				return static_cast<uint32>(Equation.Source) | static_cast<uint32>(Equation.Function) << 5
					| static_cast<uint32>(Equation.Destination) << 8;
			};
			return Equation(State.Colour) | Equation(State.Alpha) << 16 | (State.SeparateAlpha ? 1u << 29 : 0u)
				| (State.Enabled ? 1u << 30 : 0u);
		}

		/** The GPU's depth control word: test, write, comparison. */
		static uint32 DepthWord(const Presentation::FDepthState& State)
		{
			return (State.Test ? 2u : 0u) | (State.Write ? 4u : 0u) | static_cast<uint32>(State.Compare) << 4;
		}

		/** The sampler's first word: the addressing across and down, the coordinates in texels. */
		static uint32 SamplerWord(const Presentation::FSampler& Sampler)
		{
			constexpr std::array<uint32, 3> Modes = {0, 1, 2};
			return Modes[static_cast<std::size_t>(Sampler.U)] | Modes[static_cast<std::size_t>(Sampler.V)] << 3
				| (Sampler.Texels ? 0x8000u : 0u);
		}

		/** The GPU's primitive type for the port's. */
		static uint32 PrimitiveType(Presentation::EPrimitive Primitive)
		{
			constexpr std::array<uint32, 7> Types = {1, 2, 3, 4, 6, 5, 0x13};
			return Types[static_cast<std::size_t>(Primitive)];
		}

	private:
		std::vector<uint8> Bytes;
		uint32 Count = 0;
	};
}
