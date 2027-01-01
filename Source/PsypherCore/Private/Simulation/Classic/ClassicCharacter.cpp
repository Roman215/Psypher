#include "Simulation/Classic/ClassicCharacter.h"

#include "Data/ClassicGrowthData.h"
#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicPhozon.h"
#include "Simulation/Classic/ClassicShots.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace Psypher::Simulation
{
	namespace
	{
		/** The options that change how blows are taken. */
		namespace Option
		{
			/** Who strikes is the one to be thrown from, a little behind them. */
			constexpr int32 FromBehind = 0x1A8;
			/** A player's guard in time takes everything. */
			constexpr int32 WholeGuard = 0x1A9;
			/** Who stands through a blow is struck like any other; a foe that strikes does not stand through them. */
			constexpr int32 NoStandingThrough = 0x1AC, FoesFlinch = 0x1AD;
			/** A longer flash, coloured by what came of the blow; and one of a foe whose blow no guard holds against. */
			constexpr int32 LongFlash = 0x1AE, WarningFlash = 0x1AF;
		}

		constexpr int32 HardestDifficulty = 3;
		constexpr std::array<float, 4> StrengthOfPlayers{1.1f, 1.0f, 1.0f, 1.0f}, StrengthOfFoes{1.0f, 1.0f, 1.2f, 1.5f};
		constexpr float LifeOfFoesWhenEasy = 0.75f, LifeOfAFrog = 0.1f;
		/** Most life by what is worn, a ring of each. */
		constexpr std::array<float, 3> MoreLifeWorn{1.05f, 1.1f, 1.2f};
		/** The degree from which a frog is a small one. */
		constexpr int32 SmallFrom = 2;
		constexpr int32 MostLifeOfPlayers = 9999, MostLifeOfFoes = 999999;

		constexpr float WeaklyStruck = 0.5f, OnGuard = 0.33f, Spread = 0.05f;
		/** How a nature takes cold and fire. */
		constexpr uint8 Weak = 2, Hard = 3;

		constexpr int32 ShockOfOne = 256, ShockFades = 16, MostUnrest = 100, UnrestFadesEvery = 8;
		constexpr int32 DeepestAilment = 3;

		constexpr float TumbleGravity = 0.3f, TumbleMost = 32.0f, Rebound = 0.4f, LeastRebound = 1.0f, TumbleSlows = 0.3f;
		constexpr float MostFrozenPush = 5.0f;
		constexpr float BehindBy = 150.0f;
		/** A shot that strikes so near whoever let it go is a blow of theirs. */
		constexpr float NearOwner = 150.0f;
		/** A draw as a share of the largest. */
		constexpr float OfLargestDraw = 0x1p-30f;
		/** The steps one that is dead still shows before it is gone. */
		constexpr int32 VanishesFor = 0x1F;

		constexpr uint8 ShortFlash = 6, LongerFlash = 30;
		constexpr std::array<uint8, 4> Red{255, 0, 0, 255}, Blue{0, 0, 255, 255}, Green{0, 255, 0, 255}, White{255, 255, 255, 255};

		/** The share of what it was that what a body spans keeps in a step, as it comes to what it is. */
		constexpr float SpanKeeps = 0.8f, SpanGains = 0.2f;
		/** The area is parted into columns so wide; after so many of them the first is meant again. */
		constexpr float ColumnWidth = 600.0f, OfColumn = 0.0016666667f;
		constexpr int32 ColumnsAround = 32;
		/** Past this nothing is in the area. */
		constexpr float NoPlace = -500000.0f;

		/** The drawings of the ailments among the effects. */
		namespace Shows { constexpr int32 Curse = 0x2B, Dizzy = 0x2F, Poison = 0x30, Paralysis = 0x31, Flame = 0x33, FlameSpark = 0x39, Mends = 0x57; }
		/** The steps a body is frozen before the ice is about it, and before it can work itself free. */
		constexpr uint32 IceFrom = 2, WearsFrom = 3;

		namespace SoundOf
		{
			constexpr int32 Guard = 0xF6, Death = 0xF8, Blow = 0xF4;
			/** Of a blow on her while half of every hurt is kept off her. */
			constexpr int32 Hardened = ClassicBlowSound::Hard;
			/** Of the blows by the items they are of, from this one on. */
			constexpr int32 FirstItem = 8;
			constexpr std::array<int16, 27> Items{0xF0, 0xF1, 0xF2, 0xF3, 0xF4, 0xFE, 0xFF, 0xF5, 0xF4, 0xF9, 0x36, 0x37, 0x38, 0xF4,
				0x85, 0x86, 0x10E, 0xFB, 0xC7, 0x98, 0x99, 0x9A, 0xF4, 0x100, 0x101, 0x274, 0x1F6};
		}

		/** What holds cold, fire and the ailments off a nature: fire, cold, poison, frog, curse, and a hold; some take the first two worse. */
		constexpr std::array<std::array<uint8, 6>, 16> Natures{{
			{0, 0, 0, 0, 0, 0}, {1, 1, 1, 1, 1, 1}, {0, 0, 0, 1, 1, 0}, {0, 1, 1, 1, 1, 1}, {3, 2, 1, 1, 1, 1}, {0, 0, 0, 0, 0, 0},
			{3, 2, 0, 0, 0, 0}, {2, 3, 0, 0, 0, 0}, {0, 0, 1, 0, 0, 0}, {1, 1, 1, 0, 0, 0}, {3, 2, 1, 0, 0, 0}, {0, 0, 0, 1, 0, 0},
			{0, 0, 1, 1, 0, 0}, {1, 1, 1, 1, 1, 1}, {2, 0, 1, 1, 1, 1}, {0, 0, 0, 0, 0, 0}}};
		constexpr std::size_t ToFire = 0, ToCold = 1, ToHold = 5;

		int32 ColumnOf(EClassicAilment Which)
		{
			switch (Which)
			{
				case EClassicAilment::Poison: return 2;
				case EClassicAilment::Freeze: return static_cast<int32>(ToCold);
				case EClassicAilment::Flame: return static_cast<int32>(ToFire);
				case EClassicAilment::Frog: return 3;
				case EClassicAilment::Curse: return 4;
				default: return -1;
			}
		}
	}

	FClassicCharacter::FClassicCharacter(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicKind& InKind)
		: FClassicActor(InWorld), Flags(InFlags), Kind(InKind)
	{
		SetLevels(World.Level, World.Level);
	}

	int32 FClassicCharacter::Word(int32 Number) const { return Flags.Word(Number); }
	std::size_t FClassicCharacter::Pick(std::initializer_list<int32> Weights)
	{
		int32 All = 0;
		for (const int32 Each : Weights) { All += Each; }
		if (All == 0) { return 0; }
		int32 Drawn = Draw() % All;
		std::size_t Which = 0;
		for (const int32 Each : Weights)
		{
			if (Drawn < Each) { break; }
			Drawn -= Each;
			++Which;
		}
		return Which;
	}

	float FClassicCharacter::Between(float From, float To)
	{
		return (To - From) * (static_cast<float>(Draw()) * OfLargestDraw) + From;
	}

	int32 FClassicCharacter::Draw() { return World.Random.Next(); }

	void FClassicCharacter::SetTeam(EClassicTeam To)
	{
		GoOverTo(To);
		Reckon();
	}

	void FClassicCharacter::GoOverTo(EClassicTeam To)
	{
		Team = To;
		switch (To)
		{
			case EClassicTeam::Foe: return SetMeets(PlayersBody | AnybodysMark, FoesBody);
			case EClassicTeam::Player: return SetMeets(FoesBody | AnybodysMark, PlayersBody);
			case EClassicTeam::All: return SetMeets(0, AnybodysMark);
			case EClassicTeam::Nobody: return SetMeets(0, 0);
		}
	}

	void FClassicCharacter::TakesAfter(const FClassicCharacter& Whom)
	{
		Levels = Whom.Levels;
		Strength = Whom.Strength;
		LifeMost = Whom.LifeMost;
		LifeLeft = Whom.LifeLeft;
		Shock = Whom.Shock;
		Unrest = Whom.Unrest;
		SteadyFor = Whom.SteadyFor;
		Calm = Whom.Calm;
	}

	void FClassicCharacter::SetLevels(int32 OfLife, int32 OfStrength)
	{
		constexpr int32 Last = static_cast<int32>(std::size(ClassicGrowthData::Life)) - 1;
		Levels = {std::clamp(OfLife, 0, Last), std::clamp(OfStrength, 0, Last)};
		Reckon();
	}

	void FClassicCharacter::Reckon()
	{
		const int32 Hardness = std::clamp(Word(ClassicWord::Difficulty), 0, HardestDifficulty);
		const float Share = static_cast<float>(ClassicGrowthData::Strength[Levels[1]]) / 100.0f;
		Strength = (IsPlayers() ? StrengthOfPlayers : StrengthOfFoes)[static_cast<std::size_t>(Hardness)] * Share;

		const int32 Before = LifeMost;
		int32 Most = TruncateToInt32(static_cast<float>(ClassicGrowthData::Life[Levels[0]]) * static_cast<float>(Kind.Life) / 100.0f) + Fed;
		if (Hardness == HardestDifficulty && this == World.Played) { Most = Kind.Life; }
		for (std::size_t Ring = 0; Ring < MoreLifeWorn.size(); ++Ring)
		{
			if (!IsUnder(ClassicWorn::Life + static_cast<int32>(Ring))) { continue; }
			Most = TruncateToInt32(static_cast<float>(Most) * MoreLifeWorn[Ring]);
			break;
		}
		if (SmallFrom <= Ailment(EClassicAilment::Frog)) { Most = TruncateToInt32(static_cast<float>(Kind.Life) * LifeOfAFrog); }
		Most = std::min(Most, this == World.Played ? MostLifeOfPlayers : MostLifeOfFoes);
		if (Hardness == 0 && this != World.Played) { Most = TruncateToInt32(static_cast<float>(Most) * LifeOfFoesWhenEasy); }
		LifeMost = std::max(Most, 1);
		const float Left = static_cast<float>(LifeLeft) / static_cast<float>(Before) * static_cast<float>(LifeMost) + 0.5f;
		LifeLeft = std::min(TruncateToInt32(Left), LifeMost);
	}

	void FClassicCharacter::Forget(const FClassicCharacter& Gone)
	{
		if (Owner == &Gone) { Owner = nullptr; }
		if (HoldsFast == &Gone) { HoldsFast = nullptr; }
		if (HeldFastBy == &Gone)
		{
			HeldFastBy = nullptr;
			bDrawnByHolder = false;
		}
		std::erase_if(Met, [&Gone](const auto& Each) { return Each.first == &Gone; });
	}

	void FClassicCharacter::ForgetLeft(const FClassicCharacter& Gone)
	{
		const auto Charmed = std::ranges::find_if(CharmsOn, [&Gone](const FClassicCharm* Each) { return Each == &Gone; });
		if (Charmed != CharmsOn.end()) { LoseCharm(**Charmed); }
		if (Striker != &Gone) { return; }
		Striker = nullptr;
		StruckWith = nullptr;
	}

	/** The ice about a body, broken: it throws whom it held a little way up, and is gone. */
	class FClassicCharacter::FBrokenIce final : public FClassicCharacter
	{
	public:
		FBrokenIce(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter& Held) : FClassicCharacter(InWorld, InFlags, {.Life = 100})
		{
			Owner = &Held;
			bNoShadow = true;
		}

	private:
		void Do() override
		{
			static constexpr FClassicSkill Throw{.Ways = FClassicSkill::Throws, .Calm = 10, .Chance = 100.0f, .Push = {0.0f, -10.0f},
				.Throw = {0.0f, -10.0f}, .Number = 3, .More = FClassicSkill::Untold};
			Stance.bUntouched = true;
			Striking = &Throw;
			bGone = true;
			if (Owner == nullptr) { return; }
			Owner->StruckWith = Striking;
			Owner->Struck(this);
		}
	};

	void FClassicCharacter::StrikeWith(const FClassicSkill& Which)
	{
		if (Striking != &Which && this == World.Played) { bWeakly = IsSpentOut(); }
		StrikesWith = &Which;
	}

	void FClassicCharacter::StrikeAtOnce(const FClassicSkill& Which, FClassicCharacter& Whom, bool bTold)
	{
		if (Striking != &Which) { ForgetMet(); }
		Striking = &Which;
		StrikesWith = nullptr;
		if (bTold) { Whom.StruckWith = &Which; }
		Whom.Struck(this);
	}

	void FClassicCharacter::Grip(FClassicCharacter& Whom) { Whom.bGripped = Whom.bHidden = true; }

	void FClassicCharacter::HoldFast(FClassicCharacter& Whom)
	{
		HoldsFast = &Whom;
		Whom.HeldFastBy = this;
	}

	void FClassicCharacter::LetGoFast()
	{
		if (HoldsFast != nullptr && HoldsFast->HeldFastBy == this)
		{
			HoldsFast->HeldFastBy = nullptr;
			HoldsFast->bDrawnByHolder = false;
		}
		HoldsFast = nullptr;
	}

	void FClassicCharacter::IsKeptStill()
	{
		Stop();
		Stance.bHarmless = true;
	}

	bool FClassicCharacter::CanBeHeldFast() const { return Natures[Kind.Nature][ToHold] != 1; }

	void FClassicCharacter::StrikeGripped(const FClassicSkill& Which, FClassicCharacter& Whom)
	{
		Whom.Stance.bUntouched = Whom.Stance.bUnhurt = false;
		Whom.Calm = 0;
		StrikeAtOnce(Which, Whom, false);
		Whom.Stance.bUntouched = Whom.Stance.bUnhurt = true;
	}

	void FClassicCharacter::StrikeNow(const FClassicSkill& Which, FClassicCharacter& Whom)
	{
		Striking = &Which;
		Whom.Struck(this);
	}

	void FClassicCharacter::HoldInHand(FClassicCharacter& Whom, const FClassicSkill* Blow, bool bFirst)
	{
		Whom.Stance.bKeepsLast = true;
		KeepStill(Whom);
		Whom.bHidden = true;
		if (Blow != nullptr)
		{
			Whom.Stance.bUnhurt = false;
			StrikeNow(*Blow, Whom);
		}
		if (!bFirst) { Whom.Stance.bUnhurt = true; }
	}

	FClassicPicture FClassicCharacter::ShownInHand(FClassicCharacter& Whom, float Towards, const std::optional<FPoint>& At, bool bHeld)
	{
		Whom.ShowsFrozen();
		Whom.Face(Towards);
		if (At) { Whom.Place = *At; }
		const bool bWasHidden = std::exchange(Whom.bHidden, false);
		Whom.Show(bHeld);
		Whom.bHidden = bWasHidden;
		FClassicPicture Shows = Whom.Picture;
		Whom.Picture.bShown = false;
		return Shows;
	}

	bool FClassicCharacter::MeetsBody(FClassicCharacter& Whom)
	{
		if (0 < Whom.Calm || Whom.IsUnstruck() || Whom.IsDead() || Whom.bStaysHeld || Whom.bGripped || Whom.bHidden) { return false; }
		const auto Next = [](const FSprite& Of, uint32 Kind, std::size_t From)
		{
			const std::size_t Used = std::min<std::size_t>(Of.BoxesUsed, Of.Boxes.size());
			while (From < Used && (Of.Boxes[From].Box.Kind != Kind || Of.Tracks.size() <= Of.Boxes[From].Track)) { ++From; }
			return From < Used ? std::optional(From) : std::nullopt;
		};
		const auto Laid = [](const FSprite& Of, std::size_t Index) { return FClassicOutline::Of(Of.Boxes[Index], Of.Tracks[Of.Boxes[Index].Track].World); };
		const std::optional<std::size_t> Strikes = Next(Picture.Sprite, ClassicBox::Blow, 0);
		if (!Strikes) { return false; }
		const FClassicOutline Blow = Laid(Picture.Sprite, *Strikes);
		const FSprite& Its = Whom.Picture.Sprite;
		for (std::optional<std::size_t> Each = Next(Its, ClassicBox::Body, 0); Each; Each = Next(Its, ClassicBox::Body, *Each + 1))
		{
			if (Blow.Meets(Laid(Its, *Each))) { return true; }
		}
		return false;
	}

	void FClassicCharacter::LetGo(FClassicCharacter& Whom, const FPoint& At, float Towards)
	{
		Whom.Place = At;
		Whom.bGripped = Whom.bHidden = false;
		Whom.IsLetGo(Towards);
		Whom.Calm = 0;
	}

	void FClassicCharacter::TakeUpBlow(bool bHeld, bool bLeftOut)
	{
		if (!bHeld && !bLeftOut && !bGripped)
		{
			if (Striking != StrikesWith) { ForgetMet(); }
			Striking = StrikesWith;
			StrikesWith = nullptr;
		}
		if (0 < Halt && !bLeftOut) { --Halt; }
		if (IsPlayers() && 1 < Halt) { World.Halt(); }
	}

	void FClassicCharacter::Ask() { Stance = {}; }

	int32 FClassicCharacter::PictureSteps()
	{
		if (bDrawnByHolder) { return 0; }
		// Paralysed, only half a step goes by in every second one.
		const bool bHalf = Ailment(EClassicAilment::Paralysis) != 0 && (World.Frame & 1) == 0;
		PictureAhead += bHalf ? 0.5f : DrawnFast;
		const int32 Whole = TruncateToInt32(PictureAhead);
		PictureAhead -= static_cast<float>(Whole);
		return Whole;
	}

	bool FClassicCharacter::IsStill() const { return FClassicActor::IsStill() || (Ailment(EClassicAilment::Paralysis) != 0 && (World.Frame & 1) == 0); }

	void FClassicCharacter::Act()
	{
		if (State() == Vanishes) { Vanish(); }
		else if (State() == StaysDead) { LieDead(); }
		else if (Ailment(EClassicAilment::Freeze) != 0) { Frozen(); }
		else { Do(); }
	}

	void FClassicCharacter::Leave(int32 Phozons, int32 AtOnce)
	{
		Leaves = {Phozons, AtOnce};
		if (StaysWhenDead()) { LetPhozonsGo(); }
		SetState(StaysWhenDead() ? StaysDead : Vanishes);
	}

	void FClassicCharacter::LeaveAtOnce(int32 Phozons, int32 AtOnce)
	{
		Leaves = {Phozons, AtOnce};
		LetPhozonsGo();
		if (StaysWhenDead()) { SetState(StaysDead); }
		else { bGone = true; }
	}

	void FClassicCharacter::Vanish()
	{
		if (Part() == 0) { Next(); }
		Stance.bUntouched = true;
		bHidden = (Steps() & 2) != 0;
		if (Steps() < VanishesFor) { return; }
		bGone = true;
		LeaveSomething();
		LetPhozonsGo();
	}

	void FClassicCharacter::LieDead()
	{
		constexpr float Gravity = 0.7f, MostFall = 32.0f, Slows = 1.0f;
		Stance.bPassesThrough = true;
		if (Begins()) { LifeLeft = 0; }
		Slow(Slows);
		Fall(Gravity, MostFall);
	}

	void FClassicCharacter::LeaveSomething()
	{
		struct FRow { int32 From, Times; };
		static constexpr std::array<FRow, 5> MoreTries{{{100, 12}, {80, 10}, {60, 7}, {40, 5}, {20, 2}}};
		if (bHasLeft || IsChest()) { return; }
		constexpr int32 TriesCharmed = 10;
		int32 Tries = (Draw() & (Word(ClassicWord::Difficulty) == 0 ? 1 : 0)) + 1;
		if (World.Played != nullptr && World.Played->IsUnder(ClassicCharm::LeavesMore)) { Tries = std::max(Tries, TriesCharmed); }
		if (World.Played != nullptr && World.Played->IsUnder(ClassicWorn::LeavesMore)) { Tries *= 2; }
		const int32 Row = World.Fight != nullptr ? World.Fight->Chain() : 0;
		if (const auto More = std::ranges::find_if(MoreTries, [Row](const FRow& Each) { return Each.From <= Row; }); More != MoreTries.end()) { Tries *= More->Times; }
		const FClassicLeavings* What = Leavings();
		float Reach = 0.0f;
		if (What != nullptr)
		{
			for (const FClassicLeavings::FEntry& Each : What->Entries) { Reach += Each.Chance; }
		}
		for (; What != nullptr && 0 < Tries; --Tries)
		{
			float Drawn = RatedDraw(static_cast<float>((World.Luck.Next() + World.Frame) & 0xFFFF) * 100.0f / 65535.0f, Reach,
				World.Mends.Rewards.Of(EReward::Drops));
			for (const FClassicLeavings::FEntry& Each : What->Entries)
			{
				if (Drawn < Each.Chance)
				{
					if (Each.Item == 0) { return; }
					FClassicChest::Come(World, Flags, *this).Hold(Each.Item, 1, Each.Degree);
					bHasLeft = true;
					return;
				}
				Drawn -= Each.Chance;
			}
		}
	}

	void FClassicCharacter::LetPhozonsGo() { LetPhozonsGo(Leaves[0], Leaves[1], Place); }

	void FClassicCharacter::LetPhozonsGo(int32 All, int32 Sure, const FPoint& From)
	{
		constexpr float Apart = 10.0f, Over = 50.0f, Rises = -2.0f;
		if (All == 0 && Sure == 0) { return; }
		if (Word(ClassicWord::Difficulty) == 0 && !LessonsGiven())
		{
			++All;
			Sure = std::max(Sure, 1);
		}
		Sure = std::min(All, Sure);
		const auto OfLuck = [this](int32 Span) { return static_cast<int32>(World.Luck.Next() % static_cast<uint32>(Span)); };
		for (int32 Left = Sure + OfLuck(All + 1 - Sure); 0 < Left; --Left)
		{
			FClassicPhozon* Phozon = FClassicPhozon::Come(World, Flags, FClassicPhozon::EOf::Fight, Parent);
			if (Phozon == nullptr) { continue; }
			Phozon->Place[0] = static_cast<float>(OfLuck(4)) * Apart + From[0];
			Phozon->Place[1] = From[1] - static_cast<float>(OfLuck(4)) * Apart - Over;
			Phozon->Speed = {static_cast<float>((Draw() & 7) - 4), Rises};
		}
	}

	void FClassicCharacter::Calms()
	{
		if (Striking == nullptr) { ForgetMet(); }
		if (0 < Calm) { --Calm; }
		if (0 < Shock) { Shock -= ShockFades; }
		if (0 < SteadyFor)
		{
			if (--SteadyFor < 1) { bSteady = false; }
		}
		else if (World.Frame % UnrestFadesEvery == 0 && 0 < Unrest) { --Unrest; }
	}

	void FClassicCharacter::Move()
	{
		Calms();
		FClassicActor::Move();
		const FSprite& Sprite = Picture.Sprite;
		const std::size_t Used = std::min<std::size_t>(Sprite.BoxesUsed, Sprite.Boxes.size());
		bHasBody = false;
		float Top = Boundless, Bottom = -Boundless;
		for (const FSpriteBoxResult& Box : std::span(Sprite.Boxes).first(Used))
		{
			if (Box.Box.Kind != ClassicBox::Body) { continue; }
			bHasBody = true;
			for (const FSpritePoint& Corner : Box.Corners)
			{
				Top = std::min(Top, Corner.Y);
				Bottom = std::max(Bottom, Corner.Y);
			}
		}
		BodyHeight = Bottom - Top;
	}

	void FClassicCharacter::AnimationSet()
	{
		PictureAhead = 0.0f;
		const FSprite& Sprite = Picture.Sprite;
		SetFrom = Sprite.TimeSinceSet;
		std::array<float, 4> Spans{Boundless, Boundless, -Boundless, -Boundless};
		bool bAny = false;
		for (std::size_t Index = 0; Index < Sprite.BoxesUsed && Index < Sprite.Boxes.size(); ++Index)
		{
			const FSpriteBoxResult& Box = Sprite.Boxes[Index];
			if ((Box.Box.Kind & ClassicBox::Body) == 0 || Sprite.Tracks.size() <= Box.Track) { continue; }
			bAny = true;
			const auto& M = Sprite.Tracks[Box.Track].World.Rows;
			for (const FSpritePoint& Corner : Box.Corners)
			{
				const FPoint At{Corner.X * M[0][0] + Corner.Y * M[1][0], Corner.X * M[0][1] + Corner.Y * M[1][1]};
				for (std::size_t Axis = 0; Axis < 2; ++Axis)
				{
					Spans[Axis] = std::min(Spans[Axis], At[Axis]);
					Spans[Axis + 2] = std::max(Spans[Axis + 2], At[Axis]);
				}
			}
		}
		if (bAny)
		{
			SpanNow = Spans;
			if (!bPushes) { SpanEased = SpanNow; }
		}
		bPushes = bAny;
	}

	void FClassicCharacter::PushApart(std::span<FClassicCharacter* const> InColumns)
	{
		const auto Pushes = [](const FClassicCharacter& Each) 
		{
			return Each.Striking != nullptr && Each.bPushes && !Each.bOfNoKind && !Each.bGone && !Each.Stance.bUntouched && !Each.Stance.bPassesThrough;
		};
		if (!Pushes(*this) || Team == EClassicTeam::Nobody || Team == EClassicTeam::All) { return; }
		for (std::size_t Index = 0; Index < SpanEased.size(); ++Index) { SpanEased[Index] = SpanEased[Index] * SpanKeeps + SpanNow[Index] * SpanGains; }
		float Left = SpanEased[0] + Place[0], Right = Place[0] + SpanEased[2], Top = SpanEased[1] + Place[1], Bottom = Place[1] + SpanEased[3];
		// Two that share several columns are pushed once for each.
		const int32 Last = TruncateToInt32(Right * OfColumn + 1.0f);
		for (int32 Column = TruncateToInt32(Left * OfColumn - 1.0f); Column <= Last; ++Column)
		{
			for (FClassicCharacter* const Other : InColumns)
			{
				if (Other == this || !Other->IsInColumn(Column) || !Pushes(*Other)) { continue; }
				if (Other->Team == EClassicTeam::Nobody || Other->Team == EClassicTeam::All || Other->Team == Team) { continue; }
				const float Its = Other->Place[0], ItsLeft = Its + Other->SpanEased[0], ItsRight = Its + Other->SpanEased[2];
				if (Right < ItsLeft || Bottom < Other->Place[1] + Other->SpanEased[1] || ItsRight < Left || Other->Place[1] + Other->SpanEased[3] < Top) { continue; }
				if (Left <= NoPlace || ItsLeft <= NoPlace) { continue; }
				const float Over = Place[0] <= Other->LastPlace[0] ? ItsLeft - Right : ItsRight - Left;
				if (!Stance.bHeavy && !Other->Stance.bHeavy)
				{
					Place[0] = Over * 0.5f + Place[0];
					Other->Place[0] -= Over * 0.5f;
				}
				else if (Over != 0.0f && Stance.bHeavy != Other->Stance.bHeavy)
				{
					FClassicCharacter& Lighter = Stance.bHeavy ? *Other : *this;
					Lighter.Place[0] += Stance.bHeavy ? -Over : Over;
					Lighter.Speed[0] = 0.0f;
				}
				Left = Place[0] + SpanEased[0];
				Right = Place[0] + SpanEased[2];
				Top = Place[1] + SpanEased[1];
				Bottom = Place[1] + SpanEased[3];
			}
		}
	}

	void FClassicCharacter::FindColumns()
	{
		if (Picture.Sprite.Set == nullptr) { return; }
		std::array<float, 4> Extent{};
		Picture.Sprite.MeasureBounds(Extent);
		const float At = static_cast<float>(TruncateToInt32(World.Within(Place[0]))), Before = Place[0] < 0.0f ? World.Width : 0.0f;
		const int32 Left = TruncateToInt32((Before + (At + Extent[0])) / ColumnWidth), Right = TruncateToInt32((Before + (At + Extent[2])) / ColumnWidth);
		const std::array<int32, 2> Now{std::min(Left, Right), std::max(Left, Right)};
		if (Now == Columns) { return; }
		Columns = Now;
		ColumnsSince = World.EntersColumns();
	}

	bool FClassicCharacter::IsInColumn(int32 Column) const
	{
		return ((Column - Columns[0]) & (ColumnsAround - 1)) <= Columns[1] - Columns[0];
	}

	void FClassicCharacter::Prepare(bool)
	{
		// One held fast is where its holder is, drawn with it, and frozen to look at.
		if (HeldFastBy != nullptr)
		{
			ShowsFrozen();
			Place = HeldFastBy->Place;
			FClassicActor::Rest();
		}
		if (Word(Option::WarningFlash) != 0 && Striking != nullptr && (Striking->Ways & FClassicSkill::BreaksGuards) != 0 && this != World.Played && !IsFlashing())
		{
			Flash(LongerFlash, White);
		}
		const bool bLong = Word(Option::LongFlash) != 0;
		if (bLong && (bMetNow || bMended)) { Flash(LongerFlash, bMetOnGuard ? Blue : bMetNow ? Red : Green); }
		else if (bMetNow) { Flash(ShortFlash, White); }
	}

	void FClassicCharacter::AfterShown()
	{
		// Its holder's drawing of it leaves it at the whole numbers of its place.
		if (HeldFastBy != nullptr) { Place = {std::trunc(Place[0]), std::trunc(Place[1])}; }
	}

	void FClassicCharacter::TumblesAbout()
	{
		Stance.bHarmless = true;
		const float Down = std::fabs(Speed[1]);
		if (Fall(TumbleGravity, TumbleMost) && LeastRebound <= Down * Rebound) { Lift(-(Down * Rebound), TumbleMost); }
		if (Landed()) { Slow(TumbleSlows); }
	}

	float FClassicCharacter::SideOf(float X, float Off) const
	{
		X += Off;
		if (World.bGoesRound)
		{
			const float Half = World.Width * 0.5f;
			if (X < Place[0] - Half) { X += World.Width; }
			else if (Place[0] + Half < X) { X -= World.Width; }
		}
		return Place[0] < X ? 1.0f : -1.0f;
	}

	void FClassicCharacter::LayBoxes()
	{
		bOverTheEnd = false;
		FindColumns();
		if (bGone || bHidden || Stance.bUntouched || Picture.Sprite.Set == nullptr) { return; }
		constexpr uint32 Floors = ClassicBox::Solid | ClassicBox::Platform;
		const bool bDead = IsDead();
		const FSprite& Sprite = Picture.Sprite;
		for (std::size_t Index = 0; Index < Sprite.BoxesUsed && Index < Sprite.Boxes.size(); ++Index)
		{
			const FSpriteBoxResult& Box = Sprite.Boxes[Index];
			// Of the dead, others stand on what they stood on.
			const uint32 Left = Stance.bStrikesDead ? Floors | ClassicBox::Blow : Floors;
			if (Sprite.Tracks.size() <= Box.Track || (bDead && (Box.Box.Kind & Left) == 0)) { continue; }
			const bool bHolds = (Box.Box.Kind & (Floors | ClassicBox::Wall)) != 0;
			if (bHolds && Stance.bLaysNoFloors) { continue; }
			FClassicStrikes& Among = bHolds ? World.Solids : World.Strikes;
			FClassicOutline Quad = FClassicOutline::Of(Box, Sprite.Tracks[Box.Track].World);
			const auto Within = std::ranges::count_if(Quad.Corners, [this](const FPoint& Corner) { return 0.0f <= Corner[0] && Corner[0] < World.Width; });
			if ((Box.Box.Kind == ClassicBox::Blow && Stance.bHarmless) || (Box.Box.Kind == ClassicBox::Body && Stance.bUnhurt)) { continue; }
			// The dead give what they lay no lines of its own, but for what is laid beyond the end.
			const uint32 Line = static_cast<uint32>(Animation()) << 16 | static_cast<uint32>(Index + 1);
			Among.Lay(Quad, *this, Box.Box.Kind, bDead ? std::nullopt : std::optional(Line));
			// One that lies over the area's end is found beyond the other as well.
			if (Within == 0 || Within == 4) { continue; }
			Quad.Move(World.Width * 0.5f <= Place[0] ? -World.Width : World.Width);
			bOverTheEnd = bOverTheEnd || Box.Box.Kind == ClassicBox::Blow;
			Among.Lay(Quad, *this, Box.Box.Kind, bDead ? static_cast<uint32>(Index * 4) : Line);
		}
	}

	void FClassicCharacter::ComeOutOfWalls()
	{
		bPutOut = false;
		if (this != World.Played || bFloats || bHidden || !IsHeldBySolids()) { return; }
		const FSprite& Sprite = Picture.Sprite;
		std::optional<std::array<float, 4>> Spans;
		for (std::size_t Index = 0; Index < Sprite.BoxesUsed && Index < Sprite.Boxes.size(); ++Index)
		{
			const FSpriteBoxResult& Box = Sprite.Boxes[Index];
			if (Box.Box.Kind != ClassicBox::Body || Sprite.Tracks.size() <= Box.Track) { continue; }
			const std::array<float, 4> Its = FClassicOutline::Of(Box, Sprite.Tracks[Box.Track].World).Span;
			if (!Spans) { Spans = Its; }
			for (std::size_t Axis = 0; Axis < 2; ++Axis)
			{
				(*Spans)[Axis] = std::min((*Spans)[Axis], Its[Axis]);
				(*Spans)[Axis + 2] = std::max((*Spans)[Axis + 2], Its[Axis + 2]);
			}
		}
		const std::optional<float> X = Spans ? World.Solids.Outside(*Spans, Place[0], ClassicBox::Solid | ClassicBox::Wall, this) : std::nullopt;
		if (!X) { return; }
		World.PushView(*X - Place[0]);
		Place[0] = *X;
		bPutOut = true;
	}

	void FClassicCharacter::SetIcon(const FClassicIconFiles& Files) { Sign = {World.FindArt(Files.Art), Files.Down}; }

	bool FClassicCharacter::ShowsLife() const
	{
		return !bHidesLife && Kind.Nature != NatureOfThings && 1 < LifeMost && !IsDead();
	}

	void FClassicCharacter::MeetBlows()
	{
		if (bStaysHeld) { return; }
		bMetNow = bMetOnGuard = bMetByLuck = false;
		if (!std::exchange(bLetPass, false) && !Stance.bUntouched && (!IsDead() || bGoesOnDead) && !bGone && Calm == 0) { FindBlows(); }
		if (Striker == nullptr || !bMetNow || Calm != 0 || bGone) { return; }
		FClassicCharacter& By = *Striker;
		if (Ailment(EClassicAilment::Frog) == 0) { Struck(&By); }
		else { StruckAsFrog(&By); }
		By.HasMet(*this);
		if (By.Striking == nullptr) { return; }
		int32 Sound = Kind.SoundStruck;
		if (Sound == 0)
		{
			const int32 Item = World.DrawNumber(*By.Striking) - SoundOf::FirstItem;
			const bool bItsOwn = 0 <= Item && Item < static_cast<int32>(SoundOf::Items.size());
			Sound = bItsOwn ? SoundOf::Items[static_cast<std::size_t>(Item)] : SoundOf::Blow;
		}
		if (this == World.Played && IsUnder(ClassicCharm::HalvesHurt)) { Sound = SoundOf::Hardened; }
		else if (bGuards) { Sound = SoundOf::Guard; }
		Sound = HeardAsStruck(Sound);
		if (Sound != ClassicBlowSound::None) { By.Sounds(Sound); }
	}

	void FClassicCharacter::CountAsMet(const FClassicCharacter& Whom)
	{
		if (Striking == nullptr) { return; }
		std::erase_if(Met, [&Whom](const auto& Each) { return Each.first == &Whom; });
		Met.emplace_back(&Whom, Striking);
	}

	void FClassicCharacter::FindBlows()
	{
		if (bHidden || Stance.bUnhurt) { return; }
		// Her ring guards one blow in four, drawn in each step whatever comes.
		if (IsPlayers() && IsUnder(ClassicWorn::Guards) && (Draw() & 0xC0) < 0x40) { bGuards = true; }
		const FSprite& Sprite = Picture.Sprite;
		for (std::size_t Index = 0; Index < Sprite.BoxesUsed && Index < Sprite.Boxes.size(); ++Index)
		{
			const FSpriteBoxResult& Box = Sprite.Boxes[Index];
			if (Box.Box.Kind != ClassicBox::Body || Sprite.Tracks.size() <= Box.Track) { continue; }
			const auto Strikes = [this](const FClassicCharacter& Other)
			{
				return &Other != this && !Other.bMetNow && (Other.StrikesWhom & StruckAs) != 0;
			};
			const FClassicStrikes::FLaid* Blow = World.Strikes.Find(FClassicOutline::Of(Box, Sprite.Tracks[Box.Track].World), ClassicBox::Blow, Strikes);
			if (Blow == nullptr) { continue; }
			FClassicCharacter& By = *Blow->Of;
			const FClassicSkill* With = By.Striking;
			if (With != nullptr && std::ranges::find(By.Met, std::pair(static_cast<const FClassicCharacter*>(this), With)) != By.Met.end()) { continue; }

			Striker = &By;
			StruckWith = With;
			if (With != nullptr)
			{
				if ((With->Ways & FClassicSkill::StrikesOnce) != 0)
				{
					std::erase_if(By.Met, [this](const auto& Each) { return Each.first == this; });
					By.Met.emplace_back(this, With);
				}
				if (Calm < 1 && (IsPlayers() || By.IsPlayers()))
				{
					const int32 Stops = std::min<int32>(With->Halt, Kind.Halt);
					if (!Stance.bNeverHalts)
					{
						Halt = Stops;
						if (By.IsPlayers()) { World.Halt(); }
						if (By.Halt == 0) { By.Halt = Stops; }
					}
				}
				bMetByLuck = bMetByLuck || By.IsUnder(ClassicCharm::Luck);
				if (bGuards && !Stance.bGuardGiven && ((With->Ways & FClassicSkill::BreaksGuards) != 0 || By.IsUnder(ClassicCharm::Luck))) { bGuards = false; }
			}
			const bool bOnGuard = bGuards && !Stance.bGuardGiven;
			if (bOnGuard) { By.bHitGuard = true; }
			else
			{
				By.bHit = true;
				if (With != nullptr && (With->More & FClassicSkill::ShakesView) != 0 && World.Fight != nullptr) { World.Fight->ShakeView(); }
			}
			if (!Stance.bUnmarked) { MarkBlow(*Blow, By, bOnGuard); }
			bMetOnGuard = bOnGuard;
			bMetNow = true;
		}
	}

	void FClassicCharacter::MarkBlow(const FClassicStrikes::FLaid& Blow, const FClassicCharacter& By, bool bOnGuard)
	{
		std::array<float, 4> Span{};
		Picture.Sprite.MeasureBounds(Span);
		const std::array<float, 4>& Its = Blow.Box.Span;
		const float Left = std::max(Span[0] + Place[0], Its[0]), Right = std::min(Span[2] + Place[0], Its[2]);
		const float Top = std::max(Span[1] + Place[1], Its[1]), Bottom = std::min(Span[3] + Place[1], Its[3]);
		const float Half = (Bottom - Top) * 0.5f;
		const float X = static_cast<float>(Draw() & 7) * (Right - Left) / 7.0f + Left;
		const float Y = static_cast<float>(Draw() & 7) * Half / 7.0f + Top;
		if (FClassicEffect* Mark = World.MarkBlow(bOnGuard ? EClassicMark::Guard : EClassicMark::Hit))
		{
			Mark->bMirrored = Place[0] < By.Place[0];
			Mark->Place = {X, Y};
			Mark->Turn = static_cast<float>(Draw() & 15) * (std::numbers::pi_v<float> / 4.0f) * 0.0625f;
			if (Y < Half * 0.5f + Top) { Mark->Turn = -Mark->Turn; }
		}
		if (&By != World.Played || By.Striking == nullptr || By.IsSpentOut() || World.Spark) { return; }
		const uint16 Number = World.NumberOf(*By.Striking);
		if (Number != 1 && Number != 2 && (Number < 0x12 || 0x15 < Number)) { return; }
		World.Spark.emplace().Place = {X, Y};
		World.Spark->bRed = By.Kind.bRedStone;
	}

	int32 FClassicCharacter::Damage(const FClassicCharacter& By, const FClassicSkill& With)
	{
		/** How much stronger each ring of strength makes who wears it, the first of them worn; and the most her life lost does. */
		static constexpr std::array<float, 4> StrongerBy{1.05f, 1.1f, 1.2f, 1.3f};
		constexpr float MostRage = 1.5f, StrongerByLuck = 3.0f;
		if (const std::optional<int32> Its = LosesBy(With)) { return *Its; }
		float Share = By.bWeakly ? WeaklyStruck : 1.0f;
		if (bGuards) { Share = this == World.Played && Word(Option::WholeGuard) != 0 ? 0.0f : Share * OnGuard; }
		float Strong = By.Strength;
		std::size_t Ring = 0;
		while (Ring < StrongerBy.size() && !By.IsUnder(ClassicWorn::Strength + static_cast<int32>(Ring))) { ++Ring; }
		if (Ring < StrongerBy.size()) { Strong *= StrongerBy[Ring]; }
		else if (By.IsUnder(ClassicWorn::Rages))
		{
			const float Gone = static_cast<float>(By.LifeMost - By.LifeLeft) / static_cast<float>(By.LifeMost);
			Strong *= std::min(MostRage, Gone * Gone + 1.0f);
		}
		if (By.IsUnder(ClassicCharm::Luck)) { Strong *= StrongerByLuck; }
		const float Whole = static_cast<float>(TruncateToInt32(Strong * (static_cast<float>(With.Rate) * Share)));
		int32 Comes = TruncateToInt32(static_cast<float>(Draw() & 0xFF) * (Whole * Spread) / 255.0f + Whole);
		if (FeelsLittleOf(With)) { Comes = 1; }
		const std::array<uint8, 6>& Nature = Natures[Kind.Nature];
		const auto Tries = [&With](EClassicAilment Which) { return With.Ailments >> (Which == EClassicAilment::Freeze ? 0 : 4) & 3; };
		if (Tries(EClassicAilment::Freeze) != 0)
		{
			if (Nature[ToCold] == Hard) { Comes = TruncateToInt32(static_cast<float>(Comes) * 0.5f); }
			else if (Nature[ToCold] == Weak) { Comes *= 2; }
		}
		if (Tries(EClassicAilment::Flame) != 0)
		{
			if (Nature[ToFire] == Hard) { Comes = TruncateToInt32(static_cast<float>(Comes) * 0.5f); }
			else if (Nature[ToFire] == Weak) { Comes = TruncateToInt32(static_cast<float>(Comes) * 1.5f); }
		}
		const FClassicCharacter* const For = By.StrikesFor();
		const FClassicCharacter& Dealer = For != nullptr ? *For : By;
		if (Dealer.IsUnder(ClassicCharm::Doubles)) { Comes *= 2; }
		if (IsUnder(ClassicCharm::HalvesHurt)) { Comes = TruncateToInt32(static_cast<float>(Comes) * 0.5f); }
		if (Dealer.IsUnder(ClassicCharm::LastBlow)) { Comes = Dealer.LifeLeft * 5 - 5; }
		if (Stance.bTakesNone) { return 0; }
		return Stance.bKeepsLast ? std::min(Comes, LifeLeft - 1) : Comes;
	}

	void FClassicCharacter::TryAilments(const FClassicSkill& With)
	{
		static constexpr std::pair<EClassicAilment, int32> Order[] = {{EClassicAilment::Poison, 2}, {EClassicAilment::Freeze, 0},
			{EClassicAilment::Flame, 4}, {EClassicAilment::Frog, 6}, {EClassicAilment::Dizzy, 8}, {EClassicAilment::Curse, 10}};
		for (const auto& [Which, Shift] : Order)
		{
			const int32 Tries = static_cast<int32>(With.Ailments >> Shift & 3);
			for (int32 Try = 0; Try < Tries; ++Try)
			{
				const int32 Now = Ailment(Which);
				float Chance = Tries <= Now ? With.Chance * 0.5f : With.Chance;
				if (Now == 1) { Chance *= 0.75f; }
				else if (Now == 2) { Chance *= 0.5f; }
				if (static_cast<float>(Draw() % 100) < Chance) { Worsen(Which, 1); }
			}
		}
	}

	void FClassicCharacter::Worsen(EClassicAilment Which, int32 By)
	{
		const auto Undoes = [this, By](EClassicAilment Other) -> int32
		{
			const int32 Had = Ailment(Other);
			if (Had == 0) { return By; }
			Worsen(Other, -By);
			return std::max(By - Had, 0);
		};
		int32 Left = By;
		if (0 < By)
		{
			if (Which == EClassicAilment::Flame) { Left = Undoes(EClassicAilment::Freeze); }
			else if (Which == EClassicAilment::Freeze) { Left = Undoes(EClassicAilment::Flame); }
			if (Left == 0) { return; }
		}
		SetAilment(Which, Ailment(Which) + Left);
	}

	bool FClassicCharacter::NatureMinds(EClassicAilment Which) const
	{
		const int32 Column = ColumnOf(Which);
		return 0 <= Column && Natures[Kind.Nature][static_cast<std::size_t>(Column)] != 0;
	}

	FClassicCharm* FClassicCharacter::CharmOf(int32 Number) const
	{
		const auto Found = std::ranges::find_if(CharmsOn, [Number](const FClassicCharm* Each) { return Each->Number() == Number; });
		return Found != CharmsOn.end() ? *Found : nullptr;
	}

	void FClassicCharacter::TakeCharm(FClassicCharm& Charm)
	{
		if (FClassicCharm* Before = CharmOf(Charm.Number()))
		{
			Before->bGone = true;
			LoseCharm(*Before);
		}
		CharmsOn.push_back(&Charm);
		Charms |= uint64{1} << Charm.Number();
	}

	void FClassicCharacter::LoseCharm(const FClassicCharm& Charm)
	{
		const auto Found = std::ranges::find(CharmsOn, &Charm);
		if (Found == CharmsOn.end()) { return; }
		CharmsOn.erase(Found);
		Charms &= ~(uint64{1} << Charm.Number());
	}

	void FClassicCharacter::EndCharms(int32 Number)
	{
		for (FClassicCharm* Charm : std::vector(CharmsOn))
		{
			if (Charm->Number() != Number) { continue; }
			Charm->WearsOff();
			LoseCharm(*Charm);
		}
	}

	FClassicCharm* FClassicCharacter::WornSign() const
	{
		const auto Found = std::ranges::find_if(CharmsOn, [](const FClassicCharm* Each) { return Each->IsWorn(); });
		return Found == CharmsOn.end() ? nullptr : *Found;
	}

	bool FClassicCharacter::IsLetAlone() const { return bHidden || bUndrawn || IsOutOfSight() || (bBlinks && (World.Frame & 1) != 0); }

	void FClassicCharacter::SetAilment(EClassicAilment Which, int32 To)
	{
		FAil& Ail = Ailing[static_cast<std::size_t>(Which)];
		const int32 Was = Ail.Degree;
		// Nothing ails her any more while the lessons are given, nor while a charm has her unseen.
		if (Was <= To && (LessonsGiven() || (this == World.Played && IsUnder(ClassicCharm::Unseen)))) { return; }
		if (Was < To)
		{
			if (Stance.bNeverAils) { return; }
			const int32 Column = ColumnOf(Which);
			if ((0 <= Column && Natures[Kind.Nature][static_cast<std::size_t>(Column)] - 1u < 3u) || (IsPlayers() && Wards(Which)))
			{
				Resists(Which);
				return;
			}
		}
		Ail.Degree = static_cast<uint8>(std::clamp(To, 0, DeepestAilment));
		if (Ail.Degree == Was) { return; }
		if (Which == EClassicAilment::Frog && (Was < SmallFrom) != (Ail.Degree < SmallFrom))
		{
			// What is more than so small a body holds is lost, not kept as a share of it.
			const bool bSmall = SmallFrom <= Ail.Degree;
			LifeMost = std::max(bSmall ? TruncateToInt32(static_cast<float>(Kind.Life) * LifeOfAFrog) : Kind.Life, 1);
			LifeLeft = std::min(LifeLeft, LifeMost);
			if (!bSmall) { Reckon(); }
		}
		if (World.Fight != nullptr) { World.Fight->Ailed(*this, Which, Ail.Degree, Was); }
		if (Ail.Degree == 0)
		{
			Ail.Left = 1.0f;
			Ail.bLast = true;
			AilmentEnds(Which);
			if (Which == EClassicAilment::Freeze) { World.AddTo(*this, std::make_unique<FBrokenIce>(World, Flags, *this)); }
		}
		else if (Was == 0)
		{
			Ail = {.Degree = Ail.Degree};
			AilmentBegins(Which);
		}
	}

	void FClassicCharacter::MakeWell()
	{
		LifeLeft = LifeMost;
		Cure();
	}

	void FClassicCharacter::Cure()
	{
		for (std::size_t Which = 0; Which < Ailing.size(); ++Which) { SetAilment(static_cast<EClassicAilment>(Which), 0); }
	}

	bool FClassicCharacter::Wards(EClassicAilment Which) const
	{
		/** The frames of every 256 in which the ring that keeps all off does. */
		constexpr uint32 Phase = 0xC0;
		if (IsUnder(ClassicWorn::WardsAny) && (World.Frame & Phase) == 0) { return true; }
		switch (Which)
		{
		case EClassicAilment::Poison: return IsUnder(ClassicWorn::WardsPoison) || IsUnder(ClassicCharm::WardsPoison);
		case EClassicAilment::Freeze: return IsUnder(ClassicWorn::WardsIce);
		case EClassicAilment::Flame: return IsUnder(ClassicWorn::WardsFire);
		case EClassicAilment::Frog: return IsUnder(ClassicWorn::WardsFrog) || IsUnder(ClassicCharm::WardsFrog);
		default: return false;
		}
	}

	void FClassicCharacter::Resists(EClassicAilment Which)
	{
		if (TellsResisting() && World.Fight != nullptr) { World.Fight->Resisted(*this, Which); }
	}

	void FClassicCharacter::Mend(int32 Amount, bool bGlows)
	{
		constexpr float Least = 0.8f, AndSoMuch = 0.1f, Degree = 0.017453292f;
		constexpr uint8 LayerOver = 7;
		if (LifeMost <= LifeLeft) { return; }
		const int32 Before = LifeLeft;
		LifeLeft = std::min(Amount + LifeLeft, LifeMost);
		bMended = true;
		if (World.Fight != nullptr) { World.Fight->Mended(*this, LifeLeft - Before); }
		if (LifeLeft <= Before || !bGlows) { return; }
		FClassicEffect Glow = World.EffectOf(Shows::Mends);
		Glow.Of = Glow.With = this;
		Glow.Off = {0.0f, BodyHeight * -0.5f};
		Glow.Picture.Sprite.DisplayList = static_cast<uint8>(World.GroundLayer + LayerOver);
		Glow.Larger = static_cast<float>(Draw() % 4) * AndSoMuch + Least;
		Glow.TurnedMore = static_cast<float>(Draw() % 11 * 5 - 25) * Degree;
		Glow.bMirrored = (Draw() & 1) != 0;
		World.Effects.push_back(std::move(Glow));
	}

	bool FClassicCharacter::Wilts()
	{
		const FClassicItem* Item = AsItem();
		return (Item == nullptr || !Item->MayBeTaken()) && Kind.Nature != NatureOfThings;
	}

	void FClassicCharacter::Wilt()
	{
		constexpr int32 PhozonsLost = 2;
		if (0 < LifeLeft)
		{
			const int32 Lost = std::max(TruncateToInt32(static_cast<float>(LifeLeft) * 0.01f), 0);
			if (World.Fight != nullptr) { World.Fight->Harmed(*this, Lost); }
			LifeLeft = std::max(LifeLeft - Lost, 0);
		}
		if (LifeLeft <= 0) { Struck(nullptr); }
		LetPhozonsGo(PhozonsLost, PhozonsLost, Place);
	}

	void FClassicCharacter::Wither()
	{
		const int32 Lost = std::min(std::max(TruncateToInt32(static_cast<float>(LifeMost) * 0.01f), 1), LifeLeft - 1);
		if (Lost < 1) { return; }
		LifeLeft -= Lost;
		if (World.Fight != nullptr) { World.Fight->Harmed(*this, Lost); }
	}

	void FClassicCharacter::Suffer()
	{
		const auto Wanes = [](FAil& Ail, float By) { Ail.Left = std::max(0.0f, Ail.Left - By); };
		const bool bPressed = World.Played != nullptr && World.Played->AnyPressed();
		for (std::size_t Index = 0; Index < Ailing.size(); ++Index)
		{
			FAil& Ail = Ailing[Index];
			const auto Which = static_cast<EClassicAilment>(Index);
			if (Ail.Degree == 0 && !Ail.bLast) { continue; }
			const uint32 Gone = Ail.Gone++;
			const bool bWasLast = Ail.bLast;
			const auto HurtsEvery = [this, &Ail](int32 Steps)
			{
				if (Ail.Counted++ < Steps) { return; }
				Wither();
				Ail.Counted = 0;
			};
			switch (Which)
			{
				case EClassicAilment::Poison:
					ShowAilment(Which, Shows::Poison, {0.0f, -BodyHeight});
					SetTint({1.0f, 0.19607843f, 1.0f, 1.0f}, 0);
					if (Ail.Degree != 0) { HurtsEvery(240 - Ail.Degree * 60); }
					Wanes(Ail, 1.0f / 5400.0f);
					break;
				case EClassicAilment::Freeze:
					if (Gone < IceFrom) { break; }
					ShowIce();
					if (Gone < WearsFrom) { break; }
					if (this == World.Played ? bPressed : (Draw() & 15) == 0)
					{
						Wanes(Ail, 0.02f);
						Place[0] = ((Gone & 1) == 0 ? 2.0f : -2.0f) + Place[0];
					}
					Wanes(Ail, 1.0f / 1800.0f);
					break;
				case EClassicAilment::Flame:
				{
					const FPoint Off{0.0f, BodyHeight * -0.5f};
					ShowAilment(Which, Shows::Flame + Kind.Size, Off);
					// Not while it is let alone: hidden, or blinking in a step it is not seen.
					if (!bHidden && (!bBlinks || (World.Frame & 1) == 0) && Gone % 8 == 0)
					{
						FClassicEffect Spark = World.EffectOf(Shows::FlameSpark);
						Spark.Of = this;
						Spark.Picture.Sprite.DisplayList = static_cast<uint8>(Layer - 1);
						Spark.Place = {Place[0] + Off[0], Place[1] + Off[1]};
						for (float& Axis : Spark.Place) { Axis = static_cast<float>((Draw() & 15) - 31) + Axis; }
						World.Effects.push_back(std::move(Spark));
					}
					SetTint({1.0f, Gone % 2 == 0 ? 0.78431374f : 0.0f, 0.0f, 1.0f}, 0);
					HurtsEvery(90);
					// It goes out by moving.
					const float Went = std::max(std::fabs(Place[0] - LastPlace[0]), std::fabs(Place[1] - LastPlace[1]));
					if (1.0f <= Went) { Wanes(Ail, Went / 1200.0f); }
					break;
				}
				case EClassicAilment::Frog: Wanes(Ail, 1.0f / static_cast<float>(14400 - Ail.Degree * 3600)); break;
				case EClassicAilment::Paralysis:
					ShowAilment(Which, Shows::Paralysis, {0.0f, BodyHeight * -0.5f});
					SetTint({1.0f, 1.0f, 0.0f, 1.0f}, 0);
					Wanes(Ail, 1.0f / 180.0f);
					break;
				case EClassicAilment::Dizzy:
					ShowAilment(Which, Shows::Dizzy, {0.0f, -BodyHeight});
					if (bPressed) { Wanes(Ail, 0.01f); }
					Wanes(Ail, 1.0f / 360.0f);
					break;
				case EClassicAilment::Curse:
				{
					ShowAilment(Which, Shows::Curse, {0.0f, -BodyHeight});
					const FClassicEffect* Mark = World.FindAilment(*this, Which);
					if (Mark == nullptr || (Mark->Picture.Sprite.Flags & SpriteFlags::Marked) == 0) { break; }
					Stance.bUntouched = Stance.bUnhurt = false;
					Calm = 0;
					if (World.Fight != nullptr) { World.Fight->Harmed(*this, LifeLeft); }
					LifeLeft = 0;
					Struck(nullptr);
					Worsen(Which, -1);
					break;
				}
			}
			if (Ail.Degree != 0 && Ail.Left <= 0.0f)
			{
				Ail.Left = 1.0f;
				Worsen(Which, -1);
			}
			// What ends in its own step is done with, but for the fire; the ice breaks only once it is there.
			const bool bIce = Which == EClassicAilment::Freeze;
			if (!Ail.bLast || (bIce && Gone < WearsFrom) || (!bWasLast && !bIce && Which != EClassicAilment::Curse)) { continue; }
			Ail.bLast = false;
			HideAilment(Which);
			SetTint({1.0f, 1.0f, 1.0f, 1.0f}, 0);
		}
	}

	void FClassicCharacter::ShowAilment(EClassicAilment Which, int32 Animation, FPoint Off, float Larger)
	{
		FClassicEffect* Mark = World.FindAilment(*this, Which);
		if (Mark == nullptr)
		{
			FClassicEffect Made = World.EffectOf(Animation);
			Made.Of = Made.With = this;
			Made.Ail = Which;
			Made.bEndsAtMark = false;
			Made.Larger = Larger;
			Mark = &World.Effects.emplace_back(std::move(Made));
		}
		Mark->Off = Off;
		Mark->Picture.Sprite.DisplayList = Layer;
		Mark->bHidden = bHidden || !bHasBody || (bBlinks && (World.Frame & 1) != 0);
	}

	void FClassicCharacter::ShowIce()
	{
		struct FIce { FPoint Holds; int32 Animation; };
		static constexpr FIce Sizes[] = {{{60.0f, 117.0f}, 0x1D}, {{90.0f, 150.0f}, 0x1F}, {{120.0f, 230.0f}, 0x21}};
		constexpr float About = 16.0f, Stretches = 1.5f;
		const FPoint Wide{SpanNow[2] - SpanNow[0] + About, SpanNow[3] - SpanNow[1] + About};
		const FIce* Ice = std::ranges::find_if(Sizes, [&](const FIce& Each) { return Wide[0] <= Each.Holds[0] * Stretches && Wide[1] <= Each.Holds[1] * Stretches; });
		if (Ice == std::end(Sizes)) { --Ice; }
		ShowAilment(EClassicAilment::Freeze, Ice->Animation, {(SpanNow[0] + SpanNow[2]) * 0.5f, SpanNow[3]},
			std::max(Wide[0] / Ice->Holds[0], Wide[1] / Ice->Holds[1]));
	}

	void FClassicCharacter::HideAilment(EClassicAilment Which)
	{
		FClassicEffect* Mark = World.FindAilment(*this, Which);
		if (Mark == nullptr) { return; }
		if (Which == EClassicAilment::Freeze)
		{
			Mark->Ail.reset();
			Mark->bEndsAtMark = true;
			Mark->Picture.Set(Mark->Picture.Sprite.Animation + 1);
			return;
		}
		World.Effects.erase(World.Effects.begin() + (Mark - World.Effects.data()));
	}

	void FClassicCharacter::LoseLife(FClassicCharacter* By, int32 Flies)
	{
		const FClassicSkill* With = By != nullptr ? By->Striking : nullptr;
		Striker = By;
		if ((With == nullptr || (With->More & FClassicSkill::StrikesTheCalm) == 0) && 0 < Calm) { return; }
		if (With != nullptr)
		{
			StruckWith = With;
			if ((With->More & FClassicSkill::TakesAtOnce) != 0) { LeaveSomething(); }
			const int32 Lost = Bears(*With, Damage(*By, *With));
			LifeLeft -= Lost;
			if ((With->More & FClassicSkill::Untold) == 0 && World.Fight != nullptr) { World.Fight->Harmed(*this, Lost); }
			FClassicCharacter* const For = By->StrikesFor();
			FClassicCharacter& Dealer = For != nullptr ? *For : *By;
			if (Dealer.IsUnder(ClassicCharm::LastBlow))
			{
				// Such a blow takes all the life of whose it is but the last of it, and is the charm's last.
				if (0 < Dealer.LifeLeft)
				{
					const int32 Spent = Dealer.LifeLeft - 1;
					if (World.Fight != nullptr) { World.Fight->Harmed(Dealer, Spent); }
					Dealer.LifeLeft -= Spent;
				}
				FClassicCharm& Charm = *Dealer.CharmOf(ClassicCharm::LastBlow);
				Charm.WearsOff();
				Dealer.LoseCharm(Charm);
			}
			if (FClassicCharm* Lucky = By->CharmOf(ClassicCharm::Luck)) { Lucky->WearsOff(); }
			// The ring drinks a hundredth of what the blow takes, at least one from a half.
			if (Dealer.IsUnder(ClassicWorn::Drinks))
			{
				const float Back = static_cast<float>(Lost) * 0.01f;
				if (1.0f <= Back) { Dealer.Mend(TruncateToInt32(Back), false); }
				else if (0.5f <= Back) { Dealer.Mend(1, false); }
			}
			By->bHasStruck = true;
			if (LifeLeft < 0) { LifeLeft = 0; }
			else if (0 < LifeLeft && !bGuards) { TryAilments(*With); }
			Calm = With->Calm;
		}
		if (By != nullptr && Ailment(EClassicAilment::Freeze) != 0)
		{
			if (NoState < Flies) { SetState(static_cast<uint8>(Flies)); }
			float Pushed = MostFrozenPush;
			if (With != nullptr && (With->Ways & FClassicSkill::Throws) != 0) { SetAilment(EClassicAilment::Freeze, 0); }
			else
			{
				SetAcross(0.0f);
				SetDown(0.0f);
				if (With != nullptr) { Pushed = std::min(MostFrozenPush, std::fabs(With->Push[0])); }
				Speed[0] = std::clamp(Place[0] <= By->Place[0] ? Speed[0] - Pushed : Pushed + Speed[0], -Boundless, Boundless);
				Speed[1] = std::clamp(Speed[1] - Pushed, -Boundless, Boundless);
			}
		}
		// While the lessons are given, no blow fells her.
		if (LifeLeft < 1 && World.Played == this && LessonsGiven()) { LifeLeft = LifeMost; }
		if (LifeLeft < 1 && IsUnder(ClassicWorn::LiftsOnce))
		{
			LifeLeft = TruncateToInt32(static_cast<float>(LifeMost) * 0.5f);
			Lifted();
		}
		if (LifeLeft < 1) { Die(Flies); }
	}

	void FClassicCharacter::Die(int32 Flies)
	{
		if (!Stance.bUnmarked) { Sounds(SoundOf::Death); }
		if (FClassicEffect* const Mark = Stance.bUnmarked ? nullptr : World.MarkBlow(EClassicMark::Death))
		{
			Mark->Turn = static_cast<float>(Draw() & 0x3F) * (2.0f * std::numbers::pi_v<float>) * 0.015625f;
			std::array<float, 4> Span{};
			Picture.Sprite.MeasureBounds(Span);
			Mark->Place = {(Span[0] + Span[2]) * 0.5f + Place[0], (Span[1] + Span[3]) * 0.5f + Place[1]};
		}
		for (std::size_t Which = 0; Which < Ailing.size(); ++Which) { SetAilment(static_cast<EClassicAilment>(Which), 0); }
		if (NoState < Flies) { SetState(static_cast<uint8>(Flies)); }
		Shock = 0;
		bSteady = false;
		SteadyFor = 0;
		Calm = 0;
		if (World.Fight != nullptr) { World.Fight->ShakeView(); }
	}

	bool FClassicCharacter::LessonsGiven() const { return World.Lessons != nullptr && World.Lessons->bOn; }

	void FClassicCharacter::Hurt(FClassicCharacter* By, int32 Staggers, int32 Flies)
	{
		bool bThrough = bSteady || Stance.bStandsThrough || (Word(Option::NoStandingThrough) == 0 && 0 < SteadyFor);
		if (!DoFoesFlinch() && Team == EClassicTeam::Foe && Striking != nullptr) { bThrough = true; }
		const FClassicSkill* With = By != nullptr ? By->Striking : nullptr;
		if (With != nullptr && (With->Ways & FClassicSkill::BreaksGuards) != 0) { bGuards = false; }
		const bool bGuarded = bGuards;
		LoseLife(By, Flies);
		if (By == nullptr || StateGiven()) { return; }

		const bool bThrows = With != nullptr && (With->Ways & FClassicSkill::Throws) != 0;
		if (By->IsSpentOut() || (With != nullptr && (With->Ways & FClassicSkill::Light) != 0)) { Staggers = NoState; }
		if (bGuarded || !bThrows)
		{
			if (!bGuarded && !Stance.bFirm && With != nullptr)
			{
				const int32 Added = With->Shock * ShockOfOne;
				Shock += bThrough ? TruncateToInt32(static_cast<float>(Added) * 0.5f) : Added;
			}
			const int32 Bears = Kind.Firmness * ShockOfOne;
			if (Shock < Bears)
			{
				if (bThrough || bGuarded || (Stance.bKeepsLast && LifeLeft == 1)) { return; }
				Unrest = std::min(Unrest + Kind.Unrest, MostUnrest);
				if (Draw() % (MostUnrest + 1) < Unrest)
				{
					Unrest = 0;
					SteadyFor = SteadyTime;
					bSteady = Word(Option::NoStandingThrough) == 0;
				}
				else if (NoState < Staggers) { SetState(static_cast<uint8>(Staggers)); }
				return;
			}
		}
		if (NoState < Flies) { SetState(static_cast<uint8>(Flies)); }
		if (this == World.Played)
		{
			const uint32 Seldom = With != nullptr && (With->Ways & FClassicSkill::Dizzies) != 0 ? 3 : 15;
			// The game means a harder blow to make her dizzier, but takes what she had from what is left: it is always one degree.
			if ((World.Frame & Seldom) == 0) { Worsen(EClassicAilment::Dizzy, 1); }
		}
		Shock = 0;
	}

	void FClassicCharacter::WearsOnGuard(const FClassicCharacter* By)
	{
		if (!bGuards || By == nullptr || By->Striking == nullptr) { return; }
		Shock = std::min(Shock + By->Striking->Shock * ShockOfOne, Kind.Firmness * ShockOfOne);
	}

	bool FClassicCharacter::DoFoesFlinch() const { return Word(Option::FoesFlinch) != 0; }

	bool FClassicCharacter::IsThrownByBlow() const { return IsThrownByItself() || (StruckWith != nullptr && bMetByLuck && DoFoesFlinch()); }

	bool FClassicCharacter::IsThrownByItself() const
	{
		if (StruckWith == nullptr) { return false; }
		return (StruckWith->Ways & FClassicSkill::Throws) != 0 || (DoFoesFlinch() && (StruckWith->Ways & FClassicSkill::BreaksGuards) != 0);
	}

	float FClassicCharacter::SideOfStriker(const FClassicCharacter& Whose, bool bFromBehind) const
	{
		const FClassicCharacter* By = Striker;
		if (By == nullptr) { return Whose.Side; }
		if (Word(Option::FromBehind) == 0) { return Whose.SideOf(By->Place[0]); }
		if (By->Owner != nullptr)
		{
			const float Across = By->Owner->Place[0] - Place[0], Down = By->Owner->Place[1] - Place[1];
			if (std::sqrt(Across * Across + Down * Down) < NearOwner) { By = By->Owner; }
		}
		return Whose.SideOf(By->Place[0], bFromBehind ? By->Side * -BehindBy : 0.0f);
	}

	void FClassicCharacter::FaceStriker()
	{
		if (Striker != nullptr) { Face(SideOfStriker()); }
	}

	void FClassicCharacter::ThrowByBlow(float Across, float Down, bool bStaggers, bool bAnew, const FPoint& MoreOrLess)
	{
		if (bAnew) { Rest(); }
		if (StruckWith == nullptr) { return; }
		const std::array<float, 2>& How = bStaggers ? StruckWith->Push : StruckWith->Throw;
		FPoint Goes{Across * How[0], Down * How[1]};
		for (std::size_t Axis = 0; Axis < Goes.size(); ++Axis)
		{
			if (MoreOrLess[Axis] <= 0.0f) { continue; }
			const float More = MoreOrLess[Axis] * Goes[Axis] * (static_cast<float>(Draw()) * OfLargestDraw);
			Goes[Axis] += static_cast<float>((Draw() & 1) * 2 - 1) * More;
		}
		const uint32 OneWay = bStaggers ? FClassicSkill::PushesOneWay : FClassicSkill::ThrowsOneWay;
		if ((StruckWith->More & OneWay) == 0 && Striker != nullptr) { Goes[0] *= SideOfStriker(); }
		for (std::size_t Axis = 0; Axis < Goes.size(); ++Axis) { Speed[Axis] = std::clamp(Goes[Axis] + Speed[Axis], -Boundless, Boundless); }
	}
}
