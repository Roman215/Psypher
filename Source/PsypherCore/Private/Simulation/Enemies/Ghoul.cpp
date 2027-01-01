#include "Simulation/Enemies/Ghoul.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/ObjectFlags.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** The attack its ghostly body carries while its shield is raised. */
		constexpr int32 GhostAttack = 0x210;
		/** Its strike's wind-up. */
		constexpr int32 StrikeWindUp = 20012;
		/** The larger variant's size. */
		constexpr float LargerScale = 1.1f;
		/** The three ghouls' zones, each type its own (left, top, right, bottom, relative to its body facing right). */
		constexpr std::array<float, 4> Zones[] = {
			{60.0f, -100.0f, 400.0f, 0.0f},
			{60.0f, -20.0f, 500.0f, 20.0f},
			{300.0f, 100.0f, 400.0f, 400.0f},
		};
	}

	FGhoul::FGhoul(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 InType, int32 InVariant)
		: FShieldedEnemy(BodyAnimations, InParameters, InRandom)
	{
		ObjectType = InType;
		Variant = InVariant;
		// Its light is lit from its making and never put out.
		BodyLight = {true, {0.0f, -14.0f}, {0, 0, 0x33, 0}, 120.0f};
	}

	void FGhoul::ClassSetUp()
	{
		FShieldedEnemy::ClassSetUp();
		if (Variant == 1)
		{
			DrawScale = {LargerScale, LargerScale};
		}
	}

	bool FGhoul::ShieldMayRise() const
	{
		// The larger variant, once solid, stays solid.
		return Variant != 1 && FShieldedEnemy::ShieldMayRise();
	}

	void FGhoul::ClassBeforeStep()
	{
		// Ghostly, it hurts to the touch; bodies never push it.
		if (ShieldRaised())
		{
			AttackId = GhostAttack;
		}
		ObjectFlags[0] |= Object::NoPush;
		FShieldedEnemy::ClassBeforeStep();
	}

	const std::array<float, 4>* FGhoul::Zone(int32 Index) const
	{
		return 0 <= Index && Index < static_cast<int32>(std::size(Zones)) ? &Zones[Index] : nullptr;
	}

	bool FGhoul::ChooseAttacking()
	{
		// Its target behind it, it turns; else it prowls toward it.
		if (Target == nullptr || !Target->CanBeTargeted())
		{
			return false;
		}
		const FTargetMeasure Measure = MeasureTarget(*Target);
		Request(Measure.bBehind ? ObjectAction::Turn : GhoulAction::Prowl);
		return true;
	}

	bool FGhoul::EngagedTargetable() const
	{
		return Engaged != nullptr && Engaged->CanBeTargeted();
	}

	void FGhoul::StrikeStart(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Stopped; its shield lowered when raised.
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				if (!ShieldRaised())
				{
					Sequence.SetStep(Level, 1);
					return;
				}
			}
			if (LowerShieldSteps(Level + 1))
			{
				Sequence.SetStep(Level, 1);
			}
			return;
		case 1:
			if (PlayToEnd(Level + 1, StrikeWindUp))
			{
				Sequence.SetStep(Level, 2);
			}
			return;
		default:
			return;
		}
	}
}
