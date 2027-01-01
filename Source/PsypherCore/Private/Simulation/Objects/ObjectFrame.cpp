#include "Simulation/Objects/RefinedObject.h"

#include "Games/RefinedSpriteResource.h"
#include "Presentation/RefinedSpritePlacement.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Combat/CombatTables.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Math/Matrix44.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StageFixtures.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		bool Overlaps(const FStrikeBox& A, const FStrikeBox& B, FStrikeBox& Result)
		{
			return FStrikeBox::Overlap(A, B, Result);
		}

		namespace Parameter
		{
			/** The push's limits: whether every push is limited, its rate and its largest step. */
			constexpr std::size_t PushLimited = 0xF3, PushRate = 0xF4, PushLimit = 0xF5;
			/** The motion's dust: a dash's speed and offset; slowing from a fast run, the dust's spread across (of the
			 * width), the least speed it rises at, the speed that counts as fast, the speed under which it is braking,
			 * and the frames between puffs; a jump's speed across for the larger puff; a landing's offset (of the
			 * speed across), its dust's speed (of the same), and the falls that raise a larger and the largest. */
			constexpr std::size_t DustDashSpeed = 0x1621, DustDashOffset = 0x1622, DustSpread = 0x1623;
			constexpr std::size_t DustSlowSpeed = 0x1624, DustFastSpeed = 0x1625, DustBrakeSpeed = 0x1626;
			constexpr std::size_t DustInterval = 0x1627, DustJumpSpeed = 0x162B, DustLandOffset = 0x162C;
			constexpr std::size_t DustLandMove = 0x162D, DustLandHard = 0x162E, DustLandFast = 0x162F;
			/** A surface effect's size by the body's width, and the spreads of its size and its place across. */
			constexpr std::size_t SurfaceWidthRate = 0x161E, SurfaceSizeSpread = 0x161F, SurfacePlaceSpread = 0x1620;
		}

		/** The surface effects' kinds: a jump's puffs, a landing's dusts, a dash's, a brake's. */
		namespace SurfaceKind
		{
			constexpr int32 JumpPuff = 0, JumpPuffLarge = 1, LandSoft = 3, LandHard = 4, Dash = 5, Brake = 6;
			constexpr int32 LandFast = 7;
		}

		/** The look of a surface's effects: the group by the floor's material, each group's colour and its set of the
		 * common effects' dust (its first animation 0x106 on, 32 a set, a kind's two looks side by side). */
		struct FSurfaceLook
		{
			uint32 Colour;
			int32 Set;
		};
		constexpr int32 SurfaceGroups[] = {0, 1, 0, 0, 0, 1, 2, 3, 4, 5, 0, 0};
		constexpr FSurfaceLook SurfaceLooks[] = {{0xFFC1E4FFu, 0}, {0xFFFFE6E1u, 0}, {0xFFFFFFFFu, 1}, {0xFFFFFFFFu, 2},
			{0xFFCBC7C0u, 3}, {0xFF86C7CCu, 3}};
	}

	const FCombatSettings& FRefinedObject::Settings() const
	{
		static const FCombatSettings Defaults;
		return Objects != nullptr ? Objects->Settings : Defaults;
	}

	bool FRefinedObject::LogicHeld() const
	{
		return Objects != nullptr && Objects->Paused() && !RunsThroughPause();
	}

	int32 FRefinedObject::SizeClass() const
	{
		// A body below the first character type (a shot) has no row and keeps the class it was made with.
		constexpr int32 FirstCharacterType = 2, MadeClass = 3;
		if (ObjectType < FirstCharacterType)
		{
			return MadeClass;
		}
		const FCharacterCombat* Row = FindCharacterCombat(ObjectType, Variant);
		return Row != nullptr ? Row->Int(0x30) : 0;
	}

	int32 FRefinedObject::WeightClass() const
	{
		return (ObjectFlags[1] & Object1::Weightless) != 0 ? 0 : SizeClass();
	}

	void FRefinedObject::FirstPass()
	{
		// What hangs on it stands with it while a pause holds it, but for a body not come yet.
		bTasksHeld = bAppeared && LogicHeld();
		// Nothing while a pause holds it, nor while a strike has it stopped once it has appeared.
		if (LogicHeld() || (bAppeared && 0 < StopTimer))
		{
			return;
		}
		Drag = 0.1f;
		Gravity = Action() == ObjectAction::Entrance ? 0.0f : 0.7f;
		AnimationRate = 1.0f;
		// The box contacts: the boxes the body's last pose carries, the last frame's kept.
		if (0 < LastStrikeFrames)
		{
			--LastStrikeFrames;
		}
		constexpr uint32 CarriesThird = 1u << 11, CarriesFourteenth = 1u << 10;
		uint32& Contacts = Body.Motion.ContactFlags;
		ContactHistory = (ContactHistory & ~(CarriesThird | CarriesFourteenth)) | (Contacts & (CarriesThird | CarriesFourteenth));
		Contacts &= ~(CarriesThird | CarriesFourteenth);
		if (SpriteHasBox(BodySprite, 3))
		{
			Contacts |= CarriesThird;
		}
		if (SpriteHasBox(BodySprite, 14))
		{
			Contacts |= CarriesFourteenth;
		}
		// What its strikes remember counts down: a body its frames are out for may be struck by that attack again.
		for (auto Entry = Struck.begin(); Entry != Struck.end();)
		{
			if (0 < Entry->second)
			{
				--Entry->second;
			}
			Entry = Entry->second == 0 ? Struck.erase(Entry) : std::next(Entry);
		}
		ClassFirstPass();
	}

	void FRefinedObject::Shake()
	{
		// Struck, it stands a few dots to one side and the other, two frames each, nearer once the impact has passed;
		// the dots are the screen's, so the camera's zoom sets how far that is on the stage.
		constexpr std::size_t ImpactFrames = 0xE2, ImpactDots = 0xE3, ReleaseDots = 0xE4;
		if ((ObjectFlags[1] & Object1::Unshaken) == 0)
		{
			if (ShakeFrames < 1)
			{
				ShakeOffset = 0.0f;
			}
			else
			{
				const bool bImpact = ShakeLength - ShakeFrames < Parameters.Int(ImpactFrames);
				float Dots = Parameters.Float(bImpact ? ImpactDots : ReleaseDots);
				const float Zoom = Objects != nullptr ? Objects->CameraZoom() : 0.0f;
				if (0.0f < Zoom)
				{
					Dots = Dots / Zoom;
				}
				Dots = Dots * FacingX;
				ShakeOffset = (ShakeFrames & 2) == 0 ? -Dots : Dots;
			}
		}
		if (0 < ShakeFrames)
		{
			--ShakeFrames;
		}
	}

	void FRefinedObject::LogicPass()
	{
		// Until it has appeared (its entrance's first step), its logic is its action's sequence alone, paused or
		// stopped (a body made during a hit's stop enters all the same).
		if (!bAppeared)
		{
			RunActions();
			return;
		}
		if (LogicHeld())
		{
			return;
		}
		// Stopped a moment by a strike, it only follows its striker (and the scroll).
		if (StopTimer >= 1)
		{
			FollowStriker();
			RideScroll();
			return;
		}
		ObjectLogic();
	}

	void FRefinedObject::TakeStageTint()
	{
		const std::array<float, 2> Place{Body.Motion.Position[0], Body.Motion.Position[1]};
		if (!TakesStageTint() || Objects == nullptr || Objects->Fixtures == nullptr || TintedAt == Place)
		{
			return;
		}
		TintedAt = Place;
		if (const std::optional<FStageTint> Tint = Objects->Fixtures->TintAt(Place))
		{
			const FItemColour& Given = Tint->Colour;
			BodySprite.Colours[1] = BodySprite.ColourTargets[1] = {Given.Red, Given.Green, Given.Blue, Given.Alpha};
			BodySprite.ColourFades[1] = 0;
			StageFog = Tint->Fog;
		}
	}

	void FRefinedObject::ThirdPass()
	{
		if (bAppeared)
		{
			Shake();
			TakeStageTint();
		}
		if (bAppeared && RaisesMotionDust())
		{
			RaiseMotionDust();
		}
		if (bAppeared)
		{
			constexpr int32 MapFade = 10;
			const int32 Faded = MapAlpha + ((ObjectFlags[2] & Object2::FadesOffRadar) != 0 ? -MapFade : MapFade);
			MapAlpha = static_cast<uint8>(std::clamp(Faded, 0, 0xFF));
		}
		if (LogicHeld() || StopTimer > 0)
		{
			return;
		}
		// Once it has appeared, its place in the grid is renewed where the push and the strikes left it.
		if (bAppeared && Objects != nullptr)
		{
			// Made small, it shrinks toward a quarter of its size, a tenth of the way each frame, and grows back the same
			// way once the state is gone.
			constexpr std::size_t SmallScale = 0xD3, SmallTest = 0xD4, SnareRate = 0xD0;
			if (HasEffect(EffectKind::Small) || Parameters.Int(SmallTest) != 0)
			{
				const float Target = Parameters.Float(SmallScale);
				if (ShrunkScale != Target)
				{
					ShrunkScale = Target * 0.1f + ShrunkScale * 0.9f;
					DrawScale = {ShrunkScale, ShrunkScale};
				}
			}
			else if (ShrunkScale != 1.0f)
			{
				ShrunkScale = ShrunkScale * 0.9f + 0.1f;
				DrawScale = {ShrunkScale, ShrunkScale};
			}
			// Snared by a freeze, or slowed, its animations play slower (unless its action is exempt).
			if ((FreezeLevel() == 1 || HasEffect(EffectKind::Slow)) && !SnareExempt())
			{
				AnimationRate = Parameters.Float(SnareRate) * AnimationRate;
			}
			// Its sprites play at its animation's rate this frame.
			const float Rate = AnimationPace * AnimationRate * 1000.0f;
			BodySprite.Speed = ShadowFigure.Speed = 0.0f <= Rate ? static_cast<int32>(Rate) : 0;
			Objects->Register(*this);
		}
		if (bAppeared)
		{
			AfterRegister();
			RegisteredPlace = Body.Motion.Position;
		}
		ClassThirdPass();
	}

	void FRefinedObject::AfterRegister()
	{
		if (!BodyLight.bOn)
		{
			return;
		}
		BodyLight.Phase = Combat::RandomBetween(Random, 1.0f, 2.5f) + BodyLight.Phase;
		if (360.0f < BodyLight.Phase)
		{
			BodyLight.Phase = BodyLight.Phase - 360.0f;
		}
	}

	void FRefinedObject::RaiseMotionDust()
	{
		uint32& Contacts = Body.Motion.ContactFlags;
		if ((Contacts & Contact::LoopEvent) != 0)
		{
			return;
		}
		const float Speed = std::fabs(VelocityX);
		if (!LogicHeld() && StopTimer < 1)
		{
			if (!Grounded())
			{
				// Leaving the ground upward (not thrown down): a puff, larger running.
				if (Body.Ground.PreviouslyGrounded && Action() != ObjectAction::Down
					&& Body.Ground.VerticalVelocity < 0.0f)
				{
					RaiseSurfaceEffect(Parameters.Float(Parameter::DustJumpSpeed) <= Speed ? SurfaceKind::JumpPuffLarge
						: SurfaceKind::JumpPuff, 0.0f);
				}
			}
			else if (!Body.Ground.PreviouslyGrounded)
			{
				// Landing: by how fast it came down (a down's a hard one), ahead as it moves, its dust carried along.
				const float Fall = Body.Ground.LandingSpeed;
				int32 Kind = SurfaceKind::LandFast;
				if (Fall <= Parameters.Float(Parameter::DustLandFast))
				{
					Kind = Action() == ObjectAction::Down || Parameters.Float(Parameter::DustLandHard) < Fall
						? SurfaceKind::LandHard : SurfaceKind::LandSoft;
				}
				if (FStageEffect* Dust = RaiseSurfaceEffect(Kind, Parameters.Float(Parameter::DustLandOffset) * Speed))
				{
					Dust->Speed[0] = Parameters.Float(Parameter::DustLandMove) * VelocityX;
				}
			}
		}
		const bool bGrounded = Grounded();
		// Slowing hard from a fast run raises dust every few frames.
		if ((Contacts & Contact::Hurtling) == 0)
		{
			if (Parameters.Float(Parameter::DustFastSpeed) < VelocityX * FacingX)
			{
				Contacts |= Contact::Hurtling;
			}
		}
		else
		{
			if (Speed - std::fabs(MovedSpeed) < 0.0f && (Contacts & Contact::Braking) == 0
				&& Speed < Parameters.Float(Parameter::DustBrakeSpeed))
			{
				Contacts |= Contact::Braking;
			}
			if ((Contacts & Contact::Braking) != 0 && bGrounded && Parameters.Float(Parameter::DustSlowSpeed) < Speed)
			{
				const int32 Interval = Parameters.Int(Parameter::DustInterval);
				if (Interval == 0 || Sequence.Ages()[0] % static_cast<uint32>(Interval) == 0)
				{
					// Each puff lands somewhere across the body's width (scaled as it is drawn).
					const float Spread = ShrunkScale * BodyWidth() * Parameters.Float(Parameter::DustSpread);
					if (FStageEffect* Dust = RaiseSurfaceEffect(SurfaceKind::Brake, 0.0f))
					{
						Dust->Place[0] += Combat::RandomBetween(Random, -Spread, Spread);
					}
					else if (Objects == nullptr && SurfaceRises(false))
					{
						Combat::RandomBetween(Random, -Spread, Spread);
					}
				}
			}
		}
		// A dash raises dust once, behind.
		if (Parameters.Float(Parameter::DustDashSpeed) < Speed && (Contacts & Contact::Dashing) == 0)
		{
			Contacts |= Contact::Dashing;
			if (bGrounded)
			{
				RaiseSurfaceEffect(SurfaceKind::Dash, Parameters.Float(Parameter::DustDashOffset));
			}
		}
	}

	void FRefinedObject::RaiseStopDust(uint32 Age)
	{
		constexpr float StopOffset = 60.0f;
		if (Grounded() && 14u < Age && 5.0f <= std::fabs(VelocityX))
		{
			RaiseSurfaceEffect(SurfaceKind::Brake, StopOffset);
		}
	}

	void FRefinedObject::FinalPass()
	{
		// Its speed as the frame leaves it, which the next frame's dust is judged against (even while it is held).
		if (bAppeared)
		{
			MovedSpeed = VelocityX;
		}
		if (LogicHeld())
		{
			if (Objects->Mutes(*this))
			{
				MuteSounds();
			}
			if (bAppeared)
			{
				BodyFlashes.CountDown(true);
			}
			return;
		}
		if (bAppeared)
		{
			BodyFlashes.CountDown(false);
		}
		// A shake counts down here as well as in the third pass.
		if (bAppeared && 0 < ShakeFrames)
		{
			--ShakeFrames;
		}
		if (StopTimer < 1)
		{
			BeforeSpriteStep();
			StepBodySprite();
			AfterSpriteStep();
			if (Objects != nullptr)
			{
				Objects->Register(*this);
			}
			return;
		}
		--StopTimer;
	}

	void FRefinedObject::ObjectLogic()
	{
		ObjectHistory = ObjectFlags;
		DrawOffset = {};
		ObjectFlags = {};
		if (bAlwaysSpared)
		{
			ObjectFlags[0] |= Object::Twenty;
		}
		LookForCounter();
		for (int32* Timer : {&GuardTimer, &DownTimer, &DownRecover})
		{
			if (0 < *Timer)
			{
				--*Timer;
			}
		}
		++FramesSinceStop;
		PositionKept = Body.Motion.Position;
		RunActions();
		FollowStriker();
		// A floating body neither drags nor falls, outside its death, and moves only as it steers.
		if ((ObjectFlags[0] & Object::Floating) != 0)
		{
			if (Action() != ObjectAction::Death)
			{
				Drag = 0.0f;
				Gravity = 0.0f;
				ObjectFlags[0] |= Object::Rising;
			}
			ObjectFlags[0] |= Object::OwnMotion;
		}
		// A held body neither drags nor falls, and is out of play; its holder places it.
		if (HolderObject != nullptr)
		{
			Drag = 0.0f;
			Gravity = 0.0f;
			ObjectFlags[0] |= Object::NoPush | Object::OwnMotion | Object::TwentyFour | Object::Rising;
		}
		// The guard gauge comes back while the body neither guards nor is knocked back on its guard, and wears down while
		// it does.
		constexpr std::size_t GuardWear = 0xE9, GuardRegain = 0xEA;
		if ((ObjectFlags[0] & Object::Guarding) == 0 && 1u < static_cast<uint16>(Action() - ObjectAction::Guard))
		{
			SetGuardGauge(GuardGauge + Parameters.Float(GuardRegain));
		}
		else
		{
			SetGuardGauge(GuardGauge + -Parameters.Float(GuardWear));
		}
		UpdatePosition();
		if (Objects != nullptr && Objects->Flown())
		{
			EndIfLeftBehind();
		}
		KnockbackX *= 0.95f;
		KnockbackY *= 0.95f;
		BounceOffCamera();
		// An action that does not steer the body itself gives way to a fall once the ground is gone.
		const uint16 Number = Action();
		const bool bFallsByItself = Number <= ObjectAction::Fall && ((0x403u >> Number) & 1u) != 0;
		if ((ObjectFlags[0] & Object::OwnMotion) == 0 && !bFallsByItself && HitPoints != 0 && !Grounded())
		{
			Request(ObjectAction::Fall);
		}
		// The push's contact bits are the last frame's from here on.
		constexpr uint32 Pushed = 1u << 6, PushedToward = 1u << 7;
		uint32& Contacts = Body.Motion.ContactFlags;
		ContactHistory = (ContactHistory & ~(Pushed | PushedToward)) | (Contacts & (Pushed | PushedToward));
		Contacts &= ~(Pushed | PushedToward);
		if (Body.Motion.Position[1] < Body.Ground.FallStartY + 64.0f)
		{
			ObjectFlags[0] |= Object::NearFallStart;
		}
		// Its shadow comes over some frames, and goes so where its action has none.
		constexpr float ShadowStep = 0.07f;
		const bool bFades = BodySprite.Animation == -1 || (ObjectFlags[2] & Object2::ShadowFades) != 0;
		ShadowOpacity = std::clamp(ShadowOpacity + (bFades ? -ShadowStep : ShadowStep), 0.0f, 1.0f);
		// Nothing lies under a stage flown through: what has fallen from it is ended.
		constexpr float FallenAway = 200.0f;
		if (Objects != nullptr && Objects->Flown() && Group != 1 && (ObjectFlags[1] & Object1::NeverFallenAway) == 0
			&& Objects->Stage().Bounds.Bottom + FallenAway < Body.Motion.Position[1])
		{
			EndTask();
			return;
		}
		// Marked to be felled, it takes its final blow.
		constexpr uint32 SparedFinalBlow = 1u << 20;
		if (bFelledAtOnce && (ObjectFlags[0] & SparedFinalBlow) == 0 && HitPoints != 0)
		{
			TakeFinalBlow();
		}
	}

	void FRefinedObject::LookForCounter()
	{
		// With its counter's pose, its guard's hold over and enough strikes guarded in a row, a hostile body close ahead
		// (aloft, down, out of view or held as well) makes its next action its counter.
		if (MapAnimation(10047) < 0 || bCounterDue || GuardTimer != 0 || !ReactiveGuardDue() || Objects == nullptr)
		{
			return;
		}
		FActorQuery Query;
		Query.Source = this;
		Query.Radius = CounterReach();
		Query.Facing = EQueryFacing::Ahead;
		Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
			| FActorQuery::Attached | FActorQuery::Status3;
		if (Objects->Query(Query) != nullptr)
		{
			bCounterDue = true;
		}
	}

	void FRefinedObject::FollowStriker()
	{
		constexpr uint32 FollowsAcross = 1u << 30, FollowsDown = Contact::OwnGravity;
		if ((ObjectFlags[0] & Object::TwentyFour) != 0)
		{
			return;
		}
		uint32& Contacts = Body.Motion.ContactFlags;
		if (1u < static_cast<uint16>(Action() - ObjectAction::Flinch))
		{
			Contacts &= ~(FollowsAcross | FollowsDown);
		}
		const FRefinedObject* Striker = LastStriker;
		if (Striker == nullptr)
		{
			Contacts &= ~(FollowsAcross | FollowsDown);
			return;
		}
		if (const FAttackRecord* Record = FindAttack(Striker->Attack()); Record == nullptr)
		{
			Contacts &= ~(FollowsAcross | FollowsDown);
		}
		else
		{
			if ((Record->Flags() & 0x80u) == 0)
			{
				Contacts &= ~FollowsAcross;
			}
			if ((Record->Flags() & 0x100u) == 0)
			{
				Contacts &= ~FollowsDown;
			}
		}
		if ((Contacts & FollowsAcross) != 0)
		{
			VelocityX = 0.0f;
			Body.Motion.Position[0] = (Striker->Body.Motion.Position[0] - Striker->PositionKept[0])
				+ Body.Motion.Position[0];
		}
		if ((Contacts & FollowsDown) != 0)
		{
			if (Striker->Body.Ground.VerticalVelocity < 0.0f || !Striker->Grounded())
			{
				Gravity = Striker->Gravity;
				Body.Motion.Position[1] = (Striker->Body.Motion.Position[1] - Striker->PositionKept[1])
					+ Body.Motion.Position[1];
			}
			const float Floor = Body.Ground.Contact.Position[1];
			if (Floor < Body.Motion.Position[1])
			{
				Body.Motion.Position[1] = Floor;
			}
		}
	}

	void FRefinedObject::DrawPass()
	{
		// An appeared body's view is measured anew each draw pass.
		if (bAppeared)
		{
			Body.Motion.ContactFlags &= ~Contact::OutOfView;
			ViewShift = 0.0f;
			ShadeSprites();
		}
		// A held body is its holder's to place and pose, in its holder's order.
		if (HolderObject != nullptr)
		{
			bPosedToDraw = true;
			return;
		}
		PlaceSprite();
		BodySprite.Priority = DrawLayer;
		const bool bMeasured = bAppeared;
		bool bDrawn = true;
		if (bMeasured)
		{
			const uint32 Sides = ViewSides(ViewShift);
			if ((Sides & 1u) != 0)
			{
				Body.Motion.ContactFlags |= Contact::LeftOfView;
			}
			else if ((Sides & 2u) != 0)
			{
				Body.Motion.ContactFlags |= Contact::RightOfView;
			}
			if ((Sides & 4u) != 0)
			{
				Body.Motion.ContactFlags |= Contact::AboveView;
			}
			else if ((Sides & 8u) != 0)
			{
				Body.Motion.ContactFlags |= Contact::BelowView;
			}
			// A stage's own entry beyond the lane (or with nothing playing) is not drawn, but for the phozon butterflies
			// and the penitents: it raises no surface effects and keeps the pose it was last drawn in, where strikes
			// meet it still.
			constexpr int32 ButterflyType = 21, PenitentType = 86;
			const FActorSpawnProperties* Row = RefinedActorSpawnProperties(ObjectType, Variant);
			bDrawn = Sides == 0 || Row == nullptr || !Row->UsesStageEntry || ObjectType == ButterflyType
				|| ObjectType == PenitentType;
		}
		bPosedToDraw = bDrawn;
		if (bMeasured && bDrawn)
		{
			FollowSurface();
		}
		if (bDrawn)
		{
			BodySprite.DisplayList = static_cast<int16>(ShownView());
			BodySprite.Pose();
			// Its extra sprites take their body's drawing state and are posed with it.
			SyncSprites();
			for (Simulation::FSprite& Extra : ExtraSprites)
			{
				Extra.DisplayList = BodySprite.DisplayList;
				Extra.Pose();
			}
			if (bMeasured)
			{
				RaiseSurfaceEffects();
			}
		}
		// A body it holds is placed at its hand.
		if (bDrawn)
		{
			PlaceHeldBody();
		}
	}

	int32 FRefinedObject::ShownView() const
	{
		const FStageCameraLayout* Stage = StageLayout();
		const uint32 Lane = Stage != nullptr ? Stage->CharacterView.value_or(0) : 0;
		return static_cast<int32>(SceneView.value_or(Lane)) - ViewsBehind;
	}

	void FRefinedObject::ShadeSprites()
	{
		bDarkShape = false;
		if ((ObjectFlags[1] & Object1::Unshaded) == 0)
		{
			BodyShade = BodyFlashes.ShadeOf(BodySprite.Colours[1], true);
			ExtraShade = {};
			for (Simulation::FSprite& Extra : ExtraSprites)
			{
				ExtraShade = BodyFlashes.ShadeOf(Extra.Colours[1], false);
			}
		}
		// Fallen, it is darkened.
		if ((HitPoints == 0 && !bKeepsColoursFallen) || (ObjectFlags[2] & Object2::Darkened) != 0)
		{
			BodyShade = ExtraShade = {0x80, {0x00, 0x00, 0x20, 0x80}};
		}
		// Out of the enemies' sight, it (and what shares its shade) is a dark shape; not the player in a scene, at a table
		// or in another body's hold.
		const FRefinedObject* Owner = bSharesOwnersShade ? OwnedBy() : nullptr;
		if ((IsUnseen() || (Owner != nullptr && Owner->IsUnseen())) && !KeepsColoursUnseen())
		{
			BodyShade = ExtraShade = {0xFF, FlashColour::Unseen};
			bDarkShape = true;
		}
		// Frozen, it pales to blue, whatever else is laid over it.
		if (HasEffect(EffectKind::Freeze))
		{
			const float Share = static_cast<float>(BodyShade.Cover) / 255.0f, Rest = 1.0f - Share;
			const auto Mixed = [](float Value) { return static_cast<uint8>(std::min(static_cast<int32>(Value), 255)); };
			const FFlashColour& Under = BodyShade.Colour;
			BodyShade = ExtraShade = {std::max(BodyShade.Cover, uint8{0x80}),
				{Mixed(Under[0] * Share + Rest * 128.0f), Mixed(Share * Under[1] + Rest * 255.0f),
					Mixed(Share * Under[2] + Rest * 255.0f), 0xFF}};
		}
	}

	void FRefinedObject::PoseAcross()
	{
		if (!bPosedToDraw || IsPlayer() || std::fabs(ViewShift) < 1.1920929e-07f)
		{
			return;
		}
		const int32 Shown = SceneView ? static_cast<int32>(*SceneView) - ViewsBehind : 0;
		if (47 <= Shown && Shown <= 67)
		{
			return;
		}
		for (Simulation::FSprite* Sprite : SpritesForDrawing())
		{
			Sprite->Matrix.Rows[3][0] = ViewShift + Sprite->Matrix.Rows[3][0];
			Sprite->Pose();
		}
	}

	std::vector<Simulation::FSprite> FRefinedObject::SpritesBeyondView()
	{
		const Simulation::FSprite OwnBody = BodySprite;
		const std::vector<Simulation::FSprite> OwnExtra = ExtraSprites;
		BodySprite.DisplayList = static_cast<int16>(ShownView());
		BodySprite.Priority = DrawLayer;
		BodySprite.Matrix.Rows[3][0] += ViewShift;
		SyncSprites();
		std::vector<Simulation::FSprite> Posed;
		for (Simulation::FSprite* Sprite : SpritesForDrawing())
		{
			Sprite->Pose();
			Posed.push_back(*Sprite);
		}
		BodySprite = OwnBody;
		ExtraSprites = OwnExtra;
		return Posed;
	}

	/** The side of a sprite that plays nothing. */
	static constexpr uint32 UnmeasuredSides = 0x10;

	uint32 FRefinedObject::ViewSidesOf(const Simulation::FSprite& Sprite, const FRefinedObjects* Objects, float& Shift)
	{
		const std::optional<FStageCameraBounds>* Lane = Objects != nullptr ? &Objects->CharacterLane() : nullptr;
		if (Lane == nullptr || !Lane->has_value())
		{
			Shift = 0.0f;
			return Sprite.Set == nullptr || Sprite.Animation < 0 ? UnmeasuredSides : 0;
		}
		return ViewSidesOf(Sprite, *Objects, **Lane, Shift);
	}

	uint32 FRefinedObject::ViewSidesOf(const Simulation::FSprite& Sprite, const FRefinedObjects& Objects,
		const FStageCameraBounds& View, float& Shift)
	{
		Shift = 0.0f;
		if (Sprite.Set == nullptr || Sprite.Animation < 0)
		{
			return UnmeasuredSides;
		}
		const FStrikeBox Box = PlacedExtent(Sprite, &Objects, Shift);
		uint32 Sides = 0;
		if (View.Right < Box.X0)
		{
			Sides = 2;
		}
		else if (Box.X1 < View.Left)
		{
			Sides = 1;
		}
		if (Box.Y1 < View.Top)
		{
			Sides |= 4;
		}
		else if (View.Bottom < Box.Y0)
		{
			Sides |= 8;
		}
		return Sides;
	}

	FStrikeBox FRefinedObject::PlacedExtent(const Simulation::FSprite& Sprite, const FRefinedObjects* Objects, float& Shift)
	{
		// The animation's extent placed by the sprite's matrix: its four corners, each a sum in the program's order.
		const std::array<float, 4>& Extent = Sprite.Set->Animations[Sprite.Animation].Bounds;
		const float X0 = std::min(Extent[0], Extent[2]), X1 = std::max(Extent[0], Extent[2]);
		const float Y0 = std::min(Extent[1], Extent[3]), Y1 = std::max(Extent[1], Extent[3]);
		const auto& M = Sprite.Matrix.Rows;
		constexpr float Far = 100000.0f;
		FStrikeBox Box{Far, Far, -Far, -Far, 0.0f};
		for (const auto& [X, Y] : {std::array<float, 2>{X0, Y0}, {X1, Y0}, {X1, Y1}, {X0, Y1}})
		{
			const float PlacedX = M[3][0] + X * M[0][0] + Y * M[1][0];
			const float PlacedY = M[3][1] + X * M[0][1] + Y * M[1][1];
			Box.X0 = std::min(PlacedX, Box.X0);
			Box.Y0 = std::min(PlacedY, Box.Y0);
			Box.X1 = std::max(PlacedX, Box.X1);
			Box.Y1 = std::max(PlacedY, Box.Y1);
		}
		// On a looping stage the extent is taken at its copy nearer the camera.
		Shift = Objects != nullptr ? Objects->NearerTheView((Box.X0 + Box.X1) * 0.5f) + (Box.X0 + Box.X1) * -0.5f : 0.0f;
		if (1.1920929e-07f <= std::fabs(Shift))
		{
			Box.X1 = Shift + Box.X1;
			Box.X0 = Shift + Box.X0;
		}
		return Box;
	}

	void FRefinedObject::PoseAtPlace(bool bOffset)
	{
		PlaceSprite(bOffset);
		BodySprite.Pose();
	}

	int32 FRefinedObject::CurrentDrawRank() const
	{
		if (DrawRank)
		{
			return *DrawRank;
		}
		const FActorSpawnProperties* Row = RefinedActorSpawnProperties(ObjectType, Variant);
		return Row != nullptr ? Row->DrawRank : UnrankedDrawing;
	}

	int32 FRefinedObject::RankSortKey(int32 Rank)
	{
		constexpr std::array<int32, 9> Keys{-800, -600, -400, -200, -100, 0, 100, 200, 300};
		return 0 <= Rank && Rank < static_cast<int32>(Keys.size()) ? Keys[static_cast<std::size_t>(Rank)] : 0;
	}

	void FRefinedObject::DrawBefore(const FRefinedObject& Other)
	{
		BodySprite.Flags &= ~Simulation::SpriteFlags::OffsetDepth;
		BodySprite.Flags |= Simulation::SpriteFlags::OffsetPriority;
		SceneView = Other.SceneView;
		DrawLayer = Other.DrawnLayer() + 1;
	}

	void FRefinedObject::MirrorSprite()
	{
		const bool bMirrored = (BodySprite.Flags & Simulation::SpriteFlags::MirrorX) != 0;
		if (bMirrored != (FacingX < 0.0f))
		{
			BodySprite.Flags ^= Simulation::SpriteFlags::MirrorX;
			for (float& Across : BodySprite.Matrix.Rows[0])
			{
				Across = -Across;
			}
		}
	}

	void FRefinedObject::PlaceSprite(bool bOffset)
	{
		Presentation::FRefinedSpritePlacement& Placement = SpritePlacement;
		Placement = {.Position = Body.Motion.Position, .Scale = DrawScale};
		if (bOffset)
		{
			Placement.Position = DrawnPlace();
			// By its rank in its layer; lifted toward the view, it is drawn a little smaller and sorted before what stands
			// behind it.
			BodySprite.Depth = RankSortKey(CurrentDrawRank());
			if (Lift != 0.0f)
			{
				constexpr std::size_t DepthScale = 0xD2, DepthInterval = 0xD1;
				const float Shrink = Parameters.Float(DepthScale);
				Placement.Scale = {DrawScale[0] - Shrink * Lift, DrawScale[1] - Shrink * Lift};
				const float Interval = Parameters.Float(DepthInterval);
				if (0.0f < Interval)
				{
					BodySprite.Depth += static_cast<int32>((Lift / Interval) * 100.0f);
				}
			}
			BodySprite.Depth += SortOffset;
		}
		Placement.Rotation[2] = DrawTurn;
		if (FacingX < 0.0f)
		{
			BodySprite.Flags |= Simulation::SpriteFlags::MirrorX;
		}
		else
		{
			BodySprite.Flags &= ~Simulation::SpriteFlags::MirrorX;
		}
		BodySprite.Matrix = Presentation::RefinedSpriteMatrix(Placement, BodySprite.Flags);
	}

	bool FRefinedObject::SurfaceRises(bool bWhateverItsPose) const
	{
		// No effect in an air attack, on a stage without dust, nor where the body stands on no surface, nor (unless asked
		// regardless) while its pose carries its own.
		constexpr int32 NoSurface = 11;
		return (ObjectFlags[1] & Object1::AirAttacking) == 0 && !Settings().bDustless && Body.Ground.Contact.Material != NoSurface
			&& (bWhateverItsPose || (Body.Motion.ContactFlags & Contact::LoopEvent) == 0);
	}

	FStageEffect* FRefinedObject::RaiseSurfaceEffect(int32 Kind, float Offset, bool bWhateverItsPose, float Height,
		float Size)
	{
		if (!SurfaceRises(bWhateverItsPose))
		{
			return nullptr;
		}
		const int32 Material = Body.Ground.Contact.Material;
		const int32 LookGroup = 0 <= Material && Material < 12 ? SurfaceGroups[Material] : 0;
		const FSurfaceLook& Look = SurfaceLooks[LookGroup];
		int32 Animation = Kind < 8 ? Look.Set * 32 + Kind * 2 + 0x106 : -1;
		// Its size by the body's width (from 0.7 to 3), or as given; above 1.5 it takes its larger look.
		float Scale = 1.0f;
		if (Size != NoPlace)
		{
			Scale = Size;
		}
		else if (const FCharacterCombat* Row = FindCharacterCombat(ObjectType, Variant))
		{
			const float BySize = Parameters.Float(Parameter::SurfaceWidthRate) * (Row->Float(0x2C) / 80.0f - 1.0f) + 1.0f;
			Scale = BySize < 0.7f ? 0.7f : std::min(BySize, 3.0f);
		}
		if (1.5f < Scale)
		{
			Animation += 0x10;
		}
		const float SizeSpread = Parameters.Float(Parameter::SurfaceSizeSpread);
		Scale *= Combat::RandomBetween(Random, -SizeSpread, SizeSpread) + 1.0f;
		if (HasEffect(EffectKind::Small))
		{
			Scale = Scale * ShrunkScale * 2.0f;
		}
		// Across the way it moves, or faces when still.
		const float Across = 1.1920929e-07f <= std::fabs(VelocityX) ? (0.0f < VelocityX ? 1.0f : -1.0f) : FacingX;
		const float PlaceSpread = Parameters.Float(Parameter::SurfacePlaceSpread);
		const float Shift = Combat::RandomBetween(Random, -PlaceSpread, PlaceSpread);
		if (Objects == nullptr)
		{
			return nullptr;
		}
		FStageEffect& Dust = Objects->Effects().MakeCommon(StageEffectKind::Plain, Animation,
			{Shift + Across * Offset + Body.Motion.Position[0], Height == NoPlace ? Body.Motion.Position[1] : Height});
		Dust.Direction = {Across, 0.0f};
		Dust.Scale = {Scale, Scale};
		Dust.Colour = Look.Colour;
		Dust.Layer = DrawLayer;
		Dust.Depth = SortKey();
		return &Dust;
	}

	FStageEffect* FRefinedObject::RaiseFloorEffect(int32 Kind, float Offset, float Size)
	{
		// The offset may not reach past the floor's end that way.
		const float Ahead = FacingX < 0.0f ? -Offset : Offset;
		const FStageFloorContact& Floor = Body.Ground.Contact;
		if (Offset != 0.0f && (0.0f <= Ahead ? Floor.RightDistance < Ahead : Floor.LeftDistance < -Ahead))
		{
			return nullptr;
		}
		return RaiseSurfaceEffect(Kind, Offset, false, Floor.Position[1], Size);
	}

	void FRefinedObject::RaiseSurfaceEffects()
	{
		// The box kinds 21 to 28 are the surface effects' eight kinds: each box of a kind not posed last frame raises
		// one at its first corner, turned the way the box points.
		constexpr uint32 FirstKind = 21, KindCount = 8;
		uint32 Posed = 0;
		for (uint16 Index = 0; Index < BodySprite.BoxesUsed; ++Index)
		{
			const Simulation::FSpriteBoxResult& Result = BodySprite.Boxes[Index];
			const uint32 Kind = Result.Box.Kind - FirstKind;
			if (KindCount <= Kind)
			{
				continue;
			}
			Posed |= 1u << Kind;
			if (((SurfaceBoxes >> Kind) & 1u) != 0)
			{
				continue;
			}
			if (FStageEffect* Effect = RaiseSurfaceEffect(static_cast<int32>(Kind), 0.0f, true))
			{
				const Simulation::FMatrix44& World = BodySprite.Tracks[Result.Track].World;
				Effect->Place = Simulation::TransformPoint(World, Result.Corners[0].X, Result.Corners[0].Y);
				if (Result.Corners[3].X - Result.Corners[0].X < 0.0f)
				{
					Effect->Direction[0] = -Effect->Direction[0];
				}
			}
		}
		SurfaceBoxes = Posed;
	}

	FStrikeBox FRefinedObject::PushBox() const
	{
		return LocalBoxes.Kinds[StrikeKind::Body].At(Body.Motion.Position[0], Body.Motion.Position[1]);
	}

	void FRefinedObject::PushAgainst(FRefinedObject& Other, int32 Weight, int32 OtherWeight)
	{
		const FStrikeBox A = PushBox(), B = Other.PushBox();
		if (A.Empty() || B.Empty() || B.Y1 < A.Y0 || A.Y1 < B.Y0)
		{
			return;
		}
		// Each moves by the other's share; a weightless body pushes without being moved.
		float OtherShare = 0.0f, Share = 0.0f;
		if (OtherWeight != 0 || Weight != 0)
		{
			OtherShare = 1.0f;
			if (Weight != 0)
			{
				OtherShare = 0.0f;
				Share = 1.0f;
				if (OtherWeight != 0)
				{
					OtherShare = static_cast<float>(Weight) / static_cast<float>(OtherWeight + Weight);
					Share = 1.0f - OtherShare;
				}
			}
		}
		FStrikeBox Overlap;
		float Direction = 0.0f, Amount = 0.0f;
		if (A.X0 < B.X0 || B.X1 < A.X1)
		{
			if (B.X0 < A.X0 || A.X1 < B.X1)
			{
				// The two only partly overlap: the one on the left goes left.
				if (!Overlaps(A, B, Overlap))
				{
					bPushContained = false;
					return;
				}
				Direction = A.X0 < B.X0 ? -1.0f : 1.0f;
				Amount = A.X0 < B.X0 ? std::fabs(A.X0 - B.X0) : std::fabs(A.X1 - B.X1);
			}
			else
			{
				// This one holds the other across: out by the nearer side.
				const float Left = std::fabs(A.X0 - B.X0), Right = std::fabs(A.X1 - B.X1);
				Direction = Left < Right ? 1.0f : -1.0f;
				if (Direction >= 0.0f)
				{
					if (Left < Right)
					{
						Overlap.X1 = A.X1;
						Overlap.X0 = B.X0;
					}
				}
				else
				{
					Overlap.X1 = B.X1;
					Overlap.X0 = A.X0;
				}
				bPushContained = true;
			}
		}
		else
		{
			// The other holds this one across.
			const float Left = std::fabs(A.X0 - B.X0), Right = std::fabs(A.X1 - B.X1);
			Direction = Left < Right ? -1.0f : 1.0f;
			if (Right <= Left)
			{
				if (0.0f < Direction)
				{
					Overlap.X1 = B.X1;
					Overlap.X0 = A.X0;
				}
			}
			else
			{
				Overlap.X1 = A.X1;
				Overlap.X0 = B.X0;
			}
			bPushContained = true;
		}
		if (!Overlap.Empty())
		{
			Amount = (Overlap.X1 - Overlap.X0) + 1.0f;
		}
		else
		{
			bPushContained = false;
		}
		if (bPushContained || Other.bPushContained || Parameters.Float(Parameter::PushLimited) != 0.0f)
		{
			Amount = std::min(Parameters.Float(Parameter::PushLimit), Parameters.Float(Parameter::PushRate) * Amount);
		}
		constexpr uint32 Pushed = 1u << 6, PushedToward = 1u << 7;
		Body.Motion.ContactFlags |= Pushed;
		Other.Body.Motion.ContactFlags |= Pushed;
		const float Centre = (A.X0 + A.X1) * 0.5f, OtherCentre = (B.X0 + B.X1) * 0.5f;
		if ((OtherCentre < Centre && VelocityX < 0.0f) || (Centre < OtherCentre && 0.0f < VelocityX))
		{
			Body.Motion.ContactFlags |= PushedToward;
		}
		if ((Other.VelocityX < 0.0f && Centre < OtherCentre) || (OtherCentre < Centre && 0.0f < Other.VelocityX))
		{
			Other.Body.Motion.ContactFlags |= PushedToward;
		}
		Body.Motion.Position[0] = Direction * Share * Amount + Body.Motion.Position[0];
		Other.Body.Motion.Position[0] = (0.0f - Direction * OtherShare * Amount) + Other.Body.Motion.Position[0];
	}
}
