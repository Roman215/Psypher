#pragma once

#include "Simulation/Classic/ClassicActor.h"
#include "Simulation/Classic/ClassicStrikes.h"

#include <initializer_list>
#include <span>
#include <utility>
#include <vector>

namespace Psypher::Simulation
{
	class FClassicCharm;
	class FClassicFlags;
	struct FClassicLeavings;

	/** Whose a body is in a fight. */
	enum class EClassicTeam : uint8 { Foe, Player, All, Nobody };

	/** What may ail a body, each in up to three degrees. */
	enum class EClassicAilment : uint8 { Poison, Freeze, Flame, Frog, Paralysis, Dizzy, Curse };

	/** What works on a body for a time, by the number the game gives it. */
	namespace ClassicCharm
	{
		/** The heat kept off and her fire put out; more tries for what foes leave; half of every hurt, and she stands through it;
		 * life now and then; the dark lit wider; power coming back; her next blow as strong as all her life but the last of it,
		 * which it takes; the cold kept off; more learnt of what she eats; unseen; her blows twice as hard; shadows of her that
		 * strike after her. */
		constexpr int32 Cools = 0xC, LeavesMore = 0xD, HalvesHurt = 0xF, Mends = 0x10, LightsTheDark = 0x12, FillsPow = 0x13,
			LastBlow = 0x14, Warms = 0x15, FeedsMore = 0x16, Unseen = 0x19, Doubles = 0x1A, Shadows = 0x1C;
		/** Poison kept off, and the frog. */
		constexpr int32 WardsPoison = 0xB, WardsFrog = 0xE;
		/** Orbs about her, which take the blows that would strike her. */
		constexpr int32 Orbs = 1;
		/** Luck is with her blow. */
		constexpr int32 Luck = 0x37;
	}

	/** What is worn, by the number its sign works as a charm by: strength by a twentieth on (four of them, each more); most life by a
	 * twentieth, a tenth and a fifth; quicker; power back twice as fast; twice the tries for what a foe leaves; more of phozons; fire,
	 * ice and poison kept off, any ailment a quarter of the time, and the frog; one blow in four guarded; life by her blows; strength
	 * as life goes; all that lies about comes to her; what she eats not chewed; and lifted up once. */
	namespace ClassicWorn
	{
		constexpr int32 Strength = 0x20, Life = 0x24, Quicker = 0x27, PowBack = 0x29, LeavesMore = 0x2A, Phozons = 0x2B, WardsFire = 0x2C,
			WardsIce = 0x2D, WardsPoison = 0x2E, WardsAny = 0x2F, WardsFrog = 0x30, Guards = 0x31, Drinks = 0x32, Rages = 0x33,
			Draws = 0x34, Swallows = 0x35, LiftsOnce = 0x36;
	}

	/** What a blow does to who is struck, and what it takes of who strikes. */
	struct FClassicSkill
	{
		/** The ways of a blow. */
		enum EWay : uint16
		{
			/** Who takes it without a guard is thrown, whatever he bears. */
			Throws = 0x01,
			/** A player thrown by it is more often dizzy after. */
			Dizzies = 0x02,
			/** It strikes nobody twice. */
			StrikesOnce = 0x04,
			/** No guard holds against it. */
			BreaksGuards = 0x08,
			/** It makes nobody stagger. */
			Light = 0x40,
		};
		/** And more of them. */
		enum EMore : uint32
		{
			ShakesView = 0x001,
			/** Luck may be with it, or is a blow nearer after it. */
			TriesLuck = 0x020,
			/** Who is struck by it leaves at once what they would when they die. */
			TakesAtOnce = 0x080,
			/** How much it took is not shown. */
			Untold = 0x100,
			/** It strikes also who cannot be struck for a while. */
			StrikesTheCalm = 0x200,
			/** Its push goes one way, wherever it comes from. */
			PushesOneWay = 0x400,
			ThrowsOneWay = 0x800,
			/** It hurts an ooze as much as any other. */
			HurtsOozes = 0x1000,
		};

		/** How much of the strength is in it. */
		int16 Rate = 0;
		uint16 Ways = 0;
		int16 Shock = 0;
		/** The steps all stand still for it, and those for which the struck is struck no more. */
		uint8 Halt = 0;
		uint8 Calm = 0;
		/** How many tries it has at each ailment, two bits each, and the chance of one in a hundred. */
		uint32 Ailments = 0;
		float Chance = 0.0f;
		/** How it pushes who staggers and who is thrown, across (away) and down. */
		std::array<float, 2> Push{};
		std::array<float, 2> Throw{};
		/** What it takes of her power. */
		uint16 Pow = 0;
		/** The item or shot it is of. */
		uint16 Number = 0;
		uint32 More = 0;
	};

	/** What a body is by its kind. */
	struct FClassicKind
	{
		/** The life of the first level. */
		int32 Life = 100;
		/** The shock it bears until it is thrown, and how much nearer each blow brings it to standing through the next. */
		int32 Firmness = 100;
		int16 Unrest = 10;
		/** The most steps a blow stops it for. */
		uint8 Halt = 60;
		/** How it takes cold, fire and the ailments. */
		uint8 Nature = 13;
		/** How large it is, of three. */
		uint8 Size = 0;
		/** The stone of its weapon glows red, not blue. */
		bool bRedStone = false;
		/** The sound of a blow on it, whatever it is struck with (0: the blow's). */
		int16 SoundStruck = 0;
		/** Which of the characters it is, for the sounds that each has of its own (0: none of them). */
		uint8 Character = 0;
	};

	/** The small drawing that stands for a body on the radar: its animations are numbered as the body's, and it lies so far under
	 * the body's place. */
	struct FClassicIconFiles
	{
		FClassicArtFiles Art;
		int32 Down = 0;
	};
	struct FClassicIcon
	{
		FClassicArt Art;
		int32 Down = 0;
		/** Its own colour on the radar, laid over the body's. */
		std::array<float, 4> Shade{1.0f, 1.0f, 1.0f, 1.0f};
	};

	/** What a blow is heard with on one that says so itself: nothing, or what it is on somebody hard. */
	namespace ClassicBlowSound
	{
		constexpr int32 None = -1, Hard = 0xF7;
	}

	/**
	 * A body that strikes and is struck: whose it is, what is left of its life, what it bears and what ails it. Its blows
	 * are laid out as it is drawn, and met by the others in the next step.
	 */
	class PSYPHERCORE_API FClassicCharacter : public FClassicActor
	{
	public:
		/** No state: where one is given for what a blow does. */
		static constexpr int32 NoState = -1;
		/** Dead, it fades from sight and leaves what it has; or it stays lying where it fell, as the last of a battle. */
		static constexpr uint8 Vanishes = 0xB0;
		static constexpr uint8 StaysDead = 0xB1;
		/** The nature of things that are no fighters: chests, livestock, the parts of a body. */
		static constexpr uint8 NatureOfThings = 13;

		FClassicCharacter(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicKind& InKind);

		FClassicCharacter* AsCharacter() final { return this; }
		uint8 LayerShown() const override { return HeldFastBy != nullptr ? static_cast<uint8>(HeldFastBy->Layer - 1) : Layer; }

		/** Whose shot it is (its own: null). */
		FClassicCharacter* Owner = nullptr;

		void SetTeam(EClassicTeam To);
		/** On another's side from now on, as strong as it was. */
		void GoOverTo(EClassicTeam To);
		EClassicTeam WhoseSide() const { return Team; }
		bool IsOfNoKind() const { return bOfNoKind; }
		bool IsPlayers() const { return Team == EClassicTeam::Player; }
		/** One of the foes there are, or what one shoots (not: null). */
		virtual const class FClassicFoe* AsFoe() const { return nullptr; }
		bool IsFoes() const { return Team == EClassicTeam::Foe; }
		/** It is struck as a foe is, but is none: a chest. */
		virtual bool IsChest() const { return false; }
		virtual bool IsTree() const { return false; }
		/** A mist a mix left (another: null). */
		virtual class FClassicMist* AsMist() { return nullptr; }
		/** What works on somebody for a time (another: null). */
		virtual const class FClassicCharm* AsCharm() const { return nullptr; }
		/** How far about it a dark area is lit (0: not at all). */
		virtual float LitAbout() const { return 0.0f; }
		/** One of the players (another: null). */
		virtual class FClassicPlayer* AsPlayer() { return nullptr; }
		/** One of the townsfolk (another: null). */
		virtual class FClassicTalker* AsTalker() { return nullptr; }
		bool IsOffGround() const { return !Landed(); }
		/** What stands for it on the radar (no animations: nothing does). */
		const FClassicIcon& Icon() const { return Sign; }
		int32 Character() const { return Kind.Character; }
		void SetIcon(const FClassicIconFiles& Files);
		void ShadeIcon(const std::array<float, 4>& Shade) { Sign.Shade = Shade; }
		/** Small things that foes let go of show nothing of their life. */
		bool bHidesLife = false;
		/** Whoever stands on it is on firm ground enough to look into her bag. */
		bool bIsFooting = false;
		/** With no life left it strikes and is struck as before. */
		bool bGoesOnDead = false;
		/** What is left of its life is to be seen on it: not of things, nor of what one blow ends. */
		bool ShowsLife() const;
		/** Its levels, of life and of strength; what is left of its life keeps its share. */
		void SetLevels(int32 OfLife, int32 OfStrength);
		int32 LifeLevel() const { return Levels[0]; }
		int32 StrengthLevel() const { return Levels[1]; }
		int32 Life() const { return LifeLeft; }
		/** All its life, and the most there is of it, whatever its level. */
		void HaveLife(int32 Whole) { HaveLife(Whole, Whole); }
		void HaveLife(int32 Most, int32 Left)
		{
			LifeMost = Most;
			LifeLeft = Left;
		}
		int32 MostLife() const { return LifeMost; }
		bool IsDead() const { return LifeLeft < 1; }
		/** The degree of an ailment (none: 0), and how much is left of that degree. */
		int32 Ailment(EClassicAilment Which) const { return Ailing[static_cast<std::size_t>(Which)].Degree; }
		float LeftOf(EClassicAilment Which) const { return Ailing[static_cast<std::size_t>(Which)].Left; }
		/** An ailment so much worse (or better; fire and ice undo each other), or set to a degree, unless its kind cannot have it. */
		void Worsen(EClassicAilment Which, int32 By);
		void SetAilment(EClassicAilment Which, int32 To);
		/** Nothing ails it any more; and it has all its life besides. */
		void Cure();
		void MakeWell();
		/** So much life more, of which a light tells unless it is not to. */
		void Mend(int32 Amount, bool bGlows = true);
		/** A mix poured over the foes: a hundredth of the life it has left goes, told as any harm, and two phozons. */
		void Wilt();
		/** Whether a poured mix that wilts the foes touches it: every body, she too, but what may be taken and the things. */
		bool Wilts();
		/** The blow it strikes now (none: null), and what struck it last. */
		const FClassicSkill* Skill() const { return Striking; }
		bool IsGuarding() const { return bGuards; }
		/** The steps for which nothing strikes it yet; the shock it bears, 256 to one of a blow's; how near it is to standing through the next. */
		int32 CalmFor() const { return Calm; }
		int32 ShockBorne() const { return Shock; }
		void BearShock(int32 Much) { Shock = Much; }
		int32 Restless() const { return Unrest; }
		/** Whether a blow could be meant for it: it is seen by itself and in sight, has a body and can be hurt; and whether its own lies over the area's end. */
		bool CanBeAimedAt() const { return !IsDead() && !bGone && !IsLetAlone() && !Stance.bUntouched && !Stance.bUnhurt && bHasBody; }
		/** Nothing strikes it in this step: it is not there for others, or its body is not. */
		bool IsUnstruck() const { return Stance.bUntouched || Stance.bUnhurt; }
		/** Its blows are meant for the players' bodies. */
		bool StrikesPlayers() const { return (StrikesWhom & PlayersBody) != 0; }
		/** Its blow goes low over the ground in this step. */
		bool StrikesLow() const { return Stance.bStrikesLow; }
		/** It takes no shock in this step, as while it is thrown. */
		bool IsFirm() const { return Stance.bFirm; }
		/** Its nature has a word on an ailment: holds it off, or takes the cold or the fire harder or more lightly. */
		bool NatureMinds(EClassicAilment Which) const;
		/** What works on it for a time: whether a charm of a number does, and which (none: null). */
		bool IsUnder(int32 Charm) const { return (Charms >> Charm & 1) != 0; }
		FClassicCharm* CharmOf(int32 Number) const;
		/** A charm works on it from now on; one of the same number before it goes at once. */
		void TakeCharm(FClassicCharm& Charm);
		/** One works on it no more (one that did not: nothing). */
		void LoseCharm(const FClassicCharm& Charm);
		/** Every one of a number works on it no more, and fades. */
		void EndCharms(int32 Number);
		/** The sign of what it wears (none: null). */
		FClassicCharm* WornSign() const;
		/** It stands through blows in the next step at least. */
		void StaysSteady()
		{
			if (SteadyFor < 1) { SteadyFor = 1; }
		}
		/** It does so from now on, or no more. */
		void StandsSteady(bool bDoes) { bSteady = bDoes; }
		/** It is let alone in this step: unseen, or blinking after a blow and not drawn now. */
		bool IsLetAlone() const;
		/** So much of its power back, for one that has a gauge of it. */
		virtual void TakesPow(float) {}
		bool LiesOverTheEnd() const { return bOverTheEnd; }

		/** Held fast in another's grip: neither its step nor its drawing goes on, nor is it seen. */
		bool IsGripped() const { return bGripped; }
		/** Held fast by another that it is drawn with, just behind it; and whether its nature lets anything hold it so. */
		bool IsHeldFast() const { return HeldFastBy != nullptr; }
		bool CanBeHeldFast() const;
		/** What it hears of its pad in each step, in another's grip too. */
		virtual void Listen() {}
		/** For the one who is played, when every actor has had its step: whoever is held still. */
		virtual void AfterAll() {}

		/** Its step begins; held in it, it is not struck either, and what struck it before still counts. */
		virtual void BeginStep(bool bHeld)
		{
			bGuards = bMended = false;
			bStaysHeld = bHeld;
			if (std::exchange(bTurnsOver, false)) { SetAilment(EClassicAilment::Frog, Ailment(EClassicAilment::Frog) == 0 ? 1 : 0); }
		}
		/** Its step is done. */
		void EndStep() { bHasStruck = bHit = bHitGuard = false; }
		/** What ails it goes on, though a blow holds it still. */
		void Suffer();
		/** It and another that strike each other do not go through one another. */
		void PushApart(std::span<FClassicCharacter* const> InColumns);
		/** When it came into the columns it lies in: who was there before another is met before them. */
		uint32 InColumnsSince() const { return ColumnsSince; }
		/** Whether a blow laid out in the last step meets it, and what it does. */
		void MeetBlows();
		/** Its boxes laid out where it is drawn. */
		void LayBoxes();
		/** Whether the walls and floors that others are hold it: they do players, and what is nobody's. */
		bool IsHeldBySolids() const { return Team == EClassicTeam::Player || Team == EClassicTeam::Nobody; }
		void ComeOutOfWalls() override;
		/** After all are drawn: the blow its state asked for is the one it strikes. In a step left out its halt lasts on. */
		void TakeUpBlow(bool bHeld, bool bLeftOut);
		/** Another is gone: at once nobody whom it has met or whose shot it is, and a step later neither who struck it nor
		 * a charm on it. */
		virtual void Forget(const FClassicCharacter& Gone);
		void ForgetLeft(const FClassicCharacter& Gone);
		/** Another counts as met by the blow it strikes with, though it was a part of it, or of them, that met. */
		void CountAsMet(const FClassicCharacter& Whom);
		/** Which side of it a place is on, so far from it: 1 to the right. */
		float SideOf(float X, float Off = 0.0f) const;

	protected:
		/** Its strength and most life by its levels, its nature and what it wears; its life kept as a share of the most. */
		void Reckon();
		/** How hard its blows are, by its levels; and so hard from now on, whatever they are. */
		float HowStrong() const { return Strength; }
		void BecomesAsStrong(float As) { Strength = As; }
		/** A hundredth of its life goes, but never the last of it. */
		void Wither();
		void Ask() override;
		int32 PictureSteps() override;
		bool IsStill() const override;
		void Act() final;
		void Move() override;
		void Prepare(bool bHeld) override;
		void AfterShown() override;
		void AnimationSet() override;
		/** Its state's own part, when nothing has it in its hold. */
		virtual void Do() {}
		/** The same for each of its ways while it is frozen: it shows so, and tumbles if it is not on the ground. */
		virtual void Frozen()
		{
			ShowsFrozen();
			TumblesAbout();
		}
		/** It shows what it does frozen, as while it is held fast (with nothing of its own: what it shows already). */
		virtual void ShowsFrozen() {}
		/** A blow met it, or (by nobody) it dies; as a frog, which only those mind that then look like one; and whom its own has met. */
		virtual void Struck(FClassicCharacter*) {}
		/** A blow of this skill takes but one of its life. */
		virtual bool FeelsLittleOf(const FClassicSkill&) const { return false; }
		/** How much of what a blow of this skill would take of its life does. */
		virtual int32 Bears(const FClassicSkill&, int32 Comes) const { return Comes; }
		/** What a blow of this skill takes of its life, whatever is behind that (nothing: as of any other). */
		virtual std::optional<int32> LosesBy(const FClassicSkill&) const { return {}; }
		virtual void StruckAsFrog(FClassicCharacter*) {}
		virtual void HasMet(FClassicCharacter&) {}
		/** Whose charms and rings its blows go by, when they are not its own (its own: null). */
		virtual FClassicCharacter* StrikesFor() const { return nullptr; }
		/** The sound a blow on it is heard with, of the one that has. */
		virtual int32 HeardAsStruck(int32 Sound) const { return Sound; }
		virtual bool IsSpentOut() const { return false; }
		/** A button was pressed in this step, whichever. */
		virtual bool AnyPressed() const { return false; }
		virtual void AilmentBegins(EClassicAilment) {}
		virtual void AilmentEnds(EClassicAilment) {}

		/** Whose body it is when somebody strikes, and whose its own blows meet. */
		enum EMeets : uint8 { FoesBody = 1, PlayersBody = 2, AnybodysMark = 4, AnyBody = 7 };
		void SetMeets(uint8 InStrikes, uint8 InStruckAs)
		{
			StrikesWhom = InStrikes;
			StruckAs = InStruckAs;
		}
		uint8 Meets() const { return StrikesWhom; }
		uint8 MetAs() const { return StruckAs; }
		/** Its blows meet whom another's do, and it is struck as they are. */
		void SideWith(const FClassicCharacter& Other) { SetMeets(Other.StrikesWhom, Other.StruckAs); }
		/** Whether the blows of the players meet it besides. */
		void IsStruckByPlayers(bool bStruck) { StruckAs = static_cast<uint8>(bStruck ? StruckAs | FoesBody : StruckAs & ~FoesBody); }

		/** Another struck by it at once, whatever the boxes meet; untold what with, it is thrown by no blow. */
		void StrikeAtOnce(const FClassicSkill& Which, FClassicCharacter& Whom, bool bTold = true);
		/** Struck with it there and then, though it may be calm. */
		void StrikeNow(const FClassicSkill& Which, FClassicCharacter& Whom);
		/** Another taken into its grip, struck there (where nobody else strikes it), and let go again at a place, looking to a side. */
		static void Grip(FClassicCharacter& Whom);
		void StrikeGripped(const FClassicSkill& Which, FClassicCharacter& Whom);
		static void LetGo(FClassicCharacter& Whom, const FPoint& At, float Towards);
		virtual void IsLetGo(float) {}
		/** Another held fast by it, drawn with it from now on; kept still in each step; and let go of. */
		void HoldFast(FClassicCharacter& Whom);
		static void KeepStill(FClassicCharacter& Whom)
		{
			Whom.IsKeptStill();
			Whom.bGuards = false;
		}
		void LetGoFast();
		/** It draws whom it holds fast itself from now on, whose own drawing then goes on no more. */
		static void DrawsHeld(FClassicCharacter& Whom) { Whom.bDrawnByHolder = true; }
		/** What another's hold does to it in each step: it goes nowhere and strikes nobody. */
		virtual void IsKeptStill();
		/** Struck by what struck another last, as though by the same blow. */
		void TakeBlowOf(const FClassicCharacter& Other) { StruckWith = Other.StruckWith; }
		/** And by whoever struck them. */
		void TakeStrikerOf(const FClassicCharacter& Other) { Striker = Other.Striker; }
		/** Another held in its hand for one step, by whom alone it can be hurt and of whose life the last is not taken: struck there by
		 * a blow (none: null), hidden but for how it shows them; the first time others may still strike them. */
		void HoldInHand(FClassicCharacter& Whom, const FClassicSkill* Blow, bool bFirst);
		/** Another as they look frozen in its hand, looking to a side, at a place (none: where they are), no longer drawn of themselves. */
		static FClassicPicture ShownInHand(FClassicCharacter& Whom, float Towards, const std::optional<FPoint>& At, bool bHeld);
		/** Its blow, by the first box of that its drawing shows, meets the body of another who can be struck. */
		bool MeetsBody(FClassicCharacter& Whom);
		/** Whom it holds fast, or is about to: it forgets them as they go. */
		FClassicCharacter* HoldsFast = nullptr;

		/** The blow of this step. */
		void StrikeWith(const FClassicSkill& Which);
		void SetLeftOf(EClassicAilment Which, float To) { Ailing[static_cast<std::size_t>(Which)].Left = To; }
		/** Whom its blow has met can be met by it again. */
		void ForgetMet() { Met.clear(); }
		/** The steps it stands still for yet; and it does for so many. */
		int32 StandsStill() const { return Halt; }
		void StandStillFor(int32 Steps) { Halt = Steps; }
		/** It can be struck, but is drawn as a part of somebody else. */
		bool bUndrawn = false;
		/** Another shows the blow that met this one, and stands still for it, as though it had met it too. */
		void SharesBlowWith(FClassicCharacter& Whom) const
		{
			Whom.FlashAs(*this);
			Whom.bMetNow = Whom.bMetNow || bMetNow;
			Whom.bMetOnGuard = Whom.bMetOnGuard || bMetOnGuard;
			Whom.bMended = Whom.bMended || bMended;
			Whom.Halt = Halt;
		}
		/** Hurt by a blow (or dead of itself): it staggers, is thrown (into the states given) or stands through it. */
		void Hurt(FClassicCharacter* By, int32 Staggers, int32 Flies);
		/** Moved as the blow that struck it last would have it, each way by chance so much of it more or less. */
		void ThrowByBlow(float Across, float Down, bool bStaggers, bool bAnew, const FPoint& MoreOrLess = {});
		/** It stands through blows now, for a while or while steady; it does so for so many steps; and a foe, it strikes now. */
		bool StandsThrough() const { return 0 < SteadyFor || bSteady || Stance.bStandsThrough; }
		void StandsThroughFor(int32 Steps) { SteadyFor = Steps; }
		/** How many steps its drawing goes on in each. */
		float DrawnFast = 1.0f;
		/** For how long, once it has been struck too often. */
		int32 SteadyTime = 180;
		bool StrikesAsFoe() const { return IsFoes() && Striking != nullptr; }
		/** Dead and done with, it is gone from sight and leaves so many phozons, so many of them surely; or it stays where it fell. */
		void Leave(int32 Phozons, int32 AtOnce);
		/** The same without the fading, and nothing but them. */
		void LeaveAtOnce(int32 Phozons, int32 AtOnce);
		/** So many phozons from a place, so many of them surely (more of both on the easiest level). */
		void LetPhozonsGo(int32 All, int32 Sure, const FPoint& From);
		/** Looks to whoever struck it last. */
		void FaceStriker();
		/** Whoever struck it last. */
		const FClassicCharacter* StruckBy() const { return Striker; }
		bool HasStriker() const { return Striker != nullptr; }
		/** What struck it last (none: null), and whether that throws even one that stands through all else. */
		const FClassicSkill* BlowTaken() const { return StruckWith; }
		bool IsThrownByBlow() const;
		/** The same of the blow alone: luck begins a stagger, but does not carry it on. */
		bool IsThrownByItself() const;
		/** By an option a foe that strikes does not stand through blows. */
		bool DoFoesFlinch() const;
		/** A blow it takes on its guard wears on it as one without. */
		void WearsOnGuard(const FClassicCharacter* By);
		/** Its life less by a blow, and what comes of that at once. */
		void LoseLife(FClassicCharacter* By, int32 Flies);
		/** As strong as another now, and with as much of its life left and as much borne. */
		void TakesAfter(const FClassicCharacter& Whom);
		/** Which side of it whoever struck it last is on (nobody: the one it faces); whose shot struck counts when near. */
		float SideOfStriker(bool bFromBehind = true) const { return SideOfStriker(*this, bFromBehind); }
		/** The same of another, which this one was struck for. */
		float SideOfStriker(const FClassicCharacter& Whose, bool bFromBehind = true) const;
		/** The steps of its animation since it was set, from whatever time in it. */
		int32 AnimationSteps() const { return TruncateToInt32(Picture.Sprite.TimeSinceSet - SetFrom); }
		/** Frozen it falls and rebounds. */
		void TumblesAbout();
		int32 Word(int32 Number) const;
		/** A number from the game's common draw; one of several by it, each so much likely; and one from a number to another. */
		int32 Draw();
		std::size_t Pick(std::initializer_list<int32> Weights);
		float Between(float From, float To);

		const FClassicFlags& Flags;

		/** What is true of it for one step, as its state says. */
		struct FStance
		{
			/** Nothing of it is there for others; its body alone is not; its blows are not. */
			bool bUntouched = false;
			bool bUnhurt = false;
			bool bHarmless = false;
			/** With no life left it strikes all the same. */
			bool bStrikesDead = false;
			/** It takes no shock; no halt. */
			bool bFirm = false;
			bool bNeverHalts = false;
			/** It and others go through each other; it stands its ground, and only they are pushed off. */
			bool bPassesThrough = false;
			bool bHeavy = false;
			/** No blow takes the last of its life; none takes any. */
			bool bKeepsLast = false;
			bool bTakesNone = false;
			/** It stands through blows. */
			bool bStandsThrough = false;
			/** Its guard halves what a blow takes, but is met as though it had none, and nothing breaks it. */
			bool bGuardGiven = false;
			/** Its boxes are no floors nor walls to anybody. */
			bool bLaysNoFloors = false;
			/** Nothing shows where a blow meets it; nothing ails it. */
			bool bUnmarked = false;
			bool bNeverAils = false;
			/** It strikes low over the ground: what is hidden there is dug out. */
			bool bStrikesLow = false;
		};
		FStance Stance;
		/** What would meet it goes past it when blows next meet anybody, however long the others are held before that: newly made, and as
		 * she looks into her bag. */
		bool bLetPass = true;
		/** What another lets go is of no kind: it pushes nobody, and nobody it. */
		bool bOfNoKind = false;
		bool bGuards = false;
		/** In the last step: something met it, and on its guard; its blow has struck home. */
		bool bMetNow = false;
		bool bMetOnGuard = false;
		/** Luck was with what met it. */
		bool bMetByLuck = false;
		/** Life was given back to it since it was drawn last. */
		bool bMended = false;
		/** As its next step begins it is a frog, or no longer one. */
		bool bTurnsOver = false;
		bool bHasStruck = false;
		bool bStaysHeld = false;
		/** In the last step its blow met someone, who took it on a guard or not. */
		bool bHit = false;
		bool bHitGuard = false;
		/** The steps for which nothing strikes it. */
		int32 Calm = 0;
		int32 Unrest = 0;
		int32 LifeLeft = 1;
		/** What meals have added to its most life for good. */
		int32 Fed = 0;

	private:
		class FBrokenIce;

		void Vanish();
		/** It leaves them at once then, and does not go. */
		virtual bool StaysWhenDead() const { return false; }
		/** What lifted it once from its death is spent. */
		virtual void Lifted() {}
		void LieDead();
		/** What it may leave besides phozons (nothing: null); and one of that left, once, by chance and by how long her row of blows is. */
		virtual const FClassicLeavings* Leavings() const { return nullptr; }
		void LeaveSomething();
		void LetPhozonsGo();
		/** The columns of the area its drawing lies in, and whether one is among them. */
		void FindColumns();
		bool IsInColumn(int32 Column) const;
		void FindBlows();
		/** The shock it bears, its unrest and the time nothing strikes it go by. */
		void Calms();
		/** The effect of a blow at a place of what both boxes span. */
		void MarkBlow(const FClassicStrikes::FLaid& Blow, const FClassicCharacter& By, bool bOnGuard);
		void Die(int32 Flies);
		/** The lessons are given in its world. */
		bool LessonsGiven() const;
		int32 Damage(const FClassicCharacter& By, const FClassicSkill& With);
		void TryAilments(const FClassicSkill& With);
		/** What it wears, or what works on it, keeps an ailment off; and the fight is told it was kept off, of those it is told of
		 * (not of the things). */
		bool Wards(EClassicAilment Which) const;
		void Resists(EClassicAilment Which);
		virtual bool TellsResisting() const { return Kind.Nature != NatureOfThings; }
		/** The drawing of an ailment over it: made at first, then kept where it is. */
		void ShowAilment(EClassicAilment Which, int32 Animation, FPoint Off, float Larger = 1.0f);
		/** The ice about it. */
		void ShowIce();
		/** An ailment's drawing let go: ended, or (the ice) broken. */
		void HideAilment(EClassicAilment Which);

		FClassicIcon Sign;
		FClassicCharacter* HeldFastBy = nullptr;
		bool bDrawnByHolder = false;
		EClassicTeam Team = EClassicTeam::Foe;
		uint8 StrikesWhom = PlayersBody | AnybodysMark;
		uint8 StruckAs = FoesBody;
		bool bGripped = false;
		FClassicKind Kind;
		/** The phozons it leaves, and how many of them at once. */
		std::array<int32, 2> Leaves{};
		bool bHasLeft = false;
		int32 LifeMost = 1;
		float Strength = 1.0f;
		std::array<int32, 2> Levels{};
		struct FAil
		{
			uint8 Degree = 0;
			/** What is left of this degree, all of it 1; the steps it has been, and those until it hurts again. */
			float Left = 1.0f;
			uint32 Gone = 0;
			int32 Counted = 0;
			/** It is over, and has its last step yet. */
			bool bLast = false;
		};
		std::array<FAil, 7> Ailing{};
		/** The time in its animation that was set. */
		float SetFrom = 0.0f;
		/** The part of a step its drawing is ahead by. */
		float PictureAhead = 0.0f;
		/** The shock it bears now, 256 to one of a blow's. */
		int32 Shock = 0;
		/** It stands through whatever strikes it, for so long. */
		bool bSteady = false;
		int32 SteadyFor = 0;
		/** The steps it stands still for yet. */
		int32 Halt = 0;

		const FClassicSkill* Striking = nullptr;
		const FClassicSkill* StrikesWith = nullptr;
		bool bWeakly = false;
		FClassicCharacter* Striker = nullptr;
		const FClassicSkill* StruckWith = nullptr;
		/** Whom its blow has met, and which blow that was. */
		std::vector<std::pair<const FClassicCharacter*, const FClassicSkill*>> Met;
		/** What its body spans about it, as its drawing was set, and the same eased; whether that drawing has one. */
		std::array<float, 4> SpanNow{};
		std::array<float, 4> SpanEased{};
		std::array<int32, 2> Columns{0, -1};
		uint32 ColumnsSince = 0;
		bool bPushes = false;
		/** Whether the drawing it had as it moved last shows a body. */
		bool bHasBody = false;
		float BodyHeight = 0.0f;
		bool bOverTheEnd = false;
		/** The numbers of the charms on it, and the charms in the order they came. */
		uint64 Charms = 0;
		std::vector<FClassicCharm*> CharmsOn;
	};
}
