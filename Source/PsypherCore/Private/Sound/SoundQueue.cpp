#include "Sound/SoundQueue.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		constexpr int32 FadeFrames = 128;
		/** The share of the lead it may be off by before it is mended, and that it is mended to; and the share of a frame each
		 * is drawn out by meanwhile, a thirtieth of a semitone. */
		constexpr double Slack = 0.4, Mended = 0.025, Mends = 0.002;
		/** The puts that the frames waiting are evened over. */
		constexpr double EvenedOver = 32.0;
		/** The leads it holds: past them the device takes nothing, and the oldest are dropped. The lead itself grows to two of them at
		 * most, and it is filled to twice that at times. */
		constexpr std::size_t MostLeads = 6, MostGrown = 2;
		/** What the lead holds beside twice what the device takes at a time. */
		constexpr int32 Spare = 512;

		/** A point between two frames, by the curve through them and their neighbours. */
		float Between(float Before, float From, float To, float After, float Along)
		{
			const float Slope = 0.5f * (To - Before), Next = 0.5f * (After - From), Rise = To - From;
			const float Bend = 3.0f * Rise - 2.0f * Slope - Next, Twist = Slope + Next - 2.0f * Rise;
			return From + Along * (Slope + Along * (Bend + Along * Twist));
		}

		int16 Sample(float Value) { return static_cast<int16>(std::lrint(std::clamp(Value, -1.0f, 1.0f) * 32767.0f)); }
	}

	FSoundQueue::FSoundQueue(int32 InLead)
		: Ahead(InLead), Frames(static_cast<std::size_t>(InLead) * MostLeads), Evened(static_cast<double>(InLead))
	{
	}

	int32 FSoundQueue::Waiting() const
	{
		const std::scoped_lock Lock(Mutex);
		return static_cast<int32>(Count);
	}

	int32 FSoundQueue::TimesDry() const
	{
		const std::scoped_lock Lock(Mutex);
		return Dry;
	}

	void FSoundQueue::Append(const FFrame& Frame)
	{
		if (Count == Frames.size())
		{
			First = (First + 1) % Frames.size();
			--Count;
		}
		Frames[(First + Count) % Frames.size()] = Frame;
		++Count;
	}

	void FSoundQueue::Weigh(std::size_t Before)
	{
		if (!bFlows)
		{
			Evened = static_cast<double>(Ahead);
			bMends = false;
			return;
		}
		// What waits falls and rises by a step's length: the middle between is weighed.
		Evened += (0.5 * static_cast<double>(Before + Count) - Evened) / EvenedOver;
		const double Off = Evened - static_cast<double>(Ahead);
		bMends = (bMends ? Mended : Slack) * static_cast<double>(Ahead) < std::abs(Off);
		if (bMends)
		{
			Pace = Off < 0.0 ? 1.0 - Mends : 1.0 + Mends;
		}
	}

	void FSoundQueue::Draw(const FFrame& Now)
	{
		if (Pace == 1.0 && Along == 0.0)
		{
			Append(Last[1]);
			return;
		}
		const double Was = Along;
		for (; Along < 1.0; Along += Pace)
		{
			FFrame Frame;
			for (std::size_t Side = 0; Side < Frame.size(); ++Side)
			{
				Frame[Side] = Between(Last[0][Side], Last[1][Side], Last[2][Side], Now[Side], static_cast<float>(Along));
			}
			Append(Frame);
		}
		Along -= 1.0;
		// The lead mended, it drifts on until it falls on the frames put in again.
		if (!bMends && (1.0 < Pace) == (Along < Was))
		{
			Along = std::round(Along);
			Pace = 1.0;
		}
	}

	void FSoundQueue::Put(std::span<const float> Stereo)
	{
		const std::scoped_lock Lock(Mutex);
		const std::size_t Before = Count;
		for (std::size_t Index = 0; Index + 1 < Stereo.size(); Index += 2)
		{
			const FFrame Now{Stereo[Index], Stereo[Index + 1]};
			Draw(Now);
			Last = {Last[1], Last[2], Now};
		}
		Weigh(Before);
	}

	void FSoundQueue::Take(std::span<int16> Stereo)
	{
		const std::scoped_lock Lock(Mutex);
		const std::size_t Wanted = Stereo.size() / 2;
		Ahead = std::clamp(2 * static_cast<int32>(Wanted) + Spare, Ahead.load(), static_cast<int32>(Frames.size() / MostLeads * MostGrown));
		if (!bFlows && Count < std::max(static_cast<std::size_t>(Ahead.load()), Wanted))
		{
			std::ranges::fill(Stereo, int16{0});
			return;
		}
		if (!bFlows)
		{
			bFlows = true;
			FadedIn = 0;
		}
		const std::size_t Given = std::min(Wanted, Count);
		const bool bRunsDry = Given < Wanted;
		for (std::size_t Index = 0; Index < Given; ++Index)
		{
			float Level = 1.0f;
			if (FadedIn < FadeFrames)
			{
				Level = static_cast<float>(FadedIn++) / static_cast<float>(FadeFrames);
			}
			if (bRunsDry)
			{
				Level = std::min(Level, static_cast<float>(Given - Index) / static_cast<float>(FadeFrames));
			}
			const FFrame& Frame = Frames[(First + Index) % Frames.size()];
			Stereo[Index * 2] = Sample(Frame[0] * Level);
			Stereo[Index * 2 + 1] = Sample(Frame[1] * Level);
		}
		std::ranges::fill(Stereo.subspan(Given * 2), int16{0});
		First = (First + Given) % Frames.size();
		Count -= Given;
		bFlows = !bRunsDry;
		Dry += bRunsDry ? 1 : 0;
	}
}
