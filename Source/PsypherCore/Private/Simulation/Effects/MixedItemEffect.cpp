#include "Simulation/Effects/MixedItemEffect.h"

#include "Presentation/StageItemPose.h"
#include "Simulation/ArrangementDrops.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <cmath>

namespace Psypher
{
	namespace
	{
		/** The mixing's parameters (MAGICMIX.EFFECT_*): the frames before it homes, its speed, its homing's first rate and
		 * the frames it sharpens over, and what its icon shrinks by a frame. */
		constexpr std::size_t HomingWait = 5946, FlightSpeed = 5947, HomingRate = 5948, HomingRateFrames = 5949,
			ShrinkStep = 5955;

		/** Its sequence's steps (the second level). */
		constexpr uint16 Shrinking = 0, SettingOff = 1, Homing = 2, Bursting = 3;

		/** The on-memory sprite's icon frame it starts as; the common effects' glow under it, its streak and its bursts
		 * (four looks). */
		constexpr int32 IconFrame = 0x1F9, GlowAnimation = 0x1E6, Streak = 0xA9, Bursts = 0xAA;

		/** Its icon gone, its streak's scale, its burst's, and the reach it bursts within. */
		constexpr float Gone = 0.1f, StreakScale = 0.5f, BurstScale = 0.8f, Reached = 32.0f;
		constexpr float Epsilon = 1.1920929e-07f;
		/** The interface's view, over everything. */
		constexpr int32 InterfaceView = 0x3D;
	}

	FMixedItemEffect::FMixedItemEffect(FStageEffects& Manager, int32 Kind, uint16 Serial, const FRefinedObjects& InObjects,
		int32 Item, int8 Grade, std::array<float, 2> InTarget)
		: FStageEffect(Manager, Kind, Serial), Objects(InObjects), Number(Item), ItemGrade(Grade), Target(InTarget)
	{
	}

	void FMixedItemEffect::ClassStep(uint16)
	{
		switch (Sequence.Steps()[1])
		{
		case Shrinking: Shrink(); break;
		case SettingOff: SetOff(); break;
		case Homing: Home(); break;
		case Bursting: Burst(); break;
		default: break;
		}
		if (const std::shared_ptr<FStageEffect> Under = Glow.lock())
		{
			Under->View = EffectSprite.DisplayList;
			Under->Layer = EffectSprite.Priority;
			Under->Place = Place;
			Under->Scale = {Scale[0] * 0.5f, Scale[1] * 0.5f};
		}
	}

	void FMixedItemEffect::Shrink()
	{
		if (Sequence.OnEntry(1, true))
		{
			Presentation::ChangeItemAnimation(EffectSprite, Number, &Events);
			if (UsesAuthoredDropGrade(Number))
			{
				Presentation::ApplyItemGrade(EffectSprite, ItemGrade);
			}
			Glow = Effects.MakeCommon(StageEffectKind::Plain, GlowAnimation, {0.0f, 0.0f}).weak_from_this();
		}
		Scale[0] -= Objects.Parameters().Float(ShrinkStep);
		Scale[1] = Scale[0];
		if (Scale[0] < Gone)
		{
			if (const std::shared_ptr<FStageEffect> Under = Glow.lock())
			{
				Under->End();
			}
			Glow.reset();
			Sequence.NextStep(1);
		}
	}

	void FMixedItemEffect::SetOff()
	{
		const FRefinedParameters& Parameters = Objects.Parameters();
		if (Sequence.OnEntry(1, true))
		{
			const float Across = Combat::RandomBetween(Effects.Random(), -10.0f, 10.0f);
			const float Length = std::sqrt(Across * Across + 100.0f);
			if (Epsilon <= Length)
			{
				const float Rate = Parameters.Float(FlightSpeed) / Length;
				Speed = {Across * Rate, Rate * -10.0f};
			}
			else
			{
				Speed = {0.0f, 0.0f};
			}
			if (const FSpriteAnimationSet* Common = Effects.CommonEffects())
			{
				ResetSprite(*Common, Streak);
			}
			Scale = {StreakScale, StreakScale};
		}
		if (static_cast<uint32>(Parameters.Int(HomingWait)) <= Sequence.Ages()[1])
		{
			Sequence.SetStep(1, Homing);
		}
	}

	void FMixedItemEffect::Home()
	{
		const FRefinedParameters& Parameters = Objects.Parameters();
		const float First = Parameters.Float(HomingRate);
		const int32 Frames = Parameters.Int(HomingRateFrames);
		const int32 Age = static_cast<int32>(Sequence.Ages()[1]);
		if (HomeOn(Target, Parameters.Float(FlightSpeed), First, Reached, Frames))
		{
			Sequence.SetStep(1, Bursting);
			return;
		}
		// It is not turned along its way, and thins as it homes the more sharply.
		Turn = 0.0f;
		const float Share = Age < Frames
			? First + ((1.0f - First) * static_cast<float>(Age)) / static_cast<float>(Frames) : 1.0f;
		Scale[0] = Scale[1] = (Share * -0.75f + 1.0f) * 0.5f;
	}

	void FMixedItemEffect::Burst()
	{
		// Its burst ends it as its animation marks its end.
		if (Sequence.OnEntry(1, true))
		{
			Place = Target;
			Speed = {0.0f, 0.0f};
			Scale = {BurstScale, BurstScale};
			Events = {};
			SetRefinedSpritePose(EffectSprite, Bursts + Combat::RandomInt(Effects.Random(), 0, 4), 0.0f, &Events);
		}
	}

	void SendMixedItem(FRefinedObjects& Objects, int32 Item, int8 Grade, std::array<float, 2> From, float Scale,
		std::array<float, 2> Target)
	{
		const FSpriteAnimationSet* OnMemory = Objects.ItemAnimations();
		if (OnMemory == nullptr)
		{
			return;
		}
		FMixedItemEffect& Effect = Objects.Effects().MakeOf<FMixedItemEffect>(StageEffectKind::MixedItem, Objects, Item,
			Grade, Target);
		Effect.SetAnimation(*OnMemory, IconFrame);
		Effect.Layer = 4;
		Effect.View = InterfaceView;
		Effect.Place = From;
		Effect.Scale = {Scale, Scale};
	}
}
