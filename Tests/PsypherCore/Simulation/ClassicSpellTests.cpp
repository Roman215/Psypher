#include "Simulation/Classic/ClassicLessons.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicShots.h"
#include "Simulation/Classic/ClassicSpells.h"
#include "Support/ClassicFixture.h"
#include "Support/ClassicPlay.h"

#include <algorithm>
#include <cmath>

using namespace Psypher;
using namespace Psypher::Simulation;

namespace
{
	using EState = FClassicSpellRing::EState;

	/** Gwendolyn alone on the flat ground, strong enough for some spells and with phozons stored. */
	struct FCaster
	{
		/** Her poses go round, as her holding of the stone does. */
		const FSpriteAnimationSet Set = []
		{
			FSpriteAnimationSet Looping = Tests::Animations(0x100, 3);
			Looping.Keys.back().Flags |= SpriteKeyFlags::Jump;
			Looping.Keys.back().Jump = 0;
			return Looping;
		}();
		FClassicWorld World;
		FClassicPad Pad;
		FClassicFlags Flags;
		FClassicLessons Lessons;
		FClassicPlayer* Her = nullptr;

		explicit FCaster(int32 Strength = 10, int32 Stock = 300, Tests::FMakesPlayer Make = MakeClassicGwendolyn)
		{
			Tests::PlayOnFlatGround(World, [this](const FClassicArtFiles&) { return FClassicArt{&Set, 1}; });
			Her = &Tests::AddPlayer(World, Pad, Flags, Make);
			World.Played = Her;
			World.Lessons = &Lessons;
			Her->Place = {5000.0f, 1000.0f};
			FClassicPlayerKept Kept = Her->Keep();
			Kept.StrengthLevel = Strength;
			Kept.Stock = Stock;
			Her->PutBack(Kept);
		}

		void Play(const char* Text)
		{
			for (const FPadState& Held : Tests::Script(Text))
			{
				Pad.TakeButtons(Flags);
				Pad.Advance(Held, true);
				World.Step(false);
				World.Settle(false);
				World.Show(false);
			}
		}

		/** The mists and whirls about. */
		int32 Mists() const
		{
			return static_cast<int32>(std::ranges::count_if(World.Actors(), [](const auto& Each)
			{
				FClassicCharacter* Body = Each->AsCharacter();
				return Body != nullptr && Body->AsMist() != nullptr && !Body->bGone;
			}));
		}
	};

	/** A pad that holds what a script says at each of its steps. */
	struct FPads
	{
		FClassicPad Pad;
		FClassicFlags Flags;

		const FClassicPad& Hold(const char* Text)
		{
			for (const FPadState& Held : Tests::Script(Text))
			{
				Pad.TakeButtons(Flags);
				Pad.Advance(Held, true);
			}
			return Pad;
		}
	};
}

TEST_CASE("Classic's spells are had from a strength level on, in the ring's order", "[Simulation][ClassicSpells]")
{
	CHECK(ClassicSpellsOf(0x06, 0) == std::vector<int32>{ClassicSpell::Cyclone});
	CHECK(ClassicSpellsOf(0x06, 9) == std::vector<int32>{ClassicSpell::Cyclone});
	CHECK(ClassicSpellsOf(0x06, 10) == std::vector<int32>{ClassicSpell::Cyclone, ClassicSpell::Unseeable});
	CHECK(ClassicSpellsOf(0x06, 40) == std::vector<int32>{4, 5, 3, 6, 1, 7});
	CHECK(ClassicSpellsOf(0x16, 5) == std::vector<int32>{ClassicSpell::Cyclone, ClassicSpell::CypherHeal});
	CHECK(ClassicSpellsOf(0x1F, 0) == std::vector<int32>{ClassicSpell::RoundShot});
	CHECK(ClassicSpellsOf(0x30, 40).empty());

	REQUIRE(FindClassicSpell(ClassicSpell::ShadowArray) != nullptr);
	CHECK(FindClassicSpell(ClassicSpell::ShadowArray)->Cost == 3);
	CHECK(FindClassicSpell(ClassicSpell::Cyclone)->Name == 0x737);
	CHECK(FindClassicSpell(ClassicSpell::Protection)->Tells == 0x744);
	CHECK(FindClassicSpell(ClassicSpell::Count) == nullptr);
	CHECK(ClassicSpellsLookFirst(0x06));
	CHECK(ClassicSpellsLookFirst(0x5F));
	CHECK_FALSE(ClassicSpellsLookFirst(0x1F));
}

TEST_CASE("Classic's ring of spells opens, listens once the spells stand, goes round, and takes only what she can pay for", "[Simulation][ClassicSpells]")
{
	FPads Pads;
	FClassicSpellRing Ring;
	Ring.Open({ClassicSpell::Cyclone, ClassicSpell::Unseeable, ClassicSpell::PhozonBurst}, nullptr);
	CHECK(Ring.Spell() == ClassicSpell::Cyclone);
	for (int32 Step = 0; Step < FClassicSpellRing::OpensFor; ++Step) { Ring.Step({Pads.Hold("1"), 0, nullptr}); }
	CHECK(Ring.Now() == EState::Opens);
	CHECK(Ring.Turned() < FClassicSpellRing::LastTurn);
	// The spells came out from the tenth step, and in the last they stand.
	CHECK(Ring.Drawn().Step == FClassicSpellRing::OpensFor - 1);
	Ring.Step({Pads.Hold("1"), 0, nullptr});
	CHECK(Ring.Now() == EState::Chooses);
	CHECK(Ring.Turned() == FClassicSpellRing::LastTurn);

	Ring.Step({Pads.Hold("1 1:R"), 0, nullptr});
	CHECK(Ring.Spell() == ClassicSpell::Unseeable);
	Ring.Step({Pads.Hold("1 1:L"), 0, nullptr});
	Ring.Step({Pads.Hold("1 1:U"), 0, nullptr});
	CHECK(Ring.Place() == 2);
	CHECK(Ring.Spell() == ClassicSpell::PhozonBurst);
	// What costs two hundred is not taken with one.
	Ring.Step({Pads.Hold("1 1:X"), 1, nullptr});
	CHECK(Ring.Now() == EState::Chooses);
	Ring.Step({Pads.Hold("1 1:X"), 2, nullptr});
	CHECK(Ring.Now() == EState::Closes);
	CHECK(Ring.Spell() == ClassicSpell::PhozonBurst);
	// The step it is taken counts as the first of the closing.
	for (int32 Step = 1; Step < FClassicSpellRing::ClosesFor; ++Step) { Ring.Step({Pads.Hold("1"), 0, nullptr}); }
	CHECK(Ring.Now() == EState::Closes);
	Ring.Step({Pads.Hold("1"), 0, nullptr});
	CHECK(Ring.IsShut());

	// Left, it takes nothing.
	Ring.Open({ClassicSpell::Cyclone}, nullptr);
	for (int32 Step = 0; Step <= FClassicSpellRing::OpensFor; ++Step) { Ring.Step({Pads.Hold("1"), 0, nullptr}); }
	Ring.Step({Pads.Hold("1 1:O"), 9, nullptr});
	CHECK(Ring.Now() == EState::Closes);
	CHECK(Ring.Spell() == ClassicSpell::None);
	CHECK(Ring.Place() == -1);
}

TEST_CASE("Classic's Gwendolyn opens the ring of spells, passes its lessons, and casts what she took for what it costs", "[Simulation][ClassicSpells]")
{
	FCaster Caster;
	Caster.Lessons.Wait(ClassicLesson::OpensRing);
	Caster.Play("1:L1 40");
	CHECK(Caster.Her->State() == ClassicDoes::ChoosesSpell);
	CHECK(Caster.Her->SpellRing().Now() == EState::Chooses);
	CHECK(Caster.World.HoldsOthers());
	CHECK(Caster.Lessons.IsDone());

	Caster.Lessons.Wait(ClassicLesson::Casts);
	Caster.Play("1:X 100");
	CHECK(Caster.Lessons.IsDone());
	CHECK(Caster.Her->Stock() == 200);
	CHECK(Caster.Mists() == 1);
	CHECK(Caster.Her->State() == ClassicDoes::Stands);
	CHECK_FALSE(Caster.World.HoldsOthers());

	// Left, the ring takes nothing from her and she stands again.
	Caster.Play("1:L1 40 1:O 80");
	CHECK(Caster.Her->State() == ClassicDoes::Stands);
	CHECK(Caster.Her->Stock() == 200);
	CHECK_FALSE(Caster.World.HoldsOthers());
}

TEST_CASE("Classic's Cornelius casts the spell that heals: he pays, lets the others go and rests until he is whole", "[Simulation][ClassicSpells]")
{
	FCaster Caster(10, 300, MakeClassicCornelius);
	FClassicPlayerKept Kept = Caster.Her->Keep();
	Kept.Life = Caster.Her->MostLife() - 3;
	Caster.Her->PutBack(Kept);
	Caster.Play("1:L1 40 1:R 10 1:X 75");
	CHECK(Caster.Her->State() == ClassicDoes::Rests);
	CHECK(Caster.Her->Stock() == 200);
	CHECK_FALSE(Caster.World.HoldsOthers());
	CHECK(Caster.Her->Life() < Caster.Her->MostLife());
	Caster.Play("140");
	CHECK(Caster.Her->Life() == Caster.Her->MostLife());
	CHECK(Caster.Her->State() == ClassicDoes::Stands);
}

TEST_CASE("Classic's whirls go on ahead, and of five about the first goes as another comes", "[Simulation][ClassicSpells]")
{
	FCaster Caster;
	FClassicMist& First = FClassicMist::Rise(Caster.World, Caster.Flags, Caster.Her, FClassicMist::EKind::Whirls, {5100.0f, 1000.0f});
	for (int32 Each = 1; Each < 5; ++Each) { FClassicMist::Rise(Caster.World, Caster.Flags, Caster.Her, FClassicMist::EKind::Whirls, {5100.0f, 1000.0f}); }
	CHECK(Caster.Mists() == 5);
	FClassicMist::Rise(Caster.World, Caster.Flags, Caster.Her, FClassicMist::EKind::Whirls, {5100.0f, 1000.0f});
	CHECK(First.bGone);
	CHECK(Caster.Mists() == 5);

	// A mist of a mix counts the whirls among the mists, but makes none of them go.
	Caster.Play("1");
	for (int32 Each = 0; Each < 2; ++Each) { FClassicMist::Rise(Caster.World, Caster.Flags, Caster.Her, FClassicMist::EKind::Curses, {5000.0f, 1000.0f}); }
	CHECK(Caster.Mists() == 7);
	FClassicMist& Whirl = FClassicMist::Rise(Caster.World, Caster.Flags, Caster.Her, FClassicMist::EKind::Whirls, {5100.0f, 1000.0f});
	Caster.Play("2");
	CHECK(Whirl.Place[0] == 5100.0f + 8.0f * Caster.Her->Side);
	CHECK(Caster.Mists() == 7);
}

TEST_CASE("Classic's unseen charm keeps blows and ailments off her and darkens her until it is gone", "[Simulation][ClassicSpells]")
{
	FCaster Caster;
	FClassicCharm::Cast(Caster.World, Caster.Flags, *Caster.Her, ClassicCharm::Unseen);
	// Each part of the charm darkens her anew, the second as she has come two thirds of the way.
	Caster.Play("40");
	CHECK(Caster.Her->IsUnstruck());
	CHECK_FALSE(Caster.Her->CanBeAimedAt());
	CHECK(Caster.Her->Tint()[0] > 0.05f);
	Caster.Play("30");
	CHECK(Caster.Her->Tint()[0] < 0.01f);
	CHECK(std::fabs(Caster.Her->Tint()[3] - 0.502f) < 0.01f);
	Caster.Her->SetAilment(EClassicAilment::Poison, 1);
	CHECK(Caster.Her->Ailment(EClassicAilment::Poison) == 0);

	const auto IsWhole = [&Caster] { return (Caster.Her->Picture.Sprite.Flags & SpriteFlags::ForceGroup) != 0; };
	CHECK(IsWhole());

	// The charm fades and dies first; then she comes to light again over half a second.
	int32 Steps = 0;
	while (Caster.Her->IsUnder(ClassicCharm::Unseen) && Steps < 1900)
	{
		Caster.Play("1");
		++Steps;
	}
	CHECK(1780 < Steps);
	CHECK(Steps < 1900);
	Caster.Play("2");
	CHECK(Caster.Her->Tint()[3] < 0.6f);
	CHECK_FALSE(IsWhole());
	Caster.Play("15");
	CHECK(0.7f < Caster.Her->Tint()[3]);
	CHECK(Caster.Her->Tint()[3] < 0.9f);
	Caster.Play("20");
	CHECK(Caster.Her->Tint() == FClassicActor::FColour{1.0f, 1.0f, 1.0f, 1.0f});
	CHECK_FALSE(Caster.Her->IsUnstruck());
	Caster.Her->SetAilment(EClassicAilment::Poison, 1);
	CHECK(Caster.Her->Ailment(EClassicAilment::Poison) == 1);
}

TEST_CASE("Classic's shadow charm has three shadows strike after each blow of hers, each later than the one before", "[Simulation][ClassicSpells]")
{
	FCaster Caster;
	FClassicCharm::Cast(Caster.World, Caster.Flags, *Caster.Her, ClassicCharm::Shadows);
	Caster.Play("1");
	// Nothing but they come of her blow.
	const std::size_t Before = Caster.World.Actors().size();
	Caster.Play("1:S 2");
	REQUIRE(Caster.World.Actors().size() == Before + 3);
	std::vector<const FClassicActor*> Shadows;
	for (const auto& Each : Caster.World.Actors())
	{
		if (Each->Parent == Caster.Her) { Shadows.push_back(Each.get()); }
	}
	REQUIRE(Shadows.size() == 3);
	CHECK(Shadows[0]->Tint()[2] == 1.0f);
	CHECK(Shadows[2]->Tint()[0] < Shadows[0]->Tint()[0]);
	// Each shows itself six steps after the one before.
	CHECK(Shadows[0]->bHidden);
	for (int32 Step = 0; Step < 10 && Shadows[0]->bHidden; ++Step) { Caster.Play("1"); }
	CHECK_FALSE(Shadows[0]->bHidden);
	CHECK(Shadows[1]->bHidden);
	Caster.Play("5");
	CHECK(Shadows[1]->bHidden);
	Caster.Play("1");
	CHECK_FALSE(Shadows[1]->bHidden);
	CHECK(Shadows[2]->bHidden);
	Caster.Play("80");
	CHECK(std::ranges::all_of(Shadows, [&Caster](const FClassicActor* Each)
	{
		return std::ranges::none_of(Caster.World.Actors(), [Each](const auto& Actor) { return Actor.get() == Each && !Actor->bGone; });
	}));
}

TEST_CASE("Classic's mix bursts and curses keep to the ground, and the phozon burst of a spell does not", "[Simulation][ClassicSpells]")
{
	FCaster Caster;
	FClassicBursts& Flames = FClassicBursts::Burst(Caster.World, Caster.Flags, Caster.Her, FClassicBursts::EKind::Flames, {5200.0f, 960.0f}, 1.0f, 0);
	FClassicBursts& Phozons = FClassicBursts::Burst(Caster.World, Caster.Flags, Caster.Her, FClassicBursts::EKind::Phozons, {5300.0f, 900.0f}, 1.0f, 0);
	Caster.Play("1");
	CHECK(Flames.Place[1] == 1000.0f);
	CHECK(Phozons.Place[1] == 900.0f);
	CHECK(Phozons.Layer != Flames.Layer);
}
