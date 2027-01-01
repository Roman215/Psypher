#include "Presentation/RoundStageMarker.h"

#include "Presentation/StageItemPose.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/StageLayers.h"
#include "Text/GameTables.h"

#include <algorithm>

namespace Psypher::Presentation
{
	namespace
	{
		void ApplyPreparedItem(Simulation::FSprite& Sprite, const FMapStageTreasure& First)
		{
			using namespace Simulation;
			Sprite.Flags &= ~SpriteFlags::Hidden;
			ChangeItemAnimation(Sprite,First.TrItemID);
			if (!UsesAuthoredDropGrade(First.TrItemID)) { return; }
			ApplyItemGrade(Sprite,First.TrItemGrade);
		}
	}

	FRoundStageItemRequests FRoundStageMarker::Refresh(const FRoundRewardMap& Entry, const FRoundStageIconContext& Context,
		FRoundMapStageState Stage, bool IsCurrent, Simulation::FSprite* ItemSprite)
	{
		FRoundStageItemRequests Requests;
		if (ItemSprite && !(ItemSprite->Flags & Simulation::SpriteFlags::Playing)) { return Requests; }
		const auto& Map = Entry.Map;
		const auto Arithmetic = Context.Arithmetic;
		const FRoundMapProjection Layout(Map,Arithmetic);
		for (auto& Icon : Icons) { Icon.Position = Map.Pos; }
		ItemPosition = Map.Pos;
		ItemHidden = true;
		if (ItemSprite)
		{
			ItemSprite->Matrix.Rows[3][0] = Map.Pos[0];
			ItemSprite->Matrix.Rows[3][1] = Map.Pos[1];
			ItemSprite->Flags |= Simulation::SpriteFlags::Hidden;
		}
		Current = IsCurrent;
		Display = Stage.Visible || Stage.Marked;
		Icons[0].Animation = Current || !Stage.Marked ? Layout.Icon : Layout.AlternateIcon;
		if (Current) { Icons[1].Animation = Layout.AlternateIcon; }
		Icons[2].Animation = Map.StageBattle == 3 ? 22 : Map.StageBattle == 1 ? 20 + int(Stage.Marked) : -1;
		Icons[4].Animation = Map.RoundStart ? 55 : -1;
		for (std::size_t I = 5; I < Icons.size(); ++I) { Icons[I].Animation = -1; }
		if (Map.LoopStage && Map.StageBattle != 2 && Map.Difficulty >= 0 && Map.Difficulty < 5)
		{
			Icons[7].Animation = 30 + Map.Difficulty;
		}
		Icons[7].Position[1] += 20;

		const auto& First = Map.Treasures.front();
		const bool BattleCleared = (Context.ClearMask & StageClearBit(Entry.Location.BattleIndex,Context.MaskShift)) != 0;
		const bool ShowItem = Map.LoopStage && Map.StageBattle != 2 && First.TrItemID != 0 && !BattleCleared;
		const auto Unclaimed = std::count_if(Map.OedDrops.begin(),Map.OedDrops.end(),
			[&](uint16 Flag) { return Flag == 0xffff || !Context.Progress.Flags.test(Flag); });
		const int Drops = std::min(2,static_cast<int>(Unclaimed));
		HasRewards = Drops > 0 || ShowItem;
		if (HasRewards)
		{
			using namespace Simulation;
			const float Radians = Map.RotateTreasure * 0.017453292f;
			const auto Angle = TableAngle(Radians,Arithmetic);
			const auto Quarter = GameQuarterSine();
			const float Cosine = TableSine(Quarter,static_cast<uint16>(Angle+0x4000));
			const float Sine = TableSine(Quarter,Angle);
			// Rotate (1,0) as the sprite does, including signed zero at the axes.
			const float Cos = MultiplyAdd(Cosine,1.f,-(Sine*0.f),Arithmetic);
			const float Sin = MultiplyAdd(Sine,1.f,Cosine*0.f,Arithmetic);
			const float Distance = Map.LoopStage ? Layout.Radius + 16.f : Layout.Size[0]*0.5f + 24.f;
			auto& Pointer = Icons[5];
			Pointer.Animation = 29;
			Pointer.Rotation = Radians - 1.5707964f;
			Pointer.Position = {MultiplyAdd(Cos,Distance,Map.Pos[0],Arithmetic),
				Map.LoopStage ? MultiplyAdd(Sin,Distance,Map.Pos[1],Arithmetic)
					: MultiplyAdd(Sin*Distance,Layout.Size[1]/Layout.Size[0],Map.Pos[1],Arithmetic)};
			const auto Origin = Map.LoopStage ? Map.Pos : Pointer.Position;
			const float Offset = Map.LoopStage ? Layout.Radius+80.f : 64.f;
			const float X = MultiplyAdd(Cos,Offset,Origin[0],Arithmetic);
			const float Y = MultiplyAdd(Sin,Offset,Origin[1],Arithmetic);
			Icons[6].Animation = 27;
			Icons[6].Position = {X,Y};
			RewardBounds = {X-40.f,Y-40.f,X+40.f,Y+40.f};
			const int Count = Drops + int(ShowItem);
			for (int I = 0; I < Count; ++I)
			{
				const float SlotX = X + 16.f * (2*I - (Count-1));
				if (I < Drops)
				{
					Icons[8+I].Animation = 28;
					Icons[8+I].Position = {SlotX,Y+2.f};
				}
				else
				{
					ItemPosition = {SlotX,(Y+2.f)-24.f};
					ItemHidden = false;
					Requests.PreparedItem = First.TrItemID;
					Requests.Grade = First.TrItemGrade;
					if (ItemSprite)
					{
						ApplyPreparedItem(*ItemSprite,First);
						ItemSprite->Matrix.Rows[3][0] = SlotX;
						ItemSprite->Matrix.Rows[3][1] = ItemPosition[1];
					}
				}
			}
		}
		Icons[3].Animation = -1;
		if (Entry.Location.BattleIndex >= 0)
		{
			const int32 BestGrade = Context.Grades.Best(Context.Player,Context.Round,Entry.Location.BattleIndex);
			if (BestGrade >= 0 && BestGrade < 5) { Icons[3].Animation = 39-BestGrade; }
			Icons[3].Position[1] -= 3.f;
			Requests.OriginalItem = Entry.Treasure.OriginalFirstItem;
			Requests.DimOriginal = Requests.OriginalItem != 0 && Entry.Treasure.FirstExchanged;
			if (ItemSprite && Requests.OriginalItem != 0)
			{
				ChangeItemAnimation(*ItemSprite,Requests.OriginalItem);
				if (Requests.DimOriginal)
				{
					ItemSprite->Colours[0] = ItemSprite->ColourTargets[0] = {64,64,64,255};
					ItemSprite->ColourFades[0] = 0;
				}
			}
		}
		Bounds = {std::min(Layout.Bounds[0],RewardBounds[0])-20.f,std::min(Layout.Bounds[1],RewardBounds[1]-30.f)-20.f,
			std::max(Layout.Bounds[2],RewardBounds[2])+20.f,std::max(Layout.Bounds[3],RewardBounds[3])+20.f};
		return Requests;
	}
}
