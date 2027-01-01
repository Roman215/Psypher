#pragma once

#include "Foundation/Types.h"

#include <array>

namespace Psypher
{
	enum class ESequencePhase { Before, Step, After };

	/** The framework's four nested step numbers, each with its own entry flag and update count. */
	class FTaskSequence
	{
	public:
		const std::array<uint16, 4>& Steps() const { return Numbers; }
		const std::array<uint32, 4>& Ages() const { return Counts; }
		uint8 Repeats() const { return RepeatCount; }
		bool OnEntry(uint32 Level, bool Consume = false)
		{
			if (Level >= Numbers.size()) { return false; }
			const uint8 Bit = static_cast<uint8>(1u << Level);
			const bool Entered = (EntryBits & Bit) != 0;
			if (Consume) { EntryBits &= static_cast<uint8>(~Bit); }
			return Entered;
		}
		void SetStep(uint32 Level, uint16 Step)
		{
			for (; Level < Numbers.size(); ++Level)
			{
				Numbers[Level] = Step;
				Counts[Level] = 0;
				EntryBits |= static_cast<uint8>(1u << Level);
				Step = 0;
			}
		}

		/** A level's next step (its deeper levels from their first). */
		void NextStep(uint32 Level)
		{
			if (Level < Numbers.size()) { SetStep(Level, static_cast<uint16>(Numbers[Level] + 1)); }
		}

		/** A level's step counted from its start again. */
		void RestartAge(uint32 Level)
		{
			if (Level < Counts.size()) { Counts[Level] = 0; }
		}

		bool SkipBefore = false, SkipStep = false, SkipAfter = false;
		bool ForceRepeat = false, StopRepeating = false;

		/** Dispatch each phase. The step callback returns whether the task can continue its transition loop. */
		template<class FDispatch>
		void Update(FDispatch&& Dispatch)
		{
			if (!SkipBefore) { Dispatch(ESequencePhase::Before); }
			RepeatCount = 0;
			while (!SkipStep)
			{
				const auto Previous = Numbers;
				if (!Dispatch(ESequencePhase::Step) || StopRepeating || (!ForceRepeat && Numbers == Previous))
				{
					StopRepeating = ForceRepeat = false;
					break;
				}
				if (++RepeatCount == 51) { break; }
			}
			for (auto& Count : Counts) { ++Count; }
			if (!SkipAfter) { Dispatch(ESequencePhase::After); }
		}

	private:
		std::array<uint16, 4> Numbers{};
		std::array<uint32, 4> Counts{};
		uint8 EntryBits = 15, RepeatCount = 0;
	};
}
