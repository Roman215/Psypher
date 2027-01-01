#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <span>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr FClassicArtFiles ArtOfGalon{"GALON.MBS", "GALON.FTX"}, ArtOfClaws{"GALON_1.MBS", "GALON.FTX"}, ArtOfPuffs{"EFFECT.MBP", "EFFECT.FTP"};
		constexpr std::size_t HowManyHeads = 3, LongBends = 3, ShortBends = 2;
		constexpr int32 NothingToSee = 0x3E;
		constexpr int16 NothingYet = -1;
		enum EPuff : int32 { OfSmoke = 0x3D, OfEarth };

		enum EBlow : std::size_t { OfClaw, LongComesUp, OfLong, OfShort, LoneComesUp, OfLone, NeverStruck, OfSteps, OfSweep, OfHeadsLeaving };

		void HideTrack(FSprite& Sprite, std::size_t Number, bool bHide)
		{
			if (Sprite.Tracks.size() <= Number) { return; }
			uint16& Flags = Sprite.Tracks[Number].Flags;
			Flags = static_cast<uint16>(bHide ? Flags | SpriteTrackFlags::Hidden : Flags & ~SpriteTrackFlags::Hidden);
		}
		void HideAll(FSprite& Sprite, bool bHide)
		{
			constexpr std::size_t Tracks = 19;
			for (std::size_t Number = 0; Number < Tracks; ++Number) { HideTrack(Sprite, Number, bHide); }
		}

		/** A puff beside one of them, right over all, and faint. */
		void LetsPuff(FClassicWorld& World, const FClassicActor& Of, int32 Animation, const FClassicActor::FPoint& Off)
		{
			constexpr uint8 OverAll = 7, Faint = 0x40;
			FClassicEffect& Its = World.Effects.emplace_back();
			Its.Of = &Of;
			Its.Picture.Use(World.FindArt(ArtOfPuffs));
			Its.Picture.Set(Animation);
			Its.Picture.Sprite.DisplayList = static_cast<uint8>(World.GroundLayer + OverAll);
			Its.Picture.Sprite.Colours[0].A = Its.Picture.Sprite.ColourTargets[0].A = Faint;
			Its.Place = {Of.Side * Off[0] + Of.Place[0], Off[1] + Of.Place[1]};
			Its.bMirrored = Of.Side < 0.0f;
		}
	}

	class FClassicGalon;

	/**
	 * What Galon is made of besides his body: his heads and his chest, which alone can be hurt; the bends of his necks; and what is drawn
	 * with him for a while. When he sends his heads through the ground each of them comes up out there in a way of its own.
	 */
	class FClassicGalonPart final : public FClassicFoe
	{
	public:
		/** What it is, and does as long as it does nothing else. As he turns the outer heads change sides. */
		enum EIs : uint8 { OuterHead, MiddleHead, OtherHead, Chest = 4, Bend, Dust, Claw = 8, FarClaw, FrontRising, NeckOfLone };
		/** What a head or a bend is out there. */
		enum EOut : uint8 { LongNeck = 0xC, ShortNeck, LoneHead, LongBend, ShortBend };

		FClassicGalonPart(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicGalon& InOf, uint8 InIs);

		std::span<FClassicPicture* const> Over() override { return Pictures; }

		bool IsHead() const { return Is < HowManyHeads; }
		/** Beside another, and looking the same way. */
		void PutBeside(const FClassicActor& Whom, const FPoint& Off = {})
		{
			Side = Whom.Side;
			Place = {Whom.Side * Off[0] + Whom.Place[0], Whom.Place[1] + Off[1]};
		}
		/** Nothing is to be seen of it, nor struck. */
		void Disappears()
		{
			if (NothingYet < Animation()) { Restart(NothingToSee); }
			bHidden = true;
		}
		/** Gone at once; a head leaves a phozon. */
		void Goes();
		/** A head out there has stayed, and now goes back into the ground or comes out of it. */
		bool HasStayed() const { return IsDrawnIn <= Beat(); }
		using FClassicFoe::ShareOfLife;
		using FClassicFoe::StandStillFor;
		using FClassicFoe::SharesBlowWith;

		uint8 Is;
		/** How many bends it has left behind it, or which of them it is; of the lone head, the way it comes. */
		int32 Number = 0;

	private:
		/** What a head does out there once it is told to go on: the same for all of them. */
		enum EBeat : uint8 { IsSent, IsDrawnIn = 0xB, Waits, ComesAgain, Leaves, Sinks, IsDown };
		/** A long neck comes up, leaves a bend and goes on, or stays; a short one waits to be told, and does the same; a lone head comes, and bites. */
		enum ELongBeat : uint8 { LongComes = 1, LongGoesOn, LongStays };
		enum EShortBeat : uint8 { ShortWaits = 1, ShortComes, ShortGoesOn, ShortStays };
		enum ELoneBeat : uint8 { LoneComes = 1, LoneStays };
		enum EShows : int16
		{
			ClawAhead = 2, ClawBehind = 4, DustRising = 0xA, LongUp = 0x22, LongIn, LongAgain, LongOff, LongSinks, ShortUp = 0x28, ShortIn = 0x2A, ShortAgain = 0x2C,
			ShortOff = 0x2E, ShortSinks = 0x30, LoneUp = 0x33, LoneIn, LoneBites, LoneBitesIn, LoneSprawls, SprawlingNeck, FrontOfHim = 0x4C,
		};
		/** What the long neck and the short one have of their own. */
		struct FNeck
		{
			uint8 Bends, Stays;
			int16 In, Again, Off, Sinks;
		};

		static const FClassicFoeKind& KindOf(uint8 What)
		{
			static constexpr FClassicKind Any{100, 100, 10, 60, 13, 0};
			static constexpr FClassicFoeKind OfClaws{0, Any, ArtOfClaws, {}}, OfOthers{0, Any, ArtOfGalon, {}};
			switch (What)
			{
				case OuterHead:
				case OtherHead: return Galons[0];
				case MiddleHead: return Galons[1];
				case Chest: return Galons[2];
				case Claw:
				case FarClaw: return OfClaws;
				default: return OfOthers;
			}
		}

		bool Carry(uint8 What) override;
		void Choose() override {}
		void Move() override;
		void AnimationSet() override
		{
			FClassicFoe::AnimationSet();
			if (HasSecond()) { Second.Set(Animation() + 1); }
		}
		void ShowOver(bool bHeld) override
		{
			if (bUndrawn) { Picture.bShown = false; }
			if (HasSecond()) { ShowWith(Second, std::nullopt, bHeld); }
		}
		void Struck(FClassicCharacter* By) override;
		void HasMet(FClassicCharacter& Whom) override;
		bool IsKeyHeard(int32) const override { return Dust <= State() && State() <= ShortBend; }

		/** A short neck has a second drawing over its own. */
		bool HasSecond() const
		{
			const int32 Shows = Animation();
			return (State() == ShortNeck || State() == ShortBend) && ShortUp <= Shows && Shows <= ShortSinks && Shows % 2 == 0;
		}
		void Appears() { bHidden = bUndrawn = false; }
		/** Drawn once, then gone; true as long as it is there. */
		bool PlaysOnce(int32 Index, std::optional<uint8> InLayer = {})
		{
			if (BeatBegins())
			{
				if (InLayer) { SetLayer(*InLayer); }
				Restart(Index);
			}
			if (AnimationOver()) { Goes(); }
			return !bGone;
		}

		void BeLongNeck();
		void BeShortNeck();
		void BeLoneHead();
		/** A neck told to go on, or wanted back: into the ground and out of it again, or off, bend by bend. False once it is a head of his again. */
		bool GoesOn(const FNeck& Neck, uint8 Was, bool bTold);
		/** It and the bends it has left. */
		void ShowsWithBends(const FNeck& Neck, int32 Index);
		/** Where it comes up. */
		void GoesToPlace();
		FClassicGalonPart& BendOf(int32 Which) const;
		/** The last bend is no more, where it is itself. */
		void TakesBendBack()
		{
			Appears();
			if (Number != 0) { BendOf(--Number).SetState(Bend); }
		}

		FClassicGalon& Of;
		/** The next of the places about her where the lone head comes. */
		std::size_t Turn = 0;
		FClassicPicture Second;
		std::array<FClassicPicture*, 1> Pictures{&Second};
	};

	/**
	 * Galon, the beast with three heads: he claws at her, sweeps the ground with his breath, walks over her, and sends his heads through the
	 * ground. A head he has lost grows again unless his chest is struck in time, which he bares then; without it he is dead.
	 */
	class FClassicGalon final : public FClassicFoe
	{
	public:
		using FPart = FClassicGalonPart;
		/** The heads out there. */
		enum EOut : uint8 { Long, Short, Lone, HowManyOut };

		FClassicGalon(FClassicWorld& InWorld, const FClassicFlags& InFlags) : FClassicFoe(InWorld, InFlags, ItsKind)
		{
			constexpr uint8 UsualLayer = 2;
			bNoShadow = bHidesLife = true;
			Press(FallsDown | SlowsDown | SlowsAloft);
			SetLayer(UsualLayer);
			Restart(Standing);
		}

		FPart& Makes(uint8 Is) { return static_cast<FPart&>(World.AddTo(*this, std::make_unique<FPart>(World, Flags, *this, Is))); }
		/** One that is there but for a while. */
		FPart& MakesLoose(uint8 Is)
		{
			Loose = &Makes(Is);
			return *Loose;
		}
		void Loses(const FPart& Part);
		void LosesLoose()
		{
			if (Loose != nullptr) { Loose->Goes(); }
		}

		/** A blow met one of them, which had so much of its life before: it shows on all, and he may reel, or lose the head. */
		void IsStruckAt(const FPart& Part, float Before, bool bWereLeaving);
		void AllStandStillFor(int32 Steps)
		{
			ForAll([Steps](auto& Each) { Each.StandStillFor(Steps); });
		}
		/** A head of his, or his chest, is struck where he is drawn with it. */
		void ShowsPart(FPart& Part) const;
		bool IsLost(std::size_t Head) const { return Heads[Head].Is == Lost; }

		/** His heads are out as long as he does not want them back; and they are leaving him, or not all back yet. */
		bool WantsHeadsOut() const { return bWantsOut; }
		bool HeadsAreLeaving() const { return bAreLeaving; }
		/** A head out there is told to go on, until it does; and it has come to where it stays. */
		bool IsTold(EOut Which) const { return Told[Which]; }
		void HasHeard(EOut Which) { Told[Which] = false; }
		void HasCome(EOut Which) { bIsThere[Which] = true; }
		/** At which of its places the long neck is to stay. */
		int32 PlaceWanted() const { return Wanted; }
		FPart& BendAt(std::size_t Which) const { return *Bends[Which]; }

	private:
		static constexpr FClassicFoeKind ItsKind{ClassicFoeKinds::Galon, {100, 100, 10, 60, 13, 0}, ArtOfGalon, {}};
		enum EMove : uint8 { FightsHer, StaysThere, Turns, GoesThere, BaresChest, ClawsAtHer, Sweeps, SendsHeads, Reels, LosesHead };
		enum EPart : uint8 { LooksAtHer, WaitsFirst, Walks, WaitsNext, Decides, ClawsNow, HasClawed, SweepsNow, HasSwept, SendsNow, RestsAtLast };
		enum EShows : int16
		{
			Standing, Clawing = 3, TurningRound = 7, Walking = 9, WalkEnds = 0xB, Sweeping = 0x12, HeadsGoOut = 0x1E, HeadsComeBack, Reeling = 0x3F, Staggering,
			GettingUp, HeadBreaks = 0x43, FallsOnChest = 0x4A, RisesAgain,
		};
		/** How a head is: hurt, and he reels for it, or it breaks; then lost. */
		enum EHead : uint8 { Whole, IsHurt, ReelsNow, IsBroken, BreaksNow, Lost };
		struct FHead
		{
			FPart* It = nullptr;
			uint8 Is = Whole;
		};
		static constexpr uint32 ClawsAfter = 600, SweepsAfter = 420, SendsAfter = 2700;
		static constexpr uint8 NoZone = 10;

		void Do() override;
		void Reflect() override;
		void Choose() override
		{
			const int32 Left = HeadsLeft();
			SetState(Left == 0 || (Left < static_cast<int32>(HowManyHeads) && HoldsOut == 0) ? BaresChest : FightsHer);
		}
		bool Carry(uint8 Number) override;
		void Move() override
		{
			Stance.bUnhurt = Stance.bPassesThrough = true;
			ShowsHimself();
			FClassicFoe::Move();
		}
		/** His heads and his chest show the same. */
		void AnimationSet() override
		{
			FClassicFoe::AnimationSet();
			for (const FHead& Each : Heads) { ShowsAsHe(Each.It); }
			ShowsAsHe(Breast);
			bIsAnew = true;
		}
		void ShowsAsHe(FPart* Part) const
		{
			if (Part != nullptr) { Part->SetAnimation(Animation(), Picture.Sprite.TimeSinceSet); }
		}
		void HasMet(FClassicCharacter&) override { AllStandStillFor(StandsStill()); }
		bool IsKeyHeard(int32 Number) const override
		{
			constexpr int32 SoundOfHeads = 0x2B5;
			return Number != SoundOfHeads || HeadsLeft() != 0;
		}

		/** Which of the tracks are his heads is told by the row of what he shows. */
		std::size_t RowOfTracks() const;
		void ShowsHimself();

		std::array<FPart*, 13> Parts() const
		{
			return {Heads[0].It, Heads[1].It, Heads[2].It, Breast, Out[Long], Out[Short], Out[Lone], Loose, Bends[0], Bends[1], Bends[2], Bends[3], Bends[4]};
		}
		template <typename FDoes>
		void ForAll(const FDoes& Does)
		{
			Does(*this);
			for (FPart* const Each : Parts()) { if (Each != nullptr) { Does(*Each); } }
		}
		int32 HeadsLeft() const
		{
			if (!bIsMade) { return static_cast<int32>(HowManyHeads); }
			return static_cast<int32>(std::ranges::count_if(Heads, [](const FHead& Each) { return Each.It != nullptr; }));
		}
		/** Every head that is so becomes so. */
		void HeadsGoFrom(uint8 From, uint8 To)
		{
			for (FHead& Each : Heads) { if (Each.Is == From) { Each.Is = To; } }
		}
		static float ShareOf(const FPart* Part) { return Part != nullptr ? Part->ShareOfLife() : 0.0f; }

		bool FightHer();
		/** What it is time for (nothing: null). */
		std::optional<uint8> IsTimeFor() const;
		/** Another part of the ground before him where she is than the last. */
		uint8 DrawZone();
		bool TurnRound();
		bool GoThere();
		bool BareChest();
		bool ClawAtHer();
		bool SweepAtHer();
		bool SendHeads();
		void GiveHeadsParts();
		void TellHeads();
		void CallWraiths();
		bool Reel();
		bool LoseHead();
		void HeadIsHurt(std::size_t Head, uint8 How);

		std::array<FHead, HowManyHeads> Heads{};
		FPart* Breast = nullptr;
		std::array<FPart*, HowManyOut> Out{};
		FPart* Loose = nullptr;
		std::array<FPart*, LongBends + ShortBends> Bends{};
		bool bIsMade = false, bIsAnew = false;
		bool bWantsOut = false, bAreLeaving = false, bReels = false, bChestIsHurt = false, bHasCalled = false;
		std::array<bool, HowManyOut> Told{}, bIsThere{};
		int32 Wanted = 0;
		uint32 Clock = 0, ClockOfTelling = 0, ClawsDue = ClawsAfter, SweepsDue = SweepsAfter, SendsDue = SendsAfter;
		std::array<uint32, HowManyOut> TellsDue{};
		/** For how long a lost head does not have him bare his chest; and how long she has been before him while his heads are out. */
		int32 HoldsOut = 0, SheStays = 0;
		std::array<float, HowManyOut> FirstShares{};
		float FirstOfChest = 0.0f;
		uint8 Zone = NoZone;
	};

	FClassicGalonPart::FClassicGalonPart(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicGalon& InOf, uint8 InIs)
		: FClassicFoe(InWorld, InFlags, KindOf(InIs)), Is(InIs), Of(InOf)
	{
		constexpr uint8 UsualLayer = 2;
		bNoShadow = bHidesLife = true;
		SetState(Is);
		SetLayer(UsualLayer);
		Second.Use(World.FindArt(KindOf(Is).Art));
		// It shows nothing at all until it is first a bend.
		if (Is == Bend) { Picture.Sprite.Animation = NothingYet; }
		if (World.Fight == nullptr || !(IsHead() || Is == Chest)) { return; }
		// The outer heads have the places they are seen in.
		const bool bRight = 0.0f < InOf.Side;
		const std::size_t InPlace = Is == Chest ? 0 : Is == MiddleHead ? 2 : bRight == (Is == OuterHead) ? 1 : 3;
		World.Fight->ShowLifeOf(*this, InPlace);
	}

	void FClassicGalonPart::Goes()
	{
		const int32 Phozons = IsHead() ? 1 : 0;
		LeaveAtOnce(Phozons, Phozons);
		Of.Loses(*this);
	}

	FClassicGalonPart& FClassicGalonPart::BendOf(int32 Which) const
	{
		return Of.BendAt((State() == ShortNeck ? LongBends : 0) + static_cast<std::size_t>(Which));
	}

	bool FClassicGalonPart::Carry(uint8 What)
	{
		constexpr std::size_t OfFirst = 0, OfSecond = 14, OfThird = 15;
		constexpr uint8 OnGround = 1, Behind = 2, Before = 3;
		switch (What)
		{
			case OuterHead:
			case MiddleHead:
			case OtherHead:
			case Chest: PutBeside(Of); break;
			case Bend: Disappears(); break;
			case Dust:
				bGroundless = true;
				PlaysOnce(DustRising, OnGround);
				break;
			case Claw:
				StrikeWith(GalonBlows[OfClaw]);
				PlaysOnce(ClawAhead, Before);
				break;
			case FarClaw:
				Stance.bHarmless = true;
				PlaysOnce(ClawBehind, Behind);
				break;
			case FrontRising:
				StrikeWith(GalonBlows[OfClaw]);
				if (PlaysOnce(FrontOfHim))
				{
					HideTrack(Picture.Sprite, OfFirst, !Of.IsLost(0));
					HideTrack(Picture.Sprite, OfSecond, !Of.IsLost(1));
					HideTrack(Picture.Sprite, OfThird, !Of.IsLost(2));
				}
				break;
			case NeckOfLone:
				StrikeWith(GalonBlows[OfClaw]);
				if (BeatBegins()) { Restart(SprawlingNeck); }
				break;
			case LongNeck: BeLongNeck(); break;
			case ShortNeck: BeShortNeck(); break;
			case LoneHead: BeLoneHead(); break;
			case LongBend: StrikeWith(GalonBlows[OfLong]); break;
			case ShortBend: StrikeWith(GalonBlows[OfShort]); break;
			default: break;
		}
		return false;
	}

	void FClassicGalonPart::Move()
	{
		constexpr uint8 BeforeHim = 3, BeforeThat = 4, Foremost = 6;
		if (Is == Chest || (IsHead() && (State() == Is || !Of.HeadsAreLeaving())))
		{
			bUndrawn = bGroundless = true;
			Stance.bHarmless = Stance.bHeavy = Stance.bLaysNoFloors = Stance.bPassesThrough = true;
			Of.ShowsPart(*this);
		}
		switch (State())
		{
			case LongNeck:
			case LongBend: SetLayer(BeforeHim); break;
			case ShortNeck:
			case ShortBend: SetLayer(Foremost); break;
			case LoneHead: SetLayer(BeforeThat); break;
			default: break;
		}
		FClassicFoe::Move();
	}

	void FClassicGalonPart::Struck(FClassicCharacter* By)
	{
		if (!IsHead() && Is != Chest) { return; }
		const float Before = ShareOfLife();
		const bool bWereLeaving = Of.HeadsAreLeaving();
		// Only what may have luck with it takes the last of a head.
		const FClassicSkill* const With = By != nullptr ? By->Skill() : nullptr;
		if (bWereLeaving || (IsHead() && With != nullptr && (With->More & FClassicSkill::TriesLuck) == 0)) { Stance.bKeepsLast = true; }
		LoseLife(By, NoState);
		Of.IsStruckAt(*this, Before, bWereLeaving);
	}

	void FClassicGalonPart::HasMet(FClassicCharacter&)
	{
		if (Is != Dust && Is != FarClaw) { Of.AllStandStillFor(StandsStill()); }
	}

	void FClassicGalonPart::GoesToPlace()
	{
		constexpr float Nearest = 950.0f, Apart = 1250.0f, ApartOfShort = 700.0f;
		constexpr std::array<float, 3> BeforeHer{-1200.0f, -800.0f, -550.0f};
		const float OfWanted = static_cast<float>(Of.PlaceWanted()) * Apart + Nearest;
		float X = Of.Place[0];
		switch (State())
		{
			case LongNeck: X += Side * (static_cast<float>(Number) * Apart + Nearest); break;
			case ShortNeck: X += Side * (OfWanted + static_cast<float>(Number) * ApartOfShort); break;
			case LoneHead:
				if (Number == 0) { X += Side * OfWanted; }
				else
				{
					Face((Draw() & 1) == 0 ? -1.0f : 1.0f);
					X = Side * BeforeHer[Turn] + HerX();
					Turn = (Turn + 1) % BeforeHer.size();
				}
				break;
			default: break;
		}
		Place = {World.Around(X), Of.Place[1]};
	}

	void FClassicGalonPart::ShowsWithBends(const FNeck& Neck, int32 Index)
	{
		Restart(Index);
		const std::size_t Many = Neck.Bends == LongBend ? LongBends : ShortBends;
		for (std::size_t Which = 0; Which < Many; ++Which)
		{
			FClassicGalonPart& Each = BendOf(static_cast<int32>(Which));
			if (Each.State() == Neck.Bends) { Each.Restart(Index); }
		}
	}

	bool FClassicGalonPart::GoesOn(const FNeck& Neck, uint8 Was, bool bTold)
	{
		constexpr int32 StaysDown = 0x36;
		const FClassicGalon::EOut Which = State() == LongNeck ? FClassicGalon::Long : FClassicGalon::Short;
		const bool bOut = Of.WantsHeadsOut();
		if (Beat() == Neck.Stays && (!bOut || (Was == Neck.Stays && bTold)))
		{
			EnterBeat(IsDrawnIn);
			Of.HasHeard(Which);
		}
		if (Beat() == IsDrawnIn)
		{
			if (BeatBegins()) { ShowsWithBends(Neck, Neck.In); }
			if (AnimationOver()) { EnterBeat(Waits); }
		}
		if (Beat() == Waits)
		{
			if (!bOut) { EnterBeat(Leaves); }
			else if (Was == Waits && bTold)
			{
				EnterBeat(ComesAgain);
				Of.HasHeard(Which);
			}
		}
		if (Beat() == ComesAgain)
		{
			if (BeatBegins()) { ShowsWithBends(Neck, Neck.Again); }
			if (AnimationOver()) { EnterBeat(Neck.Stays); }
		}
		if (Beat() == Leaves)
		{
			if (BeatBegins()) { ShowsWithBends(Neck, Neck.Off); }
			if (AnimationOver()) { EnterBeat(Sinks); }
		}
		if (Beat() == Sinks)
		{
			if (BeatBegins()) { Restart(Neck.Sinks); }
			if (AnimationOver()) { EnterBeat(IsDown); }
		}
		if (Beat() == IsDown)
		{
			const bool bLong = Which == FClassicGalon::Long;
			if (!bLong && BeatSteps() <= StaysDown) { return true; }
			if (Number != 0)
			{
				FClassicGalonPart& Last = BendOf(--Number);
				PutBeside(Last);
				Last.SetState(Bend);
				EnterBeat(Sinks);
			}
			else if (!bLong) { EnterBeat(ShortWaits); }
			else
			{
				SetState(Is);
				return false;
			}
		}
		return true;
	}

	void FClassicGalonPart::BeLongNeck()
	{
		constexpr FNeck Neck{LongBend, LongStays, LongIn, LongAgain, LongOff, LongSinks};
		constexpr int32 BreaksOut = 1, SmokesAt = 6, IsUp = 8, GoesOnAfter = 0x13;
		constexpr FPoint AtBreak{-30.0f, 30.0f}, AtHead{850.0f, 30.0f};
		const uint8 Was = Beat();
		const bool bTold = Of.IsTold(FClassicGalon::Long);
		if (Beat() == IsSent)
		{
			Number = 0;
			GoesToPlace();
			EnterBeat(LongComes);
		}
		if (Beat() == LongComes)
		{
			if (BeatBegins())
			{
				Appears();
				Restart(LongUp);
			}
			if (KeyBegins(BreaksOut, 1)) { LetsPuff(World, *this, OfEarth, AtBreak); }
			if (KeyBegins(SmokesAt)) { LetsPuff(World, *this, OfSmoke, AtHead); }
			if (!KeyBegins(IsUp)) { return StrikeWith(GalonBlows[LongComesUp]); }
			if (Number == Of.PlaceWanted()) { Of.HasCome(FClassicGalon::Long); }
			EnterBeat(Number < static_cast<int32>(LongBends) ? LongGoesOn : LongStays);
		}
		if (Beat() == LongGoesOn)
		{
			if (BeatBegins())
			{
				FClassicGalonPart& Left = BendOf(Number);
				const int32 Time = TruncateToInt32(Picture.Sprite.Time);
				Left.SetState(LongBend);
				Left.Number = Number;
				Left.Appears();
				Left.Restart(LongUp, static_cast<float>(Time));
				Left.PutBeside(*this);
				++Number;
				Disappears();
			}
			if (!Of.WantsHeadsOut())
			{
				TakesBendBack();
				EnterBeat(IsDrawnIn);
			}
			else if (GoesOnAfter < BeatSteps())
			{
				EnterBeat(LongComes);
				GoesToPlace();
			}
		}
		if (GoesOn(Neck, Was, bTold)) { StrikeWith(GalonBlows[OfLong]); }
	}

	void FClassicGalonPart::BeShortNeck()
	{
		constexpr FNeck Neck{ShortBend, ShortStays, ShortIn, ShortAgain, ShortOff, ShortSinks};
		constexpr int32 IsUp = 8, GoesOnAfter = 0x18;
		const uint8 Was = Beat();
		const bool bTold = Of.IsTold(FClassicGalon::Short);
		if (Beat() == IsSent)
		{
			Number = 0;
			GoesToPlace();
			EnterBeat(ShortWaits);
		}
		if (Beat() == ShortWaits)
		{
			if (BeatBegins()) { Number = 0; }
			if (!Of.WantsHeadsOut()) { return SetState(Is); }
			if (Was == ShortWaits && bTold)
			{
				EnterBeat(ShortComes);
				Of.HasHeard(FClassicGalon::Short);
			}
		}
		if (Beat() == ShortComes)
		{
			const bool bLast = static_cast<int32>(ShortBends) <= Number;
			if (BeatBegins())
			{
				Appears();
				Restart(ShortUp);
				if (!bLast)
				{
					FClassicGalonPart& Left = BendOf(Number);
					Left.SetState(ShortBend);
					Left.Number = Number;
					Left.Restart(ShortUp);
					Left.PutBeside(*this);
				}
			}
			if (!bLast && KeyBegins(IsUp)) { EnterBeat(ShortGoesOn); }
			else if (bLast && AnimationOver())
			{
				Of.HasCome(FClassicGalon::Short);
				EnterBeat(ShortStays);
			}
		}
		if (Beat() == ShortGoesOn)
		{
			if (BeatBegins())
			{
				BendOf(Number).Appears();
				++Number;
				Disappears();
			}
			if (!Of.WantsHeadsOut())
			{
				TakesBendBack();
				EnterBeat(IsDrawnIn);
			}
			else if (GoesOnAfter < BeatSteps())
			{
				EnterBeat(ShortComes);
				GoesToPlace();
			}
		}
		if (GoesOn(Neck, Was, bTold)) { StrikeWith(GalonBlows[OfShort]); }
	}

	void FClassicGalonPart::BeLoneHead()
	{
		constexpr int32 IsUp = 0xE, StillComing = 2, Lets = 2;
		constexpr FPoint AtHead{500.0f, 30.0f};
		constexpr std::array<int16, 3> Comes{LoneUp, LoneBites, LoneSprawls};
		const uint8 Was = Beat();
		const bool bOut = Of.WantsHeadsOut(), bTold = Of.IsTold(FClassicGalon::Lone), bSprawls = Number == 2;
		if (Beat() == IsSent)
		{
			Turn = 0;
			EnterBeat(Waits);
		}
		if (Beat() == LoneComes)
		{
			if (BeatBegins())
			{
				GoesToPlace();
				Appears();
				Restart(Comes[static_cast<std::size_t>(Number)]);
				if (bSprawls) { Of.MakesLoose(NeckOfLone).PutBeside(*this); }
				LetsPuff(World, *this, OfEarth, AtHead);
			}
			if (KeyBegins(IsUp, bSprawls ? 5 : 1))
			{
				EnterBeat(LoneStays);
				Of.HasCome(FClassicGalon::Lone);
			}
			else { StrikeWith(GalonBlows[StillComing < TrackKey(bSprawls ? 4 : 0) ? OfLone : LoneComesUp]); }
		}
		if (Beat() == LoneStays)
		{
			if (bOut && !(Was == LoneStays && bTold)) { StrikeWith(GalonBlows[OfLone]); }
			else
			{
				EnterBeat(IsDrawnIn);
				Of.HasHeard(FClassicGalon::Lone);
			}
		}
		if (Beat() == IsDrawnIn)
		{
			if (BeatBegins())
			{
				Restart(Number == 0 ? LoneIn : LoneBitesIn);
				Of.LosesLoose();
			}
			if (AnimationOver()) { EnterBeat(Waits); }
			else if (Animation() == LoneBitesIn && TrackKey(1) < Lets) { StrikeWith(GalonBlows[OfLone]); }
			else { Stance.bHarmless = true; }
		}
		if (Beat() != Waits) { return; }
		if (!bOut) { SetState(Is); }
		else if (Was == Waits && bTold)
		{
			EnterBeat(LoneComes);
			Of.HasHeard(FClassicGalon::Lone);
		}
	}

	void FClassicGalon::Loses(const FPart& Part)
	{
		const auto Forgets = [&Part](FPart*& Each) { if (Each == &Part) { Each = nullptr; } };
		for (FHead& Each : Heads) { Forgets(Each.It); }
		for (FPart*& Each : Out) { Forgets(Each); }
		for (FPart*& Each : Bends) { Forgets(Each); }
		Forgets(Breast);
		Forgets(Loose);
	}

	std::size_t FClassicGalon::RowOfTracks() const
	{
		switch (Animation())
		{
			case HeadsGoOut:
			case HeadsComeBack: return 1;
			case Reeling:
			case Staggering:
			case GettingUp:
			case HeadBreaks: return 2;
			case RisesAgain: return 3;
			default: return 0;
		}
	}

	void FClassicGalon::ShowsPart(FPart& Part) const
	{
		constexpr std::array<std::array<std::size_t, HowManyHeads>, 4> OfHeads{{{4, 9, 12}, {5, 11, 15}, {4, 10, 14}, {4, 9, 12}}};
		constexpr std::size_t OfChest = 5;
		const bool bIsChest = Part.Is == FPart::Chest;
		FSprite& Sprite = Part.Picture.Sprite;
		Part.bHidden = bIsChest ? Part.Animation() != FallsOnChest : Heads[Part.Is].Is != Whole;
		if (!Part.bHidden)
		{
			HideAll(Sprite, true);
			if (bIsChest || !bReels) { HideTrack(Sprite, bIsChest ? OfChest : OfHeads[RowOfTracks()][Part.Is], false); }
		}
		if (bIsAnew) { Sprite.Pose(); }
	}

	void FClassicGalon::ShowsHimself()
	{
		constexpr std::array<std::array<std::size_t, HowManyHeads>, 4> OfHeads{{{3, 8, 11}, {2, 8, 12}, {3, 9, 13}, {3, 8, 11}}};
		constexpr std::array<std::size_t, HowManyHeads> Others{13, 14, 15}, OthersRising{0, 14, 15};
		/** Which of three a head is as he reels, by how it is. */
		constexpr std::array<std::size_t, 6> AsItIs{1, 1, 2, 1, 2, 0};
		FSprite& Sprite = Picture.Sprite;
		HideAll(Sprite, false);
		const std::size_t Row = RowOfTracks();
		for (std::size_t Head = 0; Head < HowManyHeads; ++Head)
		{
			const std::size_t First = OfHeads[Row][Head];
			const bool bLost = IsLost(Head);
			switch (Row)
			{
				case 1:
					HideTrack(Sprite, First, bLost);
					HideTrack(Sprite, First + 1, !bLost);
					HideTrack(Sprite, First + 2, !bLost);
					HideTrack(Sprite, First + 3, bLost);
					break;
				case 2:
					for (std::size_t Each = 0; Each < 3; ++Each) { HideTrack(Sprite, First + Each, AsItIs[Heads[Head].Is] != Each); }
					break;
				default:
					HideTrack(Sprite, First, !bLost);
					HideTrack(Sprite, First + 1, bLost);
					HideTrack(Sprite, Row == 0 ? Others[Head] : OthersRising[Head], Row == 0 ? bLost : !bLost);
					break;
			}
		}
		if (bIsAnew) { Sprite.Pose(); }
	}

	void FClassicGalon::IsStruckAt(const FPart& Part, float Before, bool bWereLeaving)
	{
		constexpr float OfChest = 0.333f, ALot = 0.2f, Half = 0.5f;
		/** With so many heads left a blow brings the time nearer to send them out; and so long a lost one does not have him bare his chest. */
		constexpr std::array<uint32, HowManyHeads + 1> Sooner{0, 54, 135, 0};
		constexpr int32 HoldsFor = 900;
		ForAll([&Part](FClassicCharacter& Each) { Part.SharesBlowWith(Each); });
		const float After = Part.ShareOfLife();
		const auto Crosses = [Before, After](float Share) { return Share < Before && After <= Share; };
		if (Part.Is == FPart::Chest)
		{
			if (0 < Part.Life())
			{
				bChestIsHurt = bChestIsHurt || (OfChest < FirstOfChest && Crosses(FirstOfChest - OfChest));
				return;
			}
			HeadsGoFrom(Whole, IsHurt);
			Breast->Goes();
			bReels = true;
			return SetState(LosesHead);
		}

		const std::size_t Head = Part.Is;
		if (!bAreLeaving)
		{
			if (Part.Life() < 1)
			{
				Heads[Head].It->Goes();
				HeadIsHurt(Head, 3);
			}
			else if (Crosses(ALot)) { HeadIsHurt(Head, 2); }
			else if (Crosses(Half)) { HeadIsHurt(Head, 1); }
		}
		else
		{
			const std::size_t Which = static_cast<std::size_t>(Part.State() - FPart::LongNeck);
			const bool bCrosses = Which < FirstShares.size() && ALot < FirstShares[Which] && Crosses(FirstShares[Which] - ALot);
			if (bCrosses || Part.Life() == 1) { bWantsOut = false; }
		}
		const std::size_t Left = static_cast<std::size_t>(HeadsLeft());
		if (!bWereLeaving) { SendsDue -= std::min(SendsDue, Sooner[Left]); }
		HoldsOut = Left == 1 || Left == 2 ? HoldsFor : 0;
	}

	void FClassicGalon::HeadIsHurt(std::size_t Head, uint8 How)
	{
		constexpr std::array<uint8, 3> Becomes{IsHurt, IsHurt, IsBroken};
		const uint8 To = Becomes[How - 1u];
		if (Heads[Head].Is < How) { Heads[Head].Is = To; }
		if (How != 3 && bReels) { return; }
		if (How == 1) { return SetState(Reels); }
		SetState(LosesHead);
		bReels = true;
	}

	void FClassicGalon::Do()
	{
		if (!bIsMade)
		{
			for (std::size_t Head = 0; Head < HowManyHeads; ++Head) { Heads[Head].It = &Makes(static_cast<uint8>(Head)); }
			Breast = &Makes(FPart::Chest);
			for (FPart*& Each : Bends)
			{
				Each = &Makes(FPart::Bend);
				Each->Disappears();
			}
			for (const FHead& Each : Heads) { ShowsAsHe(Each.It); }
			ShowsAsHe(Breast);
			bIsMade = true;
		}
		FClassicFoe::Do();
	}

	void FClassicGalon::Reflect()
	{
		// Whoever is on the ground beside him is not held by him.
		if (Her() != nullptr && !Her()->IsOffGround() && Her()->Bearer != this) { Stance.bLaysNoFloors = true; }
		bIsAnew = bAreLeaving = false;
		++Clock;
		++ClockOfTelling;
		if (HoldsOut != 0) { --HoldsOut; }
	}

	bool FClassicGalon::Carry(uint8 Number)
	{
		switch (Number)
		{
			case FightsHer: return FightHer();
			case StaysThere:
				if (Beat() == 0 && BeatBegins()) { Play(Standing); }
				MoveBy(GalonMoves);
				return false;
			case Turns: return TurnRound();
			case GoesThere: return GoThere();
			case BaresChest: return BareChest();
			case ClawsAtHer: return ClawAtHer();
			case Sweeps: return SweepAtHer();
			case SendsHeads: return SendHeads();
			case Reels: return Reel();
			case LosesHead: return LoseHead();
			default: return false;
		}
	}

	std::optional<uint8> FClassicGalon::IsTimeFor() const
	{
		constexpr FZone ToSweep{-110.0f, -670.0f, 960.0f, 50.0f}, ToClaw{-400.0f, -200.0f, 780.0f, 50.0f};
		if (SendsDue <= Clock) { return SendsNow; }
		if (SweepsDue <= Clock && HasHerIn(ToSweep)) { return SweepsNow; }
		if (ClawsDue <= Clock && HasHerIn(ToClaw)) { return ClawsNow; }
		return std::nullopt;
	}

	uint8 FClassicGalon::DrawZone()
	{
		constexpr float StepsOn = 35.0f;
		static constexpr std::array<FZone, 9> Zones{{{315.0f, -280.0f, 715.0f, 50.0f}, {275.0f, -665.0f, 680.0f, -265.0f}, {210.0f, -635.0f, 585.0f, -350.0f},
			{90.0f, -650.0f, 500.0f, -315.0f}, {-100.0f, -265.0f, 355.0f, 50.0f}, {-10.0f, -160.0f, 460.0f, 50.0f}, {680.0f, -265.0f, 950.0f, 20.0f},
			{525.0f, -305.0f, 930.0f, -70.0f}, {510.0f, -490.0f, 860.0f, -155.0f}}};
		if (Her() == nullptr) { return NoZone; }
		const FPoint Hers{Her()->Speed[0] * StepsOn + Her()->Place[0], Her()->Speed[1] * StepsOn + Her()->Place[1]};
		const auto IsIn = [&](const FZone& Each) { return Each.Holds(Place, Side, Hers); };
		if (std::ranges::none_of(Zones, IsIn)) { return NoZone; }
		const std::size_t From = static_cast<std::size_t>(Draw()) % Zones.size();
		uint8 Found = NoZone;
		for (std::size_t Each = 0; Each < Zones.size(); ++Each)
		{
			const std::size_t Number = (From + Each) % Zones.size();
			if (Number != Zone && IsIn(Zones[Number])) { Found = static_cast<uint8>(Number); }
		}
		return Found;
	}

	bool FClassicGalon::FightHer()
	{
		constexpr float TooNear = 100.0f, FarOff = 450.0f;
		constexpr int32 WalksFor = 300;
		constexpr std::array<uint8, 11> Moves{Turns, StaysThere, GoesThere, StaysThere, StaysThere, ClawsAtHer, StaysThere, Sweeps, StaysThere, SendsHeads, StaysThere};
		const std::optional<uint8> Then = IsTimeFor();
		TurnsToHer(LooksAtHer);
		if (Part() == WaitsFirst)
		{
			if (HasRested()) { Enter(Walks); }
			else if (Then) { Enter(Decides); }
		}
		if (Part() == Walks)
		{
			if (Begins())
			{
				const float Off = (HerX() - Place[0]) * Side;
				Hold(Off <= TooNear ? 0 : Off <= FarOff ? WayBack() : WayAhead());
			}
			if (Presses(AnyWay) && (Then || WalksFor < Steps())) { Hold(0); }
		}
		if (Part() == WaitsNext)
		{
			if (HasRested()) { return true; }
			if (Then) { Enter(Decides); }
		}
		if (Part() == Decides)
		{
			if (!Then) { return true; }
			Enter(*Then);
		}
		if (Part() == SweepsNow && Begins()) { Zone = DrawZone(); }
		if (Part() == HasClawed || Part() == HasSwept) { Enter(RestsAtLast); }
		if (Part() == RestsAtLast && HasRested()) { return true; }
		return Row(Moves);
	}

	bool FClassicGalon::TurnRound()
	{
		constexpr int32 GoesRound = 2, IsRound = 4;
		constexpr float ByFirst = -258.0f, ByLast = -200.0f;
		const bool bOver = TurnsAbout(TurningRound);
		if (!bOver && KeyBegins(GoesRound, 1)) { Place[0] += Side * ByFirst; }
		else if (!bOver && KeyBegins(IsRound, 1))
		{
			// What was his left is his right now.
			Place[0] += Side * ByLast;
			std::swap(Heads[FPart::OuterHead], Heads[FPart::OtherHead]);
			for (const uint8 Head : {FPart::OtherHead, FPart::OuterHead})
			{
				if (FPart* const It = Heads[Head].It)
				{
					It->Is = Head;
					It->SetState(Head);
				}
			}
		}
		MoveBy(GalonMoves);
		return bOver;
	}

	bool FClassicGalon::GoThere()
	{
		enum : uint8 { SetsOff, GoesOn, EndsStep, ComesToRest };
		constexpr int32 StepOver = 9;
		/** The track of a foot, the keys at which it comes down and smokes, and where. */
		struct FFoot
		{
			std::size_t Track;
			int32 Down, Smokes;
			FPoint OfDust, OfSmoke;
		};
		static constexpr std::array<FFoot, 2> Feet{{{1, 1, 3, {480.0f, 0.0f}, {440.0f, 30.0f}}, {5, 6, 8, {170.0f, -23.0f}, {130.0f, 7.0f}}}};
		// She may have him hold the way back: that takes him nowhere.
		const auto GoesOnAhead = [this] { return (Presses() & AnyWay) == WayAhead(); };
		bool bOver = false;
		if (Beat() == SetsOff)
		{
			if (GoesOnAhead()) { EnterBeat(GoesOn); }
			else { bOver = true; }
		}
		if (Beat() == GoesOn)
		{
			if (BeatBegins()) { Restart(Walking); }
			if (!GoesOnAhead()) { EnterBeat(EndsStep); }
		}
		if (Beat() == EndsStep && KeyBegins(StepOver, 1)) { EnterBeat(ComesToRest); }

		if (Animation() == Walking)
		{
			Stride(GalonSteps, 1);
			for (const FFoot& Foot : Feet)
			{
				if (KeyBegins(Foot.Down, Foot.Track)) { Makes(FPart::Dust).PutBeside(*this, Foot.OfDust); }
				if (KeyBegins(Foot.Smokes, Foot.Track)) { LetsPuff(World, *this, OfSmoke, Foot.OfSmoke); }
			}
		}
		if (Beat() == ComesToRest)
		{
			if (BeatBegins()) { Restart(WalkEnds); }
			bOver = AnimationOver();
		}
		if (!bOver) { StrikeWith(GalonBlows[OfSteps]); }
		MoveBy(GalonMoves);
		return bOver;
	}

	bool FClassicGalon::BareChest()
	{
		enum : uint8 { Falls, LiesThere, Rises };
		/** For how long, with so many heads left. */
		constexpr std::array<int32, HowManyHeads> LiesFor{1200, 300, 120};
		bool bOver = false;
		if (Beat() == Falls)
		{
			if (BeatBegins())
			{
				Restart(FallsOnChest);
				FirstOfChest = ShareOf(Breast);
				bChestIsHurt = false;
			}
			if (AnimationOver()) { EnterBeat(LiesThere); }
		}
		if (Beat() == LiesThere)
		{
			const std::size_t Left = static_cast<std::size_t>(HeadsLeft());
			if (LiesFor.size() <= Left || LiesFor[Left] <= BeatSteps() || bChestIsHurt) { EnterBeat(Rises); }
		}
		if (Beat() == Rises)
		{
			if (BeatBegins())
			{
				Restart(RisesAgain);
				MakesLoose(FPart::FrontRising).PutBeside(*this);
			}
			bOver = AnimationOver();
			for (std::size_t Head = 0; bOver && Head < HowManyHeads; ++Head)
			{
				if (!IsLost(Head)) { continue; }
				if (Heads[Head].It != nullptr) { Heads[Head].It->Goes(); }
				Heads[Head] = {&Makes(static_cast<uint8>(Head)), Whole};
			}
		}
		if (!bOver) { Stance.bHarmless = true; }
		MoveBy(GalonMoves);
		return bOver;
	}

	bool FClassicGalon::ClawAtHer()
	{
		if (BeatBegins())
		{
			Restart(Clawing);
			MakesLoose(FPart::Claw).PutBeside(*this);
			Makes(FPart::FarClaw).PutBeside(*this);
		}
		const bool bOver = AnimationOver();
		if (bOver) { ClawsDue = Clock + ClawsAfter; }
		MoveBy(GalonMoves);
		return bOver;
	}

	bool FClassicGalon::SweepAtHer()
	{
		if (BeatBegins()) { Restart(Zone == 0 || NoZone <= Zone ? Sweeping : Sweeping + 1 + Zone); }
		const bool bOver = AnimationOver();
		if (bOver) { SweepsDue = Clock + SweepsAfter; }
		else { StrikeWith(GalonBlows[OfSweep]); }
		MoveBy(GalonMoves);
		return bOver;
	}

	void FClassicGalon::GiveHeadsParts()
	{
		std::array<FPart*, HowManyHeads> Fit{};
		std::size_t Many = 0;
		for (const FHead& Each : Heads) { if (Each.Is == Whole && Each.It != nullptr) { Fit[Many++] = Each.It; } }
		const auto LifeOf = [](const FPart* Each) { return Each != nullptr ? Each->Life() : -1; };
		// Whoever has the most life first; of two alike, the one before.
		const auto Sorts = [&](std::size_t Each) { if (LifeOf(Fit[Each]) < LifeOf(Fit[Each + 1])) { std::swap(Fit[Each], Fit[Each + 1]); } };
		Sorts(0);
		Sorts(1);
		Sorts(0);
		switch (HeadsLeft())
		{
			case 1: Out = {nullptr, nullptr, Fit[0]}; break;
			case 2: Out = {Fit[1], nullptr, Fit[0]}; break;
			case 3: Out = {Fit[0], Fit[2], Fit[1]}; break;
			default: Out = {}; break;
		}
		for (FPart* const Each : Parts())
		{
			if (Each == nullptr) { continue; }
			Each->PutBeside(*this);
			Each->Number = 0;
		}
		for (std::size_t Which = 0; Which < Out.size(); ++Which)
		{
			if (Out[Which] != nullptr) { Out[Which]->SetState(static_cast<uint8>(FPart::LongNeck + Which)); }
			FirstShares[Which] = ShareOf(Out[Which]);
		}
		if (Out[Lone] != nullptr) { Out[Lone]->Number = static_cast<int32>(HowManyHeads - Many); }
	}

	void FClassicGalon::TellHeads()
	{
		// How long each stays, and is gone; the lone head by the way it comes.
		constexpr std::array<uint32, 5> Stay{120, 300, 75, 90, 120}, AreGone{150, 150, 600, 360, 240};
		for (std::size_t Which = 0; Which < Out.size(); ++Which)
		{
			const FPart* const Head = Out[Which];
			if (Head == nullptr || ClockOfTelling < TellsDue[Which]) { continue; }
			Told[Which] = true;
			const std::size_t Row = Which + (Which == Lone ? static_cast<std::size_t>(Head->Number) : 0);
			TellsDue[Which] = ClockOfTelling + (Head->HasStayed() ? AreGone : Stay)[Row];
		}
	}

	void FClassicGalon::CallWraiths()
	{
		constexpr float Behind = -300.0f, Before = 1000.0f, Near = -100.0f, Far = 800.0f, Apart = 475.0f, Nearer = 200.0f;
		constexpr int32 After = 0x1DE, HandsOnlyBehind = 2, HandsOnlyBefore = 3;
		if (bHasCalled || Her() == nullptr) { return; }
		const float Off = (HerX() - Place[0]) * Side;
		if (Off <= Behind || Before <= Off)
		{
			SheStays = 0;
			return;
		}
		if (SheStays++ <= After) { return; }
		const float About = Off < Near ? Off + Nearer : Far < Off ? Off - Nearer : Off;
		const auto Calls = [this](int32 Variant, float At, float Towards)
		{
			std::unique_ptr<FClassicFoe> Made = MakeClassicFoe(World, Flags, ClassicFoeKinds::Wraith, Variant);
			Made->ChooseFirst();
			FClassicActor& One = World.Add(std::move(Made));
			One.Place = {Side * At + Place[0], Place[1]};
			One.Side = Towards;
		};
		Calls(HandsOnlyBehind, About - Apart, Side);
		Calls(HandsOnlyBefore, About + Apart, -Side);
		bHasCalled = true;
	}

	bool FClassicGalon::SendHeads()
	{
		enum : uint8 { SinkIn, LongFirst, ThenShort, ThenLone, AreOut, ComeBack };
		constexpr int32 AreGone = 5, PuffsAt = 0xB, StrikesFrom = 9, StepsFrom = 0xD, FirstTold = 0x96;
		constexpr std::size_t OfHeads = 0x13;
		constexpr FPoint AtHeads{550.0f, 30.0f};
		/** How long they are out, with so many left; and until the lone one is told first, by the way it comes. */
		constexpr std::array<int32, HowManyHeads + 1> OutFor{0, 2100, 1800, 1980};
		constexpr std::array<uint32, 3> LoneFirst{600, 360, 240};
		/** So much sooner the next time, with so many left. */
		constexpr std::array<uint32, HowManyHeads + 1> Sooner{0, 1620, 1080, 0};
		bool bOver = false;
		if (Beat() == SinkIn)
		{
			if (BeatBegins())
			{
				Restart(HeadsGoOut);
				bWantsOut = true;
				Told = bIsThere = {};
				TellsDue.fill(ClockOfTelling);
			}
			if (KeyBegins(PuffsAt, 1)) { LetsPuff(World, *this, OfEarth, AtHeads); }
			if (KeyBegins(AreGone, OfHeads))
			{
				GiveHeadsParts();
				Wanted = static_cast<int32>(Pick({1, 3, 2}));
				EnterBeat(LongFirst);
			}
		}
		if (Beat() == LongFirst)
		{
			if (BeatBegins() && Out[Long] == nullptr) { EnterBeat(ThenLone); }
			if (!bWantsOut || bIsThere[Long]) { EnterBeat(ThenShort); }
		}
		if (Beat() == ThenShort)
		{
			if (BeatBegins())
			{
				if (Out[Short] == nullptr) { EnterBeat(ThenLone); }
				else { Told[Short] = true; }
			}
			if (!bWantsOut || bIsThere[Short]) { EnterBeat(ThenLone); }
		}
		if (Beat() == ThenLone && (BeatBegins() || !bWantsOut))
		{
			EnterBeat(AreOut);
			Told[Lone] = true;
		}
		if (Beat() == AreOut)
		{
			if (BeatBegins())
			{
				if (Out[Long] != nullptr) { TellsDue[Long] = ClockOfTelling + FirstTold; }
				if (Out[Short] != nullptr) { TellsDue[Short] = ClockOfTelling + FirstTold; }
				if (Out[Lone] != nullptr) { TellsDue[Lone] = ClockOfTelling + LoneFirst[static_cast<std::size_t>(Out[Lone]->Number)]; }
				SheStays = 0;
				bHasCalled = false;
			}
			TellHeads();
			bool bAnyOut = false;
			for (std::size_t Which = 0; Which < Out.size(); ++Which) { bAnyOut = bAnyOut || (Out[Which] != nullptr && Out[Which]->State() == FPart::LongNeck + Which); }
			const std::size_t Left = static_cast<std::size_t>(HeadsLeft());
			if (!bAnyOut) { EnterBeat(ComeBack); }
			else if (0 < Left && OutFor[Left] <= BeatSteps()) { bWantsOut = false; }
			CallWraiths();
		}
		if (Beat() == ComeBack)
		{
			if (BeatBegins())
			{
				Out = {};
				for (FPart* const Each : Bends) { Each->Disappears(); }
				Restart(HeadsComeBack);
			}
			bOver = AnimationOver();
			if (bOver) { SendsDue = Clock + SendsAfter - Sooner[static_cast<std::size_t>(HeadsLeft())]; }
		}
		if (!bOver)
		{
			const int32 At = Animation() == HeadsGoOut ? TrackKey(1) : -1;
			if (0 <= At) { StrikeWith(GalonBlows[At < StepsFrom ? OfHeadsLeaving : OfSteps]); }
			if (At <= StrikesFrom) { Stance.bHarmless = true; }
		}
		MoveBy(GalonMoves);
		if (Beat() < ComeBack) { bAreLeaving = true; }
		return bOver;
	}

	bool FClassicGalon::Reel()
	{
		if (BeatBegins())
		{
			Restart(Reeling);
			bReels = true;
			HeadsGoFrom(IsHurt, ReelsNow);
		}
		if (KeyBegins(1, 1)) { bReels = false; }
		const bool bOver = AnimationOver();
		if (bOver) { for (FHead& Each : Heads) { if (Each.Is != Lost) { Each.Is = Whole; } } }
		MoveBy(GalonMoves);
		return bOver;
	}

	bool FClassicGalon::LoseHead()
	{
		enum : uint8 { IsStruck, OneBreaks, Staggers, GetsUp };
		constexpr int32 AllIsShown = 3, IsUp = 1;
		constexpr std::size_t OfHisFeet = 5;
		bool bOver = false;
		if (Beat() == IsStruck && BeatBegins())
		{
			HeadsGoFrom(ReelsNow, Whole);
			HeadsGoFrom(IsHurt, ReelsNow);
			HeadsGoFrom(IsBroken, BreaksNow);
			const bool bBreaks = Breast != nullptr && std::ranges::any_of(Heads, [](const FHead& Each) { return Each.Is == BreaksNow; });
			if (Breast == nullptr)
			{
				for (const FHead& Each : Heads) { if (Each.It != nullptr) { Each.It->Goes(); } }
			}
			if (bBreaks) { HeadsGoFrom(ReelsNow, Whole); }
			EnterBeat(bBreaks ? OneBreaks : Staggers);
			bReels = true;
		}
		if (Beat() == OneBreaks)
		{
			if (BeatBegins()) { Restart(HeadBreaks); }
			if (KeyBegins(AllIsShown, 1))
			{
				bReels = false;
				HeadsGoFrom(BreaksNow, Lost);
			}
			if (AnimationOver()) { EnterBeat(GetsUp); }
		}
		if (Beat() == Staggers)
		{
			if (BeatBegins()) { Restart(Staggering); }
			if (KeyBegins(AllIsShown, 1))
			{
				bReels = false;
				EnterBeat(GetsUp);
			}
		}
		if (Beat() == GetsUp)
		{
			const bool bGetsUp = BeatBegins();
			if (Breast == nullptr) { if (bGetsUp) { SetState(StaysDead); } }
			else
			{
				if (bGetsUp) { Restart(GettingUp); }
				if (KeyBegins(IsUp, OfHisFeet))
				{
					HeadsGoFrom(ReelsNow, Whole);
					bReels = false;
				}
				bOver = AnimationOver();
			}
		}
		MoveBy(GalonMoves);
		return bOver;
	}

	std::unique_ptr<FClassicFoe> MakeClassicGalon(FClassicWorld& World, const FClassicFlags& Flags) { return std::make_unique<FClassicGalon>(World, Flags); }
}
