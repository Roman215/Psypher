#include "Simulation/Shots/OswaldEnemyShots.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/OswaldEnemy.h"
#include "Simulation/Enemies/OswaldEnemyParameters.h"
#include "Simulation/RefinedSpriteEvents.h"

#include <algorithm>

namespace Psypher
{
	namespace Parameter = OswaldEnemyParameter;

	namespace
	{
		/** The second sprite of his spells and waves plays before bodies of its rank. */
		constexpr int32 OverPriority = 1;
		/** A fire wave's flame glow. */
		constexpr int32 WaveGlow = 0x183;

		/** One draw among three of a wave's looks, alike in weight. */
		int32 PickLook(Simulation::FMersenneTwister& Random, const int32 (&Looks)[3])
		{
			constexpr int32 Weights[] = {0x4CCC, 0x4CCC, 0x4CCC};
			return Combat::WeightedPick(Random, Looks, Weights, 0xE664u);
		}
	}

	void FOswaldDrainFire::VanishStep()
	{
		if (Sequence.OnEntry(0))
		{
			FRefinedObject* Drainer = Owner();
			if (Drainer != nullptr && Drainer->ObjectType == FOswaldEnemy::Type && Drainer->HitPoints != 0)
			{
				const float Share = Parameters.Float(Parameter::AbsorbHoldHeal);
				Drainer->Heal(static_cast<int32>(Share * static_cast<float>(Drainer->MostHitPoints())), true, false);
				const int32 Given = static_cast<int32>(Parameters.Float(Parameter::AbsorbHoldPhozons));
				Drainer->PhozonsTaken = std::max(0, Given + Drainer->PhozonsTaken);
			}
		}
		FRefinedShot::VanishStep();
	}

	FOswaldLayeredShot::FOswaldLayeredShot(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, InLook, Place, Direction, InDelay)
	{
		SetSpriteCount(2);
	}

	void FOswaldLayeredShot::AnimationSet()
	{
		Simulation::FSprite& Over = *SpriteAt(1);
		const int32 Animation = BodySprite.Animation + 1;
		if (Over.Animation != Animation)
		{
			SetRefinedSpritePose(Over, Animation, 0.0f, &ExtraEvents[0]);
		}
		Over.Priority = OverPriority;
	}

	void FOswaldLayeredShot::SyncSprites()
	{
		// Kept with its body: all its drawing state but its layer, its priority an offset.
		Simulation::FSprite& Over = *SpriteAt(1);
		Over.Flags |= Simulation::SpriteFlags::OffsetPriority;
		CopySpriteState(Over, BodySprite, SpritePart::All & ~SpritePart::Layer);
	}

	FOswaldFireWave::FOswaldFireWave(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, InLook, Place, Direction, InDelay), Row(InLook.Row)
	{
		SetSpriteCount(2);
	}

	void FOswaldFireWave::AnimationSet()
	{
		Simulation::FSprite& Over = *SpriteAt(1);
		if (Over.Animation != WaveGlow)
		{
			SetRefinedSpritePose(Over, WaveGlow, 0.0f, &ExtraEvents[0]);
		}
		Over.Priority = OverPriority;
	}

	void FOswaldFireWave::SyncSprites()
	{
		// Kept with its body: all its drawing state but its layer, its priority an offset.
		Simulation::FSprite& Over = *SpriteAt(1);
		Over.Flags |= Simulation::SpriteFlags::OffsetPriority;
		CopySpriteState(Over, BodySprite, SpritePart::All & ~SpritePart::Layer);
	}

	void FOswaldFireWave::DressShot(int32 Kind, FShotLook& Look)
	{
		// In its own animations: the row's next wave, one further on; or its last, larger.
		if (Kind == OswaldEnemyShot::LastFireWave)
		{
			constexpr int32 Looks[] = {0x189, 0x18A, 0x18B};
			const int32 Wave = PickLook(Random, Looks);
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Poses[3] = Wave;
			Look.Scale = std::array<float, 2>{1.5f, 1.5f};
		}
		else if (Kind == OswaldEnemyShot::FireWave)
		{
			constexpr int32 Looks[] = {0x184, 0x186, 0x188};
			const int32 Wave = PickLook(Random, Looks);
			Look = FShotLook{};
			Look.Animations = &Animations;
			Look.Row = {Row.Index + 1, Row.Count, Row.Every};
			Look.Poses[3] = Wave;
		}
	}

	bool FOswaldFireWave::FlightEnds(uint32 Level)
	{
		if (Sequence.Steps()[Level] == 0 && static_cast<uint32>(Row.Every) < Sequence.Ages()[Level])
		{
			LooseNext();
			Sequence.NextStep(Level);
		}
		return false;
	}

	void FOswaldFireWave::LooseNext()
	{
		// How far ahead the next stands, by the look this one wears.
		constexpr float Apart[] = {320.0f, 300.0f, 300.0f, 300.0f, 280.0f};
		const uint32 Look = static_cast<uint32>(BodySprite.Animation - 0x184);
		const float Ahead = Look < 5u ? Apart[Look] : 300.0f;
		const std::array<float, 2> Place = Body.Motion.Position;
		const std::array<float, 2> Way = {FacingX, 0.0f};
		if (Row.Index < Row.Count - 1)
		{
			const float Off = Combat::RandomBetween(Random, -80.0f, 40.0f);
			LaunchShot(OswaldEnemyShot::FireWave, {(Off + Ahead) * FacingX + Place[0], Place[1]}, Way);
		}
		else
		{
			LaunchShot(OswaldEnemyShot::LastFireWave, {Place[0] + (Ahead + 60.0f) * FacingX, Place[1]}, Way);
		}
	}
}
