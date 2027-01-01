#include "Simulation/MirrorFloors.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObject.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/StageCamera.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** The bit of a body's contact with the stage that it stands under a mirror floor's surface. */
		constexpr uint32 UnderSurface = 1u << 5;
	}

	const FStageMirrorLine* FRefinedObject::MirrorUnder() const
	{
		const FStageCameraLayout* Stage = StageLayout();
		return Stage != nullptr && Stage->WaterView && MeetsMirrorFloors() ? Stage->MirrorOf(Body.Mirror.Item) : nullptr;
	}

	float FRefinedObject::SurfaceUnder(const FStageMirrorLine& Line) const
	{
		constexpr float NoFloor = 100000.0f;
		const float OnLand = Lift + Body.Ground.Contact.Position[1];
		return Line.Floor.UseLandHeight && OnLand != NoFloor ? OnLand : Lift + Body.Mirror.Height;
	}

	void FRefinedObject::RaiseRipple()
	{
		constexpr int32 Common = 0x190, Titania = 0x191, TitaniaRound = 7;
		const FStageCameraLayout* Stage = StageLayout();
		if (Stage == nullptr || !Stage->Ripples() || !MeetsMirrorFloors())
		{
			return;
		}
		if (FStageEffect* Raised = RaiseCommonEffect(Settings().Round == TitaniaRound ? Titania : Common))
		{
			Ripple.Hold(*Raised);
			Raised->Layer = DrawLayer;
			Raised->Colour = 0x00FFFFFFu;
		}
	}

	void FRefinedObject::LeaveRipple()
	{
		constexpr int32 Fading = 30;
		if (Ripple != nullptr)
		{
			Ripple->FadeOut(Fading);
			Ripple.LetGo();
		}
	}

	void FRefinedObject::SettleRipple()
	{
		if (Ripple != nullptr)
		{
			const bool bShown = (Body.Motion.ContactFlags & UnderSurface) != 0 && !Body.MotionRules.SkipFloors;
			Ripple->Colour = bShown ? 0xFFFFFFFFu : 0x00FFFFFFu;
		}
	}

	void FRefinedObject::ShowRipple(uint8 Opacity)
	{
		if (Ripple != nullptr)
		{
			Ripple->SpriteForDrawing().Colours[0].A = Opacity;
		}
	}

	void FRefinedObject::FollowSurface()
	{
		const FStageMirrorLine* Line = MirrorUnder();
		if (Line == nullptr)
		{
			return;
		}
		constexpr uint32 WaverEvery = 5;
		if (Objects->FrameCount() % WaverEvery == 0)
		{
			ReflectionPhase += static_cast<uint32>(Combat::RandomInt(Random, 2, 5));
		}
		if (Ripple == nullptr)
		{
			return;
		}
		constexpr float UntoldWidth = 100.0f, WidthDrawn = 80.0f;
		const FCharacterCombat* Row = FindCharacterCombat(ObjectType, Variant);
		const float Size = (Row != nullptr ? Row->Width() : UntoldWidth) * DrawScale[0] / WidthDrawn;
		Ripple->Place = {Body.Motion.Position[0], Line->Floor.EffectType != 0 ? SurfaceUnder(*Line) : 0.0f};
		Ripple->Scale = {Size, Size};
		Ripple->View = std::max(ShownView(), static_cast<int32>(*StageLayout()->WaterView));
		Ripple->Layer = 6;
		Ripple->Depth = BodySprite.Depth;
		Ripple->Flags = (ObjectFlags[2] & Object2::Rippleless) != 0 ? Ripple->Flags | StageEffectFlags::Hidden
			: Ripple->Flags & ~StageEffectFlags::Hidden;
	}

	FRefinedObject* FRefinedObject::DrawnHeld() const
	{
		return (ObjectFlags[2] & Object2::HoldsUnseen) == 0 ? HeldObject : nullptr;
	}

	std::optional<Simulation::FSprite> FRefinedObject::FrontOfHold() const
	{
		const int32 Mark = FrontMark();
		if (Mark < 0 || HeldObject == nullptr || BodySprite.Set == nullptr)
		{
			return std::nullopt;
		}
		// From the first track so marked on, whatever of them its class hides; with none marked, all of them.
		Simulation::FSprite Front = BodySprite;
		const auto First = std::ranges::find_if(Front.Tracks, [&](const Simulation::FSpriteTrack& Track)
		{
			return Track.Sequence < BodySprite.Set->Sequences.size()
				&& BodySprite.Set->Sequences[Track.Sequence].Mark == static_cast<uint32>(Mark);
		});
		const auto From = First != Front.Tracks.end() ? First : Front.Tracks.begin();
		for (auto Track = Front.Tracks.begin(); Track != Front.Tracks.end(); ++Track)
		{
			const uint32 Shown = static_cast<uint32>(Track->Flags) & ~Simulation::SpriteTrackFlags::Hidden;
			Track->Flags = static_cast<uint16>(Track < From ? Shown | Simulation::SpriteTrackFlags::Hidden : Shown);
		}
		return Front;
	}

	std::optional<FReflectedBody> FRefinedObject::Reflection()
	{
		const FStageMirrorLine* Line = MirrorUnder();
		if (Line == nullptr || HolderObject != nullptr || HiddenFromView() || BodySprite.Set == nullptr)
		{
			return std::nullopt;
		}
		const FMirrorFloorFields& Floor = Line->Floor;
		const float Surface = SurfaceUnder(*Line);
		// While its sprite plays nothing its bounds are those it was last seen in.
		if (0 <= BodySprite.Animation)
		{
			float Shift = 0.0f;
			SeenExtent = PlacedExtent(BodySprite, Objects, Shift);
		}
		FStrikeBox Bounds = SeenExtent;
		if (HeldObject != nullptr && HeldObject->BodySprite.Set != nullptr && 0 <= HeldObject->BodySprite.Animation)
		{
			float HeldShift = 0.0f;
			const FStrikeBox Held = PlacedExtent(HeldObject->BodySprite, Objects, HeldShift);
			Bounds = {std::min(Bounds.X0, Held.X0), std::min(Bounds.Y0, Held.Y0), std::max(Bounds.X1, Held.X1),
				std::max(Bounds.Y1, Held.Y1), 0.0f};
		}
		// On a floor that does not cut them, a lying item, a mandragora and a chicken are shown from higher up: standing on it,
		// not in it.
		FSeenSprite Seen{SpritePlacement.Position, SpritePlacement.Scale, BodySprite.Colours[0], StageFog};
		if (Floor.MainScissorOff)
		{
			constexpr int32 LyingItem = 5, Mandragora = 18, Chicken = 20;
			constexpr uint16 LyingItemHeld = 101, MandragoraPulled = 125;
			const float Raised = ObjectType == Chicken ? 40.0f : (ObjectType == Mandragora && Action() != MandragoraPulled)
				|| (ObjectType == LyingItem && Action() != LyingItemHeld) ? 50.0f : 0.0f;
			Seen.Place[1] -= Raised;
			Bounds.Y0 -= Raised;
			Bounds.Y1 -= Raised;
		}

		FReflectedBody Shown;
		Shown.View = *StageLayout()->WaterView;
		Shown.Depth = BodySprite.Depth;
		Shown.Cut = ReflectionCut(Floor, Surface, Bounds);
		if ((Body.Motion.ContactFlags & UnderSurface) != 0)
		{
			Shown.BodyCut = SurfaceCut(Floor, Surface, Bounds);
		}
		const FSeenSprite Mirrored = ReflectInFloor(Floor, Surface, Bounds, Seen, ReflectionPhase);
		Shown.Fog = Mirrored.Fog;
		if (bDarkShape)
		{
			return Shown;
		}

		// Its sprites placed and posed as their reflection, then left as they were.
		const auto TurnOver = [&](Simulation::FSprite& Sprite)
		{
			Sprite.Flags |= Simulation::SpriteFlags::MirrorY | Simulation::SpriteFlags::ForceGroup;
			Sprite.Colours[0] = Mirrored.Colour;
			Sprite.DisplayList = static_cast<int16>(Shown.View);
			Sprite.Priority = FReflectedBody::Layer;
		};
		const auto Keep = [&](FRefinedObject& Object)
		{
			for (Simulation::FSprite* Sprite : Object.SpritesForDrawing())
			{
				Shown.Parts.push_back({*Sprite, Object.HiddenParts(), Object.ShadeOver(*Sprite)});
			}
		};
		const Simulation::FSprite OwnBody = BodySprite;
		const std::vector<Simulation::FSprite> OwnExtra = ExtraSprites;
		TurnOver(BodySprite);
		Presentation::FRefinedSpritePlacement Placement = SpritePlacement;
		Placement.Position = Mirrored.Place;
		Placement.Scale = Mirrored.Scale;
		BodySprite.Matrix = Presentation::RefinedSpriteMatrix(Placement, BodySprite.Flags);
		if (!IsPlayer())
		{
			BodySprite.Matrix.Rows[3][0] += ViewShift;
		}
		SyncSprites();
		for (Simulation::FSprite* Sprite : SpritesForDrawing())
		{
			Sprite->Pose();
		}
		Keep(*this);
		if (FRefinedObject* Held = DrawnHeld())
		{
			const Simulation::FSprite HeldBody = Held->BodySprite;
			const std::vector<Simulation::FSprite> HeldExtra = Held->ExtraSprites;
			const Presentation::FRefinedSpritePlacement HeldPlacement = Held->SpritePlacement;
			const FActorStageMotion Stood = Held->Body.Motion;
			const std::pair HeldWay{Held->FacingX, Held->DrawTurn};
			TurnOver(Held->BodySprite);
			bReflecting = true;
			PlaceHeldBody();
			bReflecting = false;
			Keep(*Held);
			Held->BodySprite = HeldBody;
			Held->ExtraSprites = HeldExtra;
			Held->SpritePlacement = HeldPlacement;
			Held->Body.Motion = Stood;
			std::tie(Held->FacingX, Held->DrawTurn) = HeldWay;
		}
		if (const std::optional<Simulation::FSprite> Front = FrontOfHold())
		{
			Shown.Parts.push_back({*Front, HiddenParts(), BodyShade});
		}
		BodySprite = OwnBody;
		ExtraSprites = OwnExtra;
		return Shown;
	}
}
