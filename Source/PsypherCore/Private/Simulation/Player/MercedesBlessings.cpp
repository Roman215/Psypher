#include "Simulation/Player/Mercedes.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/MercedesParameters.h"
#include "Text/GameTables.h"

#include <algorithm>

namespace Psypher
{
	namespace Parameter = MercedesParameter;

	namespace
	{
		/** Her gathering pose on the ground before a blessing that is loosed from her crossbow. */
		constexpr int32 GatherGround = 0xCF;
		/** The blessing's pose (every character's request). */
		constexpr int32 BlessingPose = 20048;
	}

	bool FMercedes::CharacterAllowsSkill(int32 Skill) const
	{
		// On a shooting stage her lunarside shot, her unlimited ammo, her march and her finishing art are refused; her
		// pods' calls while both her pods are about.
		switch (Skill)
		{
		case MercedesSkill::LunarsideShot:
		case MercedesSkill::UnlimitedAmmo:
		case MercedesSkill::MandragoraMarch:
		case MercedesSkill::Brionac:
			return !OnShootingStage();
		case MercedesSkill::BansheeCall:
		case MercedesSkill::PixieCall:
			return Pods[0] == nullptr || Pods[1] == nullptr;
		default:
			return true;
		}
	}

	void FMercedes::Forget(const FRefinedObject& Gone)
	{
		FRefinedPlayer::Forget(Gone);
		for (FSpirit*& Spirit : Spirits)
		{
			if (Spirit == &Gone)
			{
				Spirit = nullptr;
			}
		}
		for (FPod*& Pod : Pods)
		{
			if (Pod == &Gone)
			{
				Pod = nullptr;
			}
		}
		// The list keeps its places: a gone one's is empty.
		std::replace(Quarry.begin(), Quarry.end(), const_cast<FRefinedObject*>(&Gone), static_cast<FRefinedObject*>(nullptr));
	}

	void FMercedes::UnlimitedAmmo()
	{
		const FLearnedSkill* Learned = Gauge.Find(UsedSkill);
		if (Learned == nullptr || Learned->Record == nullptr)
		{
			EndAction(0);
			return;
		}
		const FSkillRecord& Record = *Learned->Record;
		const uint16 Step = Sequence.Steps()[1];
		if (Step == 2)
		{
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		}
		if (Step == 1)
		{
			// Her pose, and a moment in, her blessing for its seconds.
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(Grounded() ? 0xCC : 0xCD);
			}
			if (static_cast<uint32>(Parameters.Int(Parameter::BlessingFrame)) < Sequence.Ages()[1])
			{
				MakeEffect(EffectKind::UnlimitedAmmo, 0, {static_cast<float>(Record.Values[0]),
					static_cast<float>(Record.Values[1]), static_cast<float>(Record.Values[2])});
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
			return;
		}
		if (Step == 0 && Cast(2, Record.Values[2]))
		{
			Sequence.SetStep(1, static_cast<uint16>(Step + 1));
		}
	}

	void FMercedes::MandragoraMarch()
	{
		const int32 Step = PoseBlessing(1, BlessingPose, true);
		if (Step == 3)
		{
			EndAction(0);
			return;
		}
		if (Step != 1)
		{
			return;
		}
		// The mandragoras about her not yet marching.
		if (Objects != nullptr)
		{
			QuarryCount = 0;
			Quarry.clear();
			for (FRefinedObject* Object : Objects->Objects())
			{
				if (Object != nullptr && Object->IsMandragora() && !Object->HasEffect(EffectKind::March))
				{
					Quarry.push_back(Object);
				}
			}
		}
		// Its shots fanned up from her crossbow, each of the first given a mandragora to home on.
		float Degrees = Parameters.Float(Parameter::MarchAngle);
		const float Step2 = Parameters.Float(Parameter::MarchStep);
		const int32 Count = static_cast<int32>(Parameters.Float(Parameter::MarchCount));
		for (int32 Index = 0; Index < Count; ++Index, Degrees += Step2)
		{
			const std::optional<std::array<float, 2>> Point = BoxCorner(CrossbowBox, CrossbowCorner);
			if (!Point)
			{
				continue;
			}
			const std::array<float, 2> Way = Simulation::TableWay(GameQuarterSine(), Degrees * 0.017453292f);
			FRefinedShot* Shot = LaunchShot(MercedesShot::MarchShot, *Point, {Way[0] * FacingX, Way[1]});
			if (Shot == nullptr)
			{
				continue;
			}
			const float Scale = Parameters.Float(Parameter::MarchScale);
			Shot->Rescale({Scale, Scale});
			const int32 Found = static_cast<int32>(Quarry.size());
			if (0 < Found && Index < Found)
			{
				static_cast<FMarchShot&>(*Shot).Aim(Quarry[static_cast<std::size_t>(Index % Found)],
					static_cast<int32>(Parameters.Float(Parameter::MarchWait)),
					static_cast<int32>(Parameters.Float(Parameter::MarchSteer)), Parameters.Float(Parameter::MarchTurn));
			}
		}
	}

	bool FMercedes::CallPod(int32 Kind)
	{
		const uint16 Step = Sequence.Steps()[1];
		if (Step == 1)
		{
			// Loosed up from her crossbow into the first of her two places free.
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xA4);
				PoseBody();
				AimSkill(-45.0f);
				const std::optional<std::array<float, 2>> Point = BoxCorner(CrossbowBox, CrossbowCorner);
				const int32 Slot = Pods[0] == nullptr ? 0 : (Pods[1] == nullptr ? 1 : -1);
				if (Point && 0 <= Slot)
				{
					if (FRefinedShot* Shot = LaunchShot(Kind, *Point, SkillWay()))
					{
						auto& Pod = static_cast<FPod&>(*Shot);
						Pod.Station(Slot, SkillValue());
						Pods[static_cast<std::size_t>(Slot)] = &Pod;
					}
				}
			}
			FinishSkill();
			return AnimationEnded();
		}
		if (Step == 0)
		{
			if (Sequence.OnEntry(1, true))
			{
				GatherPose(GatherGround);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
		}
		return false;
	}

	void FMercedes::SpiritCall()
	{
		const uint16 Step = Sequence.Steps()[1];
		if (Step == 1)
		{
			// Three spirits loosed up ahead, each trailing the one before (the first, her).
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xA5);
				PoseBody();
				AimSkill(45.0f);
				if (const std::optional<std::array<float, 2>> Point = BoxCorner(CrossbowBox, CrossbowCorner))
				{
					FRefinedObject* Leader = this;
					for (FSpirit*& Kept : Spirits)
					{
						if (FRefinedShot* Shot = LaunchShot(MercedesShot::Spirit, *Point, SkillWay()))
						{
							auto& Spirit = static_cast<FSpirit&>(*Shot);
							Spirit.Follow(*Leader);
							Kept = &Spirit;
							Leader = &Spirit;
						}
					}
				}
			}
			FinishSkill();
			if (AnimationEnded())
			{
				EndAction(0);
			}
			return;
		}
		if (Step == 0)
		{
			if (Sequence.OnEntry(1, true))
			{
				GatherPose(GatherGround);
			}
			if (AnimationEnded())
			{
				Sequence.SetStep(1, static_cast<uint16>(Step + 1));
			}
		}
	}

	void FMercedes::HelpersLoose(std::array<float, 2> Way)
	{
		for (FSpirit* Spirit : Spirits)
		{
			if (Spirit != nullptr)
			{
				Spirit->LooseBolt(Way);
			}
		}
		for (FPod* Pod : Pods)
		{
			if (Pod != nullptr)
			{
				Pod->Loose();
			}
		}
	}
}
