#include "Simulation/ActorPlacement.h"
#include "Games/RefinedSpriteResource.h"

namespace Psypher
{
	namespace
	{
		float Range(const FStagePlacementContext& World, float Minimum, float Width)
		{
			const float Unit = static_cast<float>(World.Random.Next() & 0x7fffu) / 32767.f;
			return Simulation::MultiplyAdd(Unit, Width, Minimum, World.Arithmetic);
		}

		int32 EntryMode(int32 Type, const FCharacterFields& Definition, const FActorEntranceTraits& Traits,
			const FActorSpawnProperties* Properties, int32 StageType)
		{
			if (Definition.AppearAct != 0) { return Definition.AppearAct >= 2 && Definition.AppearAct <= 5 ? Definition.AppearAct : 0; }
			if (StageType != 1)
			{
				if (Type == 85 || Type == 89) { return 3; }
				if (Type == 67) { return 0; }
				if (!Definition.RoundClearBoss && Properties && !Properties->UsesStageEntry && Traits.HasWalkAnimation && !Traits.HasEntryAnimation) { return 2; }
			}
			return Traits.HasEntryAnimation ? 1 : 0;
		}

		float FloorAt(const FStagePlacementContext& World, float X, float Y, uint32 Mask = 0)
		{
			return World.Stage.Floors ? World.Stage.Floors->HeightAt(X,Y,{Mask}) : 100000.f;
		}

		void ChooseSide(FActorEntrance& Entrance, const FCharacterFields& Definition, float Spread, const FStagePlacementContext& World)
		{
			uint8 Side = Definition.AppearSide;
			if (Side == 0) { Side = Definition.RoundClearBoss || World.Random.Next()%100 < 50 ? 2 : 1; }
			Entrance.Target = {0,World.CameraY};
			Entrance.Facing = 1;
			const float Left = World.Stage.CharacterView ? World.LaneLeft : 0.f;
			const float Right = World.Stage.CharacterView ? World.LaneRight : 0.f;
			if (!World.Stage.Loop)
			{
				const float Sign = Side == 2 ? -1.f : 1.f;
				const float Edge = Side == 2 ? Right : Side == 1 ? Left : 0.f;
				const float Probe = Sign * -300.f - Sign * Spread;
				if (FloorAt(World,Edge+Probe,World.CameraY,StageFloorFlags::Boundary) == 100000.f)
				{
					const float Other = Side == 2 ? Left : Right;
					if (FloorAt(World,Other-Probe,World.CameraY,StageFloorFlags::Boundary) == 100000.f)
					{
						if (!World.Portals.empty())
						{
							const auto& Portal = World.Portals[World.Random.Next()%World.Portals.size()];
							Entrance.Facing = Portal.PortalType == 1 ? 1.f : -1.f;
							Entrance.Target = {Simulation::MultiplyAdd(Entrance.Facing,Range(World,0,100),Portal.WorldPos[0],World.Arithmetic),Portal.WorldPos[1]};
						}
						Entrance.UsedPortalFallback = true;
						return;
					}
					if (!Definition.AppearSide) { Side = Side == 2 ? 1 : 2; }
				}
			}
			const float Margin = Definition.RoundClearBoss ? -100.f : 250.f;
			if (Side == 1) { Entrance.Target[0] = Left + Margin; }
			if (Side == 2) { Entrance.Target[0] = Right - Margin; Entrance.Facing = -1; }
			Entrance.Target[0] -= Entrance.Facing * Spread;
		}
	}

	FStagePoint PlaceStageActor(FActorEntrance& Entrance, const FActorEntranceTraits& Traits, int32 Type, int32 Variant,
		const FCharacterFields& Definition, uint32 Ordinal, FStagePoint AbsolutePosition, float PlayerX,
		const FStagePlacementContext& World)
	{
		if (Definition.LoopParam) { Entrance.FactoryFlag6 = false; }
		Entrance.Mode = EntryMode(Type,Definition,Traits,RefinedActorSpawnProperties(Type,Variant),World.StageType);
		const bool Fixed = World.StageType == 1 || Definition.Npc || Type == 8 || Type == 12 || Type == 14 ||
			(Type == 66 && (Variant == 1 || Variant == 3));
		const auto* Authored = RefinedActorSpawnProperties(Definition.ObjType,Definition.VariType);
		float Spread = 0;
		if (!Fixed && !Definition.StageChara && !Definition.RoundClearBoss && Type != 67 && !(Authored && Authored->UsesStageEntry))
		{
			Spread = Simulation::MultiplyAdd(static_cast<float>(Ordinal),150.f,Range(World,-100,200),World.Arithmetic);
		}
		if (Definition.AbsPosUse)
		{
			Entrance.Facing = (Definition.AppearSide == 2 || (!Definition.AppearSide && PlayerX <= AbsolutePosition[0])) ? -1.f : 1.f;
			Entrance.Target = {AbsolutePosition[0]-Entrance.Facing*Spread, AbsolutePosition[1]};
		}
		else { ChooseSide(Entrance,Definition,Spread,World); }
		const float Floor = FloorAt(World,Entrance.Target[0],Entrance.Target[1]);
		const bool Raised = !Definition.Npc && Definition.ObjType == 21;
		if (!Fixed && (Raised || Traits.FloatsAboveFloor))
		{
			Entrance.Target[1] = Floor - (Raised ? 130.f : Traits.SuppliesEntryHeight ? Traits.EntryHeight : 0.f);
		}
		auto Position = Entrance.Target;
		if (Entrance.Mode == 2) { Position[0] -= Entrance.Facing*600.f; }
		else if (Entrance.Mode == 3) { Position[0] -= Entrance.Facing*500.f; Position[1] -= 300.f; }
		else if (Entrance.Mode == 4 || Entrance.Mode == 5) { Position[1] = Floor-500.f; }
		Entrance.OffsetZ = static_cast<float>(Definition.OffsetZ);
		return Position;
	}
}
