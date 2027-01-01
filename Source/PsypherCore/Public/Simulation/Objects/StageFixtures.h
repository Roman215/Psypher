#pragma once

#include "Presentation/StageScenery.h"
#include "Simulation/StageCamera.h"
#include "Simulation/StageLayers.h"
#include "Simulation/StageTints.h"
#include "Sound/StageSounds.h"

#include <array>
#include <optional>
#include <string_view>
#include <vector>

namespace Psypher
{
	class FRefinedPlayer;

	/**
	 * A stage's own items as play runs them beside its objects: the scenery that stands on its layers, the rules that
	 * change them (the doors, the switches, the platforms and the portals that come and go), the floors its scenery
	 * carries, the areas that colour what stands in it and the wind that blows along it.
	 */
	class FStageFixtures
	{
	public:
		/** A scenery item, its picture a set of the scene's. */
		struct FScenery
		{
			Presentation::FStageScenerySprite Sprite;
			uint32 Picture = 0;
			FSpriteVoice Voice;
		};
		/** A piece of the stage that breaks, as its file has it, its animations and picture, and its sign on the radar. */
		struct FPiece
		{
			FStageCharacterFields Fields;
			int32 ItemIndex = 0;
			int16 View = 0;
			const FSpriteAnimationSet* Sprites = nullptr;
			uint32 Picture = 0;
			const FSpriteAnimationSet* Sign = nullptr;
			uint32 SignPicture = 0;
		};
		/** The item a door asks for, and how many of it; none for a door that only a key opens. */
		struct FDoorWish
		{
			int32 Item = 0, Count = 1;
		};

		/** The stage's layers and its geometry, which a rule may change. */
		PSYPHERCORE_API FStageFixtures(FStageLayers& InLayers, FStageCameraLayout& InLayout);
		FStageFixtures(const FStageFixtures&) = delete;
		FStageFixtures& operator=(const FStageFixtures&) = delete;

		/** The scenery in stage order. */
		std::vector<FScenery> Scenery;
		/** Its pieces that break, in stage order. */
		std::vector<FPiece> Pieces;
		/** What its rules leave remembered: the round's memory, or its own on a stage entered without one. */
		FStageProgress& Progress() { return RoundProgress != nullptr ? *RoundProgress : OwnProgress; }
		FStageProgress* RoundProgress = nullptr;

		/** The camera's middle as a view has it, by the last frame's; without one no area colours the scenery. */
		FStageTints::FMiddle CameraMiddle;

		/** The stage is entered: the places its doors and switches are reached from are taken as its scenery stands, which
		 * is coloured by where the camera looks. */
		PSYPHERCORE_API void Enter();
		/** Its logic pass, before the arrangement's and the objects': the scenery's colours, its changed placements and its
		 * waits, then the rules, by what the player wears and is. The scenery a rule changes is placed the next frame. */
		PSYPHERCORE_API void Logic(const FRefinedPlayer* Player, FStageProgress& Progress);
		/** The floors the scenery carries, added after the bodies'. */
		PSYPHERCORE_API void SubmitFloors();
		/** The rules' clocks, after the frame is drawn (not while a hit's stop holds). */
		void AdvanceTimers() { Layers.AdvanceRuleTimers(); }

		/** An item as the rules have left it; whether it shows. */
		const FStageItemState* State(int32 ItemIndex) const { return Layers.Item(ItemIndex); }
		bool Shows(int32 ItemIndex) const { return State(ItemIndex) != nullptr && State(ItemIndex)->Active(); }
		/** A piece broken: the round remembers it. */
		PSYPHERCORE_API void RememberBroken(int32 ItemIndex);
		/** A floor that poisons who stands on it lies somewhere on the stage; its air is poisoned; what a body stands on
		 * poisons it. */
		PSYPHERCORE_API bool HasPoisonedFloors() const;
		PSYPHERCORE_API bool HasPoisonedAir() const;
		PSYPHERCORE_API bool Poisons(const FStageFloorContact& Under) const;
		/** The message of a sign she stands by, or of a way out that is shut to her (none by neither). */
		PSYPHERCORE_API std::optional<int32> SignAt(float X) const;

		/** The door, or the switch, a place is in reach of (its rule's number), or 0. */
		int32 DoorInReach(std::array<float, 2> Place) const { return Layers.InteractionRule(Place, DoorTrigger, Layout); }
		int32 SwitchInReach(std::array<float, 2> Place) const { return Layers.InteractionRule(Place, SwitchTrigger, Layout); }
		PSYPHERCORE_API FDoorWish Wish(int32 Door) const;
		/** A door opened or a switch pressed: its rule acts on the stage's next logic pass. */
		void Request(int32 Rule) { Layers.RequestInteraction(Rule); }

		/** Where the wind of the stage carries a body from a place across it; none where there is none. It eases off toward
		 * the end it blows to, and a player whom what she wears shelters is not moved by it. */
		PSYPHERCORE_API std::optional<float> Blown(float X, bool bPlayer) const;

		/** What the stage's colouring areas give a body that stands there; none where it has none for bodies. */
		std::optional<FStageTint> TintAt(std::array<float, 2> Place) const { return Tints.ForBody(Place); }
		/** A colouring area says where a scenery item stands in its animation: it does not play by itself. */
		bool Drives(const FScenery& Entry) const { return Tints.Drives(Entry.Sprite.Item.ItemIndex); }

		/** A layer moved across the stage by an offset with all it holds, then shown in its second state, the stage built
		 * again (nothing where the stage has no such layer). */
		PSYPHERCORE_API void MoveLayer(std::string_view Label, std::array<float, 2> By);
		/** A layer set to a state, by its label (nothing where the stage has no such layer). */
		PSYPHERCORE_API void SelectLayer(std::string_view Label, int32 State);
		/** A scenery item shown in another of its animations, by its label (nothing where the stage has no such item). */
		PSYPHERCORE_API void Animate(std::string_view Label, int32 Animation);
		/** Where a scenery item stands, by its label (none where the stage has no such item). */
		PSYPHERCORE_API std::optional<std::array<float, 2>> PlaceOf(std::string_view Label);
		/** The number a scenery item's platforms go by, by its label (0 where the stage has no such item). */
		PSYPHERCORE_API int32 FloorOwner(std::string_view Label) const;
		/** A scenery item drawn in a layer of its view, its keyframes' offsets moving it among the layers (nothing where
		 * the stage has no such item). */
		PSYPHERCORE_API void DrawInLayer(std::string_view Label, int32 Layer);
		/** The stage's bounds kept from now on (walls at their sides though it loops), the stage built again. */
		PSYPHERCORE_API void Confine(const FStageCameraBounds& Bounds);

	private:
		static constexpr int32 DoorTrigger = 7, SwitchTrigger = 8;
		FScenery* Find(int32 ItemIndex);
		void ColourScenery();
		/** What a layer's change asks of the stage: built again, or a scenery item bound again. */
		void OnLayerEvent(const FStageLayerEvent& Event);
		/** The floors, the walls and the limits of the layers now shown, within the bounds kept. */
		void Rebuild();
		std::optional<FStageCameraBounds> KeptBounds;

		FStageLayers& Layers;
		FStageCameraLayout& Layout;
		FStageTints Tints;
		/** Its signs and its portals, by their numbers. */
		std::vector<int32> Signs, Portals;
		FStageProgress OwnProgress;
	};
}
