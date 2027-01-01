#include "Simulation/Objects/StageFixtures.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Props/StagePiece.h"
#include "Simulation/Sprites/SpriteFloors.h"
#include "Simulation/StageGeometry.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		/** A stage's items are numbered from here; a floor's flag that it poisons. */
		constexpr int32 FirstItem = 2;
		constexpr uint32 PoisonedFloor = 1u << 2;
	}

	FStageFixtures::FStageFixtures(FStageLayers& InLayers, FStageCameraLayout& InLayout) : Layers(InLayers), Layout(InLayout)
	{
		Tints.Rebuild(Layers, Layout);
		for (int32 Index = FirstItem; Index < FirstItem + Layers.ItemCount(); ++Index)
		{
			const EItemKind Kind = Layers.Definition(Index)->Kind;
			if (Kind == EItemKind::Text)
			{
				Signs.push_back(Index);
			}
			else if (Kind == EItemKind::Portal)
			{
				Portals.push_back(Index);
			}
		}
	}

	void FStageFixtures::RememberBroken(int32 ItemIndex)
	{
		if (const FStageItemState* Item = State(ItemIndex))
		{
			Progress().Remember({Item->SaveFlag, Layers.PersistedKey(ItemIndex)});
		}
	}

	bool FStageFixtures::HasPoisonedFloors() const
	{
		for (int32 Index = FirstItem; Index < FirstItem + Layers.ItemCount(); ++Index)
		{
			const auto* Floor = std::get_if<FFloorFields>(&Layers.Definition(Index)->Fields);
			if (Floor != nullptr && (Floor->Flags & PoisonedFloor) != 0)
			{
				return true;
			}
		}
		return false;
	}

	bool FStageFixtures::HasPoisonedAir() const
	{
		return std::ranges::any_of(Layers.Tree().Root.Children, [](const FItem& Item)
		{
			const auto* Stage = std::get_if<FStageFields>(&Item.Fields);
			return Stage != nullptr && Stage->PoisonDamage;
		});
	}

	bool FStageFixtures::Poisons(const FStageFloorContact& Under) const
	{
		const FItem* Item = Layers.Definition(Under.ItemIndex);
		const auto* Floor = Item != nullptr ? std::get_if<FFloorFields>(&Item->Fields) : nullptr;
		return Floor != nullptr && (Floor->Flags & PoisonedFloor) != 0;
	}

	std::optional<int32> FStageFixtures::SignAt(float X) const
	{
		constexpr float Reach = 100.0f;
		for (const int32 Index : Signs)
		{
			const FTextFields& Sign = std::get<FTextFields>(Layers.Definition(Index)->Fields);
			if (Shows(Index) && (Sign.IgnoreDist || std::fabs(X - Sign.Pos[0]) < Reach))
			{
				return Sign.MsgID;
			}
		}
		for (const int32 Index : Portals)
		{
			const FPortalFields& Portal = std::get<FPortalFields>(Layers.Definition(Index)->Fields);
			const bool bShut = !Shows(Index) || State(Index)->PortalHidden;
			if (bShut && 0 <= Portal.DisableMsgID && std::fabs(X - Portal.Pos[0]) <= Reach)
			{
				return Portal.DisableMsgID;
			}
		}
		return std::nullopt;
	}

	FStageFixtures::FScenery* FStageFixtures::Find(int32 ItemIndex)
	{
		const auto Found = std::ranges::find_if(Scenery,
			[ItemIndex](const FScenery& Entry) { return Entry.Sprite.Item.ItemIndex == ItemIndex; });
		return Found != Scenery.end() ? &*Found : nullptr;
	}

	void FStageFixtures::Enter()
	{
		Layers.RefreshInteractionPoints(Layout, [this](int32 ItemIndex)
		{
			const FScenery* Entry = Find(ItemIndex);
			return Entry != nullptr ? FStageRuleBounds{Entry->Sprite.Bounds, Entry->Sprite.Item.View} : FStageRuleBounds{};
		});
		ColourScenery();
	}

	void FStageFixtures::ColourScenery()
	{
		if (!CameraMiddle)
		{
			return;
		}
		Tints.Step(CameraMiddle, [this](int32 ItemIndex, const FStageTint& Tint, const FTintUse& Use)
		{
			if (FScenery* Entry = Find(ItemIndex))
			{
				Entry->Sprite.TakeTint(Tint, Use);
			}
		});
	}

	void FStageFixtures::Logic(const FRefinedPlayer* Player, FStageProgress& Progress)
	{
		ColourScenery();
		for (FScenery& Entry : Scenery)
		{
			Entry.Sprite.UpdateLayerItem(Layers);
		}
		FStageRuleInputs Inputs;
		if (Player != nullptr)
		{
			for (std::size_t Slot = 0; Slot < Inputs.Equipment.size(); ++Slot)
			{
				if (const FInventoryItem* Worn = Player->Inventory.WornIn(static_cast<int32>(Slot)))
				{
					Inputs.Equipment[Slot] = Worn->Item;
				}
			}
			Inputs.PlayerFlag6 = Player->HasEffect(EffectKind::Small);
		}
		Inputs.Floors = Layout.Floors ? &*Layout.Floors : nullptr;
		const FRefinedObjects* Objects = Player != nullptr ? Player->Objects : nullptr;
		Inputs.ReadTarget = [this, Objects](int32 ItemIndex)
		{
			FStageRuleTarget Target;
			if (const FStagePiece* Piece = Objects != nullptr ? Objects->PieceOf(ItemIndex) : nullptr)
			{
				Target.CharacterPresent = true;
				Target.CharacterLife = Piece->HitPoints;
				Target.CharacterAction = Piece->Action();
			}
			Target.CameraEventEntered = Tints.Holds(ItemIndex);
			if (const FScenery* Entry = Find(ItemIndex))
			{
				Target.Sprite = &Entry->Sprite.Sprite;
			}
			return Target;
		};
		Layers.StepRules(Inputs, Progress, [this](const FStageLayerEvent& Event) { OnLayerEvent(Event); });
	}

	void FStageFixtures::OnLayerEvent(const FStageLayerEvent& Event)
	{
		if (Event.Event == EStageLayerEvent::RebuildStage)
		{
			Rebuild();
		}
		else if (FScenery* Entry = Find(Event.ItemIndex))
		{
			Entry->Sprite.OnLayerEvent(Event);
		}
	}

	void FStageFixtures::Rebuild()
	{
		if (auto Rebuilt = BuildStageGeometry(Layers, KeptBounds))
		{
			Layout = std::move(*Rebuilt);
			const FStageTints Were = std::move(Tints);
			Tints = {};
			Tints.Rebuild(Layers, Layout);
			// What no area has any longer stand where it says plays again from its beginning.
			for (FScenery& Entry : Scenery)
			{
				if (Were.Drives(Entry.Sprite.Item.ItemIndex) && !Drives(Entry) && 0 <= Entry.Sprite.Sprite.Animation)
				{
					Entry.Sprite.Events.BeginAnimation();
					(void)Entry.Sprite.Sprite.SetAnimation(Entry.Sprite.Sprite.Animation, 0.0f, &Entry.Sprite.Events);
				}
			}
		}
	}

	void FStageFixtures::MoveLayer(std::string_view Label, std::array<float, 2> By)
	{
		const int32 Index = Layers.Find(Label);
		if (Layers.Item(Index) == nullptr)
		{
			return;
		}
		const int32 End = Layers.Move(Index, By);
		for (FScenery& Entry : Scenery)
		{
			if (Index < Entry.Sprite.Item.ItemIndex && Entry.Sprite.Item.ItemIndex < End)
			{
				std::array<float, 2>& Pos = Entry.Sprite.Item.Fields.Sprite.Pos;
				Pos = {Pos[0] + By[0], Pos[1] + By[1]};
			}
		}
		Rebuild();
		SelectLayer(Label, 1);
	}

	void FStageFixtures::SelectLayer(std::string_view Label, int32 State)
	{
		const int32 Index = Layers.Find(Label);
		if (Layers.Item(Index) != nullptr)
		{
			Layers.Select(Index, State, false, [this](const FStageLayerEvent& Event) { OnLayerEvent(Event); });
		}
	}

	int32 FStageFixtures::FloorOwner(std::string_view Label) const
	{
		const int32 Index = Layers.Find(Label);
		return Index == 0 ? 0 : Simulation::SceneryFloorOwner(Index);
	}

	std::optional<std::array<float, 2>> FStageFixtures::PlaceOf(std::string_view Label)
	{
		const FScenery* Item = Find(Layers.Find(Label));
		return Item != nullptr ? std::optional(Item->Sprite.Item.Fields.Sprite.Pos) : std::nullopt;
	}

	void FStageFixtures::Animate(std::string_view Label, int32 Animation)
	{
		Layers.Animate(Layers.Find(Label), Animation);
	}

	void FStageFixtures::DrawInLayer(std::string_view Label, int32 Layer)
	{
		const int32 Index = Layers.Find(Label);
		FScenery* Entry = Layers.Item(Index) != nullptr ? Find(Index) : nullptr;
		if (Entry == nullptr)
		{
			return;
		}
		using namespace Simulation::SpriteFlags;
		Simulation::FSprite& Sprite = Entry->Sprite.Sprite;
		Sprite.Flags = (Sprite.Flags & ~(OffsetPriority | OffsetDepth)) | OffsetPriority;
		Sprite.Priority = Layer;
	}

	void FStageFixtures::Confine(const FStageCameraBounds& Bounds)
	{
		KeptBounds = Bounds;
		Rebuild();
	}

	void FStageFixtures::SubmitFloors()
	{
		if (Layout.Floors)
		{
			for (FScenery& Entry : Scenery)
			{
				Entry.Sprite.SubmitFloors(*Layout.Floors, &Layers);
			}
		}
	}

	FStageFixtures::FDoorWish FStageFixtures::Wish(int32 Door) const
	{
		const FAIFields* Rule = Layers.Rule(Door);
		return Rule != nullptr ? FDoorWish{Rule->TriggerParam0, std::max(1, Rule->TriggerParam1)} : FDoorWish{};
	}

	std::optional<float> FStageFixtures::Blown(float X, bool bPlayer) const
	{
		// It keeps this far from the end it blows to, easing off over this distance; its speeds at most and least.
		constexpr float Margin = 150.0f, Ease = 500.0f, Most = 40.0f, Least = 0.5f;
		float Speed = Layers.BeltSpeed();
		if (Speed == 0.0f || (bPlayer && !Layers.BeltActive()))
		{
			return std::nullopt;
		}
		const float Left = Speed < 0.0f ? Layout.Bounds.Left + Margin : Layout.Bounds.Left;
		const float Right = Speed < 0.0f ? Layout.Bounds.Right : Layout.Bounds.Right - Margin;
		const float Room = Speed < 0.0f ? X - Left : Right - X;
		if (0.0f < Room)
		{
			Speed = std::clamp(Speed * (Room / Ease), -Most, Most);
		}
		const float To = X + Speed;
		if (std::fabs(Speed) < Least || To < Left || Right < To)
		{
			return std::nullopt;
		}
		return To;
	}
}
