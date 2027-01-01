#pragma once

#include "Foundation/Types.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace Psypher
{
	/** What a player may be given more of: experience; the most hit points that food adds, by the experience of life in
	 * Classic; money; the coins that restaurants take; what foes and broken things leave behind; and phozons. */
	enum class EReward : uint8 { Experience, MostHitPoints, Money, Coins, Drops, Phozons, Count };

	/** How many times as much of it there is as in the original. */
	enum class ERewardRate : uint8 { Original, OneAndAHalf, Double, Triple, Quadruple, Count };

	constexpr int32 HalvesOf(ERewardRate Rate)
	{
		constexpr std::array<int32, static_cast<std::size_t>(ERewardRate::Count)> Halves{2, 3, 4, 6, 8};
		return Halves[static_cast<std::size_t>(Rate)];
	}
	constexpr float TimesOf(ERewardRate Rate) { return static_cast<float>(HalvesOf(Rate)) * 0.5f; }

	/** It comes singly, so that only whole rates are offered of it. */
	constexpr bool IsWhole(EReward Of) { return Of == EReward::Coins; }

	/** The player's choice for each. */
	struct FRewardRates
	{
		std::array<ERewardRate, static_cast<std::size_t>(EReward::Count)> Rates{};

		constexpr ERewardRate Of(EReward Reward) const { return Rates[static_cast<std::size_t>(Reward)]; }
		constexpr void Set(EReward Reward, ERewardRate Rate) { Rates[static_cast<std::size_t>(Reward)] = Rate; }
		bool operator==(const FRewardRates&) const = default;
	};

	/** What is counted one by one, at its rate: the half left over of one is counted with the next. */
	class FRatedCount
	{
	public:
		constexpr int32 Of(int32 Given, ERewardRate Rate)
		{
			if (Rate == ERewardRate::Original) { return Given; }
			const int32 Halves = Given * HalvesOf(Rate) + Left;
			Left = Halves % 2;
			return Halves / 2;
		}

	private:
		int32 Left = 0;
	};

	/** A draw from a hundred, for chances that reach so far of it one after another: drawn in, so that each comes so many
	 * times as often, and all alike, until together they fill the hundred. */
	constexpr float RatedDraw(float Drawn, float Reach, ERewardRate Rate)
	{
		return Rate == ERewardRate::Original ? Drawn : Drawn * std::max(1.0f / TimesOf(Rate), std::min(Reach, 100.0f) / 100.0f);
	}
}
