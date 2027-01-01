#include "Simulation/Enemies/Odette.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/Creeps.h"
#include "Simulation/Enemies/Geist.h"
#include "Simulation/Enemies/GeistLady.h"
#include "Simulation/Enemies/Ghoul.h"
#include "Simulation/Enemies/Haunt.h"
#include "Simulation/Enemies/OdetteParameters.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Shots/OdetteShots.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	using namespace ObjectFlags;
	namespace Parameter = OdetteParameter;

	namespace
	{
		/** Her attacks: her spider taking form, the shadow moon, her summons' bullets, her somersault, going into the
		 * mist, her spider's dash. */
		constexpr int32 SpiderAttack = 0x415, MoonAttack = 0x409, SummonAttack = 0x40A, SomersaultAttack = 0x40B,
			MistAttack = 0x40C, DashAttack = 0x419;
		/** Her shots' point: the corner of her kind-3 box. */
		constexpr uint32 ShotBox = 3;
		/** Her after-images' colour as she steps back from her shadow moon. */
		constexpr uint32 AfterImageColour = 0xC0FF2020;
		/** Her burst's flash where it leaves. */
		constexpr int32 BurstFlash = 0x1A0;
		/** Knocked down (and getting up), the pose she takes. */
		constexpr int32 DownPose = 10021;
		/** Her spider's run's legs rise from this far either side of the floor's height. */
		constexpr float LegRise = 25.0f;
		/** The spider's legs drawn in front of the spider or behind it. */
		constexpr int32 LegsBefore = 4, LegsBehind = 2;
		/** Her large summons (fish, birds, geist ladies) cast with her larger chant. */
		constexpr int32 FirstLarge = 4, LargeCount = 3;
		/** The summons' types. */
		constexpr int32 CreepsType = FCreeps::Type, GeistType = FGeist::Type, HauntType = FHaunt::Type,
			DogType = FGhoul::DogType, FishType = FGhoul::FishType, BirdType = FGhoul::BirdType,
			LadyType = FGeistLady::Type;
		/** Her summons' bullets' zones: the fish's, the birds', the geist ladies'. */
		constexpr int32 FishZone = 2, BirdZone = 3, LadyZone = 4;
	}

	bool FOdette::EngagedTargetable() const
	{
		return Engaged != nullptr && Engaged->CanBeTargeted();
	}

	void FOdette::ClassAction(uint16 Number)
	{
		using namespace OdetteAction;
		constexpr uint32 Level = 1;
		bool bDone = false;
		switch (Number)
		{
		case Transform:
			TransformAction();
			return;
		case Pose:
			PoseAction();
			return;
		case Summon:
			if (static_cast<uint32>(SummonKind - FirstLarge) < LargeCount)
			{
				bDone = CastSequence(SummonKind, 0x3D, -1, Parameters.Int(Parameter::LargeChant), 0x3E, 0x3F, 0x40);
			}
			else
			{
				bDone = CastSequence(SummonKind, 0x2D, -1, Parameters.Int(Parameter::SmallChant), -1, 0x2E, 0x2F);
			}
			break;
		case ShadowMoon:
			if (Sequence.OnEntry(0, true))
			{
				MoonWait = Parameters.Int(Parameter::MoonWait);
			}
			// Worn to a share, she steps back from it.
			bDone = ShadowMoonSteps(Level, HitPointShare() <= Parameters.Float(Parameter::MoonMoveFromShare));
			break;
		case Somersault:
			if (Sequence.OnEntry(0, true))
			{
				SomersaultWait = Parameters.Int(Parameter::SomersaultWait);
			}
			AttackId = SomersaultAttack;
			bDone = SomersaultSteps(Level);
			break;
		case Ambush:
		case SpiderRun:
			if (Number == Ambush ? AmbushSteps(Level) : SpiderRunSteps(Level))
			{
				// Her spider hides again only after some seconds.
				HideWait = static_cast<int32>(
					static_cast<float>(Parameters.Int(Parameter::HideWaitSeconds)) * 60.0);
				EndAction(0);
			}
			return;
		case PhozonBurst:
			BurstAction();
			return;
		case SpiderDash:
			bDone = SpiderDashSteps(Level);
			break;
		case SpiderHeal:
			bDone = SpiderHealSteps(Level);
			break;
		default:
			return;
		}
		if (bDone)
		{
			EndAction(0);
		}
	}

	void FOdette::TransformAction()
	{
		constexpr uint32 Level = 1, PoseLevel = 3;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Into her spider form, or out of it.
			Sequence.SetStep(Level, bSpider ? 2 : 1);
			return;
		case 1:
			ObjectFlags[0] |= Object::Sixteen;
			AttackId = SpiderAttack;
			if (PlayToEnd(PoseLevel, 0x6C))
			{
				// The spider lasts some seconds; its legs carry her body as its poses move.
				bSpider = true;
				SpiderFrames = static_cast<int32>(Parameters.Float(Parameter::SpiderSeconds) * 60.0);
				Body.Motion.ContactFlags |= Contact::MovesByPose;
				EndAction(0);
			}
			return;
		case 2:
			ObjectFlags[0] |= Object::Sixteen;
			if (PlayToEnd(PoseLevel, 0x6D))
			{
				// Some seconds before she may take it again.
				bSpider = false;
				SpiderFrames = static_cast<int32>(Parameters.Float(Parameter::SpiderWaitSeconds) * 60.0);
				Body.Motion.ContactFlags &= ~Contact::MovesByPose;
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FOdette::PoseAction()
	{
		constexpr uint32 Level = 1, PoseLevel = 2;
		switch (Sequence.Steps()[Level])
		{
		case 0:
		{
			// One of her two poses by an even draw.
			constexpr int32 Steps[] = {1, 2};
			constexpr int32 Weights[] = {0x7FFF, 0x7FFF};
			Sequence.SetStep(Level, static_cast<uint16>(Combat::WeightedPick(Random, Steps, Weights, 0xFFFE)));
			return;
		}
		case 1:
		case 2:
			if (PlayToEnd(PoseLevel, Sequence.Steps()[Level] == 1 ? 3 : 4))
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	bool FOdette::ShadowMoonSteps(uint32 Level, bool bMove)
	{
		const auto AfterImage = [this, Level]
		{
			RaiseAfterImage(Sequence.Ages()[Level], Parameters.Int(Parameter::MoonImageEvery),
				Parameters.Int(Parameter::MoonImageFrames), Parameters.Int(Parameter::MoonImageFade), AfterImageColour);
		};
		const auto SteppingBack = [this]
		{
			Drag = 0.0f;
			EaseSpeeds(Parameters.Float(Parameter::MoonSlowing), 0.0f);
			ObjectFlags[0] |= Object::NoPush | Object::Sixteen;
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x34);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			// Wound up, it is loosed: she stands, or steps back after.
			if (Sequence.Ages()[Level] > static_cast<uint32>(Parameters.Int(Parameter::MoonWindUp)))
			{
				Sequence.SetStep(Level, bMove ? 2 : 3);
			}
			return false;
		case 2:
		case 3:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x35);
			}
			AttackId = MoonAttack;
			if (ShotPointPosed())
			{
				// From where she stands, the way she faces.
				if (BoxCorner(ShotBox, 0))
				{
					LaunchShot(OdetteShot::ShadowMoon, Body.Motion.Position, {FacingX, 0.0f});
				}
				if (Sequence.Steps()[Level] == 2)
				{
					Sequence.SetStep(Level, 4);
					return false;
				}
			}
			return AnimationEnded();
		case 4:
			if (Sequence.Ages()[Level] > static_cast<uint32>(Parameters.Int(Parameter::MoonMoveWait)))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 5:
		{
			// Back from it, fading out among after-images (only at first) until she has slowed to half her speed.
			if (Sequence.OnEntry(Level, true))
			{
				VelocityX = -(Parameters.Float(Parameter::MoonSpeed) * FacingX);
			}
			SteppingBack();
			const uint32 Age = Sequence.Ages()[Level];
			if (FadeSprite(-32) && std::fabs(VelocityX) < Parameters.Float(Parameter::MoonSpeed) * 0.5f)
			{
				Sequence.NextStep(Level);
			}
			if (Age < 8)
			{
				AfterImage();
			}
			return false;
		}
		case 6:
			// Faded in again as her pose plays out.
			SteppingBack();
			if (FadeSprite(16) && AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			AfterImage();
			return false;
		case 7:
			if (PlayToEnd(Level + 1, 0x36))
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FOdette::SomersaultSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (PlayToEnd(Level + 1, 0x49))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			// Her scythe thrown the way she faces.
			if (Sequence.OnEntry(Level, true))
			{
				LaunchShot(OdetteShot::Scythe, Body.Motion.Position, {FacingX, 0.0f});
			}
			if (PlayToEnd(Level + 1, 0x4A))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			return PlayToEnd(Level + 1, 0x4B);
		default:
			return false;
		}
	}

	bool FOdette::AmbushSteps(uint32 Level)
	{
		const auto Unseen = [this]
		{
			Gravity = 0.0f;
			ObjectFlags[0] |= Object::NoPush | Object::Sixteen | Object::OwnMotion;
		};
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (MistOut(Level + 1, 60))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			// Under her target, rising.
			if (Sequence.OnEntry(Level, true))
			{
				if (EngagedTargetable())
				{
					Body.Motion.Position = Engaged->Body.Motion.Position;
				}
				SetAnimation(0x54);
				SetVelocity({0.0f, 0.0f});
			}
			Unseen();
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
		{
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x55);
			}
			Unseen();
			if (ShotPointPosed())
			{
				// Its legs from the six corners of its pose, each pair either way: the near ones latest.
				struct FLeg
				{
					int32 Kind;
					float Way;
					int32 Delay;
				};
				const FLeg Legs[] = {
					{OdetteShot::NearLeg, FacingX, 20},
					{OdetteShot::NearLeg, -FacingX, 20},
					{OdetteShot::MiddleLeg, FacingX, 10},
					{OdetteShot::MiddleLeg, -FacingX, 10},
					{OdetteShot::FarLeg, FacingX, 0},
					{OdetteShot::FarLeg, -FacingX, 0},
				};
				for (uint32 Occurrence = 0; Occurrence < 6; ++Occurrence)
				{
					if (const std::optional<std::array<float, 2>> Corner = BoxCorner(ShotBox, 0, Occurrence))
					{
						const FLeg& Leg = Legs[Occurrence];
						LaunchShot(Leg.Kind, *Corner, {Leg.Way, 0.0f}, Leg.Delay);
					}
				}
			}
			if (AnimationEnded())
			{
				Sequence.NextStep(Level);
			}
			return false;
		}
		case 3:
			return MistIn(Level + 1);
		default:
			return false;
		}
	}

	bool FOdette::SpiderRunSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (MistOut(Level + 1, 60))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			// Beyond her target, either side by a draw, facing it.
			if (Sequence.OnEntry(Level, true))
			{
				const float Side = Random.Next() % 100 < 50 ? -1.0f : 1.0f;
				FacingX = Side;
				if (EngagedTargetable())
				{
					Body.Motion.Position = {Engaged->Body.Motion.Position[0], Engaged->Body.Ground.Contact.Position[1]};
				}
				Body.Motion.Position[0] -= Ranges()[2] * Side;
				SetAnimation(0x5A);
				SetVelocity({0.0f, 0.0f});
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
		{
			// Running at it, its legs stamping up from about its feet every so often, drawn before it when near.
			const float Gain = Parameters.Float(Parameter::HideGain);
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x5B);
				VelocityX = Gain * FacingX;
			}
			Drag = 0.0f;
			VelocityX = FRefinedEnemy::Gain(VelocityX, Gain, Parameters.Float(Parameter::HideSpeed));
			const uint32 Every = static_cast<uint32>(Parameters.Int(Parameter::HideLegEvery));
			if (Sequence.Ages()[Level] % Every == 0)
			{
				if (std::optional<std::array<float, 2>> Corner = BoxCorner(ShotBox, 0))
				{
					const float Spread = Parameters.Float(Parameter::HideLegSpread);
					const float Ahead = Combat::RandomBetween(Random, 0.0f, Spread);
					(*Corner)[0] += Ahead * FacingX;
					(*Corner)[1] += Combat::RandomBetween(Random, -LegRise, LegRise);
					if (FRefinedShot* Leg = LaunchShot(OdetteShot::RunningLeg, *Corner, {FacingX, 0.0f}))
					{
						Leg->DrawLayer = Ahead <= Spread * 0.5f ? LegsBefore : LegsBehind;
					}
				}
			}
			if (Sequence.Ages()[Level] > static_cast<uint32>(Parameters.Int(Parameter::HideRunFrames)))
			{
				Sequence.NextStep(Level);
			}
			return false;
		}
		case 3:
			Drag = 0.0f;
			VelocityX = Ease(VelocityX, Parameters.Float(Parameter::HideSlowing), 0.0f);
			if (PlayToEnd(Level + 1, 0x5C))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 4:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
			}
			return MistIn(Level + 1);
		default:
			return false;
		}
	}

	void FOdette::BurstAction()
	{
		constexpr uint32 Level = 1;
		if (AttackSequence(1.0f, 0.0f, 0.5f, Level, 0x62, 99, 100, Parameters.Int(Parameter::BurstWindUp), -1, false))
		{
			EndAction(0);
		}
		if (const std::optional<std::array<float, 2>> Hand = ShotPoint())
		{
			// A flash at her hand, and the burst after a delay.
			if (FStageEffect* Flash = RaiseCommonEffect(BurstFlash))
			{
				Flash->Place = *Hand;
				Flash->Direction = {FacingX, 0.0f};
			}
			LaunchShot(OdetteShot::PhozonBurst, *Hand, {FacingX, 0.0f}, Parameters.Int(Parameter::BurstDelay));
		}
	}

	bool FOdette::SpiderDashSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x7B);
			}
			if (BodySprite.MainTrackTurnedBack())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.Ages()[Level] > static_cast<uint32>(Parameters.Int(Parameter::DashWait)))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 2:
			if (PlayToEnd(Level + 1, 0x7C))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 3:
			// The dash for its frames, trampling where its pose sets its feet down.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x7D);
				VelocityX = Parameters.Float(Parameter::DashSpeed) * FacingX;
			}
			Drag = 0.0f;
			AttackId = DashAttack;
			if (Sequence.Ages()[Level] <= static_cast<uint32>(Parameters.Int(Parameter::DashFrames)))
			{
				if (const std::optional<std::array<float, 2>> Foot = ShotPoint())
				{
					LaunchShot(OdetteShot::Trample, *Foot, {FacingX, 0.0f});
				}
				return false;
			}
			Sequence.NextStep(Level);
			return false;
		case 4:
			// Its stop, by the foot it ends on.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(InEventWindow(5, 6) ? 0x7E : 0x7F);
			}
			if (AnimationEnded())
			{
				SetVelocity({0.0f, 0.0f});
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	bool FOdette::SpiderHealSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(0x8B);
			}
			if (Sequence.Ages()[Level] >= 31)
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
		{
			// A share of her life back every so often; late in it, any blow makes her flinch.
			const uint32 Age = Sequence.Ages()[Level];
			if (Age != 0 && Age % static_cast<uint32>(Parameters.Int(Parameter::HealEvery)) == 0)
			{
				Heal(static_cast<int32>(Parameters.Float(Parameter::HealShare) * static_cast<float>(MostHitPoints())), true,
					false);
			}
			if (Age > static_cast<uint32>(Parameters.Int(Parameter::HealKnockedFrom)))
			{
				ObjectFlags[1] |= Object1::AlwaysFlinches;
			}
			if (Age > static_cast<uint32>(Parameters.Int(Parameter::HealFrames)))
			{
				Sequence.NextStep(Level);
			}
			return false;
		}
		case 2:
			return PlayToEnd(Level + 1, 0x8C);
		default:
			return false;
		}
	}

	bool FOdette::WalkStep(uint32 Level)
	{
		// Her spider walks at its own pace, trampling where its feet come down.
		if (bSpider)
		{
			PaceAnimation(Parameters.Float(Parameter::SpiderWalkPace));
			if (const std::optional<std::array<float, 2>> Foot = ShotPoint())
			{
				LaunchShot(OdetteShot::Trample, *Foot, {FacingX, 0.0f});
			}
		}
		return FRefinedEnemy::WalkStep(Level);
	}

	bool FOdette::DownPhases(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// Standing, she goes as mist elsewhere; her spider falls in its own pose.
			SetVelocity({0.0f, 0.0f});
			Sequence.SetStep(Level, bSpider ? 2 : 1);
			return false;
		case 1:
			return MistMove(Level + 1);
		case 2:
			ObjectFlags[0] |= Object::Sixteen;
			if (PlayToEnd(Level + 1, DownPose))
			{
				if (HitPoints != 0)
				{
					return true;
				}
				Request(ObjectAction::Death);
			}
			return false;
		default:
			return false;
		}
	}

	bool FOdette::GetUpStep(uint32 Level)
	{
		if (bSpider)
		{
			ObjectFlags[0] |= Object::Sixteen;
		}
		if (!FRefinedEnemy::GetUpStep(Level))
		{
			return false;
		}
		// Up again, her spider is gone for some seconds.
		if (bSpider)
		{
			bSpider = false;
			SpiderFrames = static_cast<int32>(Parameters.Float(Parameter::SpiderWaitSeconds) * 60.0);
			Body.Motion.ContactFlags &= ~Contact::MovesByPose;
		}
		return true;
	}

	bool FOdette::MistOut(uint32 Level, uint32 Frames)
	{
		ObjectFlags[0] |= Object::NoPush | Object::Sixteen;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			AttackId = MistAttack;
			if (AttackSequence(1.0f, 0.0f, 0.5f, Level + 1, 0x4F, 0x51, -1, -1, -1, false))
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			ObjectFlags[0] |= Object::OutOfSight;
			ObjectFlags[2] |= Object2::Hidden;
			return Sequence.Ages()[Level] > Frames;
		default:
			return false;
		}
	}

	bool FOdette::MistIn(uint32 Level)
	{
		if (Sequence.OnEntry(Level, true) && EngagedTargetable())
		{
			// On the floor under her, facing her target.
			Body.Motion.Position[1] = Body.Ground.Contact.Position[1];
			FacingX = SideOf(Body.Motion.Position[0], Engaged->Body.Motion.Position[0]);
		}
		ObjectFlags[0] |= Object::NoPush | Object::Sixteen;
		return PlayToEnd(Level + 1, 0x52);
	}

	bool FOdette::MistMove(uint32 Level)
	{
		ObjectFlags[0] |= Object::NoPush | Object::Sixteen;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.OnEntry(Level, true))
			{
				SetVelocity({0.0f, 0.0f});
				if (HitPoints == 0)
				{
					return true;
				}
				ChangeAnimation(DownPose);
			}
			if (CommandWindowOpen())
			{
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			if (Sequence.OnEntry(Level, true))
			{
				// A point either side of her target, between her middle and long ranges, on the floor there (where
				// she is, without a floor).
				Point = Body.Motion.Position;
				if (EngagedTargetable())
				{
					Point = Engaged->Body.Motion.Position;
				}
				const float Side = Random.Next() % 100 < 50 ? -1.0f : 1.0f;
				const std::array<float, 4> Reach = Ranges();
				const float X = Combat::RandomBetween(Random, Reach[2], Reach[3]) * Side + Point[0];
				const float Floor = FloorHeightAt({X, Point[1]});
				Point = Floor >= 100000.0f ? Body.Motion.Position : std::array<float, 2>{X, Floor};
			}
			return MistSteer(Level + 1, Point);
		default:
			return false;
		}
	}

	bool FOdette::MistSteer(uint32 Level, std::array<float, 2> Goal)
	{
		Drag = 0.0f;
		bool bDecelerate = true;
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// There, or against a wall.
			Sequence.OnEntry(Level, true);
			if (WithinReach(Goal, true) || (Body.Motion.ContactFlags & (Contact::WallLeft | Contact::WallRight)) != 0)
			{
				Sequence.NextStep(Level);
			}
			bDecelerate = false;
			break;
		case 1:
			if (std::sqrt(VelocityX * VelocityX + Body.Ground.VerticalVelocity * Body.Ground.VerticalVelocity)
				< Parameters.Float(Parameter::MoveSlowing))
			{
				Sequence.NextStep(Level);
			}
			break;
		case 2:
			// Come together again, turned to her target.
			if (Sequence.OnEntry(Level, true))
			{
				ChangeAnimation(0x19);
				SetVelocity({0.0f, 0.0f});
			}
			if (AnimationEnded())
			{
				if (EngagedTargetable() && NotFacing(Engaged))
				{
					FacingX = -FacingX;
				}
				return true;
			}
			break;
		default:
			break;
		}
		SteerToward(Goal,
			{Parameters.Float(Parameter::MistSpeed), Parameters.Float(Parameter::MistGain),
				Parameters.Float(Parameter::MistSlowing)},
			false, bDecelerate);
		return false;
	}

	bool FOdette::CastSpell(uint32 Level, int32 Spell)
	{
		if (Action() != OdetteAction::Summon)
		{
			return true;
		}
		const auto Frames = [this](std::size_t Name) { return static_cast<uint32>(Parameters.Int(Name)); };
		switch (Spell)
		{
		case 0:
			return CreepsRows();
		case 1:
			return SummonRow(Parameters.Int(Parameter::GeistCount), Parameters.Int(Parameter::GeistEvery),
				Parameters.Float(Parameter::GeistApart), GeistType);
		case 2:
			return SummonRow(Parameters.Int(Parameter::HauntCount), Parameters.Int(Parameter::HauntEvery),
				Parameters.Float(Parameter::HauntApart), HauntType);
		case 3:
			return SummonRow(Parameters.Int(Parameter::DogCount), Parameters.Int(Parameter::DogEvery),
				Parameters.Float(Parameter::DogApart), DogType);
		case 4:
			return SummonBullets(Level, Sequence.Ages()[Level] > Frames(Parameter::FishFrames),
				Parameters.Int(Parameter::FishEvery), FishZone, FishType);
		case 5:
			return SummonBullets(Level, Sequence.Ages()[Level] > Frames(Parameter::BirdFrames),
				Parameters.Int(Parameter::BirdEvery), BirdZone, BirdType);
		case 6:
			return SummonBullets(Level, Sequence.Ages()[Level] > Frames(Parameter::LadyFrames),
				Parameters.Int(Parameter::LadyEvery), LadyZone, LadyType);
		default:
			return true;
		}
	}

	bool FOdette::CreepsRows()
	{
		if (const std::optional<std::array<float, 2>> Hand = ShotPoint())
		{
			// Pairs of circles out either way along the floor under her, each pair further and later.
			const float X = (*Hand)[0], Floor = Body.Ground.Contact.Position[1];
			const float Apart = Parameters.Float(Parameter::CreepsApart);
			const int32 Every = Parameters.Int(Parameter::CreepsEvery);
			int32 Delay = 0;
			for (int32 Index = 1; Index <= Parameters.Int(Parameter::CreepsHalf); ++Index)
			{
				const float Across = Apart * static_cast<float>(Index);
				for (const float Way : {1.0f, -1.0f})
				{
					if (auto* Circle = static_cast<FOdetteSummonCircle*>(
							LaunchShot(OdetteShot::SummonCircle, {X + Way * Across, Floor}, {Way, 0.0f}, Delay)))
					{
						Circle->Summons(CreepsType, 0);
					}
				}
				Delay += Every;
			}
		}
		return AnimationEnded();
	}

	bool FOdette::SummonRow(int32 Count, int32 Every, float Apart, int32 SummonType)
	{
		if (const std::optional<std::array<float, 2>> Hand = ShotPoint())
		{
			// A row ahead of her along the floor under her, each further and later.
			const float X = (*Hand)[0], Floor = Body.Ground.Contact.Position[1];
			int32 Delay = 0;
			for (int32 Index = 1; Index <= Count; ++Index)
			{
				const float Across = static_cast<float>(Index) * FacingX * Apart;
				if (auto* Circle = static_cast<FOdetteSummonCircle*>(
						LaunchShot(OdetteShot::SummonCircle, {X + Across, Floor}, {FacingX, 0.0f}, Delay)))
				{
					Circle->Summons(SummonType, 0);
				}
				Delay += Every;
			}
		}
		return AnimationEnded();
	}

	bool FOdette::SummonBullets(uint32 Level, bool bEnded, int32 Every, int32 ZoneIndex, int32 SummonType)
	{
		AttackId = SummonAttack;
		if (Sequence.Ages()[Level] % static_cast<uint32>(Every) != 0)
		{
			return bEnded;
		}
		const std::optional<FStrikeBox> Area = PlacedZone(ZoneIndex);
		if (!Area)
		{
			return bEnded;
		}
		const std::optional<std::array<float, 2>> Start = BoxCorner(ShotBox, 0);
		if (!Start)
		{
			return bEnded;
		}
		// Toward a point within the zone, set off turned 45 to 90 degrees up or down from it by a draw.
		const std::array<float, 2> Goal = PointIn(*Area);
		std::array<float, 2> Way{Goal[0] - (*Start)[0], Goal[1] - (*Start)[1]};
		const bool bLower = Random.Next() % 100 < 50;
		const float Degrees =
			bLower ? Combat::RandomBetween(Random, -45.0f, -90.0f) : Combat::RandomBetween(Random, 45.0f, 90.0f);
		Simulation::TurnPoint(GameQuarterSine(), Degrees * 0.017453292f, Way[0], Way[1]);
		if (auto* Bullet = static_cast<FOdetteSummonBullet*>(LaunchShot(OdetteShot::SummonBullet, *Start, Way)))
		{
			Bullet->SendTo(Goal, SummonType, 0);
		}
		return bEnded;
	}

	bool FOdette::CounterStep(uint32 Level)
	{
		AttackId = CounterAttack();
		return AttackSequence(1.0f, 0.0f, 0.5f, Level, 10046, 10047, 10034, Parameters.Int(Parameter::CounterWindUp), -1,
			false);
	}
}
