#include "Simulation/Objects/RefinedObject.h"

#include "Games/RefinedSpriteResource.h"
#include "Presentation/RefinedSpritePlacement.h"
#include "Simulation/ActorPlacement.h"
#include "Simulation/ArrangementDrops.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageFixtures.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Npcs/ItemBox.h"
#include "Simulation/Props/Butterfly.h"
#include "Simulation/Props/WildRose.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		constexpr std::size_t MarkerSeeks = 410;

		/** The time of the playing animation's first event of a kind, or none. */
		std::optional<uint32> FirstEvent(const Simulation::FSprite& Sprite, uint32 Kind)
		{
			if (Sprite.Animation < 0)
			{
				return std::nullopt;
			}
			const FSpriteAnimation& Animation = Sprite.Set->Animations[Sprite.Animation];
			for (uint32 Index = 0; Index < Animation.Events; ++Index)
			{
				const FSpriteEvent& Event = Sprite.Set->Events[Animation.FirstEvent + Index];
				if (Event.Values[1] == Kind)
				{
					return Event.Time;
				}
			}
			return std::nullopt;
		}
	}

	FRefinedObject::FRefinedObject(const FSpriteAnimationSet& BodyAnimations, const FRefinedParameters& InParameters,
		Simulation::FMersenneTwister& InRandom)
		: Animations(BodyAnimations), Parameters(InParameters), Random(InRandom), Sequence(ObjectFlags, Object::Landing)
	{
		BodySprite.Set = &Animations;
		BodySprite.Flags = Simulation::SpriteFlags::Playing | Simulation::SpriteFlags::SortByDepth
			| Simulation::SpriteFlags::OffsetDepth;
		ShadowFigure.Flags = Simulation::SpriteFlags::Playing | Simulation::SpriteFlags::OffsetDepth
			| Simulation::SpriteFlags::StraightParts;
		Body.Participates = true;
		// No fall has begun: no ride-through floor is passed for one.
		Body.Ground.FallStartY = -100000.0f;
	}

	void FRefinedObject::EnterLevel(int32 NewLevel, EDifficulty Difficulty)
	{
		StatusLevel = NewLevel;
		ComputeStatus(ObjectType, Variant, StatusLevel, StatusRules(), Difficulty, CurrentStatus, HitPoints);
		AdjustStatus(CurrentStatus);
		HitPoints = CurrentStatus.MaxHitPoints;
		Luck = CurrentStatus.Luck;
		// The gauges' thresholds from its row; the save's flag for tough enemies doubles an enemy's stagger and down
		// thresholds and multiplies its first five statuses' (the last three keep the hundred it was made with).
		constexpr std::size_t ToughStagger = 0x1A0D, ToughDown = 0x1A0E, ToughStatus = 0x1A0F;
		const bool bTough = Settings().bSecondGame && Group == 0;
		if (const FCharacterCombat* Row = FindCharacterCombat(ObjectType, Variant); Row != nullptr)
		{
			StaggerThreshold = (bTough ? Parameters.Float(ToughStagger) : 1.0f) * static_cast<float>(Row->Int(0x24));
			DownThreshold = (bTough ? Parameters.Float(ToughDown) : 1.0f) * static_cast<float>(Row->Int(0x28));
			const float StatusScale = bTough ? Parameters.Float(ToughStatus) : 1.0f;
			for (int32 Status = 0; Status < 5; ++Status)
			{
				FStatusGauge& Gauge = Gauges[static_cast<std::size_t>(Status)];
				Gauge.Threshold = Gauge.Cap = StatusScale * static_cast<float>(Row->Int(0x4C + 4 * Status));
				Gauge.Value = 0.0f;
				Gauge.Rate = 1.0f;
			}
		}
		Stagger = DownGauge = 0.0f;
		StaggerRate = DownRate = 1.0f;
	}

	void FRefinedObject::Prepare(int32 Level, EDifficulty Difficulty)
	{
		AwaitLevel(Level, Difficulty);
		Body.Drops.Table = InitialActorDropTable(ObjectType, Variant, Settings().DropTier);
		Sequence.SetStep(0, ObjectAction::Entrance);
	}

	void FRefinedObject::PlaceAt(std::array<float, 2> Place, float Facing)
	{
		Body.Motion.Position = Place;
		Body.Motion.Previous = Place;
		Body.Ground.FallStartY = -100000.0f;
		FacingX = Facing;
	}

	FActorEntranceTraits FRefinedObject::EntranceTraits()
	{
		FActorEntranceTraits Traits;
		Traits.HasWalkAnimation = 0 <= MapAnimation(10004);
		Traits.HasEntryAnimation = 0 <= MapAnimation(10063);
		Traits.SuppliesEntryHeight = TakesPart();
		Traits.FloatsAboveFloor = Floats();
		return Traits;
	}

	void FRefinedObject::SetLevel(int32 NewLevel)
	{
		const int32 Level = std::max(0, NewLevel);
		if (Level == StatusLevel && StatusLevel != 0)
		{
			return;
		}
		StatusLevel = Level;
		ComputeStatus(ObjectType, Variant, StatusLevel, StatusRules(), Settings().Difficulty, CurrentStatus, HitPoints);
		Luck = CurrentStatus.Luck;
	}

	void FRefinedObject::Forget(const FRefinedObject& Gone)
	{
		std::erase_if(Struck, [&](const auto& Entry) { return Entry.first.first == &Gone; });
		if (LastStriker == &Gone)
		{
			LastStriker = nullptr;
		}
		if (ZoneMover == &Gone)
		{
			ZoneMover = nullptr;
		}
		if (CurseFrog == &Gone)
		{
			CurseFrog = nullptr;
		}
		if (StruckTarget == &Gone)
		{
			StruckTarget = nullptr;
		}
		if (Stopper == &Gone)
		{
			Stopper = nullptr;
		}
		if (HeldObject == &Gone)
		{
			HeldObject = nullptr;
		}
		if (HolderObject == &Gone)
		{
			HolderObject = nullptr;
		}
		for (const std::unique_ptr<FAttachedEffect>& Effect : Effects)
		{
			Effect->Forget(Gone);
		}
	}

	float FRefinedObject::HitPointShare() const
	{
		const int32 Most = MostHitPoints();
		float Share = Most < 1 ? 1.0f : static_cast<float>(HitPoints) / static_cast<float>(Most);
		if (Objects != nullptr)
		{
			if (const FBossGauge* Gauge = Objects->Gauges().Of(*this); Gauge != nullptr && 0 < Gauge->ReserveMost)
			{
				Share = static_cast<float>(Gauge->Reserve) / static_cast<float>(Gauge->ReserveMost);
			}
		}
		return Share;
	}

	void FRefinedObject::KeepHitPointShare(float Share)
	{
		// The share taken to four places (and a little over), held within none and all.
		if (HitPoints == 0)
		{
			return;
		}
		const float Kept = std::clamp(static_cast<float>(static_cast<int32>(Share * 10000.0f)) * 0.0001f + 5e-05f,
			0.0f, 1.0f);
		const int32 Points = static_cast<int32>(static_cast<float>(MostHitPoints()) * Kept + 0.5f);
		HitPoints = std::min(std::max(1, Points), MostHitPoints());
	}

	void FRefinedObject::SetAnimation(int32 Request)
	{
		PlayAnimation(Request, 0.0f, false);
	}

	void FRefinedObject::ChangeAnimation(int32 Request)
	{
		PlayAnimation(Request, 0.0f, true);
	}

	void FRefinedObject::PlayAnimation(int32 Request, float Time, bool bIfDifferent)
	{
		const int32 Index = RemapPose(Request > 9999 ? MapAnimation(Request) : Request);
		if ((!bIfDifferent || BodySprite.Animation != Index) && SetRefinedSpritePose(BodySprite, Index, Time, &BodyEvents))
		{
			AfterAnimation();
		}
	}

	void FRefinedObject::ChangeAnimationAtEnd(int32 Request)
	{
		const int32 Index = RemapPose(Request > 9999 ? MapAnimation(Request) : Request);
		float Time = 0.0f;
		if (0 <= Index && static_cast<std::size_t>(Index) < Animations.Animations.size())
		{
			const FSpriteAnimation& Animation = Animations.Animations[static_cast<std::size_t>(Index)];
			Time = static_cast<float>(Animations.Sequences[Animation.FirstSequence + Animation.MainTrack].Duration);
		}
		if (BodySprite.Animation != Index && SetRefinedSpritePose(BodySprite, Index, Time, &BodyEvents))
		{
			AfterAnimation();
		}
	}

	void FRefinedObject::AfterAnimation()
	{
		bGridRenewed = true;
		if (!CastsNoShadow())
		{
			// From its start, whatever part of it the body begins at.
			ShadowFigure.Set = BodySprite.Set;
			(void)ShadowFigure.SetAnimation(BodySprite.Animation, 0.0f, nullptr);
		}
		AnimationSet();
		uint32& Contacts = Body.Motion.ContactFlags;
		Contacts &= ~Contact::CancelWindow;
		if (FirstEvent(BodySprite, 0))
		{
			Contacts |= Contact::Restricted;
		}
		else
		{
			Contacts &= ~Contact::Restricted;
		}
		if ((Contacts & Contact::SkipToMarker) != 0)
		{
			SkipToMarker();
			Contacts &= ~Contact::SkipToMarker;
		}
		Contacts &= ~(Contact::Eleven | Contact::LoopEvent);
		// A new animation's surface boxes raise their effects anew.
		SurfaceBoxes = 0;
		if (FirstEvent(BodySprite, 13))
		{
			Contacts |= Contact::LoopEvent;
		}
	}

	void FRefinedObject::SkipToMarker()
	{
		const std::optional<uint32> Marker = Parameters.Float(MarkerSeeks) != 0.0f ? FirstEvent(BodySprite, 1) : std::nullopt;
		if (Marker)
		{
			BodyVoice.Seek(Objects != nullptr ? Objects->Sounds() : nullptr, BodySprite, &BodyEvents,
				static_cast<float>(*Marker), BodySoundFrame());
		}
	}

	bool FRefinedObject::TakeLaunchEvent()
	{
		if ((BodyEvents.Flags & 1u) == 0)
		{
			return false;
		}
		BodyEvents.Flags &= ~1u;
		return true;
	}

	void FRefinedObject::Integrate()
	{
		// A body held in place does not move by itself.
		if ((ObjectFlags[0] & Object::TwentyFour) != 0)
		{
			return;
		}
		float& VerticalVelocity = Body.Ground.VerticalVelocity;
		VerticalVelocity = Gravity + VerticalVelocity;
		if (FreezeLevel() == 1)
		{
			// Snared by a freeze, it moves at a share of its speed (unless its action is exempt) and no knockback
			// moves it; its speed keeps its size.
			const auto Direction = [](float X, float Y)
			{
				const float Length = std::sqrt(X * X + Y * Y);
				if (Length < 1.1920929e-07f)
				{
					return std::array<float, 2>{};
				}
				const float Inverse = 1.0f / Length;
				return std::array<float, 2>{Inverse * X, Inverse * Y};
			};
			const float Speed = std::sqrt(VelocityX * VelocityX + VerticalVelocity * VerticalVelocity);
			if (!SnareExempt())
			{
				constexpr std::size_t SnareRate = 0xD0;
				const float Slowed = Parameters.Float(SnareRate) * Speed;
				const auto [X, Y] = Direction(VelocityX, VerticalVelocity);
				VelocityX = Slowed * X;
				VerticalVelocity = Slowed * Y;
			}
			Body.Motion.Position[0] = VelocityX + ZonePush[0] + Body.Motion.Position[0];
			Body.Motion.Position[1] = VerticalVelocity + ZonePush[1] + Body.Motion.Position[1];
			ZonePush = {};
			const auto [X, Y] = Direction(VelocityX, VerticalVelocity);
			VelocityX = Speed * X;
			VerticalVelocity = Speed * Y;
		}
		else
		{
			Body.Motion.Position[0] = VelocityX + ZonePush[0] + Body.Motion.Position[0];
			Body.Motion.Position[1] = VerticalVelocity + ZonePush[1] + Body.Motion.Position[1];
			ZonePush = {};
			// Then the knockback a hit gave it.
			Body.Motion.Position[0] = Body.Motion.Position[0] + KnockbackX;
			Body.Motion.Position[1] = Body.Motion.Position[1] + KnockbackY;
		}
		if (Grounded())
		{
			VelocityX = (1.0f - Drag) * VelocityX;
		}
		// Carried with the moving floor it stands on (or drifting on from one it left).
		if (const FStageCameraLayout* Layout = StageLayout(); Layout != nullptr && Layout->Floors && !bUncarried)
		{
			constexpr std::size_t DriftDrag = 0xF7;
			Body.Platform.Advance(*Layout->Floors, Body.Motion.Position, Body.Ground, Grounded(), Parameters.Float(DriftDrag),
				Simulation::EMultiplyAdd::Rounded);
		}
		RideScroll();
		// The stage's wind blows along what neither rises nor is held fast.
		constexpr uint32 HeldFast = 1u << 14;
		if (Objects != nullptr && Objects->Fixtures != nullptr && (ObjectFlags[0] & (Object::Rising | HeldFast)) == 0)
		{
			if (const std::optional<float> X = Objects->Fixtures->Blown(Body.Motion.Position[0], IsPlayer()))
			{
				Body.Motion.Position[0] = *X;
			}
		}
	}

	void FRefinedObject::StepBodySprite()
	{
		// The keyframes' camera shakes are this step's alone. Held this frame, its sprite stands still.
		constexpr uint32 ShakeAcross = 1u << 3, ShakeDown = 1u << 4;
		constexpr uint32 SpritesHeld = 1u << 5;
		if ((ObjectFlags[2] & SpritesHeld) == 0)
		{
			BodyEvents.Flags &= ~(ShakeAcross | ShakeDown);
			const FStageSounds* Sounds = Objects != nullptr ? Objects->Sounds() : nullptr;
			const FSpriteSoundFrame Heard = SoundFrame();
			BodyVoice.Step(Sounds, BodySprite, &BodyEvents, BodySoundFrame());
			for (std::size_t Index = 0; Index < ExtraSprites.size(); ++Index)
			{
				ExtraEvents[Index].Flags &= ~(ShakeAcross | ShakeDown);
				ExtraVoices[Index].Step(Sounds, ExtraSprites[Index], &ExtraEvents[Index], Heard);
			}
			if (!CastsNoShadow())
			{
				ShadowFigure.Step(nullptr);
			}
		}
		uint32& Contacts = Body.Motion.ContactFlags;
		Contacts &= ~(Contact::CancelWindow | Contact::SecondWindow);
		if ((BodyEvents.Flags & 2u) != 0)
		{
			Contacts |= Contact::CancelWindow;
		}
		if ((BodyEvents.Flags & 4u) != 0)
		{
			Contacts |= Contact::SecondWindow;
		}
		// Measured over all its sprites about where it is drawn: a bob or a shake moves its boxes on the stage, not about
		// the body.
		std::vector<const Simulation::FSprite*> Sprites{&BodySprite};
		for (const Simulation::FSprite& Extra : ExtraSprites)
		{
			Sprites.push_back(&Extra);
		}
		LocalBoxes = FStrikeBoxes::Measure(Sprites);
		if (const FStrikeBox& Light = LocalBoxes.Kinds[StrikeKind::Light]; Objects != nullptr && !Light.Empty())
		{
			Objects->Shine(Light.At(Body.Motion.Position[0], Body.Motion.Position[1]));
		}
		// A keyframe's shake of the camera, across or down, as it comes into play, at its strength (at most 2).
		const uint32 Shakes = ((BodyEvents.Flags & ShakeAcross) != 0 ? 1u : 0u) | ((BodyEvents.Flags & ShakeDown) != 0 ? 2u : 0u);
		const uint32 Rising = Shakes & ~CameraShakes;
		CameraShakes = Shakes;
		if (Objects != nullptr)
		{
			FStageCameraShake& Shake = Objects->Camera().Sequence.Shake;
			if ((Rising & 1u) != 0)
			{
				Shake.QueuePreset(ECameraShakeAxis::Horizontal, std::min<int32>(BodyEvents.FirstValue, 2));
			}
			if ((Rising & 2u) != 0)
			{
				Shake.QueuePreset(ECameraShakeAxis::Vertical, std::min<int32>(BodyEvents.SecondValue, 2));
			}
		}
		AskSightTips();
	}

	void FRefinedObject::AskSightTips()
	{
		if (Objects == nullptr || (Body.Motion.ContactFlags & Contact::OutOfView) != 0)
		{
			return;
		}
		FTips& Tips = Objects->Tips;
		if (CarriesShield() && ShieldRaised())
		{
			Tips.Ask(*Objects, Tip::Ghosts);
		}
		if (ObjectType == FButterfly::Type)
		{
			Tips.Ask(*Objects, Tip::Butterflies);
		}
		if (ObjectType == FWildRose::Type)
		{
			Tips.Ask(*Objects, Tip::Rosemiles);
		}
		if (IsEnemy() && Action() == ObjectAction::GuardKnockback && !Objects->InLesson())
		{
			Tips.Ask(*Objects, Tip::GuardBreaks);
		}
		const FRefinedNpc* Npc = AsNpc();
		if (Npc != nullptr && Npc->Kind() == FItemBox::NpcNumber)
		{
			Tips.Ask(*Objects, Tip::ItemBox);
		}
		// The village's stage is the fortieth's file.
		constexpr int32 VillageStage = 40;
		if (IsPlayer() && Objects->Settings.StageNumber == VillageStage)
		{
			Tips.Ask(*Objects, Tip::Restaurants);
		}
	}

	void FRefinedObject::WearBody(const FSpriteAnimationSet& Set)
	{
		Simulation::FSprite Fresh;
		Fresh.Set = &Set;
		Fresh.Flags = BodySprite.Flags;
		Fresh.DisplayList = BodySprite.DisplayList;
		Fresh.Priority = BodySprite.Priority;
		Fresh.Depth = BodySprite.Depth;
		BodySprite = std::move(Fresh);
	}

	void FRefinedObject::SetSpriteCount(int32 Count)
	{
		const std::size_t Extra = 1 < Count ? static_cast<std::size_t>(Count - 1) : 0;
		Simulation::FSprite Fresh;
		Fresh.Set = BodySprite.Set;
		Fresh.Flags = BodySprite.Flags;
		ExtraSprites.assign(Extra, Fresh);
		ExtraEvents.assign(Extra, FRefinedSpriteEvents{});
		ExtraVoices = std::vector<FSpriteVoice>(Extra);
	}

	FSpriteSoundOwner FRefinedObject::SoundsAs() const
	{
		FSpriteSoundOwner Owner;
		Owner.Kind = ESpriteSoundOwner::Actor;
		Owner.Character = ObjectType;
		Owner.Variant = Variant;
		Owner.FloorStep = static_cast<uint32>(Body.Ground.Contact.Material);
		return Owner;
	}

	FSpriteSoundFrame FRefinedObject::SoundFrame() const
	{
		FSpriteSoundFrame Frame;
		Frame.Owner = SoundsAs();
		Frame.PlaceSounds = true;
		Frame.Undamped = bSoundsUndamped;
		return Frame;
	}

	FSpriteSoundFrame FRefinedObject::BodySoundFrame() const
	{
		FSpriteSoundFrame Frame = SoundFrame();
		Frame.SkipTimeline = bBodySilent || (ObjectFlags[1] & Object1::BodySilent) != 0;
		return Frame;
	}

	void FRefinedObject::PlaySound(int32 Number, uint8 Level)
	{
		if (Objects != nullptr)
		{
			BodyVoice.Play(Objects->Sounds(), BodySprite, Number, Level, SoundFrame());
		}
	}

	void FRefinedObject::MuteSounds()
	{
		BodyVoice.Mute();
		for (FSpriteVoice& Voice : ExtraVoices)
		{
			Voice.Mute();
		}
	}

	Simulation::FSprite* FRefinedObject::SpriteAt(int32 Index)
	{
		return const_cast<Simulation::FSprite*>(std::as_const(*this).SpriteAt(Index));
	}

	const Simulation::FSprite* FRefinedObject::SpriteAt(int32 Index) const
	{
		if (Index == 0)
		{
			return &BodySprite;
		}
		if (0 < Index && static_cast<std::size_t>(Index - 1) < ExtraSprites.size())
		{
			return &ExtraSprites[static_cast<std::size_t>(Index - 1)];
		}
		return nullptr;
	}

	std::optional<FCastShadow> FRefinedObject::CastShadow()
	{
		using namespace ObjectFlags;
		constexpr uint8 Round = 1;
		constexpr float Unset = 100000.0f, MayRise = 16.0f;
		const FStageFloorContact& Floor = Body.Ground.Contact;
		const std::array<float, 2>& Place = Body.Motion.Position;
		if (CastsNoShadow() || (ObjectFlags[2] & (Object2::Hidden | Object2::Shadowless)) != 0
			|| (std::fabs(Floor.Position[1]) != Unset && Floor.Position[1] + MayRise < Place[1])
			|| (Floor.ShadowType == Round && (CastsNoRoundShadow() || (ObjectFlags[2] & Object2::NoRoundShadow) != 0)))
		{
			return std::nullopt;
		}
		// Turned as the body is; a person's is drawn the other way about with theirs.
		using namespace Simulation::SpriteFlags;
		const uint32 Turned = IsPerson() ? MirrorX | ReverseX : MirrorX;
		ShadowFigure.Flags = (ShadowFigure.Flags & ~Turned) | (BodySprite.Flags & Turned);
		FCastShadow Shadow;
		Shadow.Floor = &Floor;
		Shadow.Figure = &ShadowFigure;
		Shadow.Body = &BodySprite;
		Shadow.Facing = FacingX;
		Shadow.Place = Place;
		Shadow.Scale = DrawScale;
		Shadow.Turn = DrawTurn;
		Shadow.Alpha = static_cast<uint8>(static_cast<float>(BodySprite.Colours[0].A) * ShadowOpacity);
		Shadow.Radius = {ShadowWidth(), ShadowDepth()};
		constexpr std::size_t StruckBox = 1;
		if (const FStrikeBox& Box = LocalBoxes.Kinds[StruckBox]; !IsPerson() && !Box.Empty())
		{
			Shadow.Struck = {Box.X0, Box.X1};
		}
		return Shadow;
	}

	std::vector<FStageLight> FRefinedObject::StageLights() const
	{
		std::vector<FStageLight> Lights;
		if (bAppeared && HolderObject == nullptr)
		{
			CastLights(Lights);
		}
		return Lights;
	}

	FStageLight FRefinedObject::LightHere(float Radius, float Flicker) const
	{
		const float Wave = Simulation::TableSine(GameQuarterSine(), Simulation::TableAngle(BodyLight.Phase * 0.017453292f));
		return {{BodyLight.Offset[0] + Body.Motion.Position[0], BodyLight.Offset[1] + Body.Motion.Position[1]},
			Radius - Wave * Flicker + Flicker, Body.Ground.Contact.Position[1], BodyLight.Colour};
	}

	void FRefinedObject::CastLights(std::vector<FStageLight>& Lights) const
	{
		constexpr float Swell = 12.0f;
		if (HasEffect(EffectKind::Burn))
		{
			// On fire it glows red about its middle, as far as it is large, whatever its own light.
			constexpr float LeastRadius = 100.0f, RadiusToSide = 1.8f;
			const FStrikeBox& Box = Boxes().Kinds[StrikeKind::Body];
			const float Side = std::max(Box.X1 - Box.X0, Box.Y1 - Box.Y0);
			FStageLight Fire = LightHere(std::max(LeastRadius, Side * RadiusToSide), Swell);
			Fire.Place = DamageCentre();
			Fire.Colour = {255, 0, 0, 0};
			Lights.push_back(Fire);
		}
		else if (BodyLight.bOn)
		{
			Lights.push_back(LightHere(BodyLight.Radius, Swell));
		}
	}

	std::vector<Simulation::FSprite*> FRefinedObject::SpritesForDrawing()
	{
		const int32 Before = SpritesDrawnBeforeBody();
		std::vector<Simulation::FSprite*> Drawn;
		if (Before <= 0)
		{
			Drawn.push_back(&BodySprite);
		}
		for (std::size_t Index = 0; Index < ExtraSprites.size(); ++Index)
		{
			Drawn.push_back(&ExtraSprites[Index]);
			if (static_cast<std::size_t>(Before) == Index + 1)
			{
				Drawn.push_back(&BodySprite);
			}
		}
		if (static_cast<std::size_t>(std::max(Before, 0)) > ExtraSprites.size())
		{
			Drawn.push_back(&BodySprite);
		}
		return Drawn;
	}

	void FRefinedObject::HangHint(int32 Number, float Above) const
	{
		if (Objects != nullptr)
		{
			Objects->Hints.HangOver(*Objects, *this, Number, Above);
		}
	}

	bool FRefinedObject::HiddenFromView() const
	{
		return (ObjectFlags[2] & Object2::Hidden) != 0;
	}

	bool FRefinedObject::OutOfSight() const { return (ObjectFlags[0] & Object::OutOfSight) != 0; }

	bool FRefinedObject::OnRadar() const
	{
		return (ObjectFlags[2] & (Object2::Hidden | Object2::OffRadar)) == 0
			&& (HolderObject == nullptr || (HolderObject->ObjectFlags[2] & Object2::HoldsUnseen) == 0);
	}

	bool FRefinedObject::HasSmallGauge() const
	{
		// The great ones are told by what they cost to call in.
		constexpr float GreatCost = 2.0f;
		const FActorSpawnProperties* Row = RefinedActorSpawnProperties(ObjectType, Variant);
		return Row != nullptr && Row->bTold && Row->Cost != GreatCost && BossRank() == EBossRank::None;
	}

	bool FRefinedObject::ShowsSmallGauge() const { return (ObjectFlags[2] & Object2::Gaugeless) == 0; }

	bool FRefinedObject::OnGuard() const
	{
		return Action() == ObjectAction::Guard || Action() == ObjectAction::GuardKnockback
			|| (ObjectFlags[0] & Object::Guarding) != 0;
	}

	void FRefinedObject::SyncSprites()
	{
		for (Simulation::FSprite& Extra : ExtraSprites)
		{
			CopySpriteState(Extra, BodySprite, SpritePart::All);
		}
	}

	void FRefinedObject::CopySpriteState(Simulation::FSprite& To, const Simulation::FSprite& From, uint32 Parts)
	{
		// The placement's matrix: its turn, scale and mirroring by the scale, its place by the place.
		if ((Parts & SpritePart::Scale) != 0)
		{
			for (std::size_t Row = 0; Row < 3; ++Row)
			{
				To.Matrix.Rows[Row] = From.Matrix.Rows[Row];
			}
		}
		if ((Parts & SpritePart::Place) != 0)
		{
			To.Matrix.Rows[3] = From.Matrix.Rows[3];
		}
		if ((Parts & SpritePart::View) != 0)
		{
			To.DisplayList = From.DisplayList;
		}
		const auto CopyFlag = [&](uint32 Part, uint32 Flag)
		{
			if ((Parts & Part) != 0)
			{
				To.Flags = (To.Flags & ~Flag) | (From.Flags & Flag);
			}
		};
		CopyFlag(SpritePart::MirrorX, Simulation::SpriteFlags::MirrorX);
		CopyFlag(SpritePart::MirrorY, Simulation::SpriteFlags::MirrorY);
		for (std::size_t Colour = 0; Colour < 3; ++Colour)
		{
			// A colour copied lands at once: its target is the colour itself, with no fade left.
			if ((Parts & (1u << (5 + Colour))) != 0)
			{
				To.Colours[Colour] = From.Colours[Colour];
				To.ColourTargets[Colour] = From.Colours[Colour];
				To.ColourFades[Colour] = 0;
			}
		}
		if ((Parts & SpritePart::Layer) != 0)
		{
			To.Flags = (To.Flags & ~Simulation::SpriteFlags::OffsetPriority) | (From.Flags & Simulation::SpriteFlags::OffsetPriority);
			To.Priority = From.Priority;
		}
		if ((Parts & SpritePart::Sort) != 0)
		{
			constexpr uint32 SortFlags = Simulation::SpriteFlags::OffsetDepth | Simulation::SpriteFlags::SortByDepth;
			To.Flags = (To.Flags & ~SortFlags) | (From.Flags & SortFlags);
			To.Depth = From.Depth;
		}
	}

	void FRefinedObject::PlaceExtraSprite(Simulation::FSprite& Sprite, std::array<float, 2> Place, float Turn,
		bool bMirrored) const
	{
		if (bMirrored)
		{
			Sprite.Flags |= Simulation::SpriteFlags::MirrorX;
		}
		else
		{
			Sprite.Flags &= ~Simulation::SpriteFlags::MirrorX;
		}
		Presentation::FRefinedSpritePlacement Placement;
		Placement.Position = Place;
		Placement.Scale = DrawScale;
		Placement.Rotation[2] = Turn;
		Sprite.Matrix = Presentation::RefinedSpriteMatrix(Placement, Sprite.Flags);
	}

	bool FRefinedObject::SpritesMeet(const FRefinedObject& Other, uint32 Kind, uint32 OtherKind) const
	{
		const auto Meets = [&](const Simulation::FSprite& Sprite)
		{
			const auto Met = [&](const Simulation::FSprite& Theirs)
			{
				return SpriteBoxesOverlap(Sprite, Kind, Theirs, OtherKind, 0.0f);
			};
			return Met(Other.BodySprite) || std::ranges::any_of(Other.ExtraSprites, Met);
		};
		return Meets(BodySprite) || std::ranges::any_of(ExtraSprites, Meets);
	}

	int32 FRefinedObject::SpriteEventTime(const Simulation::FSprite& Sprite, uint32 Kind)
	{
		const std::optional<uint32> Time = FirstEvent(Sprite, Kind);
		return Time ? static_cast<int32>(*Time) : -1;
	}

	bool FRefinedObject::HasEvent(uint32 Kind) const
	{
		return FirstEvent(BodySprite, Kind).has_value();
	}

	int32 FRefinedObject::EventTime(uint32 Kind) const
	{
		const std::optional<uint32> Time = FirstEvent(BodySprite, Kind);
		return Time ? static_cast<int32>(*Time) : -1;
	}

	bool FRefinedObject::InEventWindow(uint32 Opening, uint32 Closing) const
	{
		const int32 Opens = EventTime(Opening), Closes = EventTime(Closing);
		if (Opens < 0 || Closes < 0)
		{
			return false;
		}
		const int32 Time = static_cast<int32>(BodySprite.Time);
		return std::min(Opens, Closes) <= Time && Time <= std::max(Opens, Closes);
	}

	int32 FRefinedObject::EventTimeOf(int32 Animation, uint32 Kind) const
	{
		Simulation::FSprite Other;
		Other.Set = BodySprite.Set;
		Other.Animation = Animation == -1 ? BodySprite.Animation : static_cast<int16>(Animation);
		const std::optional<uint32> Time = FirstEvent(Other, Kind);
		return Time ? static_cast<int32>(*Time) : -1;
	}

	bool FRefinedObject::MayCutAnimation() const
	{
		const uint32 Contacts = Body.Motion.ContactFlags;
		if ((Contacts & Contact::Restricted) == 0)
		{
			return false;
		}
		return (ObjectFlags[0] & Object::Landing) == 0 || (Contacts & Contact::CancelWindow) != 0;
	}

	void FRefinedObject::ObjectRequest(uint16 Next)
	{
		// Its counter due, whatever it is asked next while it flinches, gets up, guards, is knocked back on its guard or
		// dashes is its counter.
		constexpr uint32 CounteredFrom = (1u << ObjectAction::Flinch) | (1u << ObjectAction::GetUp)
			| (1u << ObjectAction::Guard) | (1u << ObjectAction::GuardKnockback) | (1u << ObjectAction::Dash);
		if (bCounterDue && Action() <= ObjectAction::Dash && ((CounteredFrom >> Action()) & 1u) != 0
			&& MapAnimation(10047) >= 0)
		{
			Next = ObjectAction::Counter;
			bCounterDue = false;
		}
		// Each request forgets the point its last action launched from.
		LaunchPoint = {NoLaunchPoint, NoLaunchPoint};
		// On the ground, any request but a down's or a seizure's lets the down's timers go.
		if (Next != ObjectAction::Down && Next != ObjectAction::Held && Grounded())
		{
			DownTimer = DownRecover = -1;
		}
		Next = StatusAction(Next);
		// A cursed body (alive, and not a frog itself) is changed whatever it is asked but its entrance's first two
		// actions and death; changed, it takes only those (a down only with no hit points) until the curse ends.
		if (!IsPlayer())
		{
			constexpr uint32 PassedByCurse = 0x8003u;
			constexpr int32 FrogType = 85;
			const bool bPassed = Next <= ObjectAction::Death && ((PassedByCurse >> Next) & 1u) != 0;
			if (Action() != ObjectAction::Cursed)
			{
				if (HitPoints != 0 && ObjectType != FrogType && HasEffect(EffectKind::Curse) && !bPassed)
				{
					Next = ObjectAction::Cursed;
				}
			}
			else if (!bPassed && (Next == ObjectAction::Down ? HitPoints != 0 : HasEffect(EffectKind::Curse)))
			{
				return;
			}
		}
		if (Next != Action())
		{
			ActionChanging(Next);
		}
		// Each request draws the body upright again.
		if (!KeepsTurn())
		{
			DrawTurn = 0.0f;
		}
		constexpr uint32 ClearedContacts = Contact::CancelWindow | (1u << 21) | Contact::Struck | (1u << 23)
			| (1u << 24) | (1u << 25) | (1u << 27) | (1u << 28) | (1u << 29);
		Body.Motion.ContactFlags &= ~ClearedContacts;
		if (Next == ObjectAction::GuardKnockback)
		{
			++GuardKnockbacksInRow;
		}
		else if (Next != ObjectAction::Guard)
		{
			GuardKnockbacksInRow = 0;
		}
		Sequence.SetStep(0, Next);
	}
}
