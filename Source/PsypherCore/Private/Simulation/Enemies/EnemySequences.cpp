#include "Simulation/Enemies/RefinedEnemy.h"

#include "Simulation/Combat/DownKinds.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Shots/ItemShots.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Simulation/Shots/ShotFactory.h"
#include "Simulation/Sprites/PosedBox.h"
#include "Simulation/StageCamera.h"
#include "Simulation/StageFloors.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		constexpr float Epsilon = 1.1920929e-07f;
		/** The keyframe events the sequences watch: the strike's start (kind 9) and the window (kind 0). */
		constexpr uint32 StrikeEvent = 1u << 5, WindowEvent = 1u << 1;
	}

	bool FRefinedEnemy::AttackSequence(float Rate, float Speed, float Deceleration, uint32 Level, int32 WindUp,
		int32 Active, int32 Recovery, int32 WindUpFrames, int32 ActiveFrames, bool bCancel)
	{
		const auto Slow = [&]
		{
			Drag = 0.0f;
			VelocityX = Ease(VelocityX, Deceleration);
			if ((ObjectFlags[0] & Object::Floating) != 0)
			{
				Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, Deceleration + Deceleration);
			}
		};
		const auto Stop = [&]
		{
			if (Epsilon <= std::fabs(Speed))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
			}
		};
		const uint32 Age = Sequence.Ages()[Level];
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				if (WindUp < 0)
				{
					Sequence.SetStep(Level, 2);
					return false;
				}
				SetAnimation(WindUp);
			}
			AnimationRate = Rate;
			// The wind-up lasts until its animation ends, straight into the strike; or until it loops, or a keyframe opens
			// the window or starts the strike, then held its frames.
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 2);
				return false;
			}
			if (!BodySprite.MainTrackTurnedBack() && (BodyEvents.Flags & (StrikeEvent | WindowEvent)) == 0)
			{
				return false;
			}
			Sequence.SetStep(Level, 0 < WindUpFrames ? 1 : 2);
			return false;
		case 1:
			if (Age <= static_cast<uint32>(WindUpFrames))
			{
				return false;
			}
			Sequence.SetStep(Level, 2);
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				if (Active < 0)
				{
					Sequence.SetStep(Level, 5);
					return false;
				}
				SetAnimation(Active);
				if (!HasEvent(9))
				{
					Sequence.SetStep(Level, 3);
					return false;
				}
			}
			if ((BodyEvents.Flags & StrikeEvent) == 0)
			{
				return false;
			}
			OnStrike();
			Sequence.SetStep(Level, 3);
			return false;
		case 3:
		{
			if (Sequence.OnEntry(Level, true) && Epsilon <= std::fabs(Speed))
			{
				VelocityX = Speed * FacingX;
			}
			Slow();
			const bool bCut = bCancel && (Body.Motion.ContactFlags & Contact::Restricted) != 0 && CommandWindowOpen();
			if (!bCut && !AnimationEnded())
			{
				if (!BodySprite.MainTrackTurnedBack())
				{
					return false;
				}
				if (0 < ActiveFrames)
				{
					Sequence.SetStep(Level, 4);
					return false;
				}
			}
			Sequence.SetStep(Level, 5);
			return false;
		}
		case 4:
			Slow();
			if (Age <= static_cast<uint32>(ActiveFrames))
			{
				return false;
			}
			Sequence.SetStep(Level, 5);
			return false;
		case 5:
			if (Sequence.OnEntry(Level, true))
			{
				if (Recovery < 0)
				{
					Stop();
					return true;
				}
				SetAnimation(Recovery);
			}
			Slow();
			if (!AnimationEnded())
			{
				return false;
			}
			Stop();
			return true;
		default:
			return false;
		}
	}

	bool FRefinedEnemy::SecondSequence(float WindUpRate, float ActiveRate, float Speed, float Deceleration,
		uint32 Level, int32 WindUp, int32 Active, int32 Recovery, int32 WindUpFrames, int32 HoldFrames)
	{
		const auto Slow = [&]
		{
			Drag = 0.0f;
			VelocityX = Ease(VelocityX, Deceleration);
			if ((ObjectFlags[0] & Object::Floating) != 0)
			{
				Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, Deceleration + Deceleration);
			}
		};
		const auto Stop = [&]
		{
			if (Epsilon <= std::fabs(Speed))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
			}
		};
		const uint32 Age = Sequence.Ages()[Level];
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(WindUp);
			}
			AnimationRate = WindUpRate;
			// The wind-up holds until its animation ends or loops, or its pose carries a box of kind word 6.
			if (!AnimationEnded() && !BodySprite.MainTrackTurnedBack() && !BoxCorner(6, 0))
			{
				return false;
			}
			Sequence.SetStep(Level, 1);
			return false;
		case 1:
			// Its gathering lasts its frames; as it begins, a flash where its pose carries its kind-6 box (else at its
			// centre).
			if (Sequence.OnEntry(Level, true))
			{
				constexpr int32 ChargeFlash = 0x1A2;
				std::array<float, 2> Place = DamageCentre();
				if (const std::optional<std::array<float, 2>> Corner = BoxCorner(6, 0))
				{
					Place = *Corner;
				}
				if (FStageEffect* Flash = RaiseCommonEffect(ChargeFlash))
				{
					Flash->Place = Place;
					Flash->Layer = 4;
				}
			}
			if (Age < static_cast<uint32>(WindUpFrames))
			{
				return false;
			}
			Sequence.SetStep(Level, 2);
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(Active);
				if (!HasEvent(9))
				{
					Sequence.SetStep(Level, 3);
					return false;
				}
			}
			AnimationRate = ActiveRate;
			if ((BodyEvents.Flags & StrikeEvent) == 0)
			{
				return false;
			}
			Sequence.SetStep(Level, 3);
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true) && Epsilon <= std::fabs(Speed))
			{
				VelocityX = Speed * FacingX;
			}
			AnimationRate = ActiveRate;
			Slow();
			if (!AnimationEnded() && !BodySprite.MainTrackTurnedBack())
			{
				return false;
			}
			Sequence.SetStep(Level, 4);
			return false;
		case 4:
			if (static_cast<uint32>(HoldFrames) < Age)
			{
				Sequence.SetStep(Level, 5);
			}
			return false;
		case 5:
			if (Sequence.OnEntry(Level, true))
			{
				if (Recovery < 0)
				{
					Stop();
					return true;
				}
				SetAnimation(Recovery);
			}
			Slow();
			if (!AnimationEnded())
			{
				return false;
			}
			Stop();
			return true;
		default:
			return false;
		}
	}

	bool FRefinedEnemy::CastSequence(int32 Spell, int32 Chant, int32 ChantLoop, int32 ChantFrames, int32 Release,
		int32 Cast, int32 Recovery, const FCastLooks& Looks)
	{
		const auto Show = [this](int32 Look, std::optional<std::array<float, 2>> Place)
		{
			if (Look < 0 || Objects == nullptr || Objects->EffectAnimations() == nullptr)
			{
				return;
			}
			FStageEffect& Effect = Objects->Effects().Make(StageEffectKind::Plain);
			Effect.SetAnimation(*Objects->EffectAnimations(), Look);
			Effect.Layer = 4;
			if (Place)
			{
				Effect.Place = *Place;
				return;
			}
			Effect.Attach(*this, true, Action());
		};
		ObjectFlags[1] |= Object1::Weightless;
		constexpr uint32 Level = 1, Inner = 2;
		const auto Next = [this](uint32 At) { Sequence.SetStep(At, static_cast<uint16>(Sequence.Steps()[At] + 1)); };
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// The chant: its animation and its glow, then its loop for its frames.
			if (Sequence.Steps()[Inner] == 1)
			{
				if (Sequence.OnEntry(Inner, true) && 0 <= ChantLoop)
				{
					ChangeAnimation(ChantLoop);
				}
				if (static_cast<uint32>(ChantFrames) < Sequence.Ages()[Inner])
				{
					Next(Level);
				}
				return false;
			}
			if (Sequence.Steps()[Inner] != 0)
			{
				return false;
			}
			if (Sequence.OnEntry(Inner, true))
			{
				Show(Looks.Chant, std::nullopt);
				if (Chant < 0)
				{
					Next(Inner);
					return false;
				}
				SetAnimation(Chant);
			}
			if (AnimationEnded() || BodySprite.MainTrackTurnedBack() || (BodyEvents.Flags & (StrikeEvent | WindowEvent)) != 0)
			{
				Next(Inner);
			}
			return false;
		case 1:
			// The release: its animation until it ends or loops.
			if (Sequence.OnEntry(Inner, true))
			{
				Show(Looks.Release, BoxCorner(Looks.ReleaseBox, 0));
				if (Release < 0)
				{
					Next(Level);
					return false;
				}
				ChangeAnimation(Release);
			}
			if ((bReleaseAtShotPoint && BoxCorner(3, 0)) || AnimationEnded() || BodySprite.MainTrackTurnedBack())
			{
				Next(Level);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Inner, true) && 0 <= Cast)
			{
				ChangeAnimation(Cast);
			}
			if (CastSpell(Inner + 1, Spell))
			{
				Next(Level);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Inner, true))
			{
				if (Recovery < 0)
				{
					return true;
				}
				SetAnimation(Recovery);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FRefinedEnemy::DashAction()
	{
		constexpr uint32 Level = 1;
		// Its speed back and how it slows, its class's.
		const std::array<float, 2> Speed = DashSpeed(), Slowing = DashSlowing();
		const auto Pose = [this](int32 OnGround, int32 InAir)
		{
			SetAnimation(MapAnimation(Grounded() ? OnGround : InAir));
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				Pose(10052, 10055);
				if (!HasEvent(9))
				{
					Sequence.SetStep(Level, 1);
					return false;
				}
			}
			ObjectFlags[1] |= 1u << 2;
			if ((BodyEvents.Flags & (1u << 5)) != 0)
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = -(FacingX * Speed[0]);
				Body.Ground.VerticalVelocity = Speed[1];
			}
			Drag = 0.0f;
			VelocityX = Ease(VelocityX, Slowing[0]);
			Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, Slowing[1]);
			ObjectFlags[1] |= 1u << 2;
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, Grounded() ? 2 : 3);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				Pose(10053, 10054);
			}
			return AnimationEnded();
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				Pose(10056, 10057);
			}
			if ((ObjectFlags[0] & Object::Floating) != 0 || !Grounded())
			{
				VelocityX = Ease(VelocityX, Slowing[0]);
				Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, Slowing[1]);
				return AnimationEnded();
			}
			Request(ObjectAction::Fall);
			return false;
		default:
			return false;
		}
	}

	bool FRefinedEnemy::Burrow(uint32 Level, int32 Animation, int32 Frames)
	{
		constexpr uint32 MostFrames = 599;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Animation);
			}
			if (AnimationEnded() || MostFrames < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			ObjectFlags[0] |= Object::OutOfSight | Object::Sixteen | Object::NoPush;
			ObjectFlags[2] |= Object2::Hidden;
			return Frames < 0 || static_cast<uint32>(Frames) < Sequence.Ages()[Level] || MostFrames < Sequence.Ages()[Level];
		default:
			return false;
		}
	}

	bool FRefinedEnemy::Emerge(uint32 Level, int32 Rising, int32 Waiting, int32 Frames, bool bOnFloor)
	{
		constexpr uint32 MostFrames = 599;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				if (bOnFloor)
				{
					Body.Motion.Position[1] = FloorHeightAt(Body.Motion.Position);
				}
				SettleOnFloor();
				if (0 < Waiting)
				{
					SetAnimation(Waiting);
				}
			}
			ObjectFlags[0] |= Object::Sixteen | Object::NoPush;
			if (Waiting < 0)
			{
				ObjectFlags[0] |= Object::OutOfSight;
				ObjectFlags[2] |= Object2::Hidden;
			}
			if (Frames < 0 || static_cast<uint32>(Frames) < Sequence.Ages()[Level] || MostFrames < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				// Up beneath a live target, it comes up facing it.
				if (Target != nullptr && Target->CanBeTargeted() && NotFacing(Target))
				{
					FacingX = -FacingX;
				}
				SetAnimation(Rising);
			}
			return AnimationEnded();
		default:
			return false;
		}
	}

	bool FRefinedEnemy::Charge(float Launch, float Push, float Most, float Slowing, float WindUpRate, uint32 Level,
		int32 WindUp, int32 Active, int32 End, std::array<float, 2> Goal, int32 WindUpFrames, int32 ActiveAttack,
		int32 EndAttack, bool bTurnAtEnd, bool bUntilStill)
	{
		constexpr uint32 Walls = Contact::WallLeft | Contact::WallRight;
		const uint16 Step = Sequence.Steps()[Level];
		switch (Step)
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				if (WindUp < 0)
				{
					Sequence.SetStep(Level, 1);
					return false;
				}
				FacingX = SideOf(Body.Motion.Position[0], Goal[0]);
				SetAnimation(WindUp);
			}
			AnimationRate = WindUpRate;
			if (!AnimationEnded())
			{
				if (!BodySprite.MainTrackTurnedBack()
					|| Sequence.Ages()[Level] < static_cast<uint32>(std::max(0, WindUpFrames)))
				{
					return false;
				}
			}
			break;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				if (Active < 0)
				{
					Sequence.SetStep(Level, 3);
					return false;
				}
				SetAnimation(Active);
				if (EventTime(9) < 0)
				{
					Sequence.SetStep(Level, 2);
					return false;
				}
			}
			if ((BodyEvents.Flags & StrikeEvent) == 0)
			{
				return false;
			}
			break;
		case 2:
		{
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = Launch * FacingX;
				bChargeHalted = false;
			}
			VelocityX = Push * FacingX + VelocityX;
			if (0.0f < Most)
			{
				VelocityX = std::clamp(VelocityX, -Most, Most);
			}
			Drag = 0.0f;
			ObjectFlags[0] |= Object::NoPush;
			AttackId = ActiveAttack;
			if ((Body.Motion.ContactFlags & Walls) == 0 && !WithinReach(Goal) && !bChargeHalted)
			{
				return false;
			}
			break;
		}
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				if (End < 0)
				{
					return true;
				}
				SetAnimation(End);
				if (bTurnAtEnd)
				{
					FacingX = -FacingX;
				}
			}
			Drag = 0.0f;
			VelocityX = Ease(VelocityX, Slowing);
			if ((ObjectFlags[0] & Object::Floating) != 0)
			{
				Body.Ground.VerticalVelocity = Ease(Body.Ground.VerticalVelocity, Slowing + Slowing);
			}
			AttackId = EndAttack;
			if (!bUntilStill)
			{
				if (!AnimationEnded() && !BodySprite.MainTrackTurnedBack())
				{
					return false;
				}
				SetVelocity({0.0f, 0.0f});
			}
			else
			{
				if (1.0f <= std::fabs(VelocityX))
				{
					return false;
				}
				VelocityX = 0.0f;
			}
			return true;
		default:
			return false;
		}
		Sequence.SetStep(Level, static_cast<uint16>(Step + 1));
		return false;
	}

	void FRefinedEnemy::PassCeilingsOnLoops()
	{
		if (const FStageCameraLayout* Stage = StageLayout(); Stage != nullptr && Stage->Loop)
		{
			ObjectFlags[0] |= Object::PassesCeilings;
		}
	}

	bool FRefinedEnemy::DropAttack(float Speed, uint32 Level, int32 Crouch, int32 Rising, int32 Waiting, int32 Landing,
		std::array<float, 2> Goal, int32 FallingAttack, int32 LandingAttack, uint32 WaitFrames, int32 GroundShot)
	{
		constexpr uint32 OutOfPlay = 1u << 16;
		PassCeilingsOnLoops();
		ObjectFlags[0] |= Object::OwnMotion;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				if (Crouch < 0)
				{
					Sequence.SetStep(Level, 1);
					return false;
				}
				SetAnimation(Crouch);
			}
			if (AnimationEnded() || BodySprite.MainTrackTurnedBack())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// Straight up through any ceiling, until its contact bit 14 comes up.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(Rising);
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = -Speed;
			}
			Gravity = 0.0f;
			ObjectFlags[0] |= Object::NoPush | Object::PassesCeilings;
			if ((Body.Motion.ContactFlags & Contact::AboveView) != 0)
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			// Out of play above the camera's view, over the point.
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
				SetAnimation(Waiting);
				const FStageCameraPose View = Objects != nullptr ? Objects->Camera().Pose() : FStageCameraPose{0.0f, 0.0f, 1.0f};
				const float Top = -224.0f / View.Zoom + View.Y;
				Body.Motion.Position = {Goal[0], Top - (ScaledWidth() + 100.0f)};
			}
			ObjectFlags[0] |= OutOfPlay | Object::NoPush | Object::PassesCeilings;
			Gravity = 0.0f;
			if (WaitFrames < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			// Straight down, facing the target it is set on.
			if (Sequence.OnEntry(Level, true))
			{
				if (Engaged != nullptr && Engaged->CanBeTargeted())
				{
					FacingX = SideOf(Body.Motion.Position[0], Engaged->Body.Motion.Position[0]);
				}
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = Speed;
			}
			Gravity = 0.0f;
			AttackId = FallingAttack;
			ObjectFlags[0] |= Object::NoPush | Object::PassesCeilings;
			if (Grounded())
			{
				Sequence.SetStep(Level, 4);
			}
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				if (GroundShot != -1)
				{
					LaunchGroundShot(GroundShot, Body.Motion.Position, {FacingX, 0.0f}, 0, 1.0f, 100000.0f, 320.0f);
				}
				if (Landing < 0)
				{
					return true;
				}
				SetAnimation(Landing);
				OnDropLanding();
			}
			AttackId = LandingAttack;
			return AnimationEnded();
		default:
			return false;
		}
	}

	std::array<float, 2> FRefinedEnemy::LeapSpeedInFrames(float Pull, std::array<float, 2> From, std::array<float, 2> To,
		uint32 Frames)
	{
		if (Frames == 0)
		{
			return {0.0f, 0.0f};
		}
		const float Count = static_cast<float>(Frames);
		return {(To[0] - From[0]) / Count, -(Count * Pull * 0.5f + (From[1] - To[1]) / Count)};
	}

	float FRefinedEnemy::DistanceAcrossTo(float X) const
	{
		const auto& Own = Body.Motion.Position;
		return StagePlaces::Distance(Own, {NearerX(Own[0], X), 0.0f}, StagePlaces::EMeasure::Across);
	}

	bool FRefinedEnemy::HopAction(bool bBack)
	{
		constexpr uint32 Level = 2;
		ObjectFlags[0] |= Object::NoPush | Object::OwnMotion;
		const std::array<float, 2> Speed = bBack ? HopBackSpeed() : HopSpeed();
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, MapAnimation(bBack ? 20006 : 20002)))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = (bBack ? -FacingX : FacingX) * Speed[0];
				Body.Ground.VerticalVelocity = Speed[1];
				ChangeAnimation(MapAnimation(bBack ? 20007 : 20003));
			}
			Drag = 0.0f;
			// A body on its feet rises until it comes down; a floater plays its pose through.
			const bool bFloating = (ObjectFlags[0] & Object::Floating) != 0;
			bool bDone = false;
			if (!bFloating)
			{
				ObjectFlags[0] |= Object::Rising;
				bDone = 0.0f <= Body.Ground.VerticalVelocity || AnimationEnded();
			}
			else
			{
				bDone = BodySprite.MainTrackTurnedBack() || AnimationEnded();
			}
			if (bDone)
			{
				Sequence.SetStep(Level, bFloating ? 3 : 2);
			}
			return false;
		}
		case 2:
			return FallToLanding(Level + 1, MapAnimation(bBack ? 20008 : 20004), MapAnimation(bBack ? 20009 : 20005));
		case 3:
		{
			if (PlayToEnd(Level + 1, MapAnimation(20009)))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			// Slowed across over the length of its pose.
			const float Step = Speed[0] / static_cast<float>(BodySprite.MainSequenceDuration());
			VelocityX = Ease(VelocityX, Step, 0.0f);
			return false;
		}
		default:
			return false;
		}
	}

	bool FRefinedEnemy::QuickMove(float Speed, uint32 Level, int32 Start, int32 Turning, int32 Dash, int32 End,
		std::array<float, 2> Goal, int32 ImageEvery, int32 ImageFrames, int32 ImageFade, bool bBackward)
	{
		constexpr int32 Burst = 500;
		constexpr uint32 ImageColour = 0xC0FF2020u;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				// It turns first when the point lies behind it (or ahead, for a move backward).
				const bool bAhead = 0.0f < SideOf(Body.Motion.Position[0], Goal[0]) * FacingX;
				int32 Pose = Start;
				if (bBackward == bAhead)
				{
					if (0 <= Turning)
					{
						Pose = Turning;
					}
					FacingX = -FacingX;
				}
				if (Pose < 0)
				{
					Sequence.SetStep(Level, 1);
					return false;
				}
				SetAnimation(Pose);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Dash);
				const float Way = bBackward ? -FacingX : FacingX;
				VelocityX = Way * Speed;
				// A burst at its centre for the move, the way it goes.
				if (FStageEffect* Effect = RaiseCommonEffect(Burst))
				{
					Effect->AttachAtCentre(*this, false, Action());
					Effect->Direction[0] = Way;
					Effect->FadeFrames = 5;
				}
			}
			Drag = 0.0f;
			ObjectFlags[0] |= Object::NoPush;
			RaiseAfterImage(Sequence.Ages()[Level], ImageEvery, ImageFrames, ImageFade, ImageColour);
			constexpr uint32 Walls = Contact::WallLeft | Contact::WallRight;
			if ((Body.Motion.ContactFlags & Walls) != 0 || WithinReach(Goal))
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				if (End < 0)
				{
					VelocityX = 0.0f;
					return true;
				}
				SetAnimation(End);
			}
			ObjectFlags[0] |= Object::NoPush;
			if (!AnimationEnded())
			{
				return false;
			}
			VelocityX = 0.0f;
			return true;
		default:
			return false;
		}
	}

	bool FRefinedEnemy::FloatingDown(uint32 Level, int32 Pose, bool bThrown)
	{
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[1] |= Object1::RefusesStagger | Object1::RefusesDown;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true) && !bThrown)
			{
				SetVelocity({0.0f, 0.0f});
			}
			if (PlayToEnd(Level + 1, Pose))
			{
				if (HitPoints != 0 && bThrown)
				{
					SetVelocity({0.0f, 0.0f});
					EndAction(0);
					return false;
				}
				Sequence.SetStep(Level, 1);
			}
			if (bThrown)
			{
				Gravity = Body.Ground.VerticalVelocity <= 0.0f ? DownKinds::RisingGravity(Parameters, DownKind)
					: DownKinds::FallingGravity(Parameters, DownKind);
			}
			break;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				// A mark on it bursts for the body it is set on (with none, for the striker that downed it).
				const FRefinedObject* For = Target;
				if (For == nullptr)
				{
					For = LastStriker;
					if (For != nullptr && For->AsShot() != nullptr)
					{
						For = For->AsShot()->Owner();
					}
				}
				BurstMarkFor(For);
				SetVelocity({0.0f, 0.0f});
			}
			if (DownLying(Level + 1))
			{
				return true;
			}
			break;
		default:
			break;
		}
		ObjectFlags[0] &= ~Object::Lying;
		return false;
	}

	bool FRefinedEnemy::JumpAttack(float Rise, uint32 Level, int32 Crouch, int32 Rising, int32 WindUp, int32 Active,
		int32 Recovery, int32 Turning, int32 Landing, std::array<float, 2> Speed, bool bKeepFacing)
	{
		PassCeilingsOnLoops();
		ObjectFlags[0] = (ObjectFlags[0] & ~Object::Floating) | Object::OwnMotion;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (!PlayToEnd(Level + 1, Crouch))
			{
				return false;
			}
			// It faces the way it leaps across, unless kept.
			if (!bKeepFacing && Epsilon <= std::fabs(Speed[0]))
			{
				FacingX = Speed[0] < 0.0f ? -1.0f : 1.0f;
			}
			VelocityX = Speed[0];
			Body.Ground.VerticalVelocity = Speed[1];
			Sequence.SetStep(Level, 1);
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Rising);
			}
			if (Body.Ground.VerticalVelocity < 0.0f)
			{
				return false;
			}
			Sequence.SetStep(Level, 2);
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Turning);
			}
			if (8 < Sequence.Ages()[Level] || Grounded())
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true) && Epsilon <= std::fabs(Rise))
			{
				Body.Ground.VerticalVelocity = -Rise;
			}
			VelocityX = Ease(VelocityX, 0.1f, 3.0f);
			Gravity = 0.35f;
			if (AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, WindUp, Active, Recovery, -1, -1, false))
			{
				Sequence.SetStep(Level, 4);
			}
			if (Grounded())
			{
				Request(ObjectAction::Fall);
			}
			return false;
		case 4:
			// Its landing takes its crouch for the falling pose.
			return FallToLanding(Level + 1, Crouch, Landing);
		default:
			return false;
		}
	}

	bool FRefinedEnemy::GuardedMoveTo(const FMoveSpeeds& Speeds, uint32 Level, std::array<float, 2> Goal)
	{
		constexpr std::size_t GuardMoveTimeout = 0x9C3;
		ObjectFlags[0] |= Object::Guarding;
		const bool bFloating = (ObjectFlags[0] & Object::Floating) != 0;
		const auto GuardHeld = [this] { return MapAnimation(Grounded() ? 10032 : 10043); };
		bool bStopping = false;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, MapAnimation(Grounded() ? 10031 : 10042)))
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
		{
			if (Sequence.OnEntry(Level, true))
			{
				// Walking guarded toward a point ahead, stepping back to one behind; its guard alone without either pose.
				const int32 Moving = MapAnimation(LiesAhead(Goal[0]) ? 10035 : 10038);
				ChangeAnimation(0 < Moving ? Moving : GuardHeld());
			}
			// Within its width of the point (or pushing toward a body), a wall, or out of frames: it stops.
			constexpr uint32 Walls = Contact::WallLeft | Contact::WallRight;
			if (static_cast<int32>(Sequence.Ages()[Level]) < Parameters.Int(GuardMoveTimeout)
				&& (Body.Motion.ContactFlags & Walls) == 0 && !WithinReach(Goal, bFloating))
			{
				break;
			}
			Sequence.SetStep(Level, 2);
			return false;
		}
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				// Its stopping pose, stepping back or walking (another inside its window of events 5-6).
				const bool bBack = BodySprite.Animation == MapAnimation(10038);
				const bool bInWindow = 0 <= MapAnimation(bBack ? 10040 : 10037) && InEventWindow(5, 6);
				const int32 Stop = MapAnimation((bBack ? 10039 : 10036) + (bInWindow ? 1 : 0));
				if (Stop <= 0)
				{
					ChangeAnimation(GuardHeld());
					return true;
				}
				ChangeAnimation(Stop);
			}
			if (AnimationEnded())
			{
				ChangeAnimation(GuardHeld());
				return true;
			}
			bStopping = true;
			break;
		default:
			break;
		}
		SteerToward(Goal, Speeds, bFloating, bStopping);
		return false;
	}

	std::array<float, 2> FRefinedEnemy::LeapSpeedTo(float Pace, float Pull, std::array<float, 2> From,
		std::array<float, 2> To) const
	{
		if (Pace <= 0.0f)
		{
			return {};
		}
		const float ToX = Objects != nullptr ? Objects->NearerTheView(To[0]) : To[0];
		const int32 Frames = static_cast<int32>(static_cast<int64>(std::fabs(From[0] - ToX) / Pace));
		if (Frames == 0)
		{
			return {};
		}
		const float Count = static_cast<float>(static_cast<uint32>(Frames));
		return {(ToX - From[0]) / Count, -(Pull * 0.5f * Count + (From[1] - To[1]) / Count)};
	}

	bool FRefinedEnemy::LeapAttack(float OwnGravity, uint32 Level, int32 Crouch, int32 Rising, int32 Falling,
		int32 Landing, int32 Recovery, std::array<float, 2> Speed, int32 FallingAttack, int32 LandingAttack,
		int32 GroundShot)
	{
		PassCeilingsOnLoops();
		ObjectFlags[0] = (ObjectFlags[0] & ~Object::Floating) | Object::OwnMotion;
		Gravity = OwnGravity;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, Crouch))
			{
				VelocityX = Speed[0];
				Body.Ground.VerticalVelocity = Speed[1];
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			ObjectFlags[1] |= Object1::RefusesStagger;
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Rising);
			}
			if (0.0f <= Body.Ground.VerticalVelocity)
			{
				Sequence.SetStep(Level, 2);
			}
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(Falling);
			}
			AttackId = FallingAttack;
			if (Grounded())
			{
				Sequence.SetStep(Level, 3);
			}
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				if (GroundShot != -1)
				{
					LaunchGroundShot(GroundShot, Body.Motion.Position, {FacingX, 0.0f}, 0, 1.0f, 100000.0f, 320.0f);
				}
			}
			ObjectFlags[1] |= Object1::Weightless;
			AttackId = LandingAttack;
			if (PlayToEnd(Level + 1, Landing))
			{
				Sequence.SetStep(Level, 4);
			}
			return false;
		case 4:
			if (Recovery < 0 && Sequence.OnEntry(Level, true))
			{
				return true;
			}
			ObjectFlags[1] |= Object1::Weightless;
			AttackId = LandingAttack;
			return PlayToEnd(Level + 1, Recovery);
		default:
			return false;
		}
	}

	bool FRefinedEnemy::RollSwing(float OwnGravity, uint32 Level, int32 Start, int32 Rising, int32 Falling, int32 Landing,
		std::array<float, 2> Speed, int32 RisingAttack, int32 FallingAttack, int32 LandingAttack, bool bKeepFacing)
	{
		PassCeilingsOnLoops();
		Gravity = OwnGravity;
		ObjectFlags[0] |= Object::OwnMotion | Object::NoPush;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				// It faces the way across it is sent, unless kept.
				if (!bKeepFacing && Speed[0] != 0.0f)
				{
					FacingX = Speed[0] < 0.0f ? -1.0f : 1.0f;
				}
				SetAnimation(Start);
			}
			if (!AnimationEnded())
			{
				return false;
			}
			VelocityX = Speed[0];
			Body.Ground.VerticalVelocity = Speed[1];
			Sequence.SetStep(Level, 1);
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Rising);
			}
			AttackId = RisingAttack;
			if (Body.Ground.VerticalVelocity < 0.0f)
			{
				return false;
			}
			Sequence.SetStep(Level, 2);
			return false;
		case 2:
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(Falling);
			}
			AttackId = FallingAttack;
			if (!Grounded())
			{
				return false;
			}
			Sequence.SetStep(Level, 3);
			return false;
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(Landing);
				if (WeightClass() == 0)
				{
					VelocityX = 0.0f;
					Body.Ground.VerticalVelocity = 0.0f;
				}
			}
			AttackId = LandingAttack;
			return AnimationEnded();
		default:
			return false;
		}
	}

	float FRefinedObject::HeightAboveFloor() const
	{
		const float Floor = Body.Ground.Contact.Position[1];
		if (100000.0f <= Floor)
		{
			return 100000.0f;
		}
		return std::fabs(Body.Motion.Position[1] - Floor);
	}

	bool FRefinedEnemy::FloatToHeight(float Above, uint32 Level, int32 Animation)
	{
		if (!Floats())
		{
			return true;
		}
		ObjectFlags[1] |= 1u << 14;
		const uint32 Age = Sequence.Ages()[Level];
		bool bSlowing = false;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				if (0 <= Animation)
				{
					ChangeAnimation(Animation);
				}
				MovePoint = {Body.Motion.Position[0], Body.Ground.Contact.Position[1] - Above};
			}
			const float Rising = Body.Ground.VerticalVelocity;
			constexpr uint32 Ceiling = 1u << 3;
			const bool bStopped = (Rising < 0.0f && (Body.Motion.ContactFlags & Ceiling) != 0)
				|| (0.0f < Rising && Grounded());
			const float Left = std::fabs(Body.Motion.Position[1] - MovePoint[1]);
			if (bStopped || Left <= std::fabs(Rising) || 299 < Age)
			{
				Sequence.SetStep(Level, 1);
			}
			break;
		}
		case 1:
		{
			// It slows to a stop.
			const float X = VelocityX, Y = Body.Ground.VerticalVelocity;
			const float Speed = std::sqrt(X * X + Y * Y);
			if (!(WalkSpeeds().Deceleration < Speed) || 300 <= Age)
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = 0.0f;
				return true;
			}
			bSlowing = true;
			break;
		}
		default:
			return false;
		}
		if (0 <= Animation && AnimationEnded())
		{
			ChangeAnimation(10000);
		}
		SteerMove(WalkSpeeds(), true, bSlowing);
		return false;
	}

	FRefinedShot* FRefinedObject::LaunchShot(int32 Kind, std::array<float, 2> Place, std::array<float, 2> Direction,
		int32 Delay)
	{
		if (Objects == nullptr || FindShot(Kind) == nullptr)
		{
			return nullptr;
		}
		// The stage's dressing by kind first (the items' shots, the circles' sparks), then the owner's class's.
		FShotLook Look;
		Look.Animations = Objects->EffectAnimations();
		DressCommonShot(Kind, Look, *Objects, Random);
		DressShot(Kind, Look);
		if (Look.Animations == nullptr)
		{
			return nullptr;
		}
		FRefinedShot& Shot = static_cast<FRefinedShot&>(Objects->Adopt(MakeShot(Kind, *this, Look, Place, Direction,
			Delay)));
		Shot.bArranged = bArranged;
		// An enemy's shot of an attack that keeps its item slot (its flag 0x200000) is held with the slot.
		if (IsEnemy())
		{
			const FAttackRecord* Attack = FindAttack(FindShot(Kind)->Attack());
			if (Attack != nullptr && (Attack->Flags() & 0x200000u) != 0)
			{
				Objects->Battle().KeepItemShot(*this, Shot, Settings().Difficulty);
			}
		}
		ShotLoosed(Shot);
		BlessShot(Shot);
		return &Shot;
	}

	std::optional<std::array<float, 2>> FRefinedObject::BoxCorner(uint32 Kind, uint32 Corner, uint32 Occurrence,
		int32 Sprite) const
	{
		const Simulation::FSprite* const On = SpriteAt(Sprite);
		if (On == nullptr)
		{
			return std::nullopt;
		}
		const std::optional<Simulation::FPosedBox> Box = Simulation::FindPosedBox(*On, Kind,
			Simulation::ESpriteSpace::World, Occurrence);
		if (!Box)
		{
			return std::nullopt;
		}
		const auto [X, Y] = Box->Corner(Corner, Simulation::EMultiplyAdd::Rounded);
		return std::array<float, 2>{NearerX(Body.Motion.Position[0], X), Y};
	}

	std::optional<std::array<float, 2>> FRefinedObject::LocalBoxCorner(uint32 Kind, uint32 Corner) const
	{
		const std::optional<Simulation::FPosedBox> Box = Simulation::FindPosedBox(BodySprite, Kind,
			Simulation::ESpriteSpace::Local);
		if (!Box)
		{
			return std::nullopt;
		}
		return Box->Corner(Corner, Simulation::EMultiplyAdd::Rounded);
	}

	bool FRefinedObject::ShotPointPosed() const
	{
		return (ContactHistory & Contact::Eleven) == 0 && (Body.Motion.ContactFlags & Contact::Eleven) != 0;
	}

	bool FRefinedObject::AimAlongBox(uint32 Kind, uint32 From, uint32 To, std::array<float, 2>& Direction,
		std::array<float, 2>& Start, uint32 Occurrence, int32 Sprite) const
	{
		const std::optional<std::array<float, 2>> First = BoxCorner(Kind, From, Occurrence, Sprite);
		if (!First)
		{
			return false;
		}
		const std::optional<std::array<float, 2>> Second = BoxCorner(Kind, To, Occurrence, Sprite);
		if (!Second)
		{
			return false;
		}
		const float Across = (*Second)[0] - (*First)[0], Down = (*Second)[1] - (*First)[1];
		const float Length = std::sqrt(Down * Down + Across * Across);
		if (Epsilon <= Length)
		{
			const float Inverse = 1.0f / Length;
			Direction = {Across * Inverse, Down * Inverse};
		}
		else
		{
			Direction = {0.0f, 0.0f};
		}
		Start = *First;
		return true;
	}

	std::array<float, 2> FRefinedObject::DamageCentre() const
	{
		const FStrikeBox& Box = LocalBoxes.Kinds[StrikeKind::Body];
		if (Box.Empty())
		{
			return Body.Motion.Position;
		}
		const FStrikeBox Placed = Box.At(Body.Motion.Position[0], Body.Motion.Position[1]);
		return {(Placed.X0 + Placed.X1) * 0.5f, (Placed.Y0 + Placed.Y1) * 0.5f};
	}

	std::array<float, 2> FRefinedObject::BodyTopCentre() const
	{
		const FStrikeBox& Box = LocalBoxes.Kinds[StrikeKind::Body];
		const std::array<float, 2>& Place = Body.Motion.Position;
		if (Box.Empty())
		{
			return Place;
		}
		return {((Box.X1 + Place[0]) + (Box.X0 + Place[0])) * 0.5f, Box.Y0 + Place[1]};
	}

	bool FRefinedObject::NotFacing(const FRefinedObject* Of) const
	{
		if (Of == nullptr)
		{
			return false;
		}
		const float Side = SideOf(Body.Motion.Position[0], Of->Body.Motion.Position[0]);
		if (0.0f < Side && 0.0f < FacingX)
		{
			return false;
		}
		return 0.0f <= FacingX || 0.0f <= Side;
	}

	bool FRefinedEnemy::TargetInZone(const FRefinedObject* Of, int32 Index) const
	{
		if (Of == nullptr || !Of->CanBeTargeted())
		{
			return false;
		}
		const std::optional<FStrikeBox> Placed = PlacedZone(Index);
		return Placed && Of->BodyMeetsBox(*Placed);
	}

	std::optional<FStrikeBox> FRefinedEnemy::PlacedZone(int32 Index) const
	{
		const std::array<float, 4>* Box = Zone(Index);
		if (Box == nullptr)
		{
			return std::nullopt;
		}
		// The zone placed as the body's sprite stands (mirrored with it), each corner's sum in the program's order.
		const auto& M = BodySprite.Matrix.Rows;
		const auto Place = [&M](float X, float Y)
		{
			return std::array<float, 2>{M[3][0] + X * M[0][0] + Y * M[1][0], M[3][1] + X * M[0][1] + Y * M[1][1]};
		};
		const std::array<float, 2> Corners[] = {Place((*Box)[0], (*Box)[1]), Place((*Box)[2], (*Box)[1]),
			Place((*Box)[2], (*Box)[3]), Place((*Box)[0], (*Box)[3])};
		FStrikeBox Placed{100000.0f, 100000.0f, -100000.0f, -100000.0f, 0.0f};
		for (const auto& [X, Y] : Corners)
		{
			Placed.X0 = std::min(Placed.X0, X);
			Placed.Y0 = std::min(Placed.Y0, Y);
			Placed.X1 = std::max(Placed.X1, X);
			Placed.Y1 = std::max(Placed.Y1, Y);
		}
		return Placed;
	}
}
