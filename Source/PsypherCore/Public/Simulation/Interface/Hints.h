#pragma once

#include "Simulation/Interface/InterfaceScreen.h"

#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace Psypher
{
	class FRefinedObject;
	struct FStageExit;

	/** The hints that hang over things, by the game's numbers; those before them are over her. */
	namespace HintNumber
	{
		constexpr int32 Chest = 26, Mandragora = 27, Fruit = 28, Leaves = 29, WildRose = 31, Butterfly = 32, CheckPoint = 35;
		/** The lessons' own: the mandragora to be dug up, and what lies in the box for each mixing and for the cook. */
		constexpr int32 LessonMandragora = 46, FirstMixing = 47, SecondMixing = 48, ThirdMixing = 49, Cooking = 50;
	}

	/**
	 * A hint's bubble: over a body, her own among them, or over an exit. It comes once she is near and goes when she is not
	 * or when what it tells has been done; over a thing it comes again, until it has been done.
	 */
	class PSYPHERCORE_API FHintBubble final : public FInterfaceScreen
	{
	public:
		FHintBubble(uint32 InSerial, int32 InNumber, const FRefinedObject& Over, float InHeight);
		FHintBubble(uint32 InSerial, int32 InNumber, const FStageExit& Over, float InHeight);

		/** Told apart by its serial; its line by its number. */
		const uint32 Serial;
		const int32 Number;
		/** Where it stands on the stage (none: what it hung on is let go). */
		std::optional<std::array<float, 2>> Place() const;
		/** Its words are seen. */
		bool ShowsWords() const { return Running(); }
		const FRefinedObject* Body() const { return OverBody; }
		bool Ended() const { return bEnded; }
		void End() { bEnded = true; }
		void Forget(const FRefinedObject& Gone);

	protected:
		void WhileClosed(FScreenFrame& Frame) override;
		void WhileOpening(FScreenFrame& Frame) override;
		void WhileRunning(FScreenFrame& Frame) override;
		void WhileClosing(FScreenFrame& Frame) override;

	private:
		/** She is near enough to what it hangs on. */
		bool SheIsNear(const FScreenFrame& Frame) const;
		/** What it tells has been done. */
		bool Done(const FScreenFrame& Frame) const;

		const FRefinedObject* OverBody = nullptr;
		const FStageExit* OverExit = nullptr;
		const float Height;
		/** It was hung over a body, and has not let it go. */
		bool bOnBody = false, bEnded = false;
	};

	/**
	 * The hints: over her, what would help her now with what she has (an item, a skill, a move), told one at a time while
	 * it would, the pressing ones first, and for good once she has used it; and over the stage's things, what may be done
	 * with them. Her save keeps those she has been told.
	 */
	class PSYPHERCORE_API FHints
	{
	public:
		static constexpr std::size_t Count = 54;

		FHints() = default;
		FHints(const FHints&) = delete;
		FHints& operator=(const FHints&) = delete;

		/** A hint hung over a body in place of any it had; none once her save has it told. */
		void HangOver(const FRefinedObjects& Objects, const FRefinedObject& Body, int32 Number, float Height);
		/** A body's hint gone. */
		void LetGo(const FRefinedObject& Body);
		/** What was asked of those over her forgotten, the one told gone. */
		void Clear();
		/** The stage is left: every one gone. */
		void LeaveStage();
		void Forget(const FRefinedObject& Gone);

		/** One frame, after the interface's screens. */
		void Logic(FScreenFrame Frame);
		/** The frame's last pass. */
		void Finish();

		const std::vector<std::unique_ptr<FHintBubble>>& Bubbles() const { return Hung; }
		/** One other than hers hangs over a body, whether it is up or not. */
		bool HangsOver(const FRefinedObject& Body) const;
		/** The one over her (none: nothing is told). */
		const FHintBubble* OverHer() const { return Hers; }
		/** Her save has it told; it is told, and rests before it may come again. */
		static bool Told(const FRefinedPlayer& Player, int32 Number);
		void MarkTold(FRefinedPlayer& Player, int32 Number);

	private:
		/** Its steps: waiting for one that would help, telling, a lesson running. */
		static constexpr uint16 Waiting = 0;
		static constexpr uint16 Telling = 1;
		static constexpr uint16 InLesson = 2;

		struct FOne
		{
			/** The frames before it may come again, those left of its turn and those it stays for unused. */
			int32 Wait = 0, Turn = 0, Stay = 0;
			bool bAsked = false;
		};

		FHintBubble& Add(std::unique_ptr<FHintBubble> Bubble, const FRefinedObjects& Objects);
		void HangOverExits(const FScreenFrame& Frame);
		void LookOver(const FScreenFrame& Frame);
		/** It would help her now. */
		bool Helps(const FScreenFrame& Frame, int32 Number);
		/** She does what it tells. */
		bool Uses(const FScreenFrame& Frame, int32 Number) const;
		/** Those that would help and may come are asked, the pressing ones alone; whether they are more so than before. */
		bool Ask(const FScreenFrame& Frame);
		void Drop(int32 Number);
		void ForgetAsked();
		void CloseHers();
		void Tell(const FScreenFrame& Frame);
		/** The one that has its turn: whether it is over. */
		bool TellOne(const FScreenFrame& Frame);
		/** One frame of her striking at guards; whether there have been enough of them. */
		bool StrikesGuards(const FRefinedPlayer& Player);
		/** Told before, the hint against guards comes to be told again. */
		void RemindOfGuards(FRefinedPlayer& Player);

		FTaskSequence Sequence;
		std::array<FOne, Count> Each;
		/** Those asked, and which of them has its turn. */
		std::vector<int32> Asked;
		std::size_t Turn = 0;
		/** What the stage holds, as it was last looked over. */
		uint32 Holds = 0;
		int32 SeedsNeed = 0;
		int32 GuardStrikes = 0, GuardFrames = 0;
		std::vector<std::unique_ptr<FHintBubble>> Hung;
		FHintBubble* Hers = nullptr;
		uint32 Serials = 0;
		/** The stage's exits have had theirs. */
		bool bExitsSeen = false;
	};
}
