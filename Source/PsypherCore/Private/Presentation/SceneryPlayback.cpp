#include "Presentation/StageScenery.h"

#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Sprites/SpriteFloors.h"
#include "Simulation/StageLayers.h"

namespace Psypher::Presentation
{
	bool FStageScenerySprite::Bind(const FStageSceneryItem& Definition, const FSpriteAnimationSet& Animations, bool StartAtEnd)
	{
		FStageScenerySprite Fresh;
		Fresh.Sprite.Set = &Animations;
		Fresh.Sprite.Flags = Simulation::SpriteFlags::Playing;
		if (!Fresh.Prepare(Definition, StartAtEnd)) { return false; }
		if (Definition.Fields.AnimeWait) { Fresh.Sprite.Speed = 0; }
		*this = std::move(Fresh);
		return true;
	}

	bool FStageScenerySprite::Bind(const FStageSceneryItem& Definition, const FSpriteAnimationSet& Animations, FStageLayers& Layers)
	{
		const auto* State = Layers.Item(Definition.ItemIndex);
		if (!State) { return false; }
		auto Selected = Definition;
		Selected.Fields.Sprite.Anime = State->Animation;
		if (!Bind(Selected, Animations, State->EndPose)) { return false; }
		Layers.SceneryPrepared(Item.ItemIndex);
		return true;
	}

	bool FStageScenerySprite::OnLayerEvent(const FStageLayerEvent& Event)
	{
		if (Event.ItemIndex != Item.ItemIndex || Event.Event != EStageLayerEvent::Rebind) { return true; }
		auto Selected = Item;
		Selected.Fields.Sprite.Anime = Event.Animation;
		return Sprite.Set && Bind(Selected, *Sprite.Set, Event.EndPose);
	}

	bool FStageScenerySprite::UpdateLayerItem(FStageLayers& Layers)
	{
		const auto* State = Layers.Item(Item.ItemIndex);
		if (!State) { return false; }
		if (State->LayerHidden) { return true; }
		if (State->PlacementDirty)
		{
			auto Selected = Item;
			Selected.Fields.Sprite.Anime = State->Animation;
			if (!Prepare(Selected, State->EndPose)) { return false; }
			Layers.SceneryPrepared(Item.ItemIndex);
		}
		AdvanceWait(false);
		return true;
	}

	void FStageScenerySprite::TakeTint(const FStageTint& Tint, const FTintUse& Use)
	{
		if (Use.bRate && 0 <= Sprite.Animation)
		{
			const int32 Duration = Sprite.MainSequenceDuration();
			Events.BeginAnimation();
			(void)Sprite.SetAnimation(Sprite.Animation, 0 < Duration ? static_cast<float>(Duration) * Tint.Rate : 0.0f, &Events);
		}
		if (Use.bColours)
		{
			Sprite.Colours[1] = Sprite.ColourTargets[1] = {Tint.Colour.Red, Tint.Colour.Green, Tint.Colour.Blue, Tint.Colour.Alpha};
			Sprite.ColourFades[1] = 0;
		}
		if (Use.bFogs)
		{
			AreaFog = Tint.Fog;
			bFogs = true;
		}
	}

	void FStageScenerySprite::AdvanceWait(bool Suspended, const FStageLayers* Layers)
	{
		const uint16 Delay = Item.Fields.AnimeWait;
		if (Suspended || Delay == 0 || Sprite.Speed != 0) { return; }
		if (Layers)
		{
			const auto* State = Layers->Item(Item.ItemIndex);
			if (!State || State->LayerHidden) { return; }
		}
		if (WaitTicks < Delay) { ++WaitTicks; }
		else { Sprite.Speed = 1000; }
	}

	void FStageScenerySprite::SynchronizeToCamera(float CameraX, bool ExternallyDriven, bool PoseThisPass, const FStageLayers* Layers)
	{
		const int32 Period = Item.Fields.SyncStageScrollVal;
		if (Period == 0 || ExternallyDriven || Sprite.Animation < 0) { return; }
		if (Layers)
		{
			const auto* State = Layers->Item(Item.ItemIndex);
			if (!State || State->GroupHidden) { return; }
		}
		const float Width = static_cast<float>(Period);
		float Fraction = Simulation::Fmodf(CameraX, Width) / Width;
		if (Fraction < 0) { Fraction += 1.f; }
		const int32 Duration = Sprite.MainSequenceDuration();
		const float Time = Duration > 0 ? Fraction * static_cast<float>(Duration) : 0.f;
		Events.BeginAnimation();
		if (Sprite.SetAnimation(Sprite.Animation, Time, &Events) && PoseThisPass) { Sprite.Update(false, &Events); }
	}

	void FStageScenerySprite::SubmitFloors(FStageFloorCollision& Stage, const FStageLayers* Layers)
	{
		if (Layers)
		{
			const auto* State = Layers->Item(Item.ItemIndex);
			if (!State || !State->Active()) { return; }
		}
		Simulation::AddSceneryFloors(Stage, Sprite, Item.Fields, Item.ItemIndex);
	}
}
