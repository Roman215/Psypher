#include "Input/HeartBeat.h"
#include "Input/PadShaking.h"
#include "Support/StagePlay.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <vector>

using namespace Psypher;

TEST_CASE("A heart beats once in 32 steps, and from its beginning when it is begun again", "[Input][Vibration]")
{
	FHeartBeat Heart;
	CHECK(Heart.Step() == 0);
	Heart.Begin();
	std::vector<uint8> Beat;
	for (int32 Step = 0; Step < 32; ++Step) { Beat.push_back(Heart.Step()); }
	CHECK(Beat.front() == 6);
	CHECK(std::ranges::max(Beat) == 236);
	CHECK(Beat.back() == 4);
	CHECK(Heart.Step() == 0);
	Heart.Begin();
	Heart.Step();
	Heart.Begin();
	CHECK(Heart.Step() == 6);
}

TEST_CASE("In Refined the heart beats while a gauge that was nearly spent comes back, until it is full", "[Input][Vibration]")
{
	constexpr float Most = 1000.0f;
	FPowHeart Heart;
	const auto Beats = [&Heart](float From, float To, float By)
	{
		int32 Count = 0;
		for (float Power = From; Power <= To; Power += By) { Count += Heart.Step(Power, Most) == 236 ? 1 : 0; }
		return Count;
	};
	// It comes back from half of it, and is as it is.
	CHECK(Beats(500.0f, 999.0f, 5.0f) == 0);
	CHECK(Heart.Step(90.0f, Most) == 0);
	for (int32 Step = 0; Step < 100; ++Step) { CHECK(Heart.Step(90.0f, Most) == 0); }
	// It comes back by 5 in 181 steps: beats begin in the first of them and every fiftieth after it.
	CHECK(Beats(95.0f, 995.0f, 5.0f) == 4);
	Heart.Step(Most, Most);
	Heart.Step(500.0f, Most);
	CHECK(Beats(505.0f, 995.0f, 5.0f) == 0);
}

TEST_CASE("A Sony gamepad's motor is told by a report of its own over USB and over Bluetooth", "[Input][Vibration]")
{
	const std::vector<uint8> Wired = DualShock4Shaking(0xEC, false);
	REQUIRE(Wired.size() == 32);
	CHECK(std::vector(Wired.begin(), Wired.begin() + 8) == std::vector<uint8>{0x05, 0x01, 0, 0, 0, 0xEC, 0, 0});
	const std::vector<uint8> Wireless = DualShock4Shaking(0xEC, true);
	REQUIRE(Wireless.size() == 78);
	CHECK(std::vector(Wireless.begin(), Wireless.begin() + 9) == std::vector<uint8>{0x11, 0xC0, 0, 0x01, 0, 0, 0, 0xEC, 0});
	CHECK(std::vector(Wireless.end() - 4, Wireless.end()) == std::vector<uint8>{0xEB, 0x72, 0xF5, 0xE0});

	const std::vector<uint8> Sense = DualSenseShaking(0xEC, false, 3);
	REQUIRE(Sense.size() == 48);
	CHECK(std::vector(Sense.begin(), Sense.begin() + 6) == std::vector<uint8>{0x02, 0x03, 0, 0, 0xEC, 0});
	const std::vector<uint8> SenseWireless = DualSenseShaking(0xEC, true, 0x13);
	REQUIRE(SenseWireless.size() == 78);
	CHECK(std::vector(SenseWireless.begin(), SenseWireless.begin() + 8) == std::vector<uint8>{0x31, 0x30, 0x10, 0x03, 0, 0, 0xEC, 0});
	CHECK(std::vector(SenseWireless.end() - 4, SenseWireless.end()) == std::vector<uint8>{0xDD, 0x65, 0xBA, 0xB6});
}

TEST_CASE("A Switch gamepad's coils hum by the scale their loudness has", "[Input][Vibration]")
{
	CHECK(SwitchShaking(0, 0x12) == std::vector<uint8>{0x10, 0x02, 0x00, 0x01, 0x40, 0x40, 0x00, 0x01, 0x40, 0x40});
	// The loudest is the hundredth step; a step between two is told by the pitch's top bit.
	CHECK(SwitchShaking(255, 0) == std::vector<uint8>{0x10, 0x00, 0x00, 0x01, 0x3D, 0x72, 0x00, 0x01, 0x3D, 0x72});
	CHECK(SwitchShaking(12, 0)[5] == 0x45);
	uint32 Last = 0;
	for (int32 Strength = 0; Strength < 256; ++Strength)
	{
		const std::vector<uint8> Report = SwitchShaking(static_cast<uint8>(Strength), 0);
		const uint32 Loudness = (Report[5] - 0x40u) * 2 + (Report[4] >> 7);
		CHECK(Last <= Loudness);
		Last = Loudness;
	}
}

TEST_CASE("The pad shakes in Refined where the player wants it, as the POW comes back", "[Games][GameData][Vibration]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	for (const bool bWanted : {false, true})
	{
		FStageRound Round;
		Round.Character = PlayerCharacter::Gwendolyn;
		Round.Number = 2;
		Round.Options.Port.bVibration = bWanted;
		Tests::FPlay Play = Tests::FPlay::On(Found, EReleaseId::PlayStation4Europe, "Round/GWE/2_Elrit.orb", "MAPSTAGE00", Round, std::array{0.0f, 240.0f});
		FPowGauge& Gauge = Play.Player().Gauge;
		Gauge.Power = Gauge.MaxPower * 0.05f;
		int32 Strongest = 0;
		for (int32 Step = 0; Step < 60; ++Step)
		{
			Play.Run(1);
			Strongest = std::max<int32>(Strongest, Play.Scene->Shakes());
		}
		CHECK(Strongest == (bWanted ? 236 : 0));
	}
}
