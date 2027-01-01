#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicTrophies.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace Psypher::Simulation
{
	using namespace ClassicFoeData;

	/**
	 * A mandragora: it lies hidden in the ground until she comes down on it from a leap, or by an option strikes low over it. Out,
	 * it runs about her until a blow makes it the thing it is; each of the five sorts is another. Left behind for long, it is gone.
	 */
	class FClassicMandragora final : public FClassicFoe
	{
	public:
		FClassicMandragora(FClassicWorld& InWorld, const FClassicFlags& InFlags, int32 InSort)
			: FClassicFoe(InWorld, InFlags, Mandragoras[0]), Sort(InSort)
		{
			constexpr uint8 LayerOfIt = 6;
			constexpr float Dimmed = 64.0f / 255.0f;
			bGoesOnDead = true;
			SetLayer(LayerOfIt);
			ShadeIcon({Dimmed, 1.0f, Dimmed, 1.0f});
		}

	private:
		/** Hidden it has four parts, of which the lessons can have it come up through each. */
		enum EPart : uint8 { LiesHidden, LastHidden = 3, ComesOut, LooksAtHer, LeapsUp, RunsOff = 8, Spits, Decides, BecomesItem };
		enum ESort : int32 { Quick = 1, Sluggish, Springy, Habanero };
		/** The first of each sort's, four apart; then the habanero's fire, what it shows after that, and nothing. */
		enum EShows : int16 { Runs = 0x27, Looks = 0x28, ComesUp = 0x29, Fire = 0x3B, RunsAfterFire = 0x3C, LooksAfterFire = 0x3D, IsHidden = 0x3E };
		static constexpr float Near = 100.0f;

		void Choose() override {}
		bool Carry(uint8) override { return false; }
		void Do() override;
		void Struck(FClassicCharacter* By) override;
		void HasMet(FClassicCharacter& Whom) override
		{
			if (&Whom == World.Played && World.Trophies != nullptr) { World.Trophies->StruckByMandragora(); }
		}
		int32 Shown(int32 Index) const override
		{
			if (Animation() != Fire) { return Index; }
			return Index == OfItsSort(Runs) ? RunsAfterFire : Index == OfItsSort(Looks) ? LooksAfterFire : Index;
		}
		int32 OfItsSort(EShows First) const
		{
			constexpr int32 Apart = 4;
			return First + Sort * Apart;
		}

		void LiesInGround();
		/** Her blow reaches it down there. */
		bool IsDugOut();
		bool IsShotOver();
		bool IsNearTo(const FPoint& At) const
		{
			const float Across = At[0] - Place[0], Down = At[1] - Place[1];
			return std::sqrt(Across * Across + Down * Down) < Near;
		}
		void MarkHer(bool bMarks) const;
		void ComeOut();
		void LookAtHer();
		void Leap();
		void RunOff();
		void Spit();
		void Decide();
		void BecomeItem();
		void LookAway() { Face(-SideOf(HerX())); }

		int32 Sort;
		/** She is over it. */
		bool bFound = false;
		/** It came out as a lesson waited for that. */
		bool bTeaches = false;
		/** The steps she has been far from it, and the actor looked at next for a shot of hers. */
		int32 Away = 0;
		std::size_t LooksNext = 0;
	};

	void FClassicMandragora::Do()
	{
		constexpr float FarOff = 700.0f, Gravity = 0.7f, MostFall = 32.0f, SlowsDown = 0.5f, SlowsAloft = 0.1f;
		constexpr int32 LeftFor = 900;
		if (Part() <= LastHidden)
		{
			LiesInGround();
			Away = 0;
		}
		else
		{
			bHidden = false;
			if (!World.bTellsStory && FarOff <= OffHer() && LeftFor <= Away++) { bGone = true; }
		}
		// Each of these may be over in the step in which what follows it begins.
		if (Part() == ComesOut) { ComeOut(); }
		if (Part() == LooksAtHer) { LookAtHer(); }
		if (Part() == LeapsUp) { Leap(); }
		if (Part() == RunsOff) { RunOff(); }
		if (Part() == Decides) { Decide(); }
		else if (Part() == Spits) { Spit(); }
		else if (Part() == BecomesItem) { BecomeItem(); }
		Fall(Gravity, MostFall);
		Slow(Landed() ? SlowsDown : SlowsAloft);
		if (0 < Calm)
		{
			--Calm;
			Stance.bUntouched = true;
		}
	}

	void FClassicMandragora::LiesInGround()
	{
		constexpr int32 SoundOver = 0x130;
		Play(IsHidden);
		bHidden = true;
		Place[1] = Ground;
		const FClassicCharacter* const She = Her();
		if (She == nullptr) { return; }
		const bool bOver = OffHer() <= Near;
		if (const bool bNow = bOver && !She->IsOffGround(); bNow != bFound)
		{
			bFound = bNow;
			if (bNow) { Sounds(SoundOver); }
			if (!bNow || Word(ClassicWord::MarksHidden) != 0) { MarkHer(bNow); }
		}
		if (!IsDugOut() && !(bOver && She->JustStood())) { return; }
		const bool bHeldBack = World.Lessons != nullptr && World.Lessons->IsHeldBack(ClassicHeld::Mandragora);
		Enter(bHeldBack ? static_cast<uint8>(Part() + 1) : ComesOut);
	}

	bool FClassicMandragora::IsDugOut()
	{
		constexpr uint16 StruckFor = 0x1F;
		if (Word(ClassicWord::BlowsDig) == 0) { return false; }
		if (IsAfterMercedes()) { return IsShotOver(); }
		FClassicPlayer* const She = Her()->AsPlayer();
		if (She == nullptr) { return false; }
		if (const std::optional<FClassicPlayer::FThrownOut> Out = She->ThrownOut()) { return Out->Tip && IsNearTo(*Out->Tip); }
		if (Near < OffHer()) { return false; }
		return She->StrikesLow() || (She->State() == ClassicDoes::Strikes && StruckFor <= She->Steps());
	}

	bool FClassicMandragora::IsShotOver()
	{
		const auto& Actors = World.Listed();
		const FClassicCharacter* const Each = LooksNext < Actors.size() ? Actors[LooksNext]->AsCharacter() : nullptr;
		if (Actors.size() <= ++LooksNext) { LooksNext = 0; }
		return Each != nullptr && Each->IsPlayers() && Each->Owner == Her() && IsNearTo(Each->Place);
	}

	void FClassicMandragora::MarkHer(bool bMarks) const
	{
		if (World.Talks == nullptr) { return; }
		if (bMarks) { World.Talks->Marks(*Her()); }
		else { World.Talks->MarksNoMore(); }
	}

	void FClassicMandragora::ComeOut()
	{
		constexpr int32 SoundOut = 0x12F;
		if (Begins())
		{
			if (World.Lessons != nullptr)
			{
				bTeaches = bTeaches || World.Lessons->Waits(ClassicLesson::DigsOut);
				World.Lessons->Pass(ClassicLesson::DigsOut);
			}
			Sounds(SoundOut);
			MarkHer(false);
			Play(OfItsSort(ComesUp));
		}
		if (AnimationOver()) { Enter(Decides); }
	}

	void FClassicMandragora::LookAtHer()
	{
		if (!Begins())
		{
			if (AnimationOver()) { Enter(Decides); }
			return;
		}
		Play(OfItsSort(Looks));
		Face(SideOf(HerX()));
	}

	void FClassicMandragora::Leap()
	{
		constexpr int32 SoundLeaps = 0x133;
		if (Begins())
		{
			Sounds(SoundLeaps);
			Play(OfItsSort(Looks));
			LookAway();
			SetDown(0.0f);
			Lift(Sort == Sluggish ? -8.0f : Sort == Springy ? -15.0f : -10.0f);
		}
		else if (Landed()) { Enter(Decides); }
		Push(1.0f, 4.0f);
	}

	void FClassicMandragora::RunOff()
	{
		if (Begins())
		{
			Play(OfItsSort(Runs));
			LookAway();
		}
		else if (AnimationOver()) { Enter(Decides); }
		if (Sort == Sluggish) { Push(0.75f, 3.0f); }
		else if (Sort == Quick) { Push(2.0f, 8.0f); }
		else { Push(1.0f, 4.0f); }
	}

	void FClassicMandragora::Decide()
	{
		constexpr float About = 300.0f;
		if (!Landed()) { return; }
		if (!IsWithin(About, About)) { Enter(LooksAtHer); }
		else if ((World.Random.Next() & 3) == 0) { Enter(LeapsUp); }
		else if (Sort == Habanero && (World.Random.Next() & 3) == 0) { Enter(Spits); }
		else { Enter(RunsOff); }
	}

	void FClassicMandragora::Spit()
	{
		if (Begins())
		{
			Play(Fire);
			Face(SideOf(HerX()));
		}
		else
		{
			StrikeWith(MandragoraFire[0]);
			if (AnimationOver()) { Enter(Decides); }
		}
		Push(1.0f, 4.0f);
	}

	void FClassicMandragora::BecomeItem()
	{
		constexpr int32 SoundBecomes = 0x135;
		constexpr std::array<uint16, ClassicMandragoraSorts> Items{0x14, 0x15, 0x17, 0x16, 0x18};
		const FClassicItem* const Fallen = FClassicItem::LetFall(World, Flags, *this, Items[static_cast<std::size_t>(Sort)], 1);
		if (bTeaches && World.Lessons != nullptr)
		{
			World.Lessons->Pass(ClassicLesson::StrikesDugOut);
			World.Lessons->Dropped = Fallen;
		}
		Sounds(SoundBecomes);
		bGone = true;
	}

	void FClassicMandragora::Struck(FClassicCharacter* By)
	{
		constexpr int32 FirstFlight = 5, CalmAtLeast = 30;
		constexpr float MostFlung = 20.0f;
		Stance.bKeepsLast = true;
		LoseLife(By, Sort + FirstFlight);
		if (Life() < 2) { Enter(BecomesItem); }
		else { GoOverTo(EClassicTeam::Foe); }
		ThrowByBlow(0.5f, 1.0f, false, true, {0.1f, 0.5f});
		Tilt = 0.0f;
		Face(1.0f);
		const float Fast = std::sqrt(Speed[0] * Speed[0] + Speed[1] * Speed[1]);
		if (MostFlung < Fast) { Speed = {Speed[0] * (MostFlung / Fast), MostFlung / Fast * Speed[1]}; }
		Calm = std::max(Calm, CalmAtLeast);
	}

	std::unique_ptr<FClassicFoe> MakeClassicMandragora(FClassicWorld& World, const FClassicFlags& Flags, int32 Variant)
	{
		return std::make_unique<FClassicMandragora>(World, Flags, Variant % ClassicMandragoraSorts);
	}

	void PlaceClassicMandragoras(FClassicWorld& World, const FClassicFlags& Flags, int32 Table, bool bAsTold)
	{
		constexpr uint32 Largest = 0x7FFF, Spots = 0x200;
		constexpr float OfHundred = 0.01f;
		if (Table < 1 || std::ssize(MandragorasDrawn) <= Table) { return; }
		const FMandragorasDrawn& Of = MandragorasDrawn[Table];
		const bool bAny = !bAsTold && Flags.Word(ClassicWord::AnyMandragora) != 0;
		for (std::size_t Each = 0; Each < Of.Tries.size(); ++Each)
		{
			const float Likely = static_cast<float>(Of.Chances[Each]) * static_cast<float>(Largest) * OfHundred;
			for (int32 Left = Of.Tries[Each]; 0 < Left; --Left)
			{
				if (Likely < static_cast<float>(World.Random.Next() & Largest)) { continue; }
				const int32 Sort = bAny ? static_cast<int32>(World.Shared.Next() % static_cast<uint32>(ClassicMandragoraSorts)) : static_cast<int32>(Each);
				FClassicActor& Made = World.Add(MakeClassicMandragora(World, Flags, Sort));
				const int32 Spot = static_cast<int32>(World.Random.Next() & (Spots - 1));
				Made.Place = {static_cast<float>(Spot * TruncateToInt32(World.Width)) / static_cast<float>(Spots), 0.0f};
			}
		}
	}
}
