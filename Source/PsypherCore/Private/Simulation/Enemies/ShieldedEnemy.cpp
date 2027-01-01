#include "Simulation/Enemies/ShieldedEnemy.h"

#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Objects/ObjectFlags.h"

#include <utility>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** ENEMY.GHOSTSTARTOFFTIME: the frames a broken shield rests before it may be raised again. */
		constexpr std::size_t ShieldRestFrames = 0x9D1;
	}

	void FShieldedEnemy::RestShield()
	{
		ShieldRest = static_cast<int32>(Parameters.Float(ShieldRestFrames));
	}

	void FShieldedEnemy::ShieldBroken()
	{
		RestShield();
		bShieldRaised = false;
	}

	void FShieldedEnemy::LightMet()
	{
		if (LightGlow.expired())
		{
			constexpr int32 Glow = 0xE3;
			constexpr float GlowScale = 0.8f;
			if (FStageEffect* Effect = RaiseCommonEffect(Glow))
			{
				Effect->Attach(*this, true, -1);
				Effect->Scale = {GlowScale, GlowScale};
				LightGlow = Effect->weak_from_this();
			}
		}
		RestShield();
		bInLight = true;
		if (HitPoints == 0 || !bShieldRaised)
		{
			return;
		}
		// It flinches with its shield down, or with no pose for that lowers it by its own.
		SetVelocity({0.0f, 0.0f});
		if (0 <= MapAnimation(10001))
		{
			bShieldRaised = false;
			Request(ObjectAction::Flinch);
		}
		else
		{
			Request(EnemyAction::LowerShield);
		}
	}

	void FShieldedEnemy::Think()
	{
		if (HitPoints != 0 && std::exchange(bInLight, false) && bShieldRaised)
		{
			RestShield();
			Request(EnemyAction::LowerShield);
			return;
		}
		FRefinedEnemy::Think();
	}

	void FShieldedEnemy::ClassBeforeStep()
	{
		// Behind its raised shield bodies do not push it and the force zones leave it be.
		if (bShieldRaised)
		{
			ObjectFlags[0] |= Object::NoPush;
			ObjectFlags[1] |= Object1::Anchored;
		}
		if (const std::shared_ptr<FStageEffect> Glow = LightGlow.lock(); Glow != nullptr && !bInLight && ShieldRest < 1)
		{
			Glow->End();
		}
		if (0 < ShieldRest)
		{
			--ShieldRest;
		}
	}

	bool FShieldedEnemy::RaiseShieldSteps(uint32 Level)
	{
		if (ShieldMayRise())
		{
			if (!PlayToEnd(Level, 20010))
			{
				return false;
			}
			bShieldRaised = true;
		}
		return true;
	}

	bool FShieldedEnemy::LowerShieldSteps(uint32 Level)
	{
		if (!PlayToEnd(Level, 20011))
		{
			return false;
		}
		bShieldRaised = false;
		return true;
	}

	void FShieldedEnemy::RaiseShieldAction()
	{
		if (RaiseShieldSteps(1))
		{
			EndAction(0);
		}
	}

	void FShieldedEnemy::LowerShieldAction()
	{
		if (LowerShieldSteps(1))
		{
			EndAction(0);
		}
	}
}
