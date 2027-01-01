#include "Sound/SoundQueue.h"

#include <catch_amalgamated.hpp>

#include <cmath>
#include <numbers>

using namespace Psypher;

namespace
{
	constexpr int32 Lead = 2048, Taken = 512;

	/** A tone put in step by step, on both sides apart. */
	struct FTone
	{
		int64 At = 0;
		std::vector<float> Step(int32 Frames)
		{
			std::vector<float> Made;
			for (int32 Frame = 0; Frame < Frames; ++Frame, ++At)
			{
				const double Turn = static_cast<double>(At) * 440.0 / 48000.0 * 2.0 * std::numbers::pi;
				Made.push_back(static_cast<float>(0.5 * std::sin(Turn)));
				Made.push_back(static_cast<float>(0.25 * std::cos(Turn)));
			}
			return Made;
		}
	};

	bool Silent(std::span<const int16> Stereo)
	{
		return std::ranges::all_of(Stereo, [](int16 Sample) { return Sample == 0; });
	}
}

TEST_CASE("The sound queue gives what is put in in its order, once it has its lead", "[Sound][SoundQueue]")
{
	FSoundQueue Queue(Lead);
	std::vector<float> Counted;
	std::vector<int16> Out(Taken * 2), Heard;
	int32 Next = 1;
	for (int32 Step = 0; Step < 18; ++Step)
	{
		std::vector<float> Made;
		for (int32 Frame = 0; Frame < 801; ++Frame, ++Next)
		{
			Made.push_back(static_cast<float>(Next) / 32767.0f);
			Made.push_back(static_cast<float>(-Next) / 32767.0f);
		}
		Queue.Put(Made);
		const bool bAhead = Lead <= Queue.Waiting();
		while (Lead / 2 < Queue.Waiting() && (bAhead || !Heard.empty()))
		{
			Queue.Take(Out);
			Heard.insert(Heard.end(), Out.begin(), Out.end());
		}
		if (Heard.empty())
		{
			Queue.Take(Out);
			CHECK(Silent(Out));
		}
	}
	// It fades in, then gives each as it was put, two frames behind.
	constexpr std::size_t Fade = 128, Behind = 2;
	REQUIRE(8192 < Heard.size());
	CHECK(Heard[2 * (Fade / 2)] < static_cast<int16>(Fade / 2));
	for (std::size_t Frame = Fade; Frame < Heard.size() / 2; ++Frame)
	{
		REQUIRE(Heard[Frame * 2] == static_cast<int16>(Frame - Behind + 1));
		REQUIRE(Heard[Frame * 2 + 1] == -static_cast<int16>(Frame - Behind + 1));
	}
}

TEST_CASE("The sound queue keeps its lead and its tone as the clocks drift apart", "[Sound][SoundQueue]")
{
	// The device's pace against the steps', far more apart than two clocks ever are; the steps one or two at a time.
	const double Drift = GENERATE(0.999, 1.0, 1.001);
	const int32 Burst = GENERATE(1, 2);
	FSoundQueue Queue(Lead);
	FTone Tone;
	std::vector<int16> Out(Taken * 2);
	double Due = 0.0;
	int32 Least = Lead * 4, Most = 0;
	std::array<double, 2> Last{};
	double Steepest = 0.0;
	int64 Flowing = 0;
	for (int32 Step = 0; Step < 6000; Step += Burst)
	{
		for (int32 Each = 0; Each < Burst; ++Each)
		{
			Queue.Put(Tone.Step(Step % 5 == 0 ? 804 : 800));
			Due += 800.8 * Drift;
		}
		for (; Taken <= Due; Due -= Taken)
		{
			Queue.Take(Out);
			if (Silent(Out) && Flowing == 0)
			{
				continue;
			}
			REQUIRE_FALSE(Silent(Out));
			for (std::size_t Frame = 0; Frame < static_cast<std::size_t>(Taken); ++Frame, ++Flowing)
			{
				// A tone's second difference is its value times a constant: what is left over is a break in it.
				const double Now = static_cast<double>(Out[Frame * 2]);
				const double Turn = 440.0 / 48000.0 * 2.0 * std::numbers::pi;
				if (1000 < Flowing)
				{
					Steepest = std::max(Steepest, std::abs(Now - 2.0 * Last[1] + Last[0] + Turn * Turn * Last[1]));
				}
				Last = {Last[1], Now};
			}
		}
		if (600 < Step)
		{
			Least = std::min(Least, Queue.Waiting());
			Most = std::max(Most, Queue.Waiting());
		}
	}
	INFO("waiting " << Least << " to " << Most << ", off the tone by " << Steepest);
	CHECK(0 < Least);
	CHECK(Most < Lead * 2);
	CHECK(Steepest < 40.0);
}

TEST_CASE("A sound queue run dry is silent until it has its lead again", "[Sound][SoundQueue]")
{
	FSoundQueue Queue(Lead);
	FTone Tone;
	std::vector<int16> Out(Taken * 2);
	Queue.Put(Tone.Step(Lead + 100));
	for (int32 Each = 0; Each < Lead / Taken; ++Each)
	{
		Queue.Take(Out);
		CHECK_FALSE(Silent(Out));
	}
	CHECK(Queue.TimesDry() == 0);
	// Its last hundred frames fade away.
	Queue.Take(Out);
	CHECK(std::abs(Out[99 * 2]) < 300);
	CHECK(Silent(std::span(Out).subspan(200)));
	Queue.Put(Tone.Step(800));
	Queue.Take(Out);
	CHECK(Silent(Out));
	CHECK(Queue.Waiting() == 800);
	Queue.Put(Tone.Step(Lead - 800));
	Queue.Take(Out);
	CHECK_FALSE(Silent(Out));
	CHECK(Queue.TimesDry() == 1);

	// Never taken from, it keeps the last of what is put in.
	for (int32 Step = 0; Step < 40; ++Step)
	{
		Queue.Put(Tone.Step(800));
	}
	CHECK(Queue.Waiting() == Lead * 6);
}

TEST_CASE("A sound queue keeps more ahead for a device that takes much at a time", "[Sound][SoundQueue]")
{
	const int32 AtOnce = GENERATE(960, 1600);
	FSoundQueue Queue(Lead);
	FTone Tone;
	std::vector<int16> Few(Taken * 2), Many(static_cast<std::size_t>(AtOnce) * 2);
	Queue.Take(Few);
	CHECK(Queue.Lead() == Lead);
	Queue.Take(Many);
	CHECK(AtOnce < Queue.Lead() / 2);
	Queue.Take(Few);
	CHECK(AtOnce < Queue.Lead() / 2);
	// A step that is late now and then is not heard.
	double Due = 0.0;
	for (int32 Step = 0; Step < 3000; ++Step)
	{
		constexpr int32 Late = 1;
		const int32 Comes = Step % 101 < Late ? 0 : Step % 101 == Late ? Late + 1 : 1;
		for (int32 Each = 0; Each < Comes; ++Each) { Queue.Put(Tone.Step(Step % 5 == 0 ? 804 : 800)); }
		for (Due += 800.8; AtOnce <= Due; Due -= AtOnce) { Queue.Take(Many); }
	}
	CHECK(Queue.TimesDry() == 0);

	// However much it takes, there is room for twice the lead and a step.
	std::vector<int16> All(static_cast<std::size_t>(Lead) * 20);
	Queue.Take(All);
	CHECK(Queue.Lead() * 2 + 801 < Lead * 6);
}
