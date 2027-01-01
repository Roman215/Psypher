#pragma once

#include "Simulation/Math/SingleFloat.h"
#include "Simulation/Random/MersenneTwister.h"

namespace Psypher::Combat
{
	/** A float between two bounds as the framework draws one: the lower bound plus the gap times a 15-bit fraction. */
	inline float RandomBetween(Simulation::FMersenneTwister& Random, float A, float B)
	{
		const float Low = B > A ? A : B, Span = B > A ? B - A : A - B;
		return (static_cast<float>(Random.Next() & 0x7FFFu) / 32767.0f) * Span + Low;
	}

	/**
	 * A whole number between two bounds as the framework draws one: from the lower up to (not reaching) the upper, by a
	 * draw's remainder; equal bounds give 0 without a draw.
	 */
	inline int32 RandomInt(Simulation::FMersenneTwister& Random, int32 A, int32 B)
	{
		const int32 Low = A < B ? A : B, Span = A < B ? B - A : A - B;
		if (Span == 0)
		{
			return 0;
		}
		return static_cast<int32>(Random.Next() % static_cast<uint32>(Span)) + Low;
	}

	/** A whole number below a bound as the framework draws one: a draw's remainder by it, plus a base; a bound of 0 gives
	 * 0 without a draw. */
	inline int32 RandomBelow(Simulation::FMersenneTwister& Random, int32 Bound, int32 Base = 0)
	{
		if (Bound == 0)
		{
			return 0;
		}
		return static_cast<int32>(Random.Next() % static_cast<uint32>(Bound)) + Base;
	}

	/**
	 * A weighted pick as the game's choice tables make it: one draw, its remainder by the weights' total walked through
	 * the entries; a remainder equal to an entry's weight stops at that entry.
	 */
	template <std::size_t Count>
	int32 WeightedPick(Simulation::FMersenneTwister& Random, const int32 (&Choices)[Count],
		const int32 (&Weights)[Count], uint32 Total)
	{
		uint32 Remainder = Random.Next() % Total;
		for (std::size_t Index = 0; Index < Count; ++Index)
		{
			const int32 Weight = Weights[Index];
			if (Remainder == static_cast<uint32>(Weight) || static_cast<int32>(Remainder) < Weight)
			{
				return Choices[Index];
			}
			Remainder -= static_cast<uint32>(Weight);
		}
		return 0;
	}

	/** A choice of a fixed table and its weight. */
	struct FTableChoice
	{
		int32 Choice, Weight;
	};

	/**
	 * A pick from a fixed table as the game's static ones are drawn: the weights summed (no entry, or no weight: -1
	 * without a draw), then one draw's remainder by the total walked through the entries, an entry taken once the
	 * remainder falls below its weight.
	 */
	template <std::size_t Count>
	int32 TablePick(Simulation::FMersenneTwister& Random, const FTableChoice (&Table)[Count])
	{
		uint32 Total = 0;
		for (const FTableChoice& Entry : Table)
		{
			Total += static_cast<uint32>(Entry.Weight);
		}
		if (Count == 0 || Total == 0)
		{
			return -1;
		}
		int32 Remainder = static_cast<int32>(Random.Next() % Total);
		for (const FTableChoice& Entry : Table)
		{
			if (Remainder < Entry.Weight)
			{
				return Entry.Choice;
			}
			Remainder -= Entry.Weight;
		}
		return -1;
	}

	/**
	 * A choice table built as the game's growing ones are: each action listed once (named again, its weight grows), 31
	 * at most; an action taken out again shares its weight among those left; then one draw over the weights' total,
	 * picked as `WeightedPick` does (an action taken out keeps its place at no weight, so a draw of nothing there still
	 * picks it).
	 */
	struct FWeightedChoices
	{
		static constexpr int32 Most = 31;
		int32 Actions[Most]{}, Weights[Most]{};
		bool bRemoved[Most]{};
		int32 Count = 0;

		void Add(int32 Action, int32 Weight)
		{
			for (int32 Index = 0; Index < Count; ++Index)
			{
				if (Actions[Index] == Action)
				{
					Weights[Index] += Weight;
					return;
				}
			}
			if (Count < Most)
			{
				Actions[Count] = Action;
				Weights[Count] = Weight;
				++Count;
			}
		}

		/**
		 * An action taken out: its weight shared among the actions not taken out, each by its share of their total (the
		 * share truncated); an action not listed, or of no weight, changes nothing.
		 */
		void Remove(int32 Action)
		{
			int32 Taken = 0, Rest = 0;
			for (int32 Index = 0; Index < Count; ++Index)
			{
				if (Actions[Index] == Action)
				{
					Taken = Weights[Index];
				}
				else if (!bRemoved[Index])
				{
					Rest += Weights[Index];
				}
			}
			if (Taken == 0)
			{
				return;
			}
			for (int32 Index = 0; Index < Count; ++Index)
			{
				if (Actions[Index] == Action)
				{
					Weights[Index] = 0;
					bRemoved[Index] = true;
				}
				else if (!bRemoved[Index])
				{
					const float Share = static_cast<float>(Weights[Index]) / static_cast<float>(Rest);
					Weights[Index] += Simulation::TruncateToInt32(static_cast<float>(Taken) * Share);
				}
			}
		}

		/** The pick (0 for an empty table, without a draw). */
		int32 Pick(Simulation::FMersenneTwister& Random) const
		{
			if (Count < 1)
			{
				return 0;
			}
			uint32 Total = 0;
			for (int32 Index = 0; Index < Count; ++Index)
			{
				Total += static_cast<uint32>(Weights[Index]);
			}
			uint32 Remainder = Random.Next() % (Total != 0 ? Total : 1u);
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const int32 Weight = Weights[Index];
				if (Remainder == static_cast<uint32>(Weight) || static_cast<int32>(Remainder) < Weight)
				{
					return Actions[Index];
				}
				Remainder -= static_cast<uint32>(Weight);
			}
			return 0;
		}
	};
}
