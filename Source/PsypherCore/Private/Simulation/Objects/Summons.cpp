#include "Simulation/Objects/RefinedObjects.h"

#include "Games/RefinedSpriteResource.h"
#include "Simulation/Enemies/EnemyFactory.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The load of summons a stage admits (inclusive). */
		constexpr std::size_t SummonLimit = 242;
	}

	void FRefinedObjects::SetBodyAnimations(int32 Type, const FSpriteAnimationSet& Animations)
	{
		TypeBodies[Type] = &Animations;
	}

	void FRefinedObjects::SetBodyAnimations(int32 Type, int32 Variant, const FSpriteAnimationSet& Animations)
	{
		VariantBodies[{Type, Variant}] = &Animations;
	}

	const FSpriteAnimationSet* FRefinedObjects::BodyAnimations(int32 Type) const
	{
		const auto Found = TypeBodies.find(Type);
		return Found != TypeBodies.end() ? Found->second : nullptr;
	}

	const FSpriteAnimationSet* FRefinedObjects::BodyAnimations(int32 Type, int32 Variant) const
	{
		const auto Found = VariantBodies.find({Type, Variant});
		return Found != VariantBodies.end() ? Found->second : BodyAnimations(Type);
	}

	FRefinedEnemy* FRefinedObjects::Summon(int32 Type, int32 Variant, FRefinedObject& Summoner,
		std::array<float, 2> Place, float Facing)
	{
		const FSpriteAnimationSet* Body = BodyAnimations(Type, Variant);
		if (Body == nullptr)
		{
			return nullptr;
		}
		// The cost is charged before the body is made: one the factory cannot make keeps it charged.
		const FActorSpawnProperties* Row = RefinedActorSpawnProperties(Type, Variant);
		const float Cost = Row != nullptr ? Row->Cost : 0.0f;
		const float Next = Load + Cost;
		if (!(Next <= Summoner.Parameters.Float(SummonLimit)))
		{
			return nullptr;
		}
		Load = Next;
		std::unique_ptr<FRefinedEnemy> Fresh = MakeRefinedEnemy(Type, Variant, *Body, Summoner.Parameters,
			Summoner.Random);
		if (!Fresh)
		{
			return nullptr;
		}
		FRefinedEnemy& Enemy = *Fresh;
		// It takes its summoner's side (its owner its summoner, or a shot's owner), its place the stage's way round, the
		// way given, its summoner's level.
		Enemy.Group = Summoner.Group;
		Enemy.Maker = Summoner.AsShot() != nullptr ? Summoner.OwnedBy() : &Summoner;
		Enemy.MakerType = Summoner.ObjectType;
		Enemy.bAlternateGrowth = !Settings.bRoundFlag0;
		Enemy.bArranged = Summoner.bArranged;
		Adopt(std::move(Fresh));
		Summoned.push_back({&Enemy, Cost});
		Enemy.EnterSummoned(Place, Facing, Summoner.StatusLevel);
		return &Enemy;
	}

	FRefinedEnemy* FRefinedObjects::MakeActor(int32 Type, int32 Variant, FRefinedObject& Maker,
		std::array<float, 2> Place, float Facing, EBossRank Rank)
	{
		const FSpriteAnimationSet* Body = BodyAnimations(Type, Variant);
		if (Body == nullptr)
		{
			return nullptr;
		}
		std::unique_ptr<FRefinedEnemy> Fresh = MakeRefinedEnemy(Type, Variant, *Body, Maker.Parameters, Maker.Random);
		if (!Fresh)
		{
			return nullptr;
		}
		FRefinedEnemy& Enemy = *Fresh;
		// Its owner its maker (a shot's owner, for a body a shot makes), and that one's type.
		Enemy.Group = Maker.Group;
		Enemy.Maker = Maker.AsShot() != nullptr ? Maker.OwnedBy() : &Maker;
		Enemy.MakerType = Enemy.Maker != nullptr ? Enemy.Maker->ObjectType : -1;
		Enemy.bAlternateGrowth = !Settings.bRoundFlag0;
		Enemy.bArranged = Maker.bArranged;
		Enemy.SetBossRank(Rank);
		Adopt(std::move(Fresh));
		Enemy.EnterSummoned(Place, Facing, Maker.StatusLevel);
		return &Enemy;
	}

	FRefinedEnemy* FRefinedObjects::MakeInPlaceOf(int32 Type, int32 Variant, FRefinedObject& Body)
	{
		const FSpriteAnimationSet* Animations = BodyAnimations(Type, Variant);
		if (Animations == nullptr)
		{
			return nullptr;
		}
		std::unique_ptr<FRefinedEnemy> Fresh = MakeRefinedEnemy(Type, Variant, *Animations, Body.Parameters,
			Body.Random);
		if (!Fresh)
		{
			return nullptr;
		}
		FRefinedEnemy& Enemy = *Fresh;
		Enemy.Group = Body.Group;
		Enemy.bAlternateGrowth = !Settings.bRoundFlag0;
		Adopt(std::move(Fresh));
		// Placed as made, facing as made, its status the body's level's at once.
		const int32 Level = std::max(0, Body.Level());
		Enemy.EnterSummoned(Body.Body.Motion.Position, Enemy.FacingX, Level);
		Enemy.EnterLevel(Level, Settings.Difficulty);
		return &Enemy;
	}

	int32 FRefinedObjects::CountBroughtIn(const FRefinedObject& Maker) const
	{
		int32 Count = 0;
		for (const FRefinedObject* Object : List)
		{
			if (Object != &Maker && Object->IsEnemy() && Object->OwnedBy() == &Maker)
			{
				++Count;
			}
		}
		return Count;
	}

	void FRefinedObjects::RefundSummons()
	{
		for (const auto& [Body, Cost] : Summoned)
		{
			if (Body->Ended())
			{
				Load -= Cost;
			}
		}
		std::erase_if(Summoned, [](const auto& Entry) { return Entry.first->Ended(); });
	}
}
