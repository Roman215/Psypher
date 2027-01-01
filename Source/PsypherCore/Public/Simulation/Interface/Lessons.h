#pragma once

#include "Simulation/Player/LogicalInputs.h"
#include "Simulation/TaskSequence.h"

#include <bitset>
#include <functional>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace Psypher
{
	class FRefinedEnemy;
	class FRefinedObject;
	class FRefinedObjects;
	class FRefinedPlayer;
	struct FInventoryItem;

	/** The lessons, by the game's numbers: the save keeps each done by its number. */
	namespace Lesson
	{
		/** Gwendolyn's first stage; Maury's cooking; the first of mixing; the psypher's skills and their use; the way to
		 * the village; the other books' first: Cornelius's, Mercedes's, Oswald's, Velvet's. */
		constexpr int32 FirstStage = 0, Cooking = 1, FirstMixing = 3, Psypher = 6, Activation = 7, VillageWay = 8,
			Cornelius = 9, Mercedes = 10, Oswald = 11, Velvet = 12;
		/** The round of the lessons' own stages. */
		constexpr int32 Round = 12;
		/** The rounds whose stages may turn her aside to a lesson: the stories' and the travellers' town's. */
		constexpr bool TurnsAsideIn(int32 RoundNumber) { return 1 <= RoundNumber && RoundNumber <= 10; }
		/** A lesson there is to play: the first stage's, the cook's, the mixing's, the psypher's, the village's and the
		 * books' first. */
		PSYPHERCORE_API bool Playable(int32 Number);
		/** The lesson that opens each book (by its character), played before its story. */
		PSYPHERCORE_API int32 OfBook(int32 Character);
		/** The stage of the lessons' round a lesson is played on, or none (it is played where she stands). */
		PSYPHERCORE_API std::string_view StageOf(int32 Number);
		/** A character type and variant a lesson makes foes of. */
		struct FFoe
		{
			int32 Type = 0, Variant = 0;
		};
		/** The foes a lesson makes on its stages, whose bodies its stages are to have. */
		PSYPHERCORE_API std::span<const FFoe> FoesOf(int32 Number);
	}

	/** The help at the picture's foot a lesson asks for: a line of the game's, how much it matters, and its reveal's
	 * clock since its words were set. */
	struct FLessonHelp
	{
		int32 Message = -1;
		int32 Weight = 0;
		float Clock = 0.0f;
	};

	/**
	 * A lesson: a sequence of its own that holds back some of what she may do, says its messages, asks for help at the
	 * picture's foot, makes the foes it teaches on and waits for what it asks of her. Its messages are said in rows: each
	 * waits its moment, and the next of its row follows as soon as one is through; the rows say theirs side by side.
	 * Its foes are of its own making; under it she is never brought below 2 hit points.
	 */
	class PSYPHERCORE_API FLesson
	{
	public:
		/** How a message is said: the next of its row waits till it has gone; it waits for a button (the stage held), or
		 * stands its frames with the stage playing; under a title's panel; with a phozon glowing before its words. */
		struct FSaying
		{
			bool bWaits = false, bButton = false, bTitle = false, bGlow = false;
		};

		virtual ~FLesson() = default;
		FLesson(const FLesson&) = delete;
		FLesson& operator=(const FLesson&) = delete;

		int32 Number() const { return Taught; }
		/** It has been through (the manager then marks it done in her save and lets it go). */
		bool Finished() const { return bFinished; }
		/** It has ended itself: no one to teach, or not the one it is for. */
		bool Ended() const { return bEnded; }

		/** The stage's exits are shut, and their marks not drawn. */
		bool ShutsExits() const { return Holds(0); }
		/** She talks to no one; no screen is asked for (the item menu, the map); the screens but the message read no
		 * keys. */
		bool ShutsTalk() const { return Holds(1); }
		/** The pause menu does not open. */
		bool ShutsPause() const { return Holds(2); }
		bool ShutsScreens() const { return Holds(4); }
		/** The cockpit's map of the round, and its radar, are not drawn. */
		bool HidesSmallMap() const { return Holds(5); }
		bool HidesRadar() const { return Holds(6); }
		bool ShutsMenuKeys() const { return Holds(10); }
		/** She takes nothing lying about (asked in its last frame). */
		bool NoPickUp() const { return bNoPickUp; }

		/** What the item menu may do with the item chosen under it: use it (take, wear, eat, plant, mix it as a material),
		 * lay it out to mix, throw it away. */
		virtual bool MayUse(const FInventoryItem& Record) const;
		virtual bool MayMix(const FInventoryItem& Record) const;
		virtual bool MayDiscard(const FInventoryItem& Record) const;
		/** In the mixing, by the item at the ring's front (none: an empty place): the mix made; the last thing laid taken
		 * back, or the mixing let go with nothing laid (told whether anything is laid); a thing laid on it, and once
		 * laid. */
		virtual bool MayMixWith(const FInventoryItem* Front) const;
		virtual bool TakeBack(const FInventoryItem* Front, bool bAnyLaid);
		virtual bool MayLay(const FInventoryItem* Front) const;
		virtual void Laid(const FInventoryItem* Front);
		/** An item lying about that its round's thinning spares. */
		virtual bool KeepsLying(int32 Item) const;

		/** What it is told of: an item taken into her bag; a stage of its round entered (by its label); an item eaten; an
		 * item mixed; the travelling cook come at the bell's first ring. */
		virtual void TookItem(const FInventoryItem& Record);
		virtual void EnteredStage(std::string_view Label);
		virtual void Ate(int32 Item);
		virtual void Mixed(int32 Item);
		virtual void CookCame();
		/** A skill learned on her tree. */
		virtual void LearnedSkill(int32 Skill);

		/** Its frame, in the logic pass: its rows of messages, its step, then the messages its step has added. */
		void Logic(FRefinedObjects& Objects);
		/** In the third pass: under 2 hit points she is made whole. */
		void ThirdPass(FRefinedObjects& Objects);

		/** The help it asks for this frame, and the inputs it refuses her in the next. */
		const FLessonHelp& Help() const { return Asked; }
		const std::bitset<128>& RefusedInputs() const { return Refused; }

	protected:
		FLesson(int32 Number, FRefinedPlayer& InPlayer);
		virtual void Step(FRefinedObjects& Objects, FRefinedPlayer& Player) = 0;

		/** A message said: aside at the view's left, letter by letter, standing its frames once all have appeared, after a
		 * wait; the next of its row follows once it has gone. */
		void Aside(int32 Message, int32 Frames, int32 Wait);
		/** A message said whole, after a wait, as asked. */
		void Say(int32 Message, int32 Frames, int32 Wait, FSaying How);
		/** Its messages join the last row from now on, or each begins a row of its own. */
		void JoinRows(bool bJoin) { bJoins = bJoin; }
		/** It has nothing left to say. */
		bool Quiet() const { return Rows.empty(); }

		/** Help at the picture's foot this frame (none while the pause menu is up). */
		void AskHelp(int32 Message, int32 Weight);
		/** The help it asks for has been up and its words all shown for 90 frames, or there is none. */
		bool HelpRead() const;

		/** Her inputs refused in the next frame: the most (and she takes nothing lying about meanwhile), fewer, or the
		 * least (the pause too, when asked). */
		void RefuseMost();
		void RefuseMany();
		void RefuseFew(bool bPause);

		/** A foe of a type and variant to be taught on, coming in from 800 to her right (or left) to 400 from her, on the
		 * floor or 250 above it; none out of play. */
		FRefinedEnemy* MakeFoe(FRefinedObjects& Objects, int32 Type, int32 Variant, bool bFromLeft, bool bAloft);
		/** A foe made from a side drawn at random (the game's generator). */
		FRefinedEnemy* MakeFoeAnySide(FRefinedObjects& Objects, int32 Type, int32 Variant, bool bAloft);
		/** The first body of a type about (of a variant, or any), or none. */
		static FRefinedObject* FirstOf(FRefinedObjects& Objects, int32 Type, int32 Variant = -1);
		/** One of the lesson's own hints hung over the first body of a type. */
		static void HangHint(FRefinedObjects& Objects, int32 Type, int32 Number);
		/** The mark of a thing done well, shown on her. */
		void MarkDone(FRefinedObjects& Objects);

		void Finish() { bFinished = true; }
		void End() { bEnded = true; }
		void SetHold(int32 Bit, bool bOn);
		bool Holds(int32 Bit) const { return (Flags & (1u << Bit)) != 0; }

		FTaskSequence Sequence;
		FRefinedPlayer* Player;

	private:
		struct FMessage
		{
			int32 Message = -1, Frames = 0, Wait = 0;
			FSaying How;
			bool bAside = false;
			uint32 Age = 0;
			bool bShown = false, bThrough = false;
		};
		using FRow = std::vector<FMessage>;

		friend class FLessons;

		void Add(const FMessage& Message);
		void RefuseSkillCalls();
		/** Each row's first message said; one through gives way to the next at once. Only those not yet said, or all. */
		void SayRows(FRefinedObjects& Objects, bool bFreshOnly);
		void SayOne(FRefinedObjects& Objects, FMessage& Message);

		int32 Taught;
		uint32 Flags = 0;
		bool bJoins = true, bFinished = false, bEnded = false, bNoPickUp = false;
		std::vector<FRow> Rows;
		/** The help asked for this frame and the one up; the frames since it was last asked; where its reveal ends. */
		FLessonHelp Asked, Last;
		int32 Unasked = 0;
		float HelpEnd = 0.0f;
		std::bitset<128> Refused;
	};

	/**
	 * The lessons: one at a time, begun on her by its number, marked done in her save once it is through and let go. It
	 * is told what it teaches on (what she takes, eats, the stages she enters) and answers for what it holds back.
	 */
	class PSYPHERCORE_API FLessons
	{
	public:
		FLessons();
		~FLessons();

		/** Where an aside's reveal ends for a message, and a help's at the foot, as their layouts give them (none: at
		 * once). */
		std::function<float(int32 Message)> RevealEnd, HelpRevealEnd;

		/** A lesson begun on her; none while one runs, or for a number without one. On a round of its own, its stage is
		 * left once it is through. */
		FLesson* Start(FRefinedObjects& Objects, int32 Number, bool bOnOwnRound = false);
		/** The lesson let go, done or not. */
		void Stop();
		/** The lesson that runs, or none. */
		FLesson* Running() const { return Current.get(); }
		/** The running lesson is on a round of its own. */
		bool OnOwnRound() const { return bOwnRound; }
		/** Her save has the lesson done. */
		static bool Done(const FRefinedPlayer& Player, int32 Number);

		/** One frame, before the tips: a lesson through is marked done and let go, and its own round left as play allows. */
		void Logic(FRefinedObjects& Objects);
		void ThirdPass(FRefinedObjects& Objects);

		/** What the running lesson holds back (nothing with none). */
		bool ShutsExits() const { return Current && Current->ShutsExits(); }
		bool ShutsTalk() const { return Current && Current->ShutsTalk(); }
		bool ShutsPause() const { return Current && Current->ShutsPause(); }
		bool ShutsScreens() const { return Current && Current->ShutsScreens(); }
		bool HidesSmallMap() const { return Current && Current->HidesSmallMap(); }
		bool HidesRadar() const { return Current && Current->HidesRadar(); }
		bool ShutsMenuKeys() const { return Current && Current->ShutsMenuKeys(); }
		bool NoPickUp() const { return Current && Current->NoPickUp(); }
		bool MayUse(const FInventoryItem& Record) const { return !Current || Current->MayUse(Record); }
		bool MayMix(const FInventoryItem& Record) const { return !Current || Current->MayMix(Record); }
		bool MayDiscard(const FInventoryItem& Record) const { return !Current || Current->MayDiscard(Record); }
		bool MayMixWith(const FInventoryItem* Front) const { return !Current || Current->MayMixWith(Front); }
		bool TakeBack(const FInventoryItem* Front, bool bAnyLaid) { return !Current || Current->TakeBack(Front, bAnyLaid); }
		bool MayLay(const FInventoryItem* Front) const { return !Current || Current->MayLay(Front); }
		void Laid(const FInventoryItem* Front) { if (Current) { Current->Laid(Front); } }
		bool KeepsLying(int32 Item) const { return !Current || Current->KeepsLying(Item); }
		/** What the running lesson is told of. */
		void TookItem(const FInventoryItem& Record) { if (Current) { Current->TookItem(Record); } }
		void EnteredStage(std::string_view Label) { if (Current) { Current->EnteredStage(Label); } }
		void Ate(int32 Item) { if (Current) { Current->Ate(Item); } }
		void Mixed(int32 Item) { if (Current) { Current->Mixed(Item); } }
		void CookCame() { if (Current) { Current->CookCame(); } }
		/** A skill learned on her tree: the POW gauge's tip asked for one that uses it, and the running lesson told. */
		void LearnedSkill(FRefinedObjects& Objects, int32 Skill);

		/** The help asked for this frame (its message -1: none), and the inputs to refuse her in the next frame, taken. */
		FLessonHelp Help() const;
		std::bitset<128> TakeRefused();

	private:
		std::unique_ptr<FLesson> Current;
		/** The manager's steps: waiting for a lesson; one running. */
		FTaskSequence Sequence;
		/** The running lesson is on a round of its own; one through there has its stage still to leave. */
		bool bOwnRound = false, bLeaves = false;
		std::bitset<128> Refused;
	};
}
