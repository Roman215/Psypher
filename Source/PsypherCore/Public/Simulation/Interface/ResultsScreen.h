#pragma once

#include "Simulation/EncounterScore.h"
#include "Simulation/Interface/InterfaceScreen.h"

#include <array>
#include <span>
#include <vector>

namespace Psypher
{
	/** A number that counts up to what it shows, a twentieth of what is left each frame. */
	struct FRollingNumber
	{
		int32 Value = 0, Shown = 0;
		/** It shows its value without counting. */
		bool bAtOnce = false;

		/** One frame; whether it counted on, which is heard. */
		PSYPHERCORE_API bool Step();
	};

	/**
	 * A battle's results beside her, once it is won: its time and her longest chain, what it was scored for rolling by and
	 * the score, the scores each grade asks, the grade, the treasures it came with and the coins. Each comes a while after
	 * the one before, sooner when hurried; then two pages to turn between, the second the list of what was scored. She
	 * moves on meanwhile.
	 */
	class PSYPHERCORE_API FResultsScreen final : public FInterfaceScreen
	{
	public:
		/** The steps while it runs. */
		enum EPart : uint16
		{
			TimeAndChain, Scores, Thresholds, Grade, Treasures, Coins, ScorePage, MainPage,
		};

		static constexpr int32 View = 61;
		/** The list's rows in sight at once. */
		static constexpr int32 RowsInSight = 10;

		/** Comes up for a battle won: its score, the scores its grades ask for, and whether it leaves every battle of its area
		 * won with the best. */
		void Show(const FEncounterScore& InScore, std::span<const uint32> Asked, const FRefinedParameters& Parameters,
			bool bInAreaMastered = false);
		/** Gone, whatever it showed. */
		void Clear();

		/** A line of what was scored: which, how often or how much, and the points it gave. */
		struct FLine
		{
			int32 Tally = 0, Amount = 0, Points = 0;
		};

		const FEncounterScore& Score() const { return Scored; }
		EPart Part() const { return static_cast<EPart>(Sequence.Steps()[1]); }
		/** The part has come up, and stays while the screen runs. */
		bool HasCome(EPart Which) const { return Running() && Which <= Furthest; }
		/** The score's list shows in place of what is told of the battle. */
		bool ShowsScorePage() const { return Running() && Part() == ScorePage; }
		int32 BackAnimation() const { return Back.Playing(); }

		/** Minutes, seconds and hundredths; her longest chain; the score, on either page; the grades' scores. */
		const std::array<FRollingNumber, 3>& Time() const { return TimeParts; }
		const FRollingNumber& Chain() const { return LongestChain; }
		const FRollingNumber& MainScore() const { return ScoreShown; }
		const FRollingNumber& PageScore() const { return PageScoreShown; }
		const std::array<FRollingNumber, 4>& Asked() const { return GradeScores; }

		/** Every line that gave anything, rolling by; and those of a point or more, which the list holds. */
		const std::vector<FLine>& Rolling() const { return RollingLines; }
		const std::vector<FLine>& Listed() const { return ListedLines; }
		/** Where the rolling lines' top stands. */
		float RollingY() const { return RollY; }
		/** The list's line chosen, and the first in sight. */
		int32 Chosen() const { return ChosenLine; }
		int32 FirstInSight() const { return FirstLine; }

		void SetAnimations(const FSpriteAnimationSet* Set) override;

	protected:
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;
		void FinishPictures() override;

	private:
		/** The next part once the wait for it is over. */
		void WaitFor(EPart Next);
		void RollScores(const FScreenFrame& Frame, bool bHurriedNow);
		/** Two pages to turn between, until she has seen enough. */
		void TurnPages(const FScreenFrame& Frame);
		/** The list's choice, a line kept in sight past it either way. */
		void Choose(int32 Line);
		void CountNumbers(const FScreenFrame& Frame);

		FEncounterScore Scored;
		std::array<FRollingNumber, 3> TimeParts;
		FRollingNumber LongestChain, ScoreShown, PageScoreShown;
		std::array<FRollingNumber, 4> GradeScores;
		std::vector<FLine> RollingLines, ListedLines;
		FScreenSprite Back;
		EPart Furthest = TimeAndChain;
		/** The frames a part waits before the next; none once hurried. */
		uint32 Wait = 0;
		bool bHurried = false, bAreaMastered = false;
		float RollY = 0.0f, RollLeft = 0.0f;
		int32 ChosenLine = 0, FirstLine = 0;
	};
}
