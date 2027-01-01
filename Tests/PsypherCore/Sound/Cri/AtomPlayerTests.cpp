#include "Sound/Cri/AtomPlayer.h"
#include "Sound/Cri/AtomRack.h"
#include "Sound/Cri/AtomServer.h"

#include "Simulation/Math/SingleFloat.h"
#include "Support/AtomPlayerDigests.h"
#include "Support/Outcome.h"
#include "Support/SoundBanks.h"
#include "Support/XorShift32.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Psypher;
using namespace Psypher::Cri;
using namespace Psypher::Tests;

namespace
{
	constexpr uint32 CaseSeed = 0x504C4159u;
	constexpr uint32 Calls = 30;
	constexpr uint32 FramesACall = 864;
	constexpr uint32 MostRate = 96000;
	constexpr uint32 ServerRate = 60;

	struct FWaveCase
	{
		const char* Bank;
		uint32 Waveform;
		uint32 Channels;
		uint32 LengthMs;
	};

	/** A one-shot at 27,000 Hz; a tiny one (one block, 562 samples); one-shots at 48,000, 24,000, 32,000, 22,050 and
	 * 29,400 Hz; loops of 4,004, 7,252 and 9,576 samples; cue 1000's wave, whose delay passes seven blocks over; a
	 * stereo one. */
	constexpr std::array<FWaveCase, 12> Waves = {{
		{"all_re", 396, 1, 60}, {"all_or", 97, 1, 20}, {"all_re", 172, 1, 156}, {"all_re", 607, 1, 176},
		{"all_re", 1431, 1, 160}, {"all_re", 935, 1, 341}, {"all_re", 767, 1, 305}, {"all_re", 274, 1, 523},
		{"all_re", 754, 1, 268}, {"all_re", 614, 1, 404}, {"all_re", 0, 1, 489}, {"all_re", 350, 2, 357},
	}};

	float DrawRatio(FXorShift32& Random)
	{
		return static_cast<float>(32 + Random.Below(97)) / 64.0f;
	}

	/** What a case does to its player, and when. */
	struct FPlayerCase
	{
		FWaveCase Wave;
		uint32 Capacity = 1;
		uint32 StartMs = 0;
		int32 Loops = -1;
		std::optional<float> Frequency;
		std::optional<float> Volume;
		std::vector<std::vector<float>> Levels;
		uint32 Resume = 0;
		std::optional<std::pair<uint32, uint32>> Pause;
		std::optional<std::pair<uint32, float>> Change;
		std::optional<uint32> Stop;

		static FPlayerCase Draw(uint32 Index)
		{
			FXorShift32 Random(CaseSeed + Index);
			FPlayerCase Case;
			Case.Wave = Waves[Index % Waves.size()];
			Case.Capacity = Case.Wave.Channels == 2 || Random.Below(4) == 0 ? 2 : 1;
			Case.StartMs = Random.Below(3) != 0 ? 0 : 1 + Random.Below(Case.Wave.LengthMs * 3 / 2 + 1);
			const uint32 Pick = Random.Below(6);
			Case.Loops = Pick < 3 ? -1 : Pick == 3 ? -2 : Pick == 4 ? 0 : 1 + static_cast<int32>(Random.Below(2));
			if (Random.Below(2) != 0)
			{
				Case.Frequency = DrawRatio(Random);
			}
			if (Random.Below(2) != 0)
			{
				Case.Volume = static_cast<float>(Random.Below(97)) / 64.0f;
			}
			if (Random.Below(2) == 0)
			{
				const uint32 Count = Random.Below(2) == 0 ? 4 : 8;
				for (uint32 Channel = 0; Channel < Case.Wave.Channels; ++Channel)
				{
					std::vector<float>& Row = Case.Levels.emplace_back();
					for (uint32 Speaker = 0; Speaker < Count; ++Speaker)
					{
						Row.push_back(static_cast<float>(Random.Below(129)) / 64.0f);
					}
				}
			}
			Case.Resume = Random.Below(3);
			if (Random.Below(2) == 0)
			{
				const uint32 At = 2 + Random.Below(6);
				Case.Pause = std::pair{At, 1 + Random.Below(4)};
			}
			if (Random.Below(4) == 0)
			{
				const uint32 At = 2 + Random.Below(10);
				Case.Change = std::pair{At, DrawRatio(Random)};
			}
			if (Random.Below(3) == 0)
			{
				Case.Stop = 1 + Random.Below(20);
			}
			return Case;
		}

		/** The last server call before which something happens. */
		uint32 LastEvent() const
		{
			uint32 Last = Resume;
			Last = Pause ? std::max(Last, Pause->first + Pause->second) : Last;
			Last = Change ? std::max(Last, Change->first) : Last;
			return Stop ? std::max(Last, *Stop) : Last;
		}
	};

	std::string DigestCase(uint32 Index, std::map<std::string, FTestBank>& Banks, const FFoundRelease& Release)
	{
		const FPlayerCase Case = FPlayerCase::Draw(Index);
		auto Found = Banks.find(Case.Wave.Bank);
		if (Found == Banks.end())
		{
			Found = Banks.emplace(Case.Wave.Bank, OpenTestBank(Release, Case.Wave.Bank)).first;
		}
		const FTestBank& Bank = Found->second;
		REQUIRE(Case.Wave.Waveform < Bank.Sheet.Waveforms().size());
		const std::vector<uint8> Bytes = Bank.Wave(Bank.Sheet.Waveforms()[Case.Wave.Waveform]);

		FAtomRack Rack(AtomSpeakers, 48000, 8);
		FAtomPlayer Player(Rack, Case.Capacity, MostRate, ServerRate);
		FAtomServer Server(Rack);
		Server.Add(Player);
		Player.SetData(Bytes);
		Player.SetStartTime(Case.StartMs);
		Player.LimitLoops(Case.Loops);
		if (Case.Frequency)
		{
			Player.SetFrequencyRatio(*Case.Frequency);
		}
		if (Case.Volume)
		{
			Player.SetVolume(*Case.Volume);
		}
		for (uint32 Channel = 0; Channel < Case.Levels.size(); ++Channel)
		{
			Player.SetLevels(Channel, Case.Levels[Channel]);
		}
		Player.Prepare();

		FOutcome Out;
		std::vector<uint32> Chunks;
		for (uint32 Call = 0; Call < Calls; ++Call)
		{
			if (Call == Case.Resume)
			{
				Player.SetPaused(false);
			}
			if (Case.Pause && Call == Case.Pause->first)
			{
				Player.SetPaused(true);
			}
			if (Case.Pause && Call == Case.Pause->first + Case.Pause->second)
			{
				Player.SetPaused(false);
			}
			if (Case.Change && Call == Case.Change->first)
			{
				Player.SetFrequencyRatio(Case.Change->second);
			}
			if (Case.Stop && Call == *Case.Stop)
			{
				Player.Stop();
			}
			Chunks.clear();
			Server.Run(FramesACall, [&](uint32 Frames, std::span<float* const> Speakers)
				{
					Chunks.push_back(Frames);
					for (float* Speaker : Speakers)
					{
						for (uint32 Frame = 0; Frame < Frames; ++Frame)
						{
							Chunks.push_back(Simulation::FloatBits(Speaker[Frame]));
						}
					}
				});
			const EAtomPlayerStatus Status = Player.Status();
			Out.U8(static_cast<uint32>(Status));
			for (const uint32 Word : Chunks)
			{
				Out.U32(Word);
			}
			if ((Status == EAtomPlayerStatus::Stopped || Status == EAtomPlayerStatus::Ended) && Call >= Case.LastEvent())
			{
				break;
			}
		}
		return Out.Digest();
	}
}

TEST_CASE("CRI's player plays the game's waves, looped, paused and stopped, frame by frame as the original does",
	"[Sound][Cri]")
{
	const FFoundRelease Release = RequireSoundRelease();
	std::map<std::string, FTestBank> Banks;
	for (uint32 Index = 0; Index < AtomPlayerDigests::Player.size(); ++Index)
	{
		INFO("case " << Index);
		CHECK(DigestCase(Index, Banks, Release) == AtomPlayerDigests::Player[Index]);
	}
}
