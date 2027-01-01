#include "Simulation/Shots/RefinedShot.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/StageCamera.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		constexpr float Epsilon = 1.1920929e-07f;
		/** The object's flag that lets it run through the stage's pause. */
		constexpr uint32 RunsThroughPauseFlag = 1u << 6;
		/** How many times a shot may be loosed back (`OBJECT.SHOT_REFLECT_LIMIT_TIMES`), and the common effects' flash
		 * where it turns. */
		constexpr std::size_t ReflectLimit = 0xFB;
		constexpr int32 ReflectFlash = 0xB9;

		/** The rate a shot's speeds take: the difficulty's for an enemy's weightless kinds, none in the test mode. */
		float SpeedRate(const FRefinedObject& Owner, const FCombatSettings& Settings, uint32 KindFlags)
		{
			if ((KindFlags & ShotFlag::DifficultyRate) != 1u || Owner.IsPlayer() || Owner.Group == 1)
			{
				return 1.0f;
			}
			if (Settings.GameMode == 2)
			{
				return 0.0f;
			}
			return CombatDifficulty::ShotSpeedRate(Settings.Difficulty);
		}

	}

	FRefinedShot::FRefinedShot(int32 Kind, FRefinedObject& InOwner, const FShotLook& Look, std::array<float, 2> Place,
		std::array<float, 2> Direction, int32 InDelay)
		: FRefinedObject(*Look.Animations, InOwner.Parameters, InOwner.Random)
	{
		// Made by the factory: its kind and serial, its owner's side.
		ShotKind = Kind;
		// A shot loosed by a shot belongs to that shot's owner (none once it has gone), as the factory sets it.
		const FRefinedShot* Launcher = InOwner.AsShot();
		ShotOwner = Launcher != nullptr ? Launcher->Owner() : &InOwner;
		BodyLight = {true, {}, {0, 0, 0, 0}};
		Objects = InOwner.Objects;
		if (Objects != nullptr)
		{
			Serial = Objects->TakeShotSerial(Kind);
		}
		Group = InOwner.Group;
		// Placed by its owner: where, the way it heads, its delay, its owner's scale.
		Body.Motion.Position = {StagePlaces::WrapX(InOwner.StageLayout(), Place[0]), Place[1]};
		Heading = Direction;
		Delay = InDelay;
		DrawScale = Look.Scale.value_or(InOwner.DrawScale);
		if (Look.Turn)
		{
			DrawTurn = *Look.Turn;
		}
		AnimationPace = Look.Pace.value_or(1.0f);
		bBodySilent = Look.bSilent;
		bSoundsUndamped = Look.bUndamped;
		DrawLayer = Look.DrawLayer;
		DrawRank = Look.DrawRank;
		bSharesOwnersShade = Look.bSharesOwnersShade;
		bKeepsColoursFallen = true;
		// Dressed: its kind's record, then its look.
		ShotRecord = FindShot(Kind);
		const uint32 KindFlags = ShotRecord->Flags();
		Durability = static_cast<float>(ShotRecord->Durability());
		const float Rate = SpeedRate(InOwner, Settings(), KindFlags);
		StartSpeed = Look.StartSpeed.value_or(Rate * ShotRecord->Speed());
		Acceleration = ShotRecord->Acceleration();
		TopSpeed = Rate * ShotRecord->TopSpeed();
		FramesLeft = Look.Frames.value_or(ShotRecord->Frames());
		FramesMost = FramesLeft;
		BlinkFrames = Look.BlinkFrames.value_or(0);
		ShotLook = Look;
		if ((KindFlags & ShotFlag::Reflects) != 0 && ShotLook.ReflectKind == -1)
		{
			ShotLook.ReflectKind = Kind;
		}
		Flags = KindFlags | ShotFlag::Dressed;
		// It strikes with its owner's status, and never stands at no hit points.
		CurrentStatus = InOwner.Status();
		HitPoints = std::max(InOwner.HitPoints, 1);
		Luck = InOwner.Luck;
		// Nothing stands on it, and it runs through the pause as it appears.
		Body.Participates = false;
		ObjectFlags[1] |= RunsThroughPauseFlag;
	}

	void FRefinedShot::LogicPass()
	{
		const bool bFirst = bAppearing;
		bAppearing = false;
		if (bFirst)
		{
			// It appears in its first logic pass, and waits out its delay (unless its owner has already sent it on).
			bAppeared = true;
			if (ShotLook.bReversed)
			{
				BodySprite.Flags |= Simulation::SpriteFlags::ReverseX;
			}
			RaiseRipple();
			if (Action() == ObjectAction::Entrance)
			{
				Sequence.SetStep(0, ShotAction::Wait);
			}
		}
		if (bFirst && Objects != nullptr && SettlesAppearing())
		{
			// As it appears it is set against the stage, come from its owner's place (or, by its kind, its own).
			const bool bFromOwner = ShotOwner != nullptr && (Flags & ShotFlag::Sixteen) == 0;
			Objects->SettleAppearing(*this, bFromOwner ? ShotOwner->Body.Motion.Position : Body.Motion.Position);
		}
		if (bFirst && ShotOwner != nullptr && !bUncarried)
		{
			// Loosed from a moving floor it drifts on the way that floor carries its owner.
			constexpr uint32 DriftsFor = 180;
			Body.Platform.Drift = ShotOwner->Body.Platform.Drift;
			Body.Platform.DriftTicks = DriftsFor;
		}
		FRefinedObject::LogicPass();
		if (bFirst)
		{
			// Its appearing leaves it free of the pause until its next frame's logic.
			ObjectFlags[1] |= RunsThroughPauseFlag;
		}
	}

	void FRefinedShot::Forget(const FRefinedObject& Gone)
	{
		FRefinedObject::Forget(Gone);
		if (ShotOwner == &Gone)
		{
			ShotOwner = nullptr;
		}
		if (TiedTo == &Gone)
		{
			TiedTo = nullptr;
		}
	}

	void FRefinedShot::TieTo(FRefinedObject& Object, int32 Action, int32 Step, int32 SecondStep, int32 ThirdStep,
		bool bAtCentre)
	{
		TiedTo = &Object;
		bTied = true;
		bTiedAtCentre = bAtCentre;
		TieWatch = {Action, Step, SecondStep, ThirdStep};
	}

	bool FRefinedShot::FollowTie()
	{
		if (TiedTo != nullptr)
		{
			Body.Motion.Position = bTiedAtCentre ? TiedTo->DamageCentre() : TiedTo->Body.Motion.Position;
			const auto& Steps = TiedTo->Sequence.Steps();
			const std::array<int32, 4> Now{TiedTo->Action(), Steps[1], Steps[2], Steps[3]};
			bool bChanged = false;
			for (std::size_t Index = 0; Index < Now.size(); ++Index)
			{
				bChanged |= TieWatch[Index] != -1 && TieWatch[Index] != Now[Index];
			}
			if (!bChanged)
			{
				return true;
			}
		}
		bTied = false;
		TiedTo = nullptr;
		Request(ShotAction::Vanish);
		return false;
	}

	int32 FRefinedShot::MapAnimation(int32 Request)
	{
		const uint32 Index = static_cast<uint32>(Request - 10000);
		return Index < ShotLook.Poses.size() ? ShotLook.Poses[Index] : -1;
	}

	int32 FRefinedShot::Pose(int32 Request)
	{
		const uint32 Index = static_cast<uint32>(Request - 10000);
		int32 Animation = Index < ShotLook.Poses.size() ? ShotLook.Poses[Index] : -1;
		if (Animation < 0 || Objects == nullptr || ShotLook.Animations != Objects->EffectAnimations())
		{
			return Animation;
		}
		// One of the common effects' pairs takes one of its looks (a draw each time it is asked).
		Animation = PairedLook(Animation, Random);
		// The common effects' ground waves and bursts (43-56, but for 47-50) turn to their splashes over water.
		constexpr int32 SplashBase = 43;
		constexpr int32 Splashes[] = {47, 48, 49, 50, -1, -1, -1, -1, 57, 58, 59, 60, 61, 62};
		const uint32 Wave = static_cast<uint32>(Animation - SplashBase);
		if (14 <= Wave || (Wave & ~3u) == 4)
		{
			return Animation;
		}
		const FStageCameraLayout* Stage = StageLayout();
		if (Stage == nullptr || !Stage->Floors)
		{
			return Animation;
		}
		constexpr int32 Water = 8;
		FStageFloorContact Contact;
		const auto& Place = Body.Motion.Position;
		const float Floor = Stage->Floors->HeightAt(Place[0], Place[1], {}, &Contact);
		if (Contact.Material == Water && Floor <= Place[1] && Floor < 100000.0f)
		{
			return Splashes[Wave];
		}
		return Animation;
	}

	void FRefinedShot::Request(uint16 Next)
	{
		if (ShotLook.bEndsInCommonEffects && Action() == ShotAction::Flight && Next != ShotAction::Flight
			&& Next != ShotAction::Vanish && Objects != nullptr && Objects->EffectAnimations() != nullptr)
		{
			// Its sprite is cleared as it takes up the other set, its boxes with it.
			BodySprite.SetAnimation(-1, 0.0f, nullptr);
			BodySprite.Boxes.clear();
			BodySprite.BoxesUsed = 0;
			BodySprite.LoopTime = BodySprite.Time = BodySprite.TimeUnlooped = BodySprite.TimeSinceSet = 0.0f;
			BodySprite.Set = ShotLook.Animations = Objects->EffectAnimations();
		}
		ObjectRequest(Next);
	}

	void FRefinedShot::RunActions()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::Before)
			{
				AttackId = -1;
				BeforeSteps();
				return true;
			}
			if (Phase == ESequencePhase::After && !bTaskEnded)
			{
				AfterSteps();
				return true;
			}
			if (Phase != ESequencePhase::Step || bTaskEnded)
			{
				return true;
			}
			StepAction = Action();
			ShotStep();
			ClassStep();
			return true;
		});
	}

	void FRefinedShot::ShotStep()
	{
		// What a shot is to the stage while it is about: moving by itself, pushed or not, in play or not.
		ObjectFlags[1] |= (1u << 11) | (1u << 14);
		ObjectFlags[0] |= Object::OwnMotion;
		if ((Flags & 0x100000u) != 0)
		{
			ObjectFlags[1] |= 1u << 6;
		}
		if ((Flags & ShotFlag::Pushed) == 0)
		{
			ObjectFlags[0] |= Object::NoPush;
		}
		else
		{
			ObjectFlags[1] |= 1u << 1;
		}
		if ((Flags & ShotFlag::OutOfPlay) != 0)
		{
			ObjectFlags[0] |= 1u << 16;
		}
		Gravity = (Flags & ShotFlag::Weightless) == 0 ? ShotLook.Gravity : 0.0f;
		if ((Flags & ShotFlag::Sixteen) != 0)
		{
			ObjectFlags[0] |= 1u << 5;
		}
		if ((Flags & 0x400000u) != 0 && ShotOwner != nullptr && (ShotOwner->ObjectFlags[1] & (1u << 6)) != 0)
		{
			ObjectFlags[1] |= 1u << 6;
		}
		ObjectFlags[0] |= Object::Rising;
		if ((Flags & 0x2000000u) != 0)
		{
			ObjectFlags[0] |= Object::NearFallStart;
		}
		if ((Flags & ShotFlag::PassesMovingFloors) != 0)
		{
			ObjectFlags[0] |= Object::PassesMovingFloors;
		}
		if ((Flags & ShotFlag::Dressed) == 0)
		{
			ObjectFlags[1] |= 1u << 7;
		}
		if ((Flags & ShotFlag::PassesFloors) != 0)
		{
			ObjectFlags[0] |= Object::PassesFloors;
		}
		if ((Flags & 0x80000u) != 0)
		{
			ObjectFlags[1] |= 1u << 26;
		}
		if ((Flags & ShotFlag::NearOwner) != 0)
		{
			if (ShotOwner != nullptr)
			{
				OwnerY = ShotOwner->Body.Motion.Position[1];
			}
			const float Y = Body.Motion.Position[1];
			if (OwnerY != 100000.0f && (Y <= OwnerY - 64.0f || OwnerY + 320.0f <= Y))
			{
				ObjectFlags[0] |= Object::NearFallStart | Object::PassesMovingFloors;
			}
		}
		if ((Flags & ShotFlag::FollowsFloor) != 0)
		{
			FollowFloor();
		}
		if (!Grounded())
		{
			ObjectFlags[2] |= 1u << 9;
		}
		// On the ground of a stage flown through it stays behind; in flight the scroll carries it.
		else if (Objects != nullptr && Objects->Flown())
		{
			ObjectFlags[1] |= Object1::Pinned;
		}
		Drag = 0.0f;

		const uint16 Number = Action();
		switch (Number)
		{
		case ShotAction::Wait:
			ObjectFlags[2] |= 1u << 11;
			ObjectFlags[0] |= Object::TwentyFour;
			if (Delay < 1 || (--Delay, Delay < 1))
			{
				Request(ShotAction::Appear);
			}
			break;
		case ShotAction::Appear:
			AppearStep();
			break;
		case ShotAction::Launch:
			LaunchStep();
			break;
		case ShotAction::Flight:
			Fly();
			break;
		case ShotAction::Struck:
			StruckStep();
			break;
		case ShotAction::Spent:
			SpentStep();
			break;
		case ShotAction::Grounded:
			if (Sequence.OnEntry(0, true))
			{
				OnGrounded();
			}
			ObjectFlags[2] |= 1u << 11;
			if (PlayOut(1, Pose(10006), false))
			{
				bTaskEnded = true;
			}
			break;
		case ShotAction::Landed:
			LandedStep();
			break;
		case ShotAction::Vanish:
			VanishStep();
			break;
		case ShotAction::Blink:
			if (0 < BlinkFrames)
			{
				--BlinkFrames;
			}
			if ((BlinkFrames & 2) != 0)
			{
				ObjectFlags[2] |= Object2::Hidden;
			}
			if (BlinkFrames == 0)
			{
				bTaskEnded = true;
			}
			break;
		default:
			break;
		}
		if (bTaskEnded)
		{
			return;
		}

		// Only the newest of a kind stay: older ones in flight or landed vanish, older ones still waiting go.
		const int32 Newer = Objects != nullptr ? Objects->ShotsSince(ShotKind, Serial) : 0;
		if ((Number == ShotAction::Landed || Number == ShotAction::Flight) && ShotRecord->Kept() <= Newer)
		{
			Request(ShotAction::Vanish);
			return;
		}
		if (Number == ShotAction::Wait && 0x3F < Newer)
		{
			bTaskEnded = true;
			return;
		}
		// A shot tied to an object stays with it until the object moves on.
		if (bTied)
		{
			FollowTie();
		}

		// It faces the way it heads, or with its kind turns along its flight.
		if ((Flags & ShotFlag::TurnsWithFlight) == 0)
		{
			FacingX = 0.0f <= Heading[0] ? 1.0f : -1.0f;
		}
		else if (std::fabs(VelocityX) < Epsilon && std::fabs(Body.Ground.VerticalVelocity) < Epsilon)
		{
			FaceAlong(Heading);
		}
		else if (static_cast<uint16>(Action() - ShotAction::Launch) < 2)
		{
			FaceAlongFlight({VelocityX, Body.Ground.VerticalVelocity});
		}
	}

	void FRefinedShot::AimAlong(std::array<float, 2> Way)
	{
		Heading = Way;
		FaceAlong(Way);
		Flags &= ~ShotFlag::TurnsWithFlight;
	}

	void FRefinedShot::FaceAlong(std::array<float, 2> Along)
	{
		const std::array<float, 2> Vector = FacedWay(Along);
		if (Epsilon <= std::fabs(Vector[0]))
		{
			FacingX = Vector[0] < 0.0f ? -1.0f : 1.0f;
		}
		else
		{
			FacingX = 0.0f <= Heading[0] ? 1.0f : -1.0f;
		}
		DrawTurn = Simulation::VectorAngle(Vector, FacingX, DrawTurn);
	}

	void FRefinedShot::AppearStep()
	{
		const bool bEntered = Sequence.OnEntry(0, true);
		if (bEntered)
		{
			OnAppear();
		}
		// With an appearing animation it waits, held in place, while its appearing effect plays: until the effect's
		// animation loops or ends, or its keyframes start their strike.
		const int32 Animation = Pose(10000);
		if (0 < Animation)
		{
			if (bEntered)
			{
				// Its appearing effect plays at its place, along its heading and at its scale, for its loops if it has
				// them (the stage's effect manager sets the animation in its third pass and steps it in its final).
				EndAppearing();
				if (Objects != nullptr && ShotLook.Animations != nullptr)
				{
					FStageEffect& Effect = Objects->Effects().Make(StageEffectKind::Plain);
					Effect.SetAnimation(*ShotLook.Animations, Animation);
					Effect.Place = Body.Motion.Position;
					Effect.Direction = Heading;
					Effect.Scale = DrawScale;
					if (0 <= ShotLook.AppearLoops)
					{
						Effect.PlayFrames = ShotLook.AppearLoops;
					}
					Appearing = Effect.weak_from_this();
				}
			}
			ObjectFlags[2] |= 1u << 11;
			ObjectFlags[0] |= Object::TwentyFour;
			if (const std::shared_ptr<FStageEffect> Effect = Appearing.lock())
			{
				if (ShotLook.AppearLoops < 0)
				{
					// It waits until the effect's main track turns back, its keyframes raise the strike's event or a
					// marking keyframe has ended, and ends it.
					constexpr uint32 StrikeEvent = 1u << 5;
					const Simulation::FSprite& Sprite = Effect->Sprite();
					if ((Effect->SpriteEvents().Flags & StrikeEvent) == 0 && !Sprite.MainTrackTurnedBack()
						&& (Sprite.Flags & Simulation::SpriteFlags::Marked) == 0)
					{
						return;
					}
					Effect->End();
				}
				else if (Effect->Step() != 2)
				{
					// With loops it waits until the effect has played them and fades.
					return;
				}
			}
		}
		else
		{
			EndAppearing();
		}
		Request(ShotAction::Launch);
	}

	void FRefinedShot::EndAppearing()
	{
		if (const std::shared_ptr<FStageEffect> Effect = Appearing.lock())
		{
			Effect->End();
		}
		Appearing.reset();
	}

	void FRefinedShot::LaunchStep()
	{
		ObjectFlags[2] |= 1u << 11;
		if (Sequence.OnEntry(0, true))
		{
			OnLaunch();
		}
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		const int32 Animation = Pose(10001);
		if (Sequence.OnEntry(1, true))
		{
			// It sets off along its heading at its speed.
			const float Length = std::sqrt(Heading[0] * Heading[0] + Heading[1] * Heading[1]);
			if (Epsilon <= Length)
			{
				const float Inverse = 1.0f / Length;
				Heading = {Inverse * Heading[0], Inverse * Heading[1]};
			}
			else
			{
				Heading = {0.0f, 0.0f};
			}
			VelocityX = StartSpeed * Heading[0];
			Body.Ground.VerticalVelocity = Heading[1] * StartSpeed;
			if (0 < Animation)
			{
				ChangeAnimation(Animation);
			}
		}
		ObjectFlags[0] |= Object::TwentyFour;
		if (0 < Animation && !AnimationEnded())
		{
			return;
		}
		Request(ShotAction::Flight);
		RaiseSettingOff();
	}

	void FRefinedShot::RaiseSettingOff()
	{
		const int32 Animation = MapAnimation(10002);
		if (Animation < 1 || Objects == nullptr || ShotLook.Animations == nullptr)
		{
			return;
		}
		FStageEffect& Effect = Objects->Effects().Make(StageEffectKind::Plain);
		Effect.SetAnimation(*ShotLook.Animations, Animation);
		Effect.Layer = 4;
		Effect.Place = DamageCentre();
		Effect.Direction = Heading;
		Effect.Scale = DrawScale;
		if ((Flags & ShotFlag::TurnsWithFlight) != 0)
		{
			Effect.Turn = Simulation::VectorAngle(Velocity(), FacingX, 0.0f);
		}
	}

	void FRefinedShot::FlightStep()
	{
		if (Sequence.OnEntry(0, true))
		{
			ChangeAnimation(Pose(10003));
		}
		if (0 < LandingGrace)
		{
			--LandingGrace;
		}
		if (ShotLook.bHarmlessInFlight)
		{
			ObjectFlags[0] |= Object::Seventeen;
		}
		StrikeWith(ShotRecord->Attack());
		const bool bGrown = Grow();
		const bool bFlying = !FramesOut();
		if (FlightEnds(1))
		{
			Request(ShotAction::Vanish);
			return;
		}
		// It goes once its frames are out and it has grown, or (unless it outlasts it) its animation has ended.
		const bool bEnded = (Flags & ShotFlag::OutlastsAnimation) == 0 && AnimationEnded();
		if ((bGrown && !bFlying) || bEnded)
		{
			Request(ShotAction::Vanish);
		}
	}

	void FRefinedShot::FollowFloor()
	{
		constexpr float None = 100000.0f;
		const FStageCameraLayout* Stage = StageLayout();
		const auto FloorAt = [Stage](float X, float Y)
		{
			return Stage != nullptr && Stage->Floors ? Stage->Floors->HeightAt(X, Y) : None;
		};
		std::array<float, 2>& Place = Body.Motion.Position;
		const auto Lost = [this]
		{
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
			ObjectFlags[0] &= ~Object::KeepsToFloor;
		};
		if (VelocityX != 0.0f)
		{
			// Running, it keeps to the floor ahead; it goes where that floor drops or rises too far from it, or from
			// the floor it last ran along.
			if (Action() == ShotAction::Vanish)
			{
				return;
			}
			const float Floor = FloorAt(VelocityX + Place[0], Place[1] - 32.0f);
			if (Floor != None)
			{
				const auto TooFar = [Floor](float Height) { return Height + 320.0f < Floor || Floor < Height - 64.0f; };
				const bool bAway = (LastFloor != None && TooFar(LastFloor)) || TooFar(Place[1]);
				if (bAway)
				{
					Lost();
					Request(ShotAction::Vanish);
				}
				else
				{
					ObjectFlags[0] |= Object::KeepsToFloor;
				}
			}
			LastFloor = Floor;
			return;
		}
		// Still, it is set on the floor below it, looked for higher up where that lies far below; with none near, it
		// goes.
		float Floor = FloorAt(VelocityX + Place[0], Place[1] - 32.0f);
		if (Floor != None)
		{
			if (Place[1] < Floor - 128.0f)
			{
				Floor = FloorAt(Place[0] + VelocityX, Place[1] - 128.0f);
				if (Place[1] < Floor - 256.0f)
				{
					Floor = FloorAt(Place[0] + VelocityX, Place[1] - 256.0f);
				}
			}
			if (Floor <= Place[1] + 320.0f)
			{
				ObjectFlags[0] |= Object::KeepsToFloor;
				LastFloor = Floor;
				Place[1] = Floor;
				return;
			}
			Lost();
			if (Action() != ShotAction::Vanish)
			{
				Request(ShotAction::Vanish);
			}
		}
		LastFloor = Floor;
	}

	void FRefinedShot::StrikeWith(int32 Attack)
	{
		const FRefinedObject* Player = Group == 1 && Objects != nullptr ? Objects->Player() : nullptr;
		AttackId = Player != nullptr ? Player->LevelAttack(Attack) : Attack;
	}

	bool FRefinedShot::Grow()
	{
		bool bGrown = true;
		for (std::size_t Axis = 0; Axis < 2; ++Axis)
		{
			if (0.0f < ScaleGrowth[Axis])
			{
				DrawScale[Axis] = std::min(MostScale[Axis], ScaleGrowth[Axis] + DrawScale[Axis]);
				bGrown = bGrown && DrawScale[Axis] == MostScale[Axis];
			}
		}
		return bGrown;
	}

	bool FRefinedShot::FramesOut()
	{
		if (FramesLeft < 1)
		{
			return 0 <= FramesLeft;
		}
		--FramesLeft;
		return FramesLeft == 0;
	}

	bool FRefinedShot::PlayOut(uint32 Level, int32 Animation, bool bUpright)
	{
		if (Sequence.OnEntry(Level, true))
		{
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
			if (Animation < 0)
			{
				Request(ShotAction::Vanish);
				return false;
			}
			if (bUpright)
			{
				DrawTurn = 0.0f;
				Heading = {1.0f, 0.0f};
			}
			ChangeAnimation(Animation);
		}
		ObjectFlags[0] |= Object::TwentyFour;
		return AnimationEnded() || BodySprite.MainTrackTurnedBack();
	}

	bool FRefinedShot::PlayToEnd(uint32 Level, int32 Animation)
	{
		if (Animation < 0)
		{
			return true;
		}
		if (Sequence.OnEntry(Level, true))
		{
			ChangeAnimation(Animation);
		}
		return AnimationEnded() || BodySprite.MainTrackTurnedBack();
	}

	bool FRefinedShot::Fade()
	{
		// Its alpha falls by the step; once it would pass nothing, it is gone.
		return FadeSprite(FadeStep);
	}

	void FRefinedShot::StruckStep()
	{
		if (Sequence.OnEntry(0, true))
		{
			OnStruck();
		}
		ObjectFlags[2] |= 1u << 11;
		if (0 <= ShotLook.StruckAttack)
		{
			StrikeWith(ShotLook.StruckAttack);
		}
		if (PlayOut(1, Pose(10004), false))
		{
			bTaskEnded = true;
		}
	}

	FRefinedShot* FRefinedShot::LaunchAsOwner(int32 Kind, std::array<float, 2> Place, std::array<float, 2> Direction,
		int32 InDelay)
	{
		return ShotOwner != nullptr ? ShotOwner->LaunchShot(Kind, Place, Direction, InDelay) : nullptr;
	}

	void FRefinedShot::SpentStep()
	{
		if (Sequence.OnEntry(0, true))
		{
			OnStruck();
		}
		ObjectFlags[2] |= 1u << 11;
		if (const int32 SpentPose = Pose(10005); 0 <= SpentPose ? PlayOut(1, SpentPose, false) : Fade())
		{
			bTaskEnded = true;
		}
	}

	void FRefinedShot::VanishStep()
	{
		const int32 Animation = MapAnimation(10008);
		const bool bEntered = Sequence.OnEntry(0, true);
		// Its owner hears it has gone.
		if (bEntered && ShotOwner != nullptr)
		{
			ShotOwner->ShotEnded(*this, false);
		}
		if (bEntered && 0 <= Animation)
		{
			VelocityX = 0.0f;
			Body.Ground.VerticalVelocity = 0.0f;
		}
		ObjectFlags[2] |= 1u << 11;
		if (0 <= ShotLook.VanishAttack)
		{
			StrikeWith(ShotLook.VanishAttack);
		}
		if (Animation < 0 ? Fade() : PlayToEnd(2, Animation))
		{
			bTaskEnded = true;
		}
	}

	void FRefinedShot::AfterLanding()
	{
		if (0 < BlinkFrames)
		{
			Request(ShotAction::Blink);
			return;
		}
		bTaskEnded = true;
	}

	void FRefinedShot::AfterRegister()
	{
		if (BodyLight.bOn)
		{
			UpdateLight();
		}
	}

	bool FRefinedShot::ItemsTurnAway() const
	{
		return TurnsFromItems() || (Flags & ShotFlag::ItemsTurnAway) != 0;
	}

	void FRefinedShot::UpdateLight()
	{
		// Its light takes its place and size from its strike's box, and its flicker turns by a draw.
		const FStrikeBox& Strike = LocalBoxes.Kinds[StrikeKind::Attack];
		const float Wide = Strike.X1 - Strike.X0, High = Strike.Y1 - Strike.Y0;
		BodyLight.Offset = {(Strike.X0 + Strike.X1) * 0.5f, High * 0.2f + (Strike.Y0 + Strike.Y1) * 0.5f};
		BodyLight.Radius = std::max(64.0f, High <= Wide ? Wide * 1.3f : High * 1.1f);
		float Phase = Combat::RandomBetween(Random, 30.0f, 60.0f) + BodyLight.Phase;
		if (360.0f < Phase)
		{
			Phase -= 360.0f;
		}
		BodyLight.Phase = Phase;
	}

	void FRefinedShot::CastLights(std::vector<FStageLight>& Lights) const
	{
		if (BodyLight.bOn)
		{
			constexpr float Flicker = 20.0f;
			Lights.push_back(LightHere(BodyLight.Radius, Flicker));
			Lights.push_back(Lights.back());
			Lights.back().bOnFloor = true;
		}
	}

	void FRefinedShot::ClassThirdPass()
	{
		// In flight it lands where it touches ground, and meets a wall.
		if (Action() != ShotAction::Flight)
		{
			return;
		}
		const uint32 Contacts = Body.Motion.ContactFlags;
		if ((Flags & (ShotFlag::NeverLands | ShotFlag::FollowsFloor)) == 0)
		{
			const bool bAloft = (Contacts & (1u << 4)) == 0 && !Grounded();
			if (LandingGrace < 1 && !bAloft)
			{
				Request(ShotAction::Landed);
				return;
			}
		}
		if (LandingGrace < 1 && (Contacts & (Contact::WallLeft | Contact::WallRight)) != 0)
		{
			if ((Flags & ShotFlag::BouncesOffWalls) != 0)
			{
				BounceOffWall();
				return;
			}
			Request(ShotAction::Grounded);
		}
	}

	void FRefinedShot::BounceOffWall()
	{
		FacingX = -FacingX;
		Heading[0] = -Heading[0];
		VelocityX = -VelocityX;
	}

	float FRefinedShot::FramesLeftShare() const
	{
		return 0 <= FramesLeft ? static_cast<float>(FramesLeft) / static_cast<float>(FramesMost) : 0.0f;
	}

	void FRefinedShot::FinalPass()
	{
		const bool bRuns = !LogicHeld() && StopTimer < 1 && !bTaskEnded;
		FRefinedObject::FinalPass();
		if (bRuns && Action() == ShotAction::Flight)
		{
			Accelerate();
		}
	}

	void FRefinedShot::Accelerate()
	{
		const float X = VelocityX, Y = Body.Ground.VerticalVelocity;
		const float Speed = std::sqrt(X * X + Y * Y);
		const float Gained = Speed + Acceleration;
		const float Next = Gained < 0.0f ? 0.0f : std::min(TopSpeed, Gained);
		float UnitX = 0.0f, UnitY = 0.0f;
		if (Epsilon <= Speed)
		{
			const float Inverse = 1.0f / Speed;
			UnitX = Inverse * X;
			UnitY = Inverse * Y;
		}
		VelocityX = Next * UnitX;
		Body.Ground.VerticalVelocity = Next * UnitY;
	}

	void FRefinedShot::AfterStrike(FHitRecord& Hit)
	{
		// The player's own reckoning of a strike counts its shots' too; a shot that does not go on plays out its strike.
		if (ShotOwner != nullptr && ShotOwner->IsPlayer())
		{
			ShotOwner->AfterStrike(Hit);
		}
		if (bReflectsOffGuards && (Hit.Flags & HitFlag::Guarded) != 0)
		{
			if (ShotLook.ReflectKind != -1 && ShotOwner != nullptr && Reflect())
			{
				bTaskEnded = true;
			}
			return;
		}
		if (!PassesThrough(Hit))
		{
			Request(ShotAction::Struck);
		}
	}

	bool FRefinedShot::PassesThrough(const FHitRecord& Hit)
	{
		if ((Flags & ShotFlag::Pierces) != 0)
		{
			return true;
		}
		return Hit.Target != nullptr && (Flags & ShotFlag::PassesTheDead) != 0 && Hit.Target->HitPoints == 0;
	}

	void FRefinedShot::LandedStep()
	{
		if (Sequence.OnEntry(0, true))
		{
			// Its owner hears it has landed, then its class lands it.
			if (ShotOwner != nullptr)
			{
				ShotOwner->ShotEnded(*this, true);
			}
			OnLanding();
		}
		ObjectFlags[2] |= 1u << 11;
		if (0 <= ShotLook.LandedAttack)
		{
			StrikeWith(ShotLook.LandedAttack);
		}
		if (PlayOut(2, Pose(10007), (Flags & ShotFlag::LandsAsFlown) == 0))
		{
			AfterLanding();
		}
	}

	void FRefinedShot::AfterHit(FHitRecord& Hit)
	{
		// A strike against it wears it down until it is spent, or, of a kind loosed again when struck, until its owner
		// looses it back.
		if (Hit.Attacker == nullptr || Hit.Record == nullptr || Hit.Record->Power() <= 0.0f)
		{
			return;
		}
		Durability -= Hit.Record->Power();
		if (0.0f < Durability)
		{
			return;
		}
		if (ShotLook.ReflectKind == -1 || ShotOwner == nullptr)
		{
			Request(ShotAction::Spent);
			return;
		}
		if (Reflect())
		{
			bTaskEnded = true;
		}
	}

	bool FRefinedShot::Reflect()
	{
		if (ShotOwner == nullptr)
		{
			return false;
		}
		// Loosed back toward its owner, as its reflect kind and on the other side, a few times at most.
		const std::array<float, 2> Way = UnitWayTo(ShotOwner->DamageCentre());
		if (Parameters.Int(ReflectLimit) <= Reflections)
		{
			return false;
		}
		FRefinedShot* Back = ShotOwner->LaunchShot(ShotLook.ReflectKind, Body.Motion.Position, Way, 0);
		if (Back == nullptr)
		{
			return true;
		}
		Back->Reflections = Reflections + 1;
		Back->Group = Back->Group != 1 ? 1 : 0;
		Back->Flags |= ShotFlag::StrikesOwner;
		// A flash where it was turned, facing back along its new way.
		if (FStageEffect* Flash = RaiseCommonEffect(ReflectFlash, true))
		{
			Flash->Place = Body.Motion.Position;
			Flash->Direction[0] = -FacingX;
			Flash->Turn = Simulation::VectorAngle(Way, -FacingX, DrawTurn);
		}
		return true;
	}

	void FRefinedShot::TurnBackOffGuard(FRefinedObject& Guard)
	{
		constexpr float MorePower = 200.0f;
		constexpr int32 Lasting = 100000;
		VelocityX = -VelocityX;
		Body.Ground.VerticalVelocity = -std::fabs(Body.Ground.VerticalVelocity);
		ShotOwner = &Guard;
		Group = Guard.Group;
		if (!HasEffect(EffectKind::ShotPower))
		{
			MakeEffect(EffectKind::ShotPower, Lasting, {MorePower, 0.0f, 0.0f});
		}
	}

	float FRefinedShot::StrikeFacing(const FHitRecord& Hit) const
	{
		FHitRecord Carried = Hit;
		const uint32 RecordFlags = Hit.Record != nullptr ? Hit.Record->Flags() : 0u;
		Carried.Flags &= ~(HitFlag::Seven | HitFlag::Eight | HitFlag::Nine);
		Carried.Flags |= (RecordFlags & 0x10u) != 0 ? HitFlag::Seven : 0u;
		Carried.Flags |= (RecordFlags & 0x1000u) != 0 ? HitFlag::Eight : 0u;
		Carried.Flags |= (RecordFlags & 0x20000u) != 0 ? HitFlag::Nine : 0u;
		return Hit.Attacker != nullptr ? KnockbackFacing(*Hit.Attacker, Carried) : FacingX;
	}
}
