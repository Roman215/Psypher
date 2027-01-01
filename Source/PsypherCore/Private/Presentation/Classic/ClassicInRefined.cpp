#include "Presentation/Classic/ClassicInRefined.h"

#include "../Interface/CockpitGauges.h"

#include "Formats/RefinedParameters.h"
#include "Presentation/Classic/ClassicGauges.h"
#include "Presentation/Interface/ChainView.h"
#include "Presentation/Interface/DamageNumberViews.h"
#include "Simulation/Classic/ClassicFlags.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Interface/ChainCounter.h"
#include "Simulation/Interface/DamageNumbers.h"

#include <algorithm>
#include <utility>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		/** Refined's own places, across then down, and the heights of the groups they stand in. */
		namespace Parameter
		{
			constexpr std::size_t TopGroupY = 5992, BottomGroupY = 5993, MainGauge = 6027, States = 6031, Bosses = 6057;
		}

		/** The shield of her strength stands to the left of her gauge, whose own is her life's; both go so far to the right for it. */
		constexpr float ShieldsApart = 38.0f, MakesRoom = 30.0f;
		/** A number rises from so far over the feet; those of the same moment beside one another. */
		constexpr float NumberUp = 70.0f, NumbersApart = 14.0f;
		constexpr int32 Hundred = 100, Beside = 3;
		/** From what a lesson marks of Classic's gauge to the same of Refined's: her POW, the levels of her life and of her strength, her
		 * stone (none is the first). */
		constexpr std::array<std::array<float, 2>, 5> Marked{{{}, {12.0f, 11.0f}, {4.0f, 3.0f}, {16.0f, 3.0f}, {52.0f, -6.0f}}};

		/** Refined's states by Classic's ailments: it has no picture for a frog. */
		constexpr std::array<std::pair<EClassicAilment, int32>, 6> States{{{EClassicAilment::Flame, StatusNumber::Burn},
			{EClassicAilment::Freeze, StatusNumber::Freeze}, {EClassicAilment::Poison, StatusNumber::Poison}, {EClassicAilment::Dizzy, StatusNumber::Stun},
			{EClassicAilment::Curse, StatusNumber::Curse}, {EClassicAilment::Paralysis, StatusNumber::Bound}}};

		float ShareOf(int32 Part, int32 Whole) { return 0 < Whole ? std::clamp(static_cast<float>(Part) / static_cast<float>(Whole), 0.0f, 1.0f) : 0.0f; }

		/** Each has a bar of its own, as many as Refined has room for; more of them lie on one, as Classic has them. */
		FBossesShown Shown(const FClassicBossGauge& Bosses)
		{
			FBossesShown Made;
			if (!Bosses.IsUp()) { return Made; }
			const FClassicBossGauge::FLives Lives = Bosses.Lives();
			const auto Fought = std::ranges::count_if(Lives, [](const auto& Each) { return Each.Most != 0; });
			std::size_t Place = 0;
			for (const FClassicBossGauge::FLife& Each : Lives)
			{
				if (Each.Most == 0) { continue; }
				FBossShown& Into = Made[Place];
				Into.bStands = true;
				Into.Bar += std::max(Each.Left, 0);
				Into.BarMost += Each.Most;
				if (Fought <= static_cast<std::ptrdiff_t>(Made.size())) { ++Place; }
			}
			for (FBossShown& Each : Made) { Each.Colour[3] = Each.bStands ? 0xFF : 0; }
			return Made;
		}
	}

	struct FClassicInRefined::FGauges
	{
		explicit FGauges(const FRefinedGaugeParts& InParts)
			: Parts(InParts), Hers(Root.Carry<FMainGauge>(*Parts.Artwork)), Strength(Root.Carry<FLevelShield>(*Parts.Artwork))
			, States(Root.Carry<FStateIcons>(*Parts.Artwork)), Bosses(Below.Carry<FBossBars>(*Parts.Artwork)), Chain(*Parts.Artwork), Numbers(*Parts.Artwork)
		{
			for (FWidget* Each : {&Root, &Below})
			{
				Each->View = ClassicViews::Cockpit;
				Each->SetScale(FStageCockpit::Magnified);
			}
			Feet.View = ClassicViews::Bodies;
			Counter.bStands = true;
			const auto At = [this](std::size_t Place) { return std::array{Parts.Parameters->Float(Place), Parts.Parameters->Float(Place + 1)}; };
			const std::array<float, 2> Main = At(Parameter::MainGauge), Upon = At(Parameter::States), Fought = At(Parameter::Bosses);
			Hers.Position = {Main[0] + MakesRoom, Main[1]};
			Strength.Position = {Hers.Position[0] - ShieldsApart, Main[1]};
			States.Position = {Upon[0], Upon[1] + Parts.Parameters->Float(Parameter::TopGroupY) / FStageCockpit::Magnified};
			Bosses.Position = {Fought[0], Fought[1] + Parts.Parameters->Float(Parameter::BottomGroupY) / FStageCockpit::Magnified};
		}

		void StandAtFeet(const FClassicWorld& World, const FClassicPlayer& Her, bool bCalm);

		FRefinedGaugeParts Parts;
		/** Her gauge with the states under it, the bosses' bars, and what stands on the ground. */
		FWidget Root, Below, Feet;
		FMainGauge& Hers;
		FLevelShield& Strength;
		FStateIcons& States;
		FBossBars& Bosses;
		std::vector<FFeetGauge*> OfFoes;
		FFeetGauge* OfHers = nullptr;
		FChainView Chain;
		FChainCounter Counter;
		int32 Told = 0;
		FDamageNumberViews Numbers;
		uint32 Raised = 0;
	};

	FClassicInRefined::FClassicInRefined(const FRefinedGaugeParts& Parts) : Gauges(std::make_unique<FGauges>(Parts)) {}
	FClassicInRefined::~FClassicInRefined() = default;

	void FClassicInRefined::Tell(const FClassicActor& Of, int32 Amount, bool bMended, bool bHers)
	{
		using enum FDamageNumber::EKind;
		const float Across = static_cast<float>(static_cast<int32>(Gauges->Raised++ % Beside) - Beside / 2) * NumbersApart;
		Gauges->Numbers.Raise({bMended ? Healed : bHers ? ToPlayer : ToFoe, Amount, {Of.Place[0] + Across, Of.Place[1] - NumberUp}},
			static_cast<int32>(ClassicViews::Bodies), FDamageNumberViews::HoldsFor(*Gauges->Parts.Parameters));
	}

	void FClassicInRefined::FGauges::StandAtFeet(const FClassicWorld& World, const FClassicPlayer& Her, bool bCalm)
	{
		std::size_t Used = 0;
		if (OfHers != nullptr) { OfHers->bHidden = true; }
		for (const auto& Actor : World.Actors())
		{
			const FClassicCharacter* const Of = Actor->AsCharacter();
			if (bCalm || Of == nullptr || !Of->Picture.bShown || Of->bGone || Of->IsGripped() || !Of->ShowsLife()) { continue; }
			const bool bHers = Of == &Her;
			const float Life = ShareOf(Of->Life(), Of->MostLife());
			const FClassicStanding Standing = bHers ? FClassicStanding::Of(Her) : FClassicStanding();
			// Refined shows hers only while some of it is gone.
			if (bHers && 1.0f <= Life && 1.0f <= Standing.PowShare) { continue; }
			if (bHers && OfHers == nullptr) { OfHers = &Feet.Carry<FFeetGauge>(*Parts.Artwork, true); }
			if (!bHers && Used == OfFoes.size()) { OfFoes.push_back(&Feet.Carry<FFeetGauge>(*Parts.Artwork, false)); }
			FFeetGauge& Gauge = bHers ? *OfHers : *OfFoes[Used++];
			Gauge.bHidden = false;
			Gauge.Position = {World.Around(Of->Place[0]), Of->Place[1]};
			Gauge.Show(Life, Standing.PowShare);
		}
		for (; Used < OfFoes.size(); ++Used) { OfFoes[Used]->bHidden = true; }
	}

	void FClassicInRefined::Step(const FNow& Now)
	{
		FGauges& Is = *Gauges;
		const FClassicPlayer& Her = Now.Her;
		const FClassicStanding Standing = FClassicStanding::Of(Her);
		Is.Hers.Stand({.HitPoints = Standing.Life, .MostHitPoints = Standing.MostLife, .Power = Standing.PowShare * Hundred, .MostPower = Hundred,
			.PhozonPoints = static_cast<float>(Her.Stock()) / Hundred, .MostPhozonPoints = static_cast<float>(Her.MostStock() / Hundred), .Character = Is.Parts.Character,
			.Level = Standing.LifeLevel, .LevelShare = Standing.LifeLevelShare});
		Is.Strength.Show(Standing.StrengthLevel, Standing.StrengthLevelShare);

		FStatesShown Upon;
		for (const auto& [Ailment, State] : States)
		{
			Upon[static_cast<std::size_t>(State)] = {Her.Ailment(Ailment), Her.LeftOf(Ailment)};
		}
		Is.States.Show(Upon);
		Is.Bosses.Show(Shown(Now.Bosses), std::nullopt, *Is.Parts.Parameters);

		const FClassicChain& Row = Now.Chain.Row();
		if (const int32 Told = Row.Told(); std::exchange(Is.Told, Told) != Told)
		{
			if (Told == 0) { Is.Counter.Break(false); }
			else { Is.Counter.Show(Told, Row.Lasting()); }
		}
		Is.Counter.Logic();
		Is.Counter.Finish();
		Is.Chain.Follow(Is.Counter, *Is.Parts.Parameters, Now.Beside);
		Is.Root.Position[0] = -Now.Beside;
		Is.Numbers.Advance([&Now](float X) { return Now.World.Around(X); });
		Is.StandAtFeet(Now.World, Her, Now.bCalm);
	}

	std::array<float, 2> FClassicInRefined::MarksOff(int32 Mark)
	{
		const std::size_t Index = static_cast<std::size_t>(Mark);
		return Index < Marked.size() ? Marked[Index] : std::array<float, 2>{};
	}

	void FClassicInRefined::Draw(FDisplayList& List, const FSeen& Seen)
	{
		FGauges& Is = *Gauges;
		Is.Feet.Draw(List);
		Is.Numbers.Draw(List);
		if (Seen.bGauge) { Is.Root.Draw(List); }
		if (Seen.bBosses) { Is.Below.Draw(List); }
		if (Seen.bRow) { Is.Chain.Draw(List); }
		for (FWidget* Each : {&Is.Feet, &Is.Root, &Is.Below}) { Each->Step(); }
		Is.Numbers.Step();
		Is.Chain.Step();
	}
}
