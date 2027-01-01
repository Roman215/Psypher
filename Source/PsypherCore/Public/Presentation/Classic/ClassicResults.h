#pragma once

#include "Presentation/Classic/ClassicFigures.h"
#include "Simulation/Classic/ClassicRound.h"

#include <array>
#include <functional>
#include <optional>
#include <vector>

namespace Psypher::Simulation { class FClassicPad; }

namespace Psypher::Presentation
{
	struct FClassicLabels;

	/**
	 * How a battle was fought, told after it: a cloth comes down with words on it, then the time it took and the life she lost,
	 * what each is worth and what was over from before, all counted up one after another, and last how good that was.
	 */
	class FClassicResults
	{
	public:
		/** The time in steps, and what is told. */
		struct FOf
		{
			int32 Steps = 0, Lost = 0;
			Simulation::FClassicScore Score;
		};

		/** `Plays` hears the number of each sound. */
		PSYPHERCORE_API FClassicResults(const FClassicPen& InPen, const FClassicLabels& Labels, const FOf& InOf, std::function<void(int32)> InPlays);

		/** A step; a button held has all of it go faster. */
		PSYPHERCORE_API void Step(const Simulation::FClassicPad& Pad, Simulation::FLibraryRand& Random);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		bool IsOver() const { return Phase == EPhase::Over; }

		/** The points told so far; and whether how good they are is. */
		int32 Whole() const { return Sum < Counts.size() ? Counts[Sum].Now : 0; }
		bool ShowsRank() const { return Grade.has_value(); }

	private:
		enum class EPhase : uint8 { Opens, Says, Lifts, Counts, Closes, Over };
		enum class ECounts : uint8 { Sum, Points, Time };
		struct FCount
		{
			ECounts Kind;
			int32 Goal;
			FClassicFigures Figures;
			int32 Now = -1;
		};
		struct FLogo
		{
			char Letter;
			Simulation::FSprite Sprite;
			bool bCome = false, bGone = false;
		};

		void Enter(EPhase Next)
		{
			Phase = Next;
			Clock = 0;
		}
		/** One thing told after another: whether the next one is due. */
		bool IsPartDone(bool bHeld) const;
		void BeginPart();
		void StepCounts(const Simulation::FClassicPad& Pad, bool bHeld);
		void StepCount(FCount& Of, bool bHeld);
		void StepLogo(FLogo& Of, bool bHeld);
		void DrawClothBeside(FDisplayList& List);

		static constexpr std::size_t Sum = 0;

		FClassicPen Pen;
		FOf Of;
		std::function<void(int32)> Plays;
		EPhase Phase = EPhase::Opens;
		int32 Clock = 0;
		int32 SaysFor;
		Simulation::FSprite Cloth;
		FClassicFigures Words;
		float WordsY;
		std::vector<FLogo> Logos;
		std::vector<FCount> Counts;
		std::optional<Simulation::FSprite> Grade;
		int32 GradeClock = 0;
		/** The part that is being told; and all of them go. */
		std::size_t Part = 0;
		bool bLeaves = false;
	};
}
