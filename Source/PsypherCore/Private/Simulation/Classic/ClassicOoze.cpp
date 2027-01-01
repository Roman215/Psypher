#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"

#include <array>
#include <cmath>
#include <memory>
#include <numbers>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	namespace
	{
		constexpr uint8 LayerOfOozes = 5;
		constexpr FClassicIconFiles OozeIcon{{"ONMEMORY_ICON.MBS", "ONMEMORY_ICON.FTX"}, 0};
		/** Its icon is green on the radar; a piece's is not to be seen. */
		constexpr std::array<float, 4> Green{128.0f / 255.0f, 1.0f, 128.0f / 255.0f, 1.0f}, Unseen{};
		constexpr FClassicArtFiles MemoryEffects{"ONMEMORY.MBS", "ONMEMORY.FTX"};
		constexpr int32 PieceVariant = 4;
		constexpr int32 SoundOfLanding = 0x18B, SoundOfHolding = 0x10E;
	}

	/**
	 * An ooze. It creeps toward whom it is after and lunges, and holds fast whom its lunge meets, hurting them now and then
	 * until they are free of it; thrown, it parts into pieces that crawl back into it. One of hers, of the mix O, is on her
	 * side and wears away as it holds her foes; a piece is no more than a part of one, going back to it.
	 */
	class FClassicOoze final : public FClassicFoe
	{
	public:
		FClassicOoze(FClassicWorld& InWorld, const FClassicFlags& InFlags, int32 Variant);

	private:
		/** What it does, by the numbers of its states: wanders (a foe's, hers) and the moves of that; holds whom it met; parts; comes
		 * to be, or shows itself (two ways), as hers comes to be, or as a piece comes and goes back; dies. */
		enum EDoes : uint8
		{
			Wanders, WandersHers, Rests, Turns, Creeps, Lunges, HoldsOn, Parts, Comes, Shows, ShowsHers, ComesHers, PieceComes, Dies
		};
		enum EShows : int16
		{
			AppearsElse = 0x242, Appears = 0x245, Resting = 0x246, Turning = 0x247, Creeping = 0x248, CreepEnds = 0x249, Lunging = 0x24A,
			Squeezing = 0x24B, LetsGo = 0x24C, Dying = 0x24D, IsWhole = 0x24F, Coming = 0x250, PieceComing = 0x254, Bursting = 0x24E
		};

		void Reflect() override { Stance.bPassesThrough = true; }
		void Choose() override { SetState(bHers ? WandersHers : Wanders); }
		void Struck(FClassicCharacter* By) override { Hurt(By, NoState, Parts); }
		int32 HeardAsStruck(int32) const override { return 0x10E; }
		/** A weapon's own blows hardly touch it, unless it is frozen. */
		bool FeelsLittleOf(const FClassicSkill& With) const override
		{
			const uint16 Its = World.NumberOf(With);
			return (Its == 1 || Its == 2 || (0x12 <= Its && Its <= 0x15)) && Ailment(EClassicAilment::Freeze) < 1
				&& (With.More & FClassicSkill::HurtsOozes) == 0;
		}
		void HasMet(FClassicCharacter& Whom) override;
		bool Carry(uint8 Number) override;
		/** Hers is after the foe nearest to it. */
		FClassicCharacter* Her() const override;

		bool Wander();
		bool Creep();
		bool Lunge();
		bool HoldOn();
		bool PartsApart();
		bool Forms(bool bPiece);
		/** One life less, as hers holds on; it parts once it has none. */
		void WearsAway();
		/** The one it holds let go, thrown off by its last blow. */
		void LetsGoOf();

		bool bHers = false;
		/** It holds one fast now (not only whom it met). */
		bool bHolding = false;
		/** A piece: which of its whole one's, and that one while it is there. Of a whole one: its pieces still away. */
		int32 Number = 0;
		FClassicOoze* Whole = nullptr;
		std::weak_ptr<const void> WholeThere;
	};

	FClassicOoze::FClassicOoze(FClassicWorld& InWorld, const FClassicFlags& InFlags, int32 Variant) : FClassicFoe(InWorld, InFlags, Oozes[0])
	{
		Press(FallsDown | SlowsDown | SlowsAloft);
		SetLayer(LayerOfOozes);
		SetIcon(OozeIcon);
		SetState(static_cast<uint8>(Variant + Comes));
		bHers = Variant == HerOoze || Variant == HerOoze - 1;
		if (bHers) { SetTeam(EClassicTeam::Player); }
		bHidesLife = Variant == PieceVariant;
		ShadeIcon(Variant == PieceVariant ? Unseen : Green);
	}

	bool FClassicOoze::Carry(uint8 Which)
	{
		bool bOver = false;
		switch (Which)
		{
			case Wanders:
			case WandersHers: return Wander();
			case Rests:
				if (BeatBegins()) { Play(Resting); }
				else { bOver = AnimationOver(); }
				break;
			case Turns: bOver = TurnsAbout(Turning); break;
			case Creeps: return Creep();
			case Lunges: return Lunge();
			case HoldsOn: return HoldOn();
			case Parts: return PartsApart();
			case Comes:
			case ComesHers: return Forms(false);
			case PieceComes: return Forms(true);
			case Shows:
			case ShowsHers:
				if (BeatBegins()) { Restart(Which == Shows ? Appears : AppearsElse); }
				else { bOver = AnimationOver(); }
				break;
			case Dies:
				if (Beat() != 0) { break; }
				if (BeatBegins()) { Restart(Dying); }
				if (AnimationOver()) { Leave(1, 0); }
				break;
			default: return false;
		}
		MoveBy(OozeCreeps);
		return bOver;
	}

	FClassicCharacter* FClassicOoze::Her() const
	{
		if (!bHers) { return FClassicFoe::Her(); }
		FClassicCharacter* Nearest = nullptr;
		float Least = Boundless;
		for (const auto& Actor : World.Listed())
		{
			FClassicCharacter* Each = Actor->AsCharacter();
			const FClassicItem* Item = Actor->AsItem();
			if (Each == nullptr || Each == this || !Each->IsFoes() || (Item != nullptr && Item->MayBeTaken())) { continue; }
			const float Across = Each->Place[0] - Place[0], Down = Each->Place[1] - Place[1];
			const float Off = std::sqrt(Across * Across + Down * Down);
			if (Off < Least)
			{
				Least = Off;
				Nearest = Each;
			}
		}
		return Nearest;
	}

	bool FClassicOoze::Wander()
	{
		static constexpr uint8 Moves[]{Turns, Creeps, Lunges, Rests};
		constexpr float Ahead = 150.0f, Behind = 100.0f;
		constexpr uint16 CreepsFor = 180, LooksBackAfter = 59, Every = 5;
		TurnsToHer(0);
		if (Part() == 1)
		{
			if (Begins()) { FClassicFoe::Hold(WayAhead()); }
			if (CreepsFor <= Steps()) { FClassicFoe::Hold(0); }
			else if (!IsWithin(Ahead, Behind))
			{
				if (LooksBackAfter < Steps() && Her() != nullptr && SideOf(HerX()) * Side < 0.0f) { FClassicFoe::Hold(0); }
			}
			else if (Steps() % Every == 0 && Draw() % Every == 0) { FClassicFoe::Hold(0); }
		}
		// It lunges only at one within its reach as it would begin.
		if (Part() == 2 && Begins() && !IsWithin(Ahead, Behind)) { Enter(3); }
		return Row(Moves);
	}

	bool FClassicOoze::Creep()
	{
		enum : uint8 { Goes, Stops, TurnsRound };
		bGrips = true;
		Stance.bHarmless = true;
		if (Beat() == Goes)
		{
			if (BeatBegins())
			{
				if (!Presses(AnyWay)) { return true; }
				Restart(Creeping);
			}
			if (!Presses(AnyWay) || PressesBack())
			{
				Play(CreepEnds);
				EnterBeat(Stops);
			}
			GoBy(OozeCreeps);
		}
		bool bOver = false;
		if (Beat() == Stops && AnimationOver())
		{
			if (PressesBack()) { EnterBeat(TurnsRound); }
			else { bOver = true; }
		}
		if (Beat() == TurnsRound)
		{
			if (BeatBegins())
			{
				Face(-Side);
				Restart(Turning);
			}
			bOver = AnimationOver();
		}
		MoveBy(OozeCreeps);
		if (JustStood()) { Sounds(SoundOfLanding); }
		return bOver;
	}

	bool FClassicOoze::Lunge()
	{
		enum : uint8 { Leaps, Lands };
		constexpr int32 PushedPast = 8;
		StrikeWith(OozeBlows[0]);
		bool bOver = false;
		if (Beat() == Leaps)
		{
			if (BeatBegins()) { Restart(Lunging); }
			if (PushedPast < TrackKey()) { Push(0.3f, 3.0f); }
			if (AnimationOver()) { EnterBeat(Lands); }
		}
		if (Beat() == Lands)
		{
			if (BeatBegins()) { Restart(LetsGo); }
			bOver = AnimationOver();
		}
		MoveBy(OozeCreeps);
		return bOver;
	}

	void FClassicOoze::HasMet(FClassicCharacter& Whom)
	{
		const FClassicItem* Item = Whom.AsItem();
		if (HoldsFast != nullptr || Whom.IsGuarding() || !Whom.CanBeHeldFast() || 0 < Whom.Ailment(EClassicAilment::Freeze)
			|| (Item != nullptr && Item->MayBeTaken()) || 0 < Ailment(EClassicAilment::Freeze))
		{
			return;
		}
		HoldFast(Whom);
		Sounds(SoundOfHolding);
		SetState(HoldsOn);
	}

	bool FClassicOoze::HoldOn()
	{
		enum : uint8 { Takes, Squeezes, LetsGoOfIt };
		constexpr uint16 HoldsFor = 180, Every = 30, WearsAt = 15;
		FClassicCharacter* const Body = HoldsFast;
		if (Body == nullptr && Beat() != LetsGoOfIt) { EnterBeat(LetsGoOfIt); }
		if (Beat() == Takes)
		{
			if (BeatBegins())
			{
				if (Animation() != Lunging) { Restart(Lunging); }
				DrawsHeld(*Body);
				bHolding = true;
				Stop();
			}
			if (AnimationOver()) { EnterBeat(Squeezes); }
		}
		if (Beat() == Squeezes)
		{
			if (BeatBegins()) { Restart(Squeezing); }
			else if (Body->Ailment(EClassicAilment::Freeze) < 1 && !Body->bGone && !Body->IsDead() && BeatSteps() < HoldsFor)
			{
				const uint16 Of = BeatSteps() % Every;
				if (Of == WearsAt && bHers) { WearsAway(); }
				else if (Of == 0) { StrikeAtOnce(OozeBlows[1], *Body); }
			}
			else { EnterBeat(LetsGoOfIt); }
			Stop();
		}
		if (Beat() < LetsGoOfIt && HoldsFast != nullptr)
		{
			KeepStill(*HoldsFast);
			Stance.bHarmless = true;
		}
		bool bOver = false;
		if (Beat() == LetsGoOfIt)
		{
			if (BeatBegins())
			{
				LetsGoOf();
				Restart(LetsGo);
			}
			bOver = AnimationOver();
		}
		MoveBy(OozeCreeps);
		return bOver;
	}

	void FClassicOoze::WearsAway()
	{
		if (LifeLeft < 1) { return; }
		--LifeLeft;
		if (World.Fight != nullptr) { World.Fight->Harmed(*this, 1); }
		if (LifeLeft < 1) { Struck(nullptr); }
	}

	void FClassicOoze::LetsGoOf()
	{
		if (bHolding && HoldsFast != nullptr) { StrikeAtOnce(OozeBlows[2], *HoldsFast); }
		LetGoFast();
		bHolding = false;
	}

	bool FClassicOoze::PartsApart()
	{
		constexpr float Over = -50.0f;
		if (Beat() == 0)
		{
			if (BeatBegins())
			{
				LetsGoOf();
				FaceStriker();
				ThrowByBlow(1.0f, 1.0f, false, true, {0.3f, 0.3f});
				const int32 About = ClassicOozesAbout(World);
				const int32 Pieces = IsOutOfSight() ? 0 : About <= 3 ? 3 : About <= 5 ? 2 : 1;
				const int32 Drawn = Draw();
				for (int32 Piece = 0; Piece < Pieces; ++Piece)
				{
					auto Made = std::make_unique<FClassicOoze>(World, Flags, PieceVariant);
					Made->Place = Place;
					Made->Face(Side);
					Made->Whole = this;
					Made->WholeThere = Presence();
					Made->Number = Drawn % 3 + Piece;
					Made->TakeBlowOf(*this);
					Made->ThrowByBlow(1.0f, 1.0f, false, true, {0.6f, 0.6f});
					++Number;
					World.Add(std::move(Made));
				}
				FClassicEffect& Burst = World.Effects.emplace_back();
				Burst.Picture.Use(World.FindArt(MemoryEffects));
				Burst.Picture.Set(Bursting);
				Burst.Place = {Place[0], Place[1] + Over};
				Burst.Turn = static_cast<float>(Draw() % 41 - 20) * (std::numbers::pi_v<float> / 180.0f);
			}
			SetState(Comes);
		}
		MoveBy(OozeGathers);
		return false;
	}

	bool FClassicOoze::Forms(bool bPiece)
	{
		enum : uint8 { Falls, Lands, Settles, Lies, OneAgain, Gathers, Gone };
		constexpr uint16 FadesFrom = 0x2E, GoneAt = 0x4C;
		constexpr float FadesBy = 0.033333335f, Within = 10.0f;
		const auto Show = [&](int32 Phase) { Restart(bPiece ? PieceComing + Number % 3 * 4 + Phase : Coming + Phase); };
		FClassicOoze* const Joins = WholeThere.expired() ? nullptr : Whole;
		bool bOver = false;
		// Out of sight a piece is no more once its whole one is, or when that has many away and there are many about.
		if (bPiece && IsOutOfSight() && Beat() != Gone)
		{
			const int32 About = ClassicOozesAbout(World);
			if (Joins == nullptr || (3 < About && (About <= 5 ? 2 : 1) < Joins->Number)) { EnterBeat(Gone); }
		}
		if (Beat() == Falls)
		{
			const bool bDown = Presses(IsDown);
			Press(KeepsFlying);
			if (BeatBegins()) { Show(Falls); }
			if (bDown) { EnterBeat(Lands); }
		}
		if (Beat() == Lands)
		{
			if (BeatBegins()) { Show(Lands); }
			if (AnimationOver()) { EnterBeat(Settles); }
		}
		if (Beat() == Settles)
		{
			if (BeatBegins()) { Show(Settles); }
			if (AnimationOver()) { EnterBeat(Lies); }
		}
		if (Beat() == Lies)
		{
			if (BeatBegins()) { Show(Lies); }
			// A whole one waits for its pieces to come back: then it dies, or is whole again; one dead goes with its pieces away.
			if (bPiece) { EnterBeat(Gathers); }
			else if (Number == 0)
			{
				if (IsDead()) { Leave(1, 0); }
				else { EnterBeat(OneAgain); }
			}
			else if (IsDead()) { EnterBeat(Gathers); }
		}
		if (Beat() == OneAgain)
		{
			if (BeatBegins()) { Restart(IsWhole); }
			bOver = AnimationOver();
		}
		if (Beat() == Gathers)
		{
			const bool bThere = Joins != nullptr && OffTo(Joins->Place[0]) < Within;
			if (bThere || Joins == nullptr)
			{
				if (FadesFrom <= BeatSteps() && BeatSteps() < GoneAt) { Fade = static_cast<float>(BeatSteps() - (FadesFrom - 1)) * -FadesBy + 1.0f; }
				else if (GoneAt <= BeatSteps()) { EnterBeat(Gone); }
			}
			if (Beat() == Gathers && Joins != nullptr && (!bThere || BeatSteps() < FadesFrom))
			{
				Press(WayTo(Joins->Place[0]));
				GoBy(OozeGathers);
			}
		}
		if (Beat() == Gone)
		{
			if (Joins != nullptr) { --Joins->Number; }
			bGone = true;
		}
		MoveBy(OozeGathers);
		if (JustStood()) { Sounds(SoundOfLanding); }
		return bOver;
	}

	int32 ClassicOozesAbout(const FClassicWorld& World)
	{
		int32 About = 0;
		for (const auto& Actor : World.Listed())
		{
			const FClassicCharacter* Each = Actor->AsCharacter();
			const FClassicFoe* Foe = Each != nullptr ? Each->AsFoe() : nullptr;
			if (Foe != nullptr && !Foe->bGone && Foe->Kind() == ClassicFoeKinds::Ooze) { ++About; }
		}
		return About;
	}

	std::unique_ptr<FClassicFoe> MakeClassicOoze(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		return std::make_unique<FClassicOoze>(World, Flags, Variant);
	}
}
