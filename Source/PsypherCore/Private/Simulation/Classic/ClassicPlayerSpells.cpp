#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicPhozon.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicShots.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <utility>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr float Gravity = 0.7f, MostFall = 32.0f, Slows = 1.0f;
		/** What shows where a spell goes off (the second look: the next). */
		constexpr int32 CastShows = 0x45;
		/** The phozons a call brings; a whirl begins so far ahead of her and over her place. */
		constexpr int32 CalledPhozons = 6;
		constexpr float WhirlAhead = 100.0f, WhirlOver = 100.0f;
		/** What a spell's cost counts in, of the phozons stored. */
		constexpr int32 CostUnit = 100;
	}

	bool FClassicPlayer::AsksRing() const { return OnGround() && !IsBerserk() && Pad.Pressed(EClassicButton::Ring); }

	void FClassicPlayer::ChoosesSpell()
	{
		enum : uint8 { Opens, Waits, Answers };
		enum : uint8 { Closing, Closed };
		using EState = FClassicSpellRing::EState;
		const auto [Raising, Holding, Lowering] = Moves().Ring;
		Speed[0] = 0.0f;
		Slow(Slows);
		if (Part() == Opens)
		{
			if (Begins())
			{
				World.HoldOthers();
				Play(Raising);
				Choosing.Open(ClassicSpellsOf(static_cast<uint8>(Character()), StrengthLevel()), World.Sounds);
			}
			if (AnimationOver()) { Play(Holding); }
			if (Choosing.Now() != EState::Chooses) { return; }
			PassLesson(ClassicLesson::OpensRing);
			Next();
		}
		if (Part() == Waits)
		{
			if (Begins()) { Play(Holding); }
			if (Choosing.Now() != EState::Shut && Choosing.Now() != EState::Closes) { return; }
			Next();
		}
		// Whatever she answered, she waits for the ring to close, lowering her stone if she took nothing.
		if (Beat() == Closing)
		{
			Play(Choosing.Spell() == ClassicSpell::None ? Lowering : Holding);
			if (!Choosing.IsShut()) { return; }
			EnterBeat(Closed);
		}
		if (Choosing.Spell() == ClassicSpell::None ? !OverOrTurns() : !AnimationOver()) { return; }
		Casting = Choosing.Spell();
		if (Casting != ClassicSpell::None) { return SetState(ClassicDoes::Casts); }
		World.LetOthersGo();
		SetState(ClassicDoes::Stands);
	}

	void FClassicPlayer::Casts()
	{
		enum : uint8 { Raises, Cast };
		(void)Fall(Gravity, MostFall);
		Slow(Slows);
		if (Begins()) { return Play(Moves().Casts); }
		if (Part() == Raises && AnimationSteps() == Moves().CastsAt)
		{
			CastsSpell(MarkedPoint().value_or(Place));
			if (StateGiven()) { return; }
			Next();
		}
		if (Part() == Cast && AnimationOver())
		{
			Casting = ClassicSpell::None;
			SetState(ClassicDoes::Stands);
		}
	}

	void FClassicPlayer::Rests()
	{
		enum : uint8 { Raises, Mends, Lowers };
		constexpr uint32 MendsEvery = 32;
		constexpr float MendsShare = 0.01f;
		const std::array<int16, 3>& Shows = Moves().DrawsIn;
		Slow(Slows);
		(void)Fall(Gravity, MostFall);
		if (Part() == Raises)
		{
			Play(Shows[Raises]);
			if (AnimationOver()) { Next(); }
		}
		if (Part() == Mends)
		{
			if (Steps() % MendsEvery == MendsEvery - 1)
			{
				Mend(std::max(1, TruncateToInt32(static_cast<float>(MostLife()) * MendsShare)), false);
			}
			Play(Shows[Mends]);
			constexpr std::array Ends{EClassicButton::Up, EClassicButton::Down, EClassicButton::Left, EClassicButton::Right,
				EClassicButton::Triangle, EClassicButton::Cross, EClassicButton::Square, EClassicButton::Circle};
			if (Life() == MostLife() || std::ranges::any_of(Ends, [this](EClassicButton Each) { return Pad.Pressed(Each); })) { Next(); }
		}
		if (Part() != Lowers) { return; }
		Play(Shows[Lowers]);
		if (AnimationOver()) { SetState(ClassicDoes::Stands); }
	}

	void FClassicPlayer::ShowsCast(const FPoint& At)
	{
		FClassicEffect Shows = World.EffectOf(ClassicSpellsLookFirst(static_cast<uint8>(Character())) ? CastShows : CastShows + 1);
		Shows.Place = At;
		Shows.Picture.Sprite.DisplayList = Layer;
		World.Effects.push_back(std::move(Shows));
	}

	void FClassicPlayer::CastsSpell(const FPoint& At)
	{
		PassLesson(ClassicLesson::Casts);
		ShowsCast(At);
		switch (Casting)
		{
			case ClassicSpell::CallPhozon:
				for (int32 Left = CalledPhozons; 0 < Left; --Left)
				{
					FClassicPhozon* Phozon = FClassicPhozon::Come(World, Flags, FClassicPhozon::EOf::Fight);
					if (Phozon == nullptr) { continue; }
					Phozon->Place = At;
					Phozon->Speed[0] += static_cast<float>(static_cast<int32>(Draw() & 7) - 4);
					Phozon->Speed[1] -= 2.0f;
				}
				break;
			case ClassicSpell::CypherHeal: SetState(ClassicDoes::Rests); break;
			case ClassicSpell::PhozonBurst:
			{
				FClassicBursts& Burst = FClassicBursts::Burst(World, Flags, this, FClassicBursts::EKind::Phozons, At, Side, 0);
				Burst.SetLevels(Burst.LifeLevel(), StrengthLevel());
				break;
			}
			case ClassicSpell::Cyclone:
			{
				const FPoint Ahead{Side * WhirlAhead + Place[0], Place[1] - WhirlOver};
				FClassicMist& Whirl = FClassicMist::Rise(World, Flags, this, FClassicMist::EKind::Whirls, Ahead);
				Whirl.SetLevels(Whirl.LifeLevel(), StrengthLevel());
				break;
			}
			case ClassicSpell::Unseeable: FClassicCharm::Cast(World, Flags, *this, ClassicCharm::Unseen); break;
			case ClassicSpell::Overload: FClassicCharm::Cast(World, Flags, *this, ClassicCharm::Doubles); break;
			case ClassicSpell::RoundShot: CastsHerOwn(); break;
			case ClassicSpell::ShadowArray: FClassicCharm::Cast(World, Flags, *this, ClassicCharm::Shadows); break;
			default: break;
		}
		if (const FClassicSpellRecord* Spell = FindClassicSpell(Casting)) { Stored = std::max(0, Stored - Spell->Cost * CostUnit); }
		// The shot she goes on with herself holds the others yet.
		const bool bHoldsYet = Casting == ClassicSpell::RoundShot && StateGiven();
		if (StateGiven()) { Casting = ClassicSpell::None; }
		if (!bHoldsYet) { World.LetOthersGo(); }
	}
}
