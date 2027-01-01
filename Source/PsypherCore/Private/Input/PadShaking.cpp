#include "Input/PadShaking.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace Psypher
{
	namespace
	{
		/** The length of Sony's reports over Bluetooth, whose last four bytes are the CRC-32 of the rest behind the link's own
		 * first byte. */
		constexpr std::size_t BluetoothLength = 78, CheckedLength = BluetoothLength - sizeof(uint32);

		uint32 Crc32(uint32 Crc, uint8 Byte)
		{
			constexpr uint32 Polynomial = 0xEDB88320;
			Crc ^= Byte;
			for (int32 Bit = 0; Bit < 8; ++Bit) { Crc = (Crc & 1u) != 0 ? Crc >> 1 ^ Polynomial : Crc >> 1; }
			return Crc;
		}

		void Seal(std::span<uint8> Report)
		{
			constexpr uint8 OutputOverBluetooth = 0xA2;
			uint32 Crc = Crc32(~0u, OutputOverBluetooth);
			for (const uint8 Byte : Report.first(CheckedLength)) { Crc = Crc32(Crc, Byte); }
			Crc = ~Crc;
			for (std::size_t Byte = 0; Byte < sizeof(uint32); ++Byte) { Report[CheckedLength + Byte] = static_cast<uint8>(Crc >> 8 * Byte); }
		}

		/** The step of a Switch gamepad's loudness nearest to one, of a scale that is finer the louder it is. */
		uint32 LoudnessOf(float Loudness)
		{
			constexpr float Loud = 0.23f, Middling = 0.12f;
			if (Loudness <= 0.0f) { return 0; }
			const float Step = Loud < Loudness ? std::log2(Loudness * 8.7f) * 32.0f : Middling < Loudness ? std::log2(Loudness * 17.0f) * 16.0f
				: std::log2(Loudness * 100.0f) * 4.0f + 1.0f;
			return static_cast<uint32>(std::max(std::lround(Step), 0l));
		}
	}

	std::vector<uint8> DualShock4Shaking(uint8 Strength, bool bBluetooth)
	{
		// Only its motors are told anything: its light stays as it is.
		constexpr uint8 OverUsb = 0x05, OverBluetooth = 0x11, Motors = 0x01, WithCrc = 0xC0;
		if (!bBluetooth)
		{
			std::vector<uint8> Report(32);
			Report[0] = OverUsb;
			Report[1] = Motors;
			Report[5] = Strength;
			return Report;
		}
		std::vector<uint8> Report(BluetoothLength);
		Report[0] = OverBluetooth;
		Report[1] = WithCrc;
		Report[3] = Motors;
		Report[7] = Strength;
		Seal(Report);
		return Report;
	}

	std::vector<uint8> DualSenseShaking(uint8 Strength, bool bBluetooth, uint8 Number)
	{
		// Its coils are to be as the older pad's motors.
		constexpr uint8 OverUsb = 0x02, OverBluetooth = 0x31, AsMotors = 0x03, Tag = 0x10;
		std::vector<uint8> Report(bBluetooth ? BluetoothLength : 48);
		const std::size_t From = bBluetooth ? 3 : 1;
		Report[0] = bBluetooth ? OverBluetooth : OverUsb;
		Report[From] = AsMotors;
		Report[From + 3] = Strength;
		if (bBluetooth)
		{
			Report[1] = static_cast<uint8>(Number << 4);
			Report[2] = Tag;
			Seal(Report);
		}
		return Report;
	}

	std::vector<uint8> SwitchShaking(uint8 Strength, uint8 Number)
	{
		constexpr uint8 Shakes = 0x10, LowPitch = 0x3D, NoPitch = 0x40, Silent = 0x40, HalfStep = 0x80;
		const uint32 Loudness = LoudnessOf(static_cast<float>(Strength) / 255.0f);
		// A side's four bytes: the high hum's pitch and loudness, at rest, then the low one's.
		const std::array<uint8, 4> Side{0x00, 0x01, static_cast<uint8>((Loudness != 0 ? LowPitch : NoPitch) | (Loudness % 2 != 0 ? HalfStep : 0)),
			static_cast<uint8>(Silent + Loudness / 2)};
		std::vector<uint8> Report{Shakes, static_cast<uint8>(Number & 0x0F)};
		for (int32 Hand = 0; Hand < 2; ++Hand) { Report.insert(Report.end(), Side.begin(), Side.end()); }
		return Report;
	}
}
