#include "Simulation/Combat/PlasmaCircle.h"

#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Combat/HitRecord.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObject.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Text/GameTables.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The shots the circles loose: a spark of Cornelius's, and the potions' two. */
		constexpr int32 PlasmaSpark = 0x7D, CircleSpark = 0x57, StoreSpark = 0x58;
		/** The sparks the potion's timed circle looses. */
		constexpr int32 CircleSparks = 3;
		/** A store's frames between the strikes it takes; the reach within which a shot's owner answers for it; the
		 * freezing strike a spark answers with. */
		constexpr int32 ShieldFrames = 10;
		constexpr float OwnerReach = 300.0f;
		constexpr int32 StoreAnswer = 0xB1;

		/** Its ring: its radius, its height above its owner's feet, and the sparks' scale in it. */
		constexpr float RingRadius = 100.0f, RingHeight = -100.0f, SparkScale = 0.75f;
		/** The step a spark's alpha rises a frame while the circle runs (and falls while it is held). */
		constexpr int32 FadeStep = 8;
	}

	FPlasmaCircle::FPlasmaCircle(FRefinedObject& InOwner, int32 InKind)
		: FAttachedEffect(InOwner, InKind)
	{
	}

	void FPlasmaCircle::Begin()
	{
		switch (Kind())
		{
		case EffectKind::SparkCircle:
			SparkPower = Values[0] * 0.01f;
			Count = CircleSparks;
			Remaining = static_cast<float>(static_cast<int32>(Values[1] * 60.0f));
			SparkKind = CircleSpark;
			break;
		case EffectKind::SparkStore:
			SparkPower = Values[0] * 0.01f;
			Stored = std::max(Count, static_cast<int32>(Values[1]));
			Count = std::max(0, Stored);
			Remaining = -1.0f;
			SparkKind = StoreSpark;
			break;
		default:
			Count = std::max(0, static_cast<int32>(Values[0]));
			SparkKind = PlasmaSpark;
			break;
		}
	}

	float FPlasmaCircle::ShareLeft() const
	{
		if (Kind() != EffectKind::SparkStore)
		{
			return FAttachedEffect::ShareLeft();
		}
		return static_cast<float>(SparksLeft()) / static_cast<float>(Stored != 0 ? Stored : 1);
	}

	int32 FPlasmaCircle::SparksLeft() const
	{
		const auto Kept = std::ranges::count_if(Sparks, [](const FRefinedShot* Spark) { return Spark != nullptr; });
		return Count + static_cast<int32>(Kept);
	}

	void FPlasmaCircle::Forget(const FRefinedObject& Gone)
	{
		for (FRefinedShot*& Spark : Sparks)
		{
			if (Spark == &Gone)
			{
				Spark = nullptr;
			}
		}
	}

	void FPlasmaCircle::Step()
	{
		if (Kind() == EffectKind::SparkStore && 0 < ShieldWait)
		{
			--ShieldWait;
		}
		Sequence.Update([this](ESequencePhase Phase) { return Phase != ESequencePhase::Step || Run(); });
	}

	void FPlasmaCircle::Shield(FHitRecord& Hit)
	{
		constexpr uint32 ThroughShields = 0x08000000u;
		if (Hit.Damage < 0 || (Hit.Record != nullptr && (Hit.Record->Flags() & ThroughShields) != 0) || 0 < ShieldWait)
		{
			return;
		}
		ShieldWait = ShieldFrames;
		const auto Found = std::find_if(Sparks.begin(), Sparks.end(), [](const FRefinedShot* Spark) { return Spark != nullptr; });
		if (Found == Sparks.end())
		{
			return;
		}
		FRefinedShot& Spark = **Found;
		if (FRefinedObject* Striker = Hit.Attacker)
		{
			// A shot's owner near the spark answers for its shot.
			if (const FRefinedShot* Shot = Striker->AsShot(); Shot != nullptr && Shot->Owner() != nullptr
				&& Spark.DistanceTo(*Shot->Owner()) < OwnerReach)
			{
				Striker = Shot->Owner();
			}
			if (Striker->IsEnemy())
			{
				FHitRecord Answer;
				Answer.Attack = StoreAnswer;
				Answer.Record = FindAttack(StoreAnswer);
				Answer.Attacker = &Spark;
				Striker->TakeHit(Answer);
			}
		}
		Spark.PlayLanded();
		*Found = nullptr;
	}

	void FPlasmaCircle::Hold()
	{
		Orbit();
		Fade(-FadeStep);
	}

	void FPlasmaCircle::Ending()
	{
		LetSparksGo();
	}

	void FPlasmaCircle::LetSparksGo()
	{
		for (FRefinedShot*& Spark : Sparks)
		{
			if (Spark != nullptr)
			{
				Spark->EndTask();
				Spark = nullptr;
			}
		}
	}

	bool FPlasmaCircle::Run()
	{
		if (0.0f < Remaining)
		{
			CountDown();
		}
		if (Remaining == 0.0f)
		{
			Remaining = 0.0f;
			StrikeOut();
			End();
		}
		switch (Sequence.Steps()[1])
		{
		case 0:
			Loose();
			break;
		case 1:
			// Its sparks strike out; it ends once they are gone.
			if (Sequence.OnEntry(1, true))
			{
				for (FRefinedShot* Spark : Sparks)
				{
					if (Spark != nullptr)
					{
						Spark->PlayStruck();
					}
				}
			}
			if (std::all_of(Sparks.begin(), Sparks.end(), [](const FRefinedShot* Spark) { return Spark == nullptr; }))
			{
				End();
			}
			break;
		default:
			break;
		}
		Orbit();
		Fade(FadeStep);
		return !Ended();
	}

	void FPlasmaCircle::Loose()
	{
		const float Facing = Owner->Facing();
		for (std::size_t Place = 0; Place < Sparks.size(); ++Place)
		{
			FRefinedShot*& Spark = Sparks[Place];
			if (Spark != nullptr)
			{
				Spark->HeadAcross(Facing);
				continue;
			}
			if (Count < 1 || bSuperseded || Remaining == 0.0f)
			{
				continue;
			}
			Spark = LaunchShot(SparkKind, Owner->Body.Motion.Position, {Facing, 0.0f});
			if (Spark != nullptr)
			{
				// Each a little later than the place before it, by a draw.
				Spark->SetDelay(static_cast<int32>(Draw() & 7u) + static_cast<int32>(Place) * 3);
				if (0.0f < SparkPower)
				{
					Spark->GivenPower = SparkPower;
				}
				--Count;
			}
		}
		const bool bNoneKept =
			std::all_of(Sparks.begin(), Sparks.end(), [](const FRefinedShot* Spark) { return Spark == nullptr; });
		if (bSuperseded || Remaining == 0.0f || (bNoneKept && Count == 0))
		{
			Sequence.SetStep(1, 1);
		}
	}

	void FPlasmaCircle::Orbit()
	{
		const uint32 Turn = Sequence.Ages()[0] & 63u;
		for (std::size_t Place = 0; Place < Sparks.size(); ++Place)
		{
			FRefinedShot* Spark = Sparks[Place];
			if (Spark == nullptr)
			{
				continue;
			}
			const std::array<float, 2> Centre = Owner->Body.Motion.Position;
			const float Degrees = static_cast<float>(static_cast<int32>(Place)) * 120.0f
				+ (static_cast<float>(Turn) * 360.0f) / 63.0f;
			const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(), Degrees * 0.017453292f);
			Spark->Face(Owner->Facing());
			Spark->Body.Motion.Position = {Centre[0] + Way[0] * RingRadius, Centre[1] + RingHeight + Way[1] * RingRadius};
			Spark->SetScale({SparkScale, SparkScale});
		}
	}

	void FPlasmaCircle::Fade(int32 Step)
	{
		for (FRefinedShot* Spark : Sparks)
		{
			if (Spark != nullptr)
			{
				Spark->SetAlpha(static_cast<uint8>(std::clamp(static_cast<int32>(Spark->Alpha()) + Step, 0, 255)));
			}
		}
	}

	void FPlasmaCircle::StrikeOut()
	{
		for (FRefinedShot*& Spark : Sparks)
		{
			if (Spark != nullptr)
			{
				Spark->PlayStruck();
				Spark = nullptr;
			}
		}
	}
}
