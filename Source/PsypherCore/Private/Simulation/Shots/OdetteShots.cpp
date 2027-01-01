#include "Simulation/Shots/OdetteShots.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/Geist.h"
#include "Simulation/Enemies/GeistLady.h"
#include "Simulation/Enemies/Ghoul.h"
#include "Simulation/Enemies/Haunt.h"
#include "Simulation/Enemies/Odette.h"
#include "Simulation/Enemies/OdetteParameters.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/RefinedSpriteEvents.h"
#include "Text/GameTables.h"

#include <cmath>

namespace Psypher
{
	namespace
	{
		namespace Parameter = OdetteParameter;

		/** Her shots' points, and the scythe's blades' boxes: the corners of kind-3 boxes. */
		constexpr uint32 ShotBox = 3;
		/** The layers her scythe and hands are drawn in, and her shadow moon. */
		constexpr int32 ScytheLayer = 2, HandLayer = 2, MoonLayer = 1;
		/** The moon's second sprite is drawn this far over it. */
		constexpr int32 MoonOverPriority = 4;
		/** The circles' poses: of the flying summons (drawn in layer 3, rank 2), and of those on the ground (layer 1). */
		constexpr int32 RaisedCircle = 0x46, GroundCircle = 0x30;
		/** The geist ladies rise this far below their circle's point. */
		constexpr float LadyDrop = 100.0f;
		/** The hands' glows as they rise: the soul bullets' and the poison's; the burst's flash. */
		constexpr int32 SoulGlow = 0x77, PoisonGlow = 0x67, BurstFlash = 0x19E;
		/** The hand's soul bullets leave this far out from its point. */
		constexpr float SoulOut = 30.0f;
		/** Its poison clouds drift either way, up or down by at most this much. */
		constexpr float CloudTilt = 0.3f;
		/** The phozon burst's flight among the common effects. */
		constexpr int32 BurstFlight = 0x208;
	}

	FOdetteScythe::FOdetteScythe(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, InLook, Place, Direction, InDelay)
	{
		DrawLayer = ScytheLayer;
	}

	void FOdetteScythe::Forget(const FRefinedObject& Gone)
	{
		FRefinedShot::Forget(Gone);
		for (FRefinedShot*& Blade : Blades)
		{
			if (Blade == &Gone)
			{
				Blade = nullptr;
			}
		}
	}

	bool FOdetteScythe::FlightEnds(uint32)
	{
		for (uint32 Index = 0; Index < Blades.size(); ++Index)
		{
			FRefinedShot*& Blade = Blades[Index];
			std::array<float, 2> Way = this->Way(), Start = Body.Motion.Position;
			if (!AimAlongBox(ShotBox, 0, 3, Way, Start, Index))
			{
				if (Blade != nullptr)
				{
					Blade->EndTask();
				}
				continue;
			}
			if (Blade == nullptr)
			{
				Blade = LaunchShot(OdetteShot::ScytheBlade, Start, Way);
				if (Blade == nullptr)
				{
					continue;
				}
			}
			Blade->Body.Motion.Position = Start;
			Blade->HeadAlong(Way);
		}
		return false;
	}

	void FOdetteScythe::VanishStep()
	{
		if (Sequence.OnEntry(0))
		{
			for (FRefinedShot* Blade : Blades)
			{
				if (Blade != nullptr)
				{
					Blade->EndTask();
				}
			}
		}
		FRefinedShot::VanishStep();
	}

	void FOdetteScythe::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != OdetteShot::ScytheBlade)
		{
			return;
		}
		Look = FShotLook{};
		Look.Animations = &Animations;
		Look.Poses[3] = 0x4D;
	}

	FOdetteShadowMoon::FOdetteShadowMoon(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, InLook, Place, Direction, InDelay)
	{
		// Part of the stage: what stands on it is carried.
		bSuppliesStageCollision = true;
		DrawLayer = MoonLayer;
		SetSpriteCount(2);
	}

	void FOdetteShadowMoon::AnimationSet()
	{
		Simulation::FSprite& Over = *SpriteAt(1);
		const int32 Animation = BodySprite.Animation + 1;
		if (Over.Animation != Animation)
		{
			SetRefinedSpritePose(Over, Animation, 0.0f, &ExtraEvents[0]);
		}
		Over.Priority = MoonOverPriority;
	}

	void FOdetteShadowMoon::SyncSprites()
	{
		Simulation::FSprite& Over = *SpriteAt(1);
		Over.Flags |= Simulation::SpriteFlags::OffsetPriority;
		CopySpriteState(Over, BodySprite, SpritePart::All & ~SpritePart::Layer);
	}

	void FOdetteSummonCircle::Summons(int32 Type, int32 OfVariant)
	{
		SummonType = Type;
		SummonVariant = OfVariant;
		// Haunts' circles the largest, geists' and geist ladies' larger; the flying summons' raised.
		int32 Circle = GroundCircle;
		float Scale = 1.0f;
		switch (Type)
		{
		case FHaunt::Type:
			Scale = 1.5f;
			break;
		case FGeist::Type:
			Scale = 1.3f;
			break;
		case FGeistLady::Type:
			Scale = 1.3f;
			Circle = RaisedCircle;
			Offset[1] = LadyDrop;
			break;
		case FGhoul::FishType:
		case FGhoul::BirdType:
			Circle = RaisedCircle;
			break;
		default:
			break;
		}
		SetLookPose(10003, Circle);
		SetLookPose(10008, Circle + 1);
		Rescale({Scale, Scale});
	}

	void FOdetteSummonCircle::Forget(const FRefinedObject& Gone)
	{
		FRefinedShot::Forget(Gone);
		if (Made == &Gone)
		{
			Made = nullptr;
		}
	}

	bool FOdetteSummonCircle::FlightEnds(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (ShotPointPosed())
			{
				if (const std::optional<std::array<float, 2>> Corner = BoxCorner(ShotBox, 0))
				{
					const float Across = Way()[0];
					Made = Objects != nullptr
						? Objects->MakeActor(SummonType, SummonVariant, *this,
							  {Across * Offset[0] + (*Corner)[0], Offset[1] + (*Corner)[1]}, Across)
						: nullptr;
				}
				Sequence.NextStep(Level);
			}
			return false;
		case 1:
			return Made == nullptr || 1 < Made->Action();
		default:
			return false;
		}
	}

	void FOdetteSummonCircle::AnimationSet()
	{
		const int32 Animation = BodySprite.Animation;
		if (static_cast<uint32>(Animation - RaisedCircle) < 2)
		{
			DrawLayer = 3;
			DrawRank = 2;
		}
		else if (static_cast<uint32>(Animation - GroundCircle) < 2)
		{
			DrawLayer = 1;
		}
	}

	void FOdetteSummonBullet::SendTo(std::array<float, 2> Point, int32 Type, int32 OfVariant)
	{
		Homing.Point = Point;
		Homing.Target = nullptr;
		SummonType = Type;
		SummonVariant = OfVariant;
	}

	void FOdetteSummonBullet::OpenCircle()
	{
		// Facing as Odette faces (the way it heads, without her).
		const float Across = Owner() != nullptr ? Owner()->Facing() : Way()[0];
		if (auto* Circle = static_cast<FOdetteSummonCircle*>(
				LaunchShot(OdetteShot::SummonCircle, Body.Motion.Position, {Across, 0.0f})))
		{
			Circle->Summons(SummonType, SummonVariant);
		}
		EndTask();
	}

	void FOdetteSummonBullet::OnStruck()
	{
		OpenCircle();
	}

	void FOdetteSummonBullet::OnGrounded()
	{
		OpenCircle();
	}

	void FOdetteSummonBullet::OnLanding()
	{
		OpenCircle();
	}

	void FOdetteSummonBullet::VanishStep()
	{
		if (Sequence.OnEntry(0))
		{
			OpenCircle();
		}
		FRefinedShot::VanishStep();
	}

	void FOdetteSummonBullet::DressShot(int32 Kind, FShotLook& Look)
	{
		if (Kind != OdetteShot::SummonCircle)
		{
			return;
		}
		Look = FShotLook{};
		Look.Animations = &Animations;
	}

	FOdetteBoneHand::FOdetteBoneHand(int32 Kind, FRefinedObject& InOwner, const FShotLook& InLook,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 InDelay)
		: FRefinedShot(Kind, InOwner, InLook, Place, Direction, InDelay)
	{
		DrawLayer = HandLayer;
	}

	bool FOdetteBoneHand::FlightEnds(uint32 Level)
	{
		switch (Kind())
		{
		case OdetteShot::SoulHand:
			SoulSteps(Level);
			return false;
		case OdetteShot::PoisonHand:
			PoisonSteps(Level);
			return false;
		case OdetteShot::BurstHand:
			BurstSteps(Level);
			return false;
		default:
			return true;
		}
	}

	void FOdetteBoneHand::SoulSteps(uint32 Level)
	{
		if (Sequence.OnEntry(Level, true))
		{
			if (FStageEffect* Glow = RaiseCommonEffect(SoulGlow))
			{
				Glow->AttachAtCorner(*this, ShotBox, 0, true, Action());
			}
		}
		const uint32 Age = Sequence.Ages()[Level];
		if (Age < static_cast<uint32>(Parameters.Int(Parameter::HandSoulFrom))
			|| Age % static_cast<uint32>(Parameters.Int(Parameter::HandSoulEvery)) != 0)
		{
			return;
		}
		const std::optional<std::array<float, 2>> Point = BoxCorner(ShotBox, 0);
		if (!Point)
		{
			return;
		}
		// Out from its point, any way round by a draw.
		std::array<float, 2> Way{FacingX, 0.0f};
		const float Degrees = Combat::RandomBetween(Random, 0.0f, 360.0f);
		Simulation::TurnPoint(GameQuarterSine(), Degrees * 0.017453292f, Way[0], Way[1]);
		const float Length = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
		std::array<float, 2> Out{};
		if (1.1920929e-07f <= Length)
		{
			const float Reach = SoulOut / Length;
			Out = {Reach * Way[0], Reach * Way[1]};
		}
		LaunchShot(OdetteShot::HandSoulBullet, {Out[0] + (*Point)[0], Out[1] + (*Point)[1]}, Way);
	}

	void FOdetteBoneHand::PoisonSteps(uint32 Level)
	{
		if (Sequence.OnEntry(Level, true))
		{
			if (FStageEffect* Glow = RaiseCommonEffect(PoisonGlow))
			{
				Glow->AttachAtCorner(*this, ShotBox, 0, true, Action());
			}
		}
		const uint32 Age = Sequence.Ages()[Level];
		if (Age < static_cast<uint32>(Parameters.Int(Parameter::HandCloudFrom))
			|| Age % static_cast<uint32>(Parameters.Int(Parameter::HandCloudEvery)) != 0)
		{
			return;
		}
		if (const std::optional<std::array<float, 2>> Point = BoxCorner(ShotBox, 0))
		{
			// A cloud either way, each tilted by a draw.
			LaunchShot(OdetteShot::PoisonCloud, *Point, {-1.0f, Combat::RandomBetween(Random, -CloudTilt, CloudTilt)});
			LaunchShot(OdetteShot::PoisonCloud, *Point, {1.0f, Combat::RandomBetween(Random, -CloudTilt, CloudTilt)});
		}
	}

	void FOdetteBoneHand::BurstSteps(uint32 Level)
	{
		switch (Sequence.Steps()[Level])
		{
		case 0:
			if (Sequence.Ages()[Level] > static_cast<uint32>(Parameters.Int(Parameter::HandBurstFrom)))
			{
				Sequence.NextStep(Level);
			}
			return;
		case 1:
			if (!Sequence.OnEntry(Level, true))
			{
				return;
			}
			if (const std::optional<std::array<float, 2>> Point = BoxCorner(ShotBox, 0))
			{
				// A flash at its point, and the burst after a delay.
				if (FStageEffect* Flash = RaiseCommonEffect(BurstFlash))
				{
					Flash->Place = *Point;
					Flash->Direction = {FacingX, 0.0f};
				}
				LaunchShot(OdetteShot::HandBurst, *Point, {FacingX, 0.0f}, Parameters.Int(Parameter::HandBurstDelay));
			}
			return;
		default:
			return;
		}
	}

	void FOdetteBoneHand::DressShot(int32 Kind, FShotLook& Look)
	{
		Look = FShotLook{};
		Look.Animations = Objects != nullptr ? Objects->EffectAnimations() : nullptr;
		float Scale = 1.0f;
		switch (Kind)
		{
		case OdetteShot::HandBurst:
			Look.Poses[3] = BurstFlight;
			Scale = Parameters.Float(Parameter::HandBurstScale);
			break;
		case OdetteShot::PoisonCloud:
			Look.Poses[3] = 0x75;
			Look.Poses[4] = 0x76;
			Look.Poses[6] = 0x76;
			Look.Poses[7] = 0x76;
			Look.Gravity = 0.07f;
			Scale = Parameters.Float(Parameter::HandCloudScale);
			break;
		case OdetteShot::HandSoulBullet:
			// Each of its poses one of two, by a draw.
			Look.Poses[2] = static_cast<int32>(Random.Next() & 1u) | 0x78;
			Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) | 0x7A;
			Look.Poses[4] = static_cast<int32>(Random.Next() & 1u) | 0x7C;
			Look.Poses[6] = static_cast<int32>(Random.Next() & 1u) | 0x7C;
			Look.Poses[7] = static_cast<int32>(Random.Next() & 1u) | 0x7C;
			Scale = Parameters.Float(Parameter::HandSoulScale);
			break;
		default:
			return;
		}
		Look.Scale = std::array<float, 2>{Scale, Scale};
	}
}
