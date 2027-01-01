#pragma once

#include "Simulation/Classic/ClassicWaves.h"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace Psypher::Simulation
{
	/** How well a battle was fought: by its time and by the wounds, each from 1 to 500, and what she had over from those before. */
	struct FClassicScore
	{
		/** What it is reckoned from: the steps it took and the life she lost; the levels of her strength and of the zone, the time the
		 * stage gives in seconds, what is over from before, and how hard the game is. */
		struct FOf
		{
			int32 Steps = 0;
			int32 Lost = 0;
			int32 Strength = 0;
			float ZoneLevel = 1.0f;
			int32 Time = 240;
			int32 Over = 0;
			int32 Difficulty = 1;
		};

		int32 ForTime = 0;
		int32 ForWounds = 0;
		int32 FromBefore = 0;
		int32 Whole = 0;
		/** From the best, 0, to the last, 4. */
		int32 Rank = 0;
		/** What she takes over into the next. */
		int32 GoesOver = 0;

		PSYPHERCORE_API static FClassicScore Of(const FOf& Battle);
	};

	/** A battle as the script of its stage has it: the waves it can send, the generators it sets down, and its clock. */
	class FClassicRound
	{
	public:
		FClassicRound(FClassicWorld& InWorld, const FClassicFlags& InFlags) : World(InWorld), Flags(InFlags) {}

		/** Another wave, then those that come in it. */
		void BeginWave() { Waves.emplace_back(); }
		PSYPHERCORE_API void Add(const FClassicComing& Coming);
		/** The wave that is next, by its number or (below 0) by chance; and those that come in it. */
		PSYPHERCORE_API void Choose(int32 Asked);
		PSYPHERCORE_API std::span<const FClassicComing> Chosen() const;
		PSYPHERCORE_API void Send();
		int32 Left() const { return ClassicFoesLeft(World); }
		/** The last wave that was sent had its boss among it. */
		bool HasBossCome() const { return bBossCame; }
		/** And is beaten: whatever befalls her then does not count. */
		bool IsBossBeaten() const { return bBossCame && !ClassicBossLives(World); }

		/** A generator, told piece by piece, then set down by its name. */
		void BeginGenerator(std::string Name, float X) { Told.emplace(FTold{std::move(Name), X, {}}); }
		/** What the one being told sends (none is: null). */
		FClassicSending* Telling() { return Told ? &Told->Sending : nullptr; }
		PSYPHERCORE_API void EndGenerator();

		/** The clock runs from here on, from nothing, unseen; begins again, told on the screen or not; and stops. */
		void BeginClock()
		{
			Taken = Lost = 0;
			bRuns = true;
			bTells = false;
		}
		void BeginClockAgain(bool bTold)
		{
			Taken = 0;
			bRuns = true;
			bTells = bTold;
		}
		void StopClock() { bRuns = bTells = false; }
		/** It counts from nothing again, running or not. */
		void ClockBack() { Taken = 0; }
		bool IsClockRunning() const { return bRuns; }
		bool IsClockTold() const { return bTells; }
		void Step()
		{
			if (bRuns) { ++Taken; }
		}
		void Wounded(int32 Amount)
		{
			if (bRuns) { Lost += Amount; }
		}
		int32 StepsTaken() const { return Taken; }
		int32 LifeLost() const { return Lost; }

	private:
		struct FTold
		{
			std::string Name;
			float X = 0.0f;
			FClassicSending Sending;
		};

		FClassicWorld& World;
		const FClassicFlags& Flags;
		std::vector<std::vector<FClassicComing>> Waves;
		std::size_t Next = 0;
		std::optional<FTold> Told;
		int32 Taken = 0;
		int32 Lost = 0;
		bool bRuns = false, bTells = false;
		bool bBossCame = false;
	};
}
