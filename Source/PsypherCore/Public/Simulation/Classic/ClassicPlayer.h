#pragma once

#include "Simulation/Classic/ClassicBagBoard.h"
#include "Simulation/Classic/ClassicCharacter.h"
#include "Simulation/Classic/ClassicItemRing.h"
#include "Simulation/Classic/ClassicItems.h"
#include "Simulation/Classic/ClassicSpells.h"
#include "Simulation/RewardRates.h"

#include <memory>

namespace Psypher { class FSaveArchive; }

namespace Psypher::Simulation
{
	class FClassicPad;
	enum class EClassicButton : uint8;

	/** What a player of the Classic game does: the states she is in. */
	namespace ClassicDoes
	{
		constexpr uint8 Stands = 0x00, Leaps = 0x01, Falls = 0x02, Lands = 0x03, Crouches = 0x04, StrikesLow = 0x05, Guards = 0x06, Strikes = 0x07;
		/** She holds her stone up and phozons come to it; she has spent herself and comes to; she is put on the ground. */
		constexpr uint8 DrawsIn = 0x9D, ComesTo = 0xA9, ComesIn = 0xAD;
		/** She casts the spell she took; she holds her stone up and chooses from the ring of spells. */
		constexpr uint8 Casts = 0x90, ChoosesSpell = 0x91;
		/** The spell that heals: she rests by her stone until she is whole, or a button has her get up. */
		constexpr uint8 Rests = 0x9E;
		/** She looks for something in her bag; eats what she has taken, drinks it, throws it, plants it, puts it down, pours it, or puts
		 * it on (or off); she reads what she has found. */
		constexpr uint8 OpensBag = 0x92, Eats = 0x93, Drinks = 0x94, Throws = 0x95, Plants = 0x96, PutsDown = 0x97, Pours = 0x98,
			PutsOn = 0x99, Reads = 0x9A;
		/** She takes on one bag more; she puts her bags in order. */
		constexpr uint8 TakesBag = 0x9B, SortsBags = 0x9C;
		/** She is dizzy, and lies dead; a blow makes her stagger, or throws her down. */
		constexpr uint8 Reels = 0x9F, LiesDead = 0xA0, Staggers = 0xA1, Thrown = 0xA2;
		/** Something holds her fast. */
		constexpr uint8 IsHeld = 0xA3;
		/** A talk: she begins to talk and ends, as its scene has her; she comes to stand for it; she turns to where it bids;
		 * it is over. */
		constexpr uint8 TalkStart = 0xAA, TalkEnd = 0xAB, Speaks = 0xAE, TurnsToGoal = 0xAF, TalkIsOver = 0xF1;
		/** At a seller's: she stands by, pays out of her purse, sells out of her bags. */
		constexpr uint8 AtSeller = 0xA4, Pays = 0xA5, Sells = 0xA6;
		/** She sits at a kitchen's table. */
		constexpr uint8 Dines = 0xA7;
	}

	enum class EClassicKitchen : uint8;

	/** What goes with a player from one stage to the next. */
	struct FClassicPlayerKept
	{
		struct FAils
		{
			uint8 Degree = 0;
			float Left = 1.0f;
		};

		int32 Life = 0;
		int32 LifeLevel = 0;
		int32 StrengthLevel = 0;
		int32 Experience = 0;
		int32 LifeExperience = 0;
		int32 Stock = 0;
		/** What meals have added to her most life. */
		int32 Fed = 0;
		std::array<FAils, 7> Ailments{};
		FClassicBags Bags;
		FClassicPurse Purse;

		PSYPHERCORE_API void Exchange(FSaveArchive& Archive);
	};

	/** How a player goes: what a step adds at a walk and at a run and the most they come to, the least she goes at once, and
	 * how she falls; what a step takes of it as she crouches. */
	struct FClassicPace
	{
		std::array<float, 2> Gains;
		std::array<float, 2> Most;
		float Least;
		float Gravity;
		float MostFall;
		float CrouchSlows;
	};

	/**
	 * A player of the Classic game: what is asked of her by the pad, what is left of her power, and the ways the five have in
	 * common. Her power goes with her blows and comes back as she stands or walks; once she has spent it she must come to first.
	 */
	class PSYPHERCORE_API FClassicPlayer : public FClassicCharacter
	{
	public:
		static constexpr float MostPow = 100.0f;

		/** What she carries, and her coins. */
		FClassicBags Bags;
		FClassicPurse Purse;
		/** She stands in a wall of fire: Velvet has nothing there to swing by. */
		bool bMayNotSwing = false;

		FClassicPlayer(FClassicWorld& InWorld, FClassicPad& InPad, const FClassicFlags& InFlags, const FClassicPace& InPace, const FClassicKind& InKind,
			const FClassicIconFiles& InIcon);

		FClassicPlayer* AsPlayer() override { return this; }
		float LitAbout() const override { return 75.0f; }
		float Pow() const { return PowLeft; }
		bool IsSpent() const { return bSpent; }
		/** Her power spent by so much (with the option of lasting power, by a quarter of it, unless it is to be the whole). */
		void Spend(float Amount, bool bWhole = false);
		/** What her stone holds of phozons, and can hold; and her experience of strength and of life. */
		int32 Stock() const { return Stored; }
		int32 MostStock() const;
		int32 Experience() const { return ExperienceOf(StrengthLevel(), Learnt); }
		int32 LifeExperience() const { return ExperienceOf(LifeLevel(), LifeLearnt); }
		/** What lies before her when she has her bag open, and where her hand is then: so far ahead and down. */
		const FClassicItemRing& Ring() const { return Looking; }
		const FPoint& RingFrom() const { return Moves().Looking; }
		/** What she uses is seen in her hand. */
		bool ShowsHeld() const { return bInHand && !bLetGo; }
		/** The board on which she puts her bags in order. */
		const FClassicBagBoard& Board() const { return Sorting; }
		/** The ring of the spells she may cast, while she chooses from it. */
		const FClassicSpellRing& SpellRing() const { return Choosing; }
		/** How far her life or her strength has come from its level to the next (the last: 1). */
		float ShareOfLevel(bool bOfLife) const;
		/** What she has still to learn to the next level of her life or of her strength (none: she is at the last). */
		std::optional<int32> LeftToLearn(bool bOfLife) const;
		FClassicPlayerKept Keep() const;
		/** What was kept of her, with three tenths of her life at least, and what she wore so that it was kept on again. */
		void PutBack(const FClassicPlayerKept& Kept);
		/** What she wears (none: null). */
		FClassicCarried* Worn() { return Bags.Worn(); }
		/** She has lain dead for as long as it is watched. */
		bool HasFallen() const { return State() == ClassicDoes::LiesDead && bFallen; }
		/** The blows until luck strikes with one of hers, drawn anew: fewer the more there are in her row, and never more than she
		 * was to have; and so many. */
		void DrawsLuck();
		void SetLuck(int32 Blows) { LuckIn = Blows; }
		/** Herself, whatever she is turned into: her art, and the animation she stands by. */
		FClassicArt OwnArt() const { return IsFrog() ? Own : FClassicArt{Picture.Sprite.Set, Picture.Picture}; }
		int32 OwnStand() const { return OwnMoves().Stands; }
		/** The buttons she is played with. */
		const FClassicPad& Buttons() const { return Pad; }
		/** The mood the talk she has begun shows her in; at its end she stays in it, holding her mood. */
		uint8 TalkMood = 0;
		bool bTalkHolds = false;
		/** She sings, speaks or is under a spell: no door is hers then. */
		bool IsInTalk() const;
		/** Somebody is near who may be spoken to, and she has come to rest since she last spoke. */
		bool IsBidToSpeak() const { return bFindsTalk && bAtRest; }
		/** She has to go and come to rest again before a chat begins by itself. */
		void HasSpoken() { bAtRest = false; }

		/** She sits at a kitchen's table: from a part of it on (0 she sits down, 1 she sits, 3 she has eaten, 4 to 6 she eats in
		 * one of three ways, 7 she gets up and goes); and the part she is at. */
		void Dine(uint8 From, EClassicKitchen At);
		uint8 DiningPart() const { return Part(); }
		/** A meal: her most life grows by so much for good, up to so much in all, and so much of her life is mended. */
		void Feed(int32 More, int32 Mends, int32 Most);
		int32 FedLife() const { return Fed; }
		/** So much experience of life more. */
		void LearnsOfLife(int32 Amount) { Learn(ELearns::Life, Amount); }

		/** How she struggles in another's hold: more by each press of the strike, less by each step without one. */
		int32 Struggles() const { return Struggling; }
		/** What she has in her hand is struck out of it (or lost, by nobody); what she has begun she has eaten. */
		void LosesIt(const FClassicCharacter* By);

		std::span<const FClassicCommand> Commands() const override;
		void SceneEnds() override { SetState(ClassicDoes::TalkIsOver); }
		void TakePhozon(const FPoint& At) final;
		void Listen() final;
		void AfterAll() final;
		void TakesPow(float Amount) override { Regain(Amount); }
		std::span<FClassicPicture* const> Over() override { return OverHer; }
		/** What her blows take, as the interface shows it: what is left, the most there is, and that it is spent; and whether she is
		 * about to let go what she has gathered. */
		struct FPowLeft
		{
			int32 Left, Most;
			bool bSpent;
			bool bLetsGo = false;
		};
		virtual FPowLeft PowToShow() const { return {TruncateToInt32(PowLeft), TruncateToInt32(MostPow), bSpent}; }
		/** What she has thrown out from her hand, as long as she does so (nothing: none), and its end (it is not out yet: none). */
		struct FThrownOut
		{
			std::optional<FPoint> Tip;
		};
		virtual std::optional<FThrownOut> ThrownOut() const { return std::nullopt; }
		/** They are shots, not power. */
		virtual bool HasShots() const { return false; }

	protected:
		/** What is asked of her, as the bits of one step. */
		enum EAsk : uint16
		{
			AskLeft = 0x001, AskRight = 0x002, AskJump = 0x004, AskDown = 0x008, AskStrikeHeld = 0x010, AskStrike = 0x020,
			AskStone = 0x100, AskUp = 0x400,
		};
		/** What she may turn to from what she does, and what of it she may not. */
		enum class ETurn : uint8 { None, Walks, Leaps, Strikes, Crouches, DrawsIn, OpensBag, SortsBags, ChoosesSpell };
		enum EBar : uint8 { BarWalk = 1, BarLeap = 2, BarStrike = 4, BarCrouch = 8, BarStone = 0x10, BarBag = 0x20, BarBoard = 0x40, BarRing = 0x80,
			BarBags = BarBag | BarBoard | BarRing };
		/** How a blow comes out: it goes on, it is over, or what comes after it. */
		enum class EBlow : uint8 { GoesOn, Over, Next, Guard, Leap, Crouch, Up };

		/** How a blow is struck. */
		struct FBlow
		{
			int32 Animation;
			const FClassicSkill* Skill;
			/** Another can follow it. */
			bool bFollowed = false;
			/** It may be broken off once it has met someone; and from a step of it on, whatever it met (none: -1). */
			bool bBreaks = false;
			int32 BreaksFrom = -1;
			/** It is the blow upward. */
			bool bUpward = false;
			/** It strikes only from its third step on. */
			bool bStrikesLate = false;
			/** Begun ahead, it goes along with whom it is meant for. */
			bool bFollowsFoe = false;
			/** It is struck from a crouch. */
			bool bLow = false;
			/** She stays facing as she did as it begins. */
			bool bKeepsFacing = false;
			/** Begun with the way ahead held it pushes her by so much. */
			float Pushes = 0.0f;
		};

		/** A stretch of an animation's steps in which she goes ahead or slows by it, from one to another (-1: to its end). */
		enum class EDrive : uint8 { Slow = 1, Thrust = 2, Slide = 4, Rush = 5, Ease = 6 };
		struct FDrive
		{
			EDrive Kind;
			int16 From;
			int16 To;
			float Amount = 0.0f;
		};

		/** The animations of the ways all five have. */
		struct FMoves
		{
			int16 Stands;
			int16 Falls, Lands, LandsLow;
			std::array<int16, 3> DrawsIn;
			/** Spent, and come to. */
			std::array<int16, 2> Spent;
			int16 Staggers;
			/** Thrown: flies, falls, lands, lies, rises again. */
			std::array<int16, 5> Thrown;
			int16 Frozen;
			/** Her bag: she opens it, looks into it, closes it, takes something out and has it in her hand. */
			std::array<int16, 5> Bag;
			/** She bites, chews and is done. */
			std::array<int16, 3> Eats;
			int16 Throws, ThrowsStraight, PutsDown, Plants, PutsOn;
			/** She drinks, drinks on and is done. */
			std::array<int16, 3> Drinks;
			/** She tips a bottle and pours it out. */
			std::array<int16, 2> Pours;
			/** The step of the first at which a bite is gone, that at which what is put down has left her hand, and that at which
			 * a seed is in the ground. */
			int16 BitesAt, PutsDownAt, PlantsAt;
			/** Where her hand is as she looks into her bag: so far ahead and down. */
			FPoint Looking;
			/** Where the mixing beside her hand stands from her, as she is herself (it asks no other). */
			FPoint Mixing{};
			/** She raises her stone for the ring of spells, holds it up and lowers it; she casts, and the spell goes off at a step of it. */
			std::array<int16, 3> Ring{};
			int16 Casts = 0;
			int16 CastsAt = 0;
			/** Crouching, where it is as the others': she goes down, stays, gets up, and gets up from halfway (the same: she just
			 * stands), turns; and the step at which she takes up what lies under her. */
			std::array<int16, 5> Crouch{};
			int16 TakesUpAt = -1;
		};
		/** In a talk, by her mood: how she comes into it, holds it, talks in it, holds it again and leaves it (none: -1). */
		struct FMood
		{
			int16 Begins, Holds, Talks, HoldsAgain, Ends;
		};
		/** Her moods (the first of them: she just listens), how she steps back from one too near, and turns round and ends that. */
		struct FTalking
		{
			std::array<FMood, 5> Moods;
			int16 StepsBack, TurnsRound, TurnsOnly;
			/** One more from which she talks as from the first of the moods (none: -1). */
			int16 TalksFrom = -1;
			/** Some that are no mood's: how she holds them, and talks in them. */
			std::array<std::array<int16, 2>, 2> TalksToo{{{-1, -1}, {-1, -1}}};
			/** How fast she slows as she comes to stand for it. */
			float Slows = 3.0f;
			/** She begins to talk and ends at its animation's beginning, not at the time she was at. */
			bool bAnew = false;
			/** She leaves her mood out of talking in it too, not only out of holding it. */
			bool bLeavesTalking = false;
			/** At the talk's end she shows to its end whatever she does. */
			bool bShowsWhole = false;
		};

		void Ask() override;
		void Do() final;
		void Frozen() final;
		void ShowsFrozen() final { Play(Moves().Frozen); }
		void Struck(FClassicCharacter* By) override;
		void HasMet(FClassicCharacter& Whom) override;
		void StruckAsFrog(FClassicCharacter* By) override { Struck(By); }
		/** What she wore is gone from her bag, and for a while nothing strikes her. */
		void Lifted() override;
		void IsLetGo(float Towards) final;
		void IsKeptStill() final;
		bool IsSpentOut() const final { return bSpent; }
		bool AnyPressed() const final;
		void AilmentBegins(EClassicAilment Which) final;
		void AilmentEnds(EClassicAilment Which) final;
		void ShowOver(bool bHeld) override;
		/** Her state's own part, and what she does before and after it, whatever body she has. */
		virtual void WillDo() {}
		virtual void Does();
		virtual void HasDone() {}
		/** She comes down on her feet; a phozon has come to her; a spell of her own goes off. */
		virtual void HasLanded() {}
		virtual void HasTakenPhozon() {}
		virtual void CastsHerOwn() {}
		/** Told by sounds that little of her power is left. */
		virtual void WarnOfPow() const;
		/** A sound of her own heard every so many steps. */
		void Heard(int32 Number, uint32 Every) const;
		/** In a rage, all her power going: it neither comes back nor is more than it is, and she asks for no stone, bag or ring. */
		virtual bool IsBerserk() const { return false; }
		/** The button she guards with. */
		virtual EClassicButton GuardsBy() const;
		/** How she sits down at a kitchen's table, sits, takes up a dish, eats it each of three ways (begins, goes on, ends),
		 * and gets up and goes (turns, sets off, walks), by her animations (none: -1). */
		struct FDining
		{
			std::array<int16, 5> SitsDown;
			int16 Sits;
			int16 Takes;
			std::array<std::array<int16, 3>, 3> Eats;
			std::array<int16, 6> Leaves;
			/** The art these are of (none: her own). */
			FClassicArtFiles Art{};
		};
		/** Hers (she does not: null). */
		virtual const FDining* Dining() const { return nullptr; }
		void Dines();
		virtual const FTalking& Talking() const = 0;
		/** How she stops from what she shows, as she comes to stand for a talk (nothing of its own: -1). */
		virtual int32 StopsBy(int32) const { return -1; }
		virtual const FMoves& OwnMoves() const = 0;
		const FMoves& Moves() const { return IsFrog() ? FrogMoves() : OwnMoves(); }
		bool IsFrog() const { return 0 < Ailment(EClassicAilment::Frog); }
		/** The steps of an animation before which nothing else can be turned to. */
		virtual int32 HoldsFor(int32) const { return 0; }
		/** And of the one she shows now. */
		virtual int32 HoldsNow() const { return HoldsFor(Shown(Animation())); }
		/** She closes her bag or lowers her stone only until she can turn to something else, not to the animation's end. */
		virtual bool IsHasty() const { return false; }
		/** How many looks her stone has come to at a level of her strength. */
		virtual int32 StoneLooks(int32 Level) const = 0;
		/** The animation she shows when she is to show one: it may depend on the one she shows. */
		virtual int32 Shown(int32 Animation) const { return Animation; }

		/** She is at home, where nobody fights. */
		bool IsAtHome() const;
		void Play(int32 Animation);
		void Restart(int32 Animation);

		bool Asks(uint16 Which) const { return (Asked & Which) != 0; }
		bool AsksAhead() const { return Asks(0.0f <= Side ? AskRight : AskLeft); }
		bool AsksBack() const { return Asks(0.0f <= Side ? AskLeft : AskRight); }
		ETurn TurnsTo(uint8 Barred);
		/** Whether the strike is asked for; and it begins. */
		virtual bool AsksToStrike() { return Asks(AskStrike) || (!SharesStrike() && Asks(AskStrikeHeld)); }
		virtual void BeginsStrike() { SetState(ClassicDoes::Guards); }
		/** The state of a turn set, when there is one. */
		bool TurnTo(ETurn To);
		/** Whatever she may turn to but walking. */
		void TurnAside();
		/** The animation is over, or, where she is hasty, she has turned to something else. */
		bool OverOrTurns();
		/** Turned that way by an animation; true once she is. */
		bool TurnsRoundTo(float Way, int32 Turning);
		/** The strike held, with the way up, where that strikes upward; and so briefly pressed that it is no guard yet. */
		bool HoldsUpward() const;
		bool TapsUpward() const;
		/** The same whatever else the strike's button asks for. */
		bool TapsWithUp() const;
		/** The strike's button is the guard's too (it is held for it), and the blows are quicker to break off. */
		bool SharesStrike() const;
		bool IsQuick() const;
		/** How fast the strike is pressed; never when she has spent herself. */
		int32 StrikeHaste() const;

		/** Whom she is near enough to speak to has its mark shown; true when she speaks to them, and so begins a talk. */
		bool Speaks();
		/** She has stopped, or turned where she stands: a chat of those near her may begin. */
		void ComesToRest() { bAtRest = true; }
		/** How much nearer she is than she may stand to one she has begun to talk with (none: 0). */
		float TooNearTalker() const;

		/** Faster the way that is asked, from AtLeast on; false when none is. */
		bool Walks(float AtLeast);
		/** As fast as she goes when she has turned that far from a walk to a run; quicker by what she wears. */
		float Gain(int32 Of) const;
		float MostSpeed(int32 Of) const;

		void Regain(float Amount);
		/** In this step her power comes back. */
		void Rest() { bRests = true; }

		void Drive(std::span<const FDrive> Table);
		EBlow Blow(const FBlow& Of);
		/** She strikes a blow that luck may be with: its charm comes over her, or is a blow nearer. */
		void TriesLuck(const FClassicSkill& Of);
		/** A blow in the air: it goes on, is over, or (pressed so fast) the next follows; `Follows` below 0: none does. Struck as
		 * she hangs there it leaves out so many steps of its drawing. */
		EBlow BlowInAir(int32 Animation, const FClassicSkill& Of, int32 Follows, int32 LeavesOut = 0);
		/** What lies at her feet taken up, as she comes down to it. */
		void TakesUp();
		/** She has done what a lesson teaches. */
		void PassLesson(int32 Number) const;

		/** The first of a row of blows in the air begins. */
		void BeginsAirBlows();
		/** Her guard, by its animations: takes it up, raises it, holds it, is struck, lets it down, walks on and back. */
		EBlow Guard(const std::array<int16, 7>& Animations);
		/** She crouches as most do; to strike from it she goes over to the low blow. */
		void CrouchesAsMost();
		/** Crouched again from a part of it on, in this same step. */
		void CrouchesAgain(uint8 From);

		bool OnGround() const { return Landed(); }
		/** Staggering or rising she may do something else again, and is asked to walk. */
		virtual bool WalksOut();
		/** A crouch asked for in a blow, with the strike held long for the guard as well, is the guard. */
		virtual bool GuardsFromCrouch() const { return true; }

		FClassicPad& Pad;
		/** Walks (0), comes to a run (1), runs (2). */
		int32 Gait = 0;

	private:
		/** The chats of those about her, when nobody is near whom she speaks to alone: one she has a part in waits for her to begin
		 * it (true: she does), another begins as she comes to rest by it. */
		bool Chats(bool bPressed);
		/** What a step of a blow on the ground comes to. */
		EBlow Strikes(const FBlow& Of);
		const FClassicPace& Pace() const;
		/** The changed body: into it and out of it, and its ways where they are not hers. */
		static const FMoves& FrogMoves();
		void BecomesFrog();
		void IsHerselfAgain();
		void Wears(const FClassicArt& Art, const FClassicIconFiles& Small, bool bLooksLeft);
		/** Whatever she was about is over. */
		void BreaksOff();
		/** She comes to stand for a talk, stepping back from too near, and shows her mood in it. */
		void ComesToTalk();
		/** She talks, or holds her mood, from the same time on. */
		void TalksInMood(bool bTalks);
		void TurnsToTalksGoal();
		/** The talk is over: she leaves her mood, and stands. */
		void EndsTalk();
		void DoesAsFrog();
		void FrogStands();
		void FrogDucks();
		/** Over the ground so fast and so high, and down again; true once it is done. */
		bool FrogLeaps(float Across, float Up);
		void FrogStaggers();
		void FrogIsThrown();

		/** So much experience of strength, or of life, more, and the levels it brings. */
		enum class ELearns : uint8 { Strength, Life };
		void Learn(ELearns What, int32 Amount);
		/** At the last level there is what that asks for, and no more. */
		static int32 ExperienceOf(int32 Level, int32 Learnt);

		/** Her stone held up, she chooses from the ring of spells, then casts what she took or lowers it again. */
		void ChoosesSpell();
		void Casts();
		/** Her stone held up she mends, little by little. */
		void Rests();
		/** The spell she casts goes off there, and she pays for it. */
		void CastsSpell(const FPoint& At);
	protected:
		/** The light of a cast shows there. */
		void ShowsCast(const FPoint& At);
		/** Her bag is asked for, where she can open it; and the ring of spells. */
		bool AsksBag();
		bool AsksRing() const;
		/** The board of her bags is asked for by a button; and she may turn to it, as to the ring of spells. */
		bool AsksForBoard() const;
		bool AsksBoard() const { return OnGround() && !IsBerserk() && AsksForBoard(); }
	private:
		/** Her bag opened: to use what she takes out, or at a seller's to pay or sell, when she stands by again. */
		void OpensBag(FClassicItemRing::EMode For = FClassicItemRing::EMode::Uses);
		void Eats();
		void Drinks();
		/** A draught of what she drinks is down: the bottle shows it, the mix does its work, and a draught is gone. */
		void DrinksDown(FClassicCarried& What);
		/** What a mix does as a draught of it is down. */
		void Drunk(int32 Mix);
		void Pours();
		/** The bottle she pours takes its own step after hers; and what its mix does once it is poured. */
		void PouringGoesOn();
		void Poured(int32 Mix);
		void Throws();
		void PutsDown();
		void Plants();
		void PutsOn();
		/** She holds up the bag she used, and has one more to put things in; then she puts them in order. */
		void TakesBag();
		void SortsBags();
		/** One of her things that is a bag becomes one of her bags, while she has not as many as there can be. */
		void OpensThing(const FClassicCarried& Thing);
		/** She holds up what she found and reads it, all else held meanwhile; a recipe is told her until she leaves it. */
		void Reads();
		/** What she has comes off if she wears it, else what she wears comes off and this goes on, from where it is on the ground;
		 * and what she wears comes off. Each time she is reckoned anew. */
		void Wear(FClassicCarried& Thing, const FPoint& At);
		void TakeOff();
		/** What is chosen in her bag, in her hand; and what is to be done with it. */
		FClassicCarried* InHand() { return bInHand ? Bags.Now().InHand() : nullptr; }
		void TakesInHand();
		void Uses(EClassicUse How);
		/** How a thing is used where she is: at home, and some of it where the doors stand open, it is only put down. */
		EClassicUse UsedHere(const FClassicCarried& What) const;
		std::optional<FClassicCarried> TakesOut();
		/** The bite is eaten: what it gives is hers, and what is nothing any more is gone. */
		void Swallows();
		/** The ground is gone under her: what she is about is over (true). */
		bool DropsIt();
		void FallsDown();
		void LandsAgain();
		void DrawsPhozonsIn();
		void ComesToHerself();
		void IsPutDown();
		void IsDizzy();
		void LiesDead();
		void Staggers();
		void IsThrown();
		void IsHeldFast();
		/** The steps after she rose for which nothing strikes her go by. */
		void Rises();
		void Recover();
		/** What lies right before her, the nearest of it (nothing: null). */
		FClassicItem* AtHerFeet() const;
		/** Into her purse or her bags, wherever there is room; or what is read is read where she stands. There is no room; she is
		 * in the air, and it is left for later. */
		enum class ETaken : uint8 { Taken, NoRoom, Later };
		ETaken Take(FClassicItem& Item);

	public:
		/** A thing given her as a lesson is passed over: taken as though from before her feet. */
		void TakeGiven(FClassicItem& Item) { (void)Take(Item); }

	private:
		/** Coins are taken as she comes by them. */
		void TakesCoins();
		/** Worn by the heat or the cold of the area she is in. */
		void Weathers();
		/** Told by sounds that little is left of her. */
		void Warn() const;
		/** Moved as the nearest foe ahead of her was, on the ground or off it. */
		void FollowFoe(bool bAloft);
		void FollowWhere(const FClassicCharacter& Foe);
		/** The word of the options that says which button she guards with. */
		int32 GuardWord() const;
		/** The strike pressed so far counts for nothing, and is asked for no more in this step. */
		void ForgetStrikes();
		void ForgetAsked();

		const FClassicPace& OwnPace;
		/** Her own art, while she has another body, and what stands for her own on the radar. */
		FClassicArt Own;
		FClassicIconFiles OwnIcon;

		uint16 Asked = 0;
		/** The steps she is still spared the area's heat or cold, as she is made and after a time it was kept from her. */
		static constexpr uint16 SparedFor = 300;
		uint16 Spared = SparedFor;
		/** The steps the strike has been held, so far as they count. */
		int32 StrikeHeld = 0;
		/** How she struggles, and the steps since she last pressed for it. */
		int32 Struggling = 0;
		int32 SinceStruggle = 0;
		float PowLeft = MostPow;
		/** The blows until luck is with one (0: with the next). */
		int32 LuckIn = 0;
		bool bSpent = false;
		/** What holds her has kept her still since her last step. */
		bool bKeptStill = false;
		int32 Stored = 0;
		int32 Learnt = 0;
		int32 LifeLearnt = 0;
		/** What comes to her at the rates the player chose. */
		FRatedCount CoinsTaken, StockTaken, StrengthGained, LifeGained;
		/** The kitchen she sits in. */
		EClassicKitchen DinesAt{};
		/** The steps until her power comes back. */
		int32 RestsIn = 0;
		bool bRests = false;

		int32 CalmLeft = 0;
		/** Her first turn is still to come. */
		bool bComesNew = true;
		bool bFallen = false;
		/** She has come to rest since she last spoke; and somebody who may be spoken to was near in her last step. */
		bool bAtRest = false;
		bool bFindsTalk = false;
		/** What the buttons pressed in a blow will have of its end. */
		bool bLeapsNext = false;
		bool bCrouchesNext = false;
		/** Struck in the air again and again she all but hangs there; the steps still left out of the blow's drawing. */
		bool bHangs = false;
		int32 LeftOut = 0;
		/** How fast she steps back from one too near to talk with. */
		float Backing = 0.0f;

		FClassicItemRing Looking;
		FClassicBagBoard Sorting;
		FClassicSpellRing Choosing;
		/** The spell she casts (none: -1). */
		int32 Casting = ClassicSpell::None;
		/** A charm has her unseen. */
		bool bUnseen = false;
		/** What she reads, held up in her hand. */
		FClassicItem* Reading = nullptr;
		/** She has what is chosen in her hand, and has bitten it or begun to drink it. */
		bool bInHand = false;
		bool bBitten = false;
		/** What she uses is out of her hand already, and not seen, though she goes on with it. */
		bool bLetGo = false;
		/** Where her hand was seen last; which way what is in it looks; and that itself. */
		FPoint Hand{};
		float HeldSide = 1.0f;
		/** How what is in her hand is drawn, while it is not as it lies (-1). */
		int32 HeldShows = -1;
		/** What lies over it. */
		FCover HeldCover;
		/** The bottle she pours: told to (it begins with the next step), running its drawing, a circle about the view, done.
		 * Its steps in that, and those until its drawing is over; the step it took last. */
		enum class EPouring : uint8 { No, Told, Runs, Circles, Done, Emptied };
		EPouring Pouring = EPouring::No;
		int32 PouringSteps = 0, PouringFor = 0;
		uint32 PouredIn = 0;
		/** What she drank empty as she lost it: out of her hand at once, out of her bag only in the next step. */
		const FClassicCarried* Emptied = nullptr;
		uint32 EmptiedIn = 0;
		FClassicPicture Held, HeldTens;

	protected:
		FClassicPicture* const OverHer[2] = {&Held, &HeldTens};
	};

	/** One of the five who can be played, by the book that is theirs: the art they are drawn from and that of their icon, the
	 * animation they walk by, and the maker. */
	struct FClassicPlayed
	{
		std::vector<FClassicArtFiles> Arts;
		int16 Walks = 0;
		std::unique_ptr<FClassicPlayer> (*Make)(FClassicWorld& World, FClassicPad& Pad, const FClassicFlags& Flags) = nullptr;
	};
	/** None who can be yet: null. */
	PSYPHERCORE_API const FClassicPlayed* FindClassicPlayed(int32 Book);
	/** Another body one of them has at home, by the name a script makes it under (it is none: null). */
	PSYPHERCORE_API const FClassicPlayed* FindClassicPlayed(std::string_view Body);

	/** The players, each with her own ways. */
	PSYPHERCORE_API std::unique_ptr<FClassicPlayer> MakeClassicGwendolyn(FClassicWorld& World, FClassicPad& Pad, const FClassicFlags& Flags);
	FClassicPlayed ClassicGwendolynPlayed();
	FClassicPlayed ClassicGwendolynDressPlayed();
	PSYPHERCORE_API std::unique_ptr<FClassicPlayer> MakeClassicCornelius(FClassicWorld& World, FClassicPad& Pad, const FClassicFlags& Flags);
	FClassicPlayed ClassicCorneliusPlayed();
	FClassicPlayed ClassicCorneliusUnarmedPlayed();
	PSYPHERCORE_API std::unique_ptr<FClassicPlayer> MakeClassicMercedes(FClassicWorld& World, FClassicPad& Pad, const FClassicFlags& Flags);
	FClassicPlayed ClassicMercedesPlayed();
	PSYPHERCORE_API std::unique_ptr<FClassicPlayer> MakeClassicOswald(FClassicWorld& World, FClassicPad& Pad, const FClassicFlags& Flags);
	FClassicPlayed ClassicOswaldPlayed();
	PSYPHERCORE_API std::unique_ptr<FClassicPlayer> MakeClassicVelvet(FClassicWorld& World, FClassicPad& Pad, const FClassicFlags& Flags);
	FClassicPlayed ClassicVelvetPlayed();
	FClassicPlayed ClassicVelvetUnarmedPlayed();
}
