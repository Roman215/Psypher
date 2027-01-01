#include "Simulation/Player/Gwendolyn.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Simulation/Shots/GwendolynShots.h"
#include "PlayerFlags.h"

#include <algorithm>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;

	namespace
	{
		namespace Parameter
		{
			constexpr std::size_t HighThrustSpeedY = 551, HighThrustFrames = 552, PainFeatherSpeedX = 557,
				PainFeatherSpeedY = 558, PainFeatherLockedSpeedY = 559, PainFeatherLockFrames = 560,
				PainFeatherLockLeaps = 561, PainFeatherSteer = 562, PainFeatherSpeedLimit = 563, SmashScale = 586,
				CometFireX = 588, CometFireY = 589, CometDegreesLeast = 590, CometDegreesMost = 591,
				IceBlitzDistance = 592, IceBlitzSpread = 593, IceBlitzInterval = 595, IceBlitzFirstDegrees = 596,
				IceBlitzStop = 597, IceBlitzTurn = 598, IceBlitzUpperFrames = 599, IceWaveDelay = 630,
				IceWaveInterval = 631, IceWaveSpacing = 632, IceWaveCount = 633, FrozenSpearScale = 634,
				PainFeatherFrames = 635;
		}

		/** Her skills by number whose records her spells read. */
		namespace GwendolynSkill
		{
			constexpr int32 FrozenSpear = 0xC, ViewFrost = 0xD, PainFeather = 0xE;
		}

		/** The cast's requests: its wind-up, its release. */
		constexpr int32 WindUpPose = 20049, ReleasePose = 20050;
		/** The step a cast reports the frame its spell is loosed, and the frame it ends. */
		constexpr int32 Loosed = 3, CastEnded = 6;
		constexpr uint32 LaunchEvent = 1u << 5;
		constexpr int32 PainFeatherSound = 110174;
		constexpr uint32 RunsThroughPauseFlag = 1u << 6;
		constexpr uint32 InSkill = 1u << 14;
		/** The ice wave's waves stop at a floor this far from the last one's; they start a little smaller each way and
		 * grow with each. */
		constexpr float WaveStep = 320.0f, WaveScale = 0.75f, WaveGrowth = 0.1f;
		/** The most feathers she keeps; an older one, let go, ends this soon. */
		constexpr std::size_t MostFeathers = 16;
		constexpr int32 FeatherLetGo = 10;
	}

	void FGwendolyn::HighThrust()
	{
		ObjectFlags[0] |= Object::OwnMotion;
		ObjectFlags[1] |= InSkill;
		const uint16 Step = Sequence.Steps()[1];
		const int32 Air = Grounded() ? 0 : 2;
		switch (Step)
		{
		case 0:
			// It gathers until the body's launch.
			ActionFlags |= Action::Quiet;
			SetAttack(0x297);
			Gravity = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xC9 + Air);
			}
			if ((BodyEvents.Flags & LaunchEvent) != 0)
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
				return;
			}
			ObjectFlags[1] |= RunsThroughPauseFlag;
			ObjectFlags[0] |= Object::TwentyFour;
			return;
		case 1:
			// She rises in its strike, which stays with her while she does.
			ActionFlags |= Action::Quiet;
			Gravity = 0.0f;
			SetAttack(0x297);
			ObjectFlags[0] |= Object::NoPush;
			if (Sequence.OnEntry(1, true))
			{
				VelocityX = 0.0f;
				Body.Ground.VerticalVelocity = Parameters.Float(Parameter::HighThrustSpeedY);
				if (FRefinedShot* Shot = LaunchShot(GwendolynShot::HighThrust, Body.Motion.Position, {FacingX, 0.0f}))
				{
					Shot->TieTo(*this, Action(), Sequence.Steps()[1]);
				}
			}
			else
			{
				DampSpeed(0.9f, 0.0f);
			}
			if (static_cast<uint32>(static_cast<int32>(Parameters.Float(Parameter::HighThrustFrames)))
				<= Sequence.Ages()[1])
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			return;
		case 2:
			SetAttack(0x2A1);
			Gravity = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xCA + Air);
			}
			if (0x22 < Sequence.Ages()[1])
			{
				ChainFromSkill();
			}
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		default:
			return;
		}
	}

	void FGwendolyn::IceBlitz()
	{
		ActionFlags |= Action::Quiet;
		const int32 Step = CastSpell(1, 0x1E, WindUpPose, ReleasePose, -1, -1);
		if (Step == CastEnded)
		{
			EndAction(0);
			return;
		}
		if (Step != Loosed)
		{
			return;
		}
		// The enemies the ice may home on, any of them wherever they are.
		std::vector<FRefinedObject*> Targets;
		if (Objects != nullptr)
		{
			FActorQuery Query;
			Query.Source = this;
			Query.Facing = EQueryFacing::Either;
			Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
				| FActorQuery::Attached | FActorQuery::Status3;
			Objects->Query(Query, &Targets);
		}
		// A fan of ice about her, each a little later than the last, each homing on an enemy drawn for it.
		const std::array<float, 2> Centre = DamageCentre();
		const FSkillRecord* Record = AbilityRecord(UsedSkill);
		const int32 Count = Record != nullptr ? Record->Values[0] : 0;
		const float Interval = Parameters.Float(Parameter::IceBlitzInterval);
		const float Stop = Parameters.Float(Parameter::IceBlitzStop);
		const float Spread = Parameters.Float(Parameter::IceBlitzSpread);
		float Degrees = Parameters.Float(Parameter::IceBlitzFirstDegrees) + static_cast<float>(Count - 1) * Spread * -0.5f;
		for (int32 Index = 0; Index < Count; ++Index, Degrees += Spread)
		{
			const std::array<float, 2> Way = WayAhead(Degrees);
			const float Distance = Parameters.Float(Parameter::IceBlitzDistance);
			const std::array<float, 2> Place{Distance * Way[0] + Centre[0], Distance * Way[1] + Centre[1]};
			auto* Ice = static_cast<FIceBlitzShot*>(LaunchShot(GwendolynShot::IceBlitz, Place, Way,
				Index * static_cast<int32>(Interval)));
			if (Ice == nullptr)
			{
				continue;
			}
			// Her dressing gives it the frames it turns the long way round.
			Ice->SetUpperFrames(Parameters.Int(Parameter::IceBlitzUpperFrames));
			if (!Targets.empty())
			{
				FRefinedObject* Target = Targets[Random.Next() % static_cast<uint32>(Targets.size())];
				Ice->Aim(Target, static_cast<int32>(Stop), Parameters.Float(Parameter::IceBlitzTurn));
			}
		}
	}

	void FGwendolyn::IceWave()
	{
		ActionFlags |= Action::Quiet;
		const int32 Step = CastSpell(1, 5, -1, 0xD0, -1, -1);
		if (Step == CastEnded)
		{
			EndAction(0);
			return;
		}
		if (Step != Loosed)
		{
			return;
		}
		const std::array<float, 2> Place = Body.Motion.Position;
		if (Objects != nullptr)
		{
			Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 2);
		}
		const int32 Count = Parameters.Int(Parameter::IceWaveCount);
		if (Count < 2)
		{
			LaunchGroundShot(GwendolynShot::IceWave, Place, {FacingX, 0.0f}, 0, 1.0f, 100000.0f, WaveStep);
			return;
		}
		// A row of waves either way along the ground, each further and later.
		const int32 Delay = Parameters.Int(Parameter::IceWaveDelay);
		const int32 Interval = Parameters.Int(Parameter::IceWaveInterval);
		const float Spacing = static_cast<float>(Parameters.Int(Parameter::IceWaveSpacing)) * FacingX;
		LaunchGroundRow(GwendolynShot::IceWave, Place, Spacing, WaveStep, WaveScale, WaveGrowth, Count, Delay, Interval,
			1);
		LaunchGroundRow(GwendolynShot::IceWave, Place, -Spacing, WaveStep, WaveScale, WaveGrowth, Count, Delay,
			Interval, 1);
	}

	void FGwendolyn::Burst()
	{
		const int32 Step = CastSpell(1, 0x1E, WindUpPose, ReleasePose, -1, -1);
		if (Step == CastEnded)
		{
			EndAction(0);
			return;
		}
		if (Step == Loosed)
		{
			const auto& Place = Body.Motion.Position;
			LaunchShot(GwendolynShot::Burst, {Place[0] + 0.0f, Place[1] - 50.0f}, {FacingX, 0.0f});
		}
	}

	void FGwendolyn::Smash()
	{
		ObjectFlags[0] |= Object::OwnMotion | Object::Sixteen;
		ObjectFlags[1] |= InSkill;
		SetAttack(0x2C9);
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			SetAnimation(0xD0);
		}
		// Seventy frames in, the smash lands and shakes the stage.
		if (Sequence.Ages()[1] == 0x46)
		{
			LaunchShot(GwendolynShot::Smash, Body.Motion.Position, {FacingX, 0.0f});
			if (Objects != nullptr)
			{
				Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Vertical, 2);
			}
		}
		if (AnimationEnded())
		{
			EndAction(0);
		}
	}

	void FGwendolyn::CometSpear()
	{
		ActionFlags |= Action::Quiet;
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			// Its spears, one every 20 frames after three seconds, each above her at its own angle.
			SetAnimation(0xD3);
			const FSkillRecord* Record = AbilityRecord(0xB);
			const int32 Count = Record != nullptr ? Record->Values[0] : 10;
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const auto& Place = Body.Motion.Position;
				const std::array<float, 2> Start{Parameters.Float(Parameter::CometFireX) + Place[0],
					Parameters.Float(Parameter::CometFireY) + Place[1]};
				const float Degrees = Combat::RandomBetween(Random, Parameters.Float(Parameter::CometDegreesLeast),
					Parameters.Float(Parameter::CometDegreesMost));
				LaunchShot(GwendolynShot::CometSpear, Start, WayAhead(Degrees), Index * 0x14 + 0xB4);
			}
		}
		if (AnimationEnded())
		{
			EndAction(0);
		}
	}

	void FGwendolyn::FrozenSpear()
	{
		ActionFlags |= Action::Quiet;
		const FSkillRecord* Record = AbilityRecord(GwendolynSkill::FrozenSpear);
		const int32 LeastHold = Record != nullptr ? Record->Values[0] : 0x78;
		const int32 Step = CastSpell(1, -1, WindUpPose, ReleasePose, -1, LeastHold);
		if (Step == CastEnded)
		{
			EndAction(0);
			return;
		}
		if (Step == Loosed)
		{
			const auto& Place = Body.Motion.Position;
			LaunchShot(GwendolynShot::FrozenSpear, {Place[0] + 50.0f, Place[1] - 50.0f}, {FacingX, 0.0f});
		}
	}

	void FGwendolyn::ViewFrost()
	{
		ActionFlags |= Action::Quiet;
		const int32 Step = CastSpell(1, 0x5A, WindUpPose, ReleasePose, -1, -1);
		if (Step == CastEnded)
		{
			EndAction(0);
			return;
		}
		if (Step == Loosed)
		{
			const auto& Place = Body.Motion.Position;
			LaunchShot(GwendolynShot::ViewFrost, {Place[0] + 50.0f, Place[1] - 50.0f}, {FacingX, 0.0f});
		}
	}

	void FGwendolyn::PainFeather()
	{
		ActionFlags |= Action::Quiet;
		ObjectFlags[0] |= Object::OwnMotion | Object::Rising | Object::Sixteen;
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			// A leap back and up (a weaker one while its lock lasts), and its blessing.
			SetAnimation(0x3F);
			VelocityX = Parameters.Float(Parameter::PainFeatherSpeedX) * FacingX;
			Body.Ground.VerticalVelocity = Parameters.Float(PainFeatherLock < 1 ? Parameter::PainFeatherSpeedY
				: Parameter::PainFeatherLockedSpeedY);
			MakeEffect(EffectKind::PainFeather, Parameters.Int(Parameter::PainFeatherFrames));
			PlaySound(PainFeatherSound);
			++PainFeatherLeaps;
			if (static_cast<int32>(Parameters.Float(Parameter::PainFeatherLockLeaps)) <= PainFeatherLeaps)
			{
				PainFeatherLock = static_cast<int32>(Parameters.Float(Parameter::PainFeatherLockFrames));
			}
		}
		// After ten frames the stick steers her, her speed across held to a limit.
		if (10 < Sequence.Ages()[1])
		{
			VelocityX = Parameters.Float(Parameter::PainFeatherSteer) * HeldDirection(0.0f) + VelocityX;
		}
		VelocityX = ClampMagnitude(VelocityX, Parameters.Float(Parameter::PainFeatherSpeedLimit));
		if (AnimationEnded())
		{
			EndAction(0);
		}
	}

	void FGwendolyn::Ward()
	{
		ActionFlags |= Action::Quiet;
		Bless(1, EffectKind::Ward);
	}

	void FGwendolyn::NeedleBarrage()
	{
		SetAttack(0x260);
		VelocityX = FacingX;
		Body.Ground.VerticalVelocity = 0.0f;
		// Two frames in four a needle, swept down an arc ahead of her and starting a quarter turn back every ten.
		if ((Sequence.Ages()[1] & 2u) == 0)
		{
			const float Degrees = static_cast<float>(NeedlesLoosed * -9 + (NeedlesLoosed / 10) * 90 + 30);
			const std::array<float, 2> Way = WayAhead(Degrees);
			const auto& Place = Body.Motion.Position;
			LaunchShot(GwendolynShot::Needle, {Place[0] + 50.0f + Way[0] * 100.0f, Place[1] - 100.0f + Way[1] * 100.0f},
				Way);
			++NeedlesLoosed;
		}
		if (0x1D < NeedlesLoosed)
		{
			Sequence.SetStep(1, static_cast<uint16>(Sequence.Steps()[1] + 1));
		}
	}

	void FGwendolyn::GwendolynLogicPass()
	{
		// The feathers that have gone are forgotten; past sixteen, the oldest are let go to end soon.
		std::erase(Feathers, nullptr);
		while (MostFeathers <= Feathers.size())
		{
			Feathers.front()->ExpireIn(FeatherLetGo);
			Feathers.erase(Feathers.begin());
		}
		if (0 < PainFeatherLock)
		{
			--PainFeatherLock;
		}
		if (Action() != PlayerAction::Skill && Grounded())
		{
			PainFeatherLeaps = 0;
		}
	}

	void FGwendolyn::DropFeathers()
	{
		// None fall while the stage is paused or in her finishing art, nor from a frog.
		if ((Objects != nullptr && Objects->Paused()) || HoldsForArt() || bFrogForm)
		{
			return;
		}
		if (FAttachedEffect* Blessing = FindEffect(EffectKind::PainFeather); Blessing != nullptr && FeatherWait < 1)
		{
			// A feather, then the wait before the next: the skill's own, longer as the blessing wears off.
			LooseFeather();
			const FSkillRecord* Record = AbilityRecord(GwendolynSkill::PainFeather);
			const float Frames = static_cast<float>(Parameters.Int(Parameter::PainFeatherFrames));
			FeatherWait = Record == nullptr ? 5
				: static_cast<int32>((1.0f - Blessing->Time() / Frames) * 10.0f + static_cast<float>(Record->Values[0]));
		}
		if (0 < FeatherWait)
		{
			--FeatherWait;
		}
	}

	void FGwendolyn::LooseFeather()
	{
		constexpr float Behind = 135.0f;
		FRefinedShot* Feather = LaunchShot(GwendolynShot::Feather, DamageCentre(), WayAhead(Behind));
		if (Feather != nullptr)
		{
			Feathers.push_back(Feather);
		}
	}

	bool FGwendolyn::DressSpellShot(int32 Kind, FShotLook& Look)
	{
		// Most wear the common effects' ice: one of two looks, each with its flight, its strike and its landing.
		const auto Ice = [this, &Look]
		{
			const int32 Pick = static_cast<int32>(Random.Next() & 1u);
			Look.Poses[2] = 0x53 + Pick;
			Look.Poses[3] = 0x55 + Pick;
			Look.Poses[4] = Look.Poses[6] = Look.Poses[7] = 0x57 + Pick;
		};
		switch (Kind)
		{
		case GwendolynShot::IceWave:
			Look.Poses[3] = 0xB6 + static_cast<int32>(Random.Next() % 3u);
			return true;
		case GwendolynShot::IceBlitz:
			Ice();
			Look.Homing.Turn = 5.0f;
			return true;
		case GwendolynShot::FrozenSpear:
		{
			// Larger the longer its cast was held, up to the skill's share; three times as long as it is tall.
			Ice();
			if (const FSkillRecord* Record = AbilityRecord(GwendolynSkill::FrozenSpear))
			{
				const float Least = Parameters.Float(Parameter::FrozenSpearScale);
				const float Share = std::min(1.0f, static_cast<float>(CastHeld) / static_cast<float>(Record->Values[0]));
				const float Scale = Least + Share * (static_cast<float>(Record->Values[1]) * 0.01f - Least);
				Look.Scale = std::array<float, 2>{Scale * 3.0f, Scale};
			}
			return true;
		}
		case GwendolynShot::ViewFrost:
			// It lasts the skill's seconds.
			Look.Poses[3] = 0x210;
			if (const FSkillRecord* Record = AbilityRecord(GwendolynSkill::ViewFrost))
			{
				Look.Frames = static_cast<int32>(static_cast<float>(Record->Values[0]) * 60.0f);
				Look.bReversed = true;
			}
			return true;
		case GwendolynShot::Needle:
			Look.Poses[2] = 0x85;
			Look.Poses[3] = 0x86;
			Look.Poses[4] = 0x87;
			Look.Poses[6] = Look.Poses[7] = 0x85;
			return true;
		case GwendolynShot::Burst:
			Look.Poses[3] = 0x208;
			Look.Scale = std::array<float, 2>{2.0f, 2.0f};
			return true;
		case GwendolynShot::Smash:
		{
			Look.Poses[3] = 0x33 + static_cast<int32>(Random.Next() & 1u);
			const float Scale = Parameters.Float(Parameter::SmashScale);
			Look.Scale = std::array<float, 2>{Scale, Scale};
			return true;
		}
		case GwendolynShot::CometSpear:
			// Her own body's spears.
			Look.Animations = &Animations;
			Look.Poses[3] = 0xFD;
			Look.Poses[4] = Look.Poses[6] = Look.Poses[7] = 0xFE;
			return true;
		case GwendolynShot::Feather:
			Look.Animations = &Animations;
			Look.Poses[3] = 0x100;
			Look.Poses[4] = Look.Poses[6] = Look.Poses[7] = 0x101;
			Look.Gravity = 0.01f;
			return true;
		case GwendolynShot::HighThrust:
			Look.Poses[3] = 0x20;
			return true;
		default:
			return false;
		}
	}
}
