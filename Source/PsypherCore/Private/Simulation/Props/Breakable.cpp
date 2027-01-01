#include "Simulation/Props/Breakable.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/FragmentEffect.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Text/GameTables.h"

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** Readied after its entrance. */
		constexpr uint16 Ready = 1;

		/** Each variant's share of its row's hit points, and its standing and breaking animations. */
		struct FBreakableLook
		{
			float HitPointShare;
			int32 Standing, Breaking;
		};
		constexpr FBreakableLook Looks[FBreakable::Variants] = {
			{0.5f, 0, 1}, {0.5f, 2, 3}, {0.5f, 4, 5},                                    // phozon crystals
			{1.0f, 0, 1}, {1.0f, 2, 3}, {1.0f, 4, 5},                                    // bones
			{1.0f, 0, 1}, {1.0f, 0xB, 0xC}, {1.0f, 0x19, 0x1A},                          // pots
			{1.0f, 0, 1}, {1.0f, 0xB, 0xC},                                              // the other pots
			{1.0f, 0, 1}, {1.0f, 2, 3}, {1.0f, 4, 5}, {1.0f, 6, 7}, {1.0f, 8, 9},        // snowmen
			{1.0f, 0xA, 0xB}, {1.0f, 0xC, 0xD}, {1.0f, 0xE, 0xF},
			{1.0f, 0, 1}, {1.0f, 6, 7}, {1.0f, 0, 1},                                    // wooden boxes
			{1.0f, 0, 1}, {1.0f, 5, 6}, {1.0f, 8, 9},                                    // barrels
			{1.0f, 0, 1},                                                                // the dove's nest
			{1.0f, 0, 3}, {1.0f, 1, 4}, {1.0f, 2, 5},                                    // stones
			{1.0f, 0, 1},                                                                // the salamander's egg
			{1.0f, 0, 2}, {1.0f, 1, 3},                                                  // fake gargoyles
			{1.0f, 0, 1},                                                                // the snail's shell
			{1.0f, 0, 1}, {1.0f, 4, 5},                                                  // fruit
		};

		/** Each variant's pieces, a run of its own animations (none: -1); the fruit has none. */
		struct FPieces
		{
			int32 First, Last;
		};
		constexpr FPieces Pieces[] = {
			{8, 14}, {16, 24}, {26, 33}, {8, 18}, {20, 28}, {30, 34}, {2, 10}, {13, 24}, {27, 47}, {3, 10}, {14, 24},
			{-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1},
			{2, 5}, {8, 11}, {2, 5}, {2, 4}, {7, 7}, {10, 11}, {-1, -1}, {7, 13}, {15, 21}, {23, 30}, {-1, -1},
			{5, 19}, {21, 33}, {2, 6},
		};

		/** The parameters of the pieces' flight: each variant's preset, and the presets' five values each (the speed,
		 * the least and most added to it, the spread's angle either side of straight up, the most pieces). */
		constexpr std::size_t FirstPreset = 459, PresetSpeed = 494, PresetStride = 5;

		/** The egg's shell stays where it broke; the bones turn from the blow; the fruit hangs. */
		constexpr int32 Egg = 29, FirstBone = 3, LastBone = 5, Bone = 3, FirstFruit = 33;
	}

	FBreakable::FBreakable(const FSpriteAnimationSet& BreakableAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom, int32 BreakableVariant)
		: FRefinedObject(BreakableAnimations, InParameters, InRandom)
	{
		ObjectType = Type;
		Variant = BreakableVariant;
		bStaysFelled = Variant == Egg;
		bKeepsColoursFallen = true;
		// Its end is no kill to be shown.
		bQuietEnd = true;
	}

	bool FBreakable::Floats() const
	{
		return FirstFruit <= Variant;
	}

	int32 FBreakable::MapAnimation(int32 Request)
	{
		if (Variant < 0 || Variants <= Variant)
		{
			return -1;
		}
		const FBreakableLook& Look = Looks[Variant];
		switch (Request)
		{
		case 10000:
			return Look.Standing;
		case 10030:
			return Look.Breaking;
		default:
			return -1;
		}
	}

	void FBreakable::AdjustStatus(FActorStatus& Status)
	{
		if (0 <= Variant && Variant < Variants)
		{
			Status.MaxHitPoints = static_cast<int32>(static_cast<float>(Status.MaxHitPoints) * Looks[Variant].HitPointShare);
		}
	}

	void FBreakable::EndAction(int32)
	{
		constexpr int32 RestFrames = 180;
		Request(ObjectAction::Idle);
		IdleFrames = RestFrames;
	}

	void FBreakable::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Step)
			{
				Step();
				if (bAppeared)
				{
					HoldInPlace();
				}
			}
			return true;
		});
	}

	void FBreakable::Step()
	{
		switch (Action())
		{
		case ObjectAction::Entrance:
		{
			// Its files loaded at once, it appears and is readied.
			constexpr uint32 RunsThroughPause = 1u << 6;
			ObjectFlags[1] |= RunsThroughPause;
			if (Sequence.Steps()[1] == 0)
			{
				Sequence.SetStep(1, 1);
				return;
			}
			Appear();
			Request(Ready);
			return;
		}
		case Ready:
			ObjectFlags[0] |= Object::Sixteen;
			ObjectFlags[1] |= Object1::Weightless;
			Request(ObjectAction::Idle);
			return;
		default:
			RunObjectAction();
			return;
		}
	}

	void FBreakable::HoldInPlace()
	{
		constexpr uint32 One = 1u << 0, Ten = 1u << 10, TwentyFour = 1u << 24, ShadowHidden = 1u << 14;
		ObjectFlags[1] |= One | Ten;
		ObjectFlags[0] |= TwentyFour | Object::OwnMotion | Object::NoPush | Object::OutOfSight;
		if (HitPoints == 0)
		{
			ObjectFlags[2] |= ShadowHidden;
		}
		if (Variant == Bone)
		{
			ObjectFlags[1] |= Object1::AlwaysDown;
		}
	}

	void FBreakable::AfterHit(FHitRecord& Hit)
	{
		if ((Hit.Flags & HitFlag::Killed) == 0)
		{
			return;
		}
		if (FirstBone <= Variant && Variant <= LastBone)
		{
			FacingX = -Hit.KnockbackDirection;
		}
		ScatterFragments(Hit.KnockbackDirection);
	}

	void FBreakable::Felled()
	{
		if (Arrangement != nullptr)
		{
			Arrangement->MarkTreasure();
		}
	}

	void FBreakable::ScatterFragments(float Direction)
	{
		if (Variant < 0 || static_cast<int32>(std::size(Pieces)) <= Variant || Objects == nullptr)
		{
			return;
		}
		const FPieces Run = Pieces[Variant];
		if (Run.First == -1 || Run.Last == -1)
		{
			return;
		}
		const std::size_t Preset = static_cast<std::size_t>(Parameters.Int(FirstPreset + static_cast<std::size_t>(Variant)))
			* PresetStride;
		const std::size_t Values = PresetSpeed + Preset;
		const int32 Count = std::min(Run.Last - Run.First + 1, Parameters.Int(Values + 4));
		if (Count <= 0)
		{
			return;
		}
		// Spread across the arc either side of straight up, tilted away from the blow; each piece starts a little out
		// from the centre, round a circle squashed flat, and is thrown its way.
		constexpr float DegreesToRadians = 0.017453292f, Arc = 15.0f;
		const auto Quarter = GameQuarterSine();
		const float Middle = 90.0f - Parameters.Float(Values + 3) * Direction;
		float Heading = Middle + -Arc;
		const float Step = ((Middle + Arc) - Heading) / static_cast<float>(Count);
		float Around = 0.0f;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FFragmentEffect& Piece = Objects->Effects().MakeOf<FFragmentEffect>(StageEffectKind::Fragment);
			Piece.SetAnimation(Animations, Run.First + Index);
			std::array<float, 2> Place = DamageCentre();
			const float Out = Combat::RandomBetween(Random, 10.0f, 30.0f);
			const std::array<float, 2> Round = Simulation::TableWay(Quarter, Around * DegreesToRadians);
			Place[0] = Out * Round[0] + Place[0];
			Place[1] = Out * Round[1] * 3.0f + Place[1];
			const float Speed = Parameters.Float(Values);
			const float Added = Combat::RandomBetween(Random, Parameters.Float(Values + 1), Parameters.Float(Values + 2));
			const float Spread = Combat::RandomBetween(Random, Step * -0.3f, Step * 0.3f);
			const std::array<float, 2> Way = Simulation::TableWay(Quarter, (Heading + Spread) * DegreesToRadians);
			const float Across = (Added + Speed) * Way[0];
			const float Up = (Added + Speed) * Way[1];
			Piece.FlightSpeed = {Across, -Up};
			Around = Around + 360.0f / static_cast<float>(Count);
			Piece.Place = {Across + Place[0], Place[1] - Up};
			Heading = Heading + Step;
		}
	}
}
