#include "Simulation/Objects/LeftThing.h"

#include "Simulation/Items/RewardChest.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Props/HiddenItem.h"
#include "Simulation/Props/Livestock.h"
#include "Simulation/Props/Mandragora.h"

#include "../Combat/CombatRandom.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		/** The round keeps a thing's amount in a byte, full past it. */
		constexpr int32 MostKept = 0xFF;
		/** The seed whose plant gives phozons rather than taking them. */
		constexpr int32 RosemileSeed = 7;
		/** How far from a chest the things in it are laid, and how far each may stray from its place. */
		constexpr float ChestSpread = 150.0f, Stray = 20.0f;
		constexpr int8 BestGrade = 8;
		/** Where a fall begins while none is under way. */
		constexpr float NoFallStart = -100000.0f;

		FLeftThing Lying(const FRefinedObject& Object)
		{
			FLeftThing Thing;
			Thing.Type = Object.ObjectType;
			Thing.Amount = Object.Variant;
			Thing.Place = Object.Body.Motion.Position;
			Thing.Facing = 0.0f < Object.Facing() ? 1.0f : -1.0f;
			return Thing;
		}
	}

	void FRefinedObject::LeaveStage()
	{
		Body.Motion = {};
		Body.Ground = {};
		Body.Ground.FallStartY = NoFallStart;
		Body.Platform = {};
		Body.Mirror = {};
		VelocityX = 0.0f;
		Drag = DragAsMade;
		Gravity = GravityAsMade;
		DrawScale = {1.0f, 1.0f};
		DrawOffset = {};
		DrawTurn = ShakeOffset = Lift = 0.0f;
		ShakeFrames = ShakeLength = 0;
		ObjectFlags = ObjectHistory = {};
		ContactHistory = 0;
		AttackId = LastStrikeAttack = LastStrikerAttack = StopperAttack = -1;
		Struck.clear();
		LastStrikeFrames = StopRepeats = 0;
		LaunchPoint = {NoLaunchPoint, NoLaunchPoint};
		GridCells = {-1, -1, -1, -1};
		bGridRenewed = true;
		SetAlpha(0xFF);
	}

	std::vector<FLeftThing> FRefinedObject::LeftBehind() const { return {}; }

	std::vector<FLeftThing> FWorldItem::LeftBehind() const
	{
		if (ObjectType != Type || bHeld || bSpent)
		{
			return {};
		}
		FLeftThing Thing = Lying(*this);
		Thing.Amount = std::clamp(Number == RosemileSeed ? RosemileLeft : PhozonsTaken, 0, MostKept);
		Thing.Item = Number;
		Thing.Grade = ItemGrade;
		Thing.Uses = TimesUsed;
		Thing.bPlanted = Action() == Planted;
		return {Thing};
	}

	void FWorldItem::TakeLeft(const FLeftThing& Thing)
	{
		TakeRecord(Thing.Item, Thing.Grade, Thing.Uses);
		(Number == RosemileSeed ? RosemileLeft : PhozonsTaken) = Thing.Amount;
		FaceWay(Thing.Facing);
		if (Thing.bPlanted)
		{
			bGrowsBack = true;
			ReadiedAction = Planted;
		}
	}

	std::vector<FLeftThing> FMandragora::LeftBehind() const
	{
		FLeftThing Thing = Lying(*this);
		Thing.bInGround = !bGiftLeft && IsBuried() && !bDugUp;
		return {Thing};
	}

	std::vector<FLeftThing> FHiddenItem::LeftBehind() const
	{
		// One its arrangement placed comes back with the arrangement.
		return Arrangement == nullptr ? std::vector{Lying(*this)} : std::vector<FLeftThing>{};
	}

	std::vector<FLeftThing> FRewardChest::LeftBehind() const
	{
		std::vector<FLeftThing> Things;
		if (Arrangement != nullptr || bReleased)
		{
			return Things;
		}
		int32 Count = 0;
		for (const FActorDropItem& Held : Body.Drops.Items)
		{
			Count += Held.Count;
		}
		// The first lies farthest to the left, the last where the chest stood.
		float Aside = 1 < Count ? -ChestSpread : 0.0f;
		for (const FActorDropItem& Held : Body.Drops.Items)
		{
			for (int32 Each = 0; Each < Held.Count; ++Each)
			{
				FLeftThing Thing = Lying(*this);
				Thing.Type = FWorldItem::Type;
				Thing.Amount = 0;
				Thing.Item = Held.Item;
				Thing.Grade = std::clamp(static_cast<int8>(Held.Grade), int8{0}, BestGrade);
				Thing.Place[0] = Aside + Combat::RandomBetween(Random, -Stray, Stray) + Thing.Place[0];
				Aside += 1 < Count ? ChestSpread / static_cast<float>(Count - 1) : 0.0f;
				Things.push_back(Thing);
			}
		}
		return Things;
	}

	std::vector<FLeftThing> FLivestock::LeftBehind() const { return {Lying(*this)}; }

	std::vector<FLeftThing> FChicken::LeftBehind() const
	{
		constexpr int32 MostEaten = 8;
		FLeftThing Thing = Lying(*this);
		Thing.Amount = std::min(Eaten, MostEaten);
		Thing.bYoung = bChick;
		return {Thing};
	}

	void FRefinedObjects::MakeAgain(const FLeftThing& Thing, int32 Level)
	{
		if (Items == nullptr)
		{
			return;
		}
		constexpr std::array<float, 2> Still{0.0f, 0.0f};
		switch (Thing.Type)
		{
		case FWorldItem::Type:
			if (FWorldItem* Item = MakeWorldItem(Thing.Item, Thing.Grade, Thing.Place, Still))
			{
				Item->TakeLeft(Thing);
			}
			return;
		case FMandragora::Type:
		{
			auto Fresh = std::make_unique<FMandragora>(*Items, Registry, Generator, Thing.Amount, Thing.bInGround);
			FMandragora& Grown = *Fresh;
			Adopt(std::move(Fresh));
			Grown.Enter(Thing.Place, Still);
			Grown.EnterLevel(Level, Settings.Difficulty);
			Grown.FaceWay(Thing.Facing);
			return;
		}
		case FHiddenItem::Type:
		{
			auto Fresh = std::make_unique<FHiddenItem>(*Items, Registry, Generator, Thing.Amount);
			FHiddenItem& Hidden = *Fresh;
			Adopt(std::move(Fresh));
			Hidden.Prepare(Level, Settings.Difficulty);
			Hidden.Body.Motion.Position = Hidden.Body.Motion.Previous = Thing.Place;
			return;
		}
		case FSheep::Type:
		case FChicken::Type:
			if (FLivestock* Animal = MakeLivestock(Thing.Type, nullptr, Thing.Place, Thing.Facing, Thing.bYoung))
			{
				Animal->EnterLevel(Level, Settings.Difficulty);
				if (Thing.Type == FChicken::Type)
				{
					static_cast<FChicken*>(Animal)->SetEaten(Thing.Amount);
				}
			}
			return;
		default:
			return;
		}
	}
}
