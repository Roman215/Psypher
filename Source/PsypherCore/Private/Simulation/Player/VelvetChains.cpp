#include "Simulation/Player/Velvet.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Shots/VelvetChainShots.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		constexpr int32 LassoKind = 0x1F1, HomingKind = 0x1F3;
		/** The frames she holds the lasso at most, and how far it runs out before her camera leads after it. */
		constexpr uint32 LassoHeld = 300;
		constexpr float LassoNear = 300.0f, LassoLead = 250.0f;
		/** The bodies the homing chains go for unlearned, the frames between one's pair and the next's, how far each
		 * pair is thrown off its body's middle, and the frames she calls them. */
		constexpr int32 HomingBodies = 3, HomingDelay = 9;
		constexpr float HomingOff = 10.0f;
		constexpr uint32 HomingCall = 0x1E;
	}

	void FVelvet::LassoChain()
	{
		ObjectFlags[1] |= (1u << 1) | (1u << 14);
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xEA);
			}
			if (CommandWindowOpen())
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			// Thrown from her hand; she holds it while it lasts.
			if (Sequence.OnEntry(1, true))
			{
				if (const std::optional<std::array<float, 2>> Hand = BoxCorner(3, 0))
				{
					LaunchShot(LassoKind, *Hand, {FacingX, 0.0f});
				}
			}
			if (Lasso == nullptr || LassoHeld < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 2);
			}
			break;
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xEB);
			}
			if (AnimationEnded())
			{
				EndAction(0);
				return;
			}
			FinishSkill();
			break;
		default:
			break;
		}
		// Her camera leads after the chain once it has run far out.
		if (Lasso != nullptr)
		{
			const float Out = std::fabs(Body.Motion.Position[0] - NearerX(Body.Motion.Position[0], Lasso->Place()[0]));
			CameraTracking.Offset[0] = Out <= LassoNear ? 0.0f : std::min(LassoLead, Out + -LassoNear) * FacingX;
		}
	}

	void FVelvet::HomingChains()
	{
		ObjectFlags[0] |= Object::Sixteen;
		ObjectFlags[1] |= 1u << 14;
		switch (Sequence.Steps()[1])
		{
		case 0:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xEF);
			}
			if (CommandWindowOpen())
			{
				Sequence.SetStep(1, 1);
			}
			break;
		case 1:
			PauseObjects();
			if (Sequence.OnEntry(1, true))
			{
				LooseHomingChains();
			}
			if (HomingCall < Sequence.Ages()[1])
			{
				Sequence.SetStep(1, 2);
			}
			break;
		case 2:
			if (Sequence.OnEntry(1, true))
			{
				SetAnimation(0xF0);
			}
			if (AnimationEnded())
			{
				EndAction(0);
				return;
			}
			FinishSkill();
			break;
		default:
			break;
		}
	}

	void FVelvet::LooseHomingChains()
	{
		if (Objects == nullptr)
		{
			return;
		}
		FActorQuery Query;
		Query.Source = this;
		Query.Side = EQuerySide::Hostile;
		Query.Facing = EQueryFacing::Either;
		Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::Status5 | FActorQuery::Attached
			| FActorQuery::Status3;
		std::vector<FRefinedObject*> Found;
		Objects->Query(Query, &Found);
		int32 Bodies = HomingBodies;
		if (const FSkillRecord* Record = AbilityRecord(VelvetSkill::HomingChain))
		{
			Bodies = Record->Values[0];
		}
		// A crossing pair for each body, nearest first, each pair a little after the last and leaning the other way.
		const int32 Count = std::min(static_cast<int32>(Found.size()), Bodies);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FRefinedObject& Target = *Found[static_cast<std::size_t>(Index)];
			const float OffX = Combat::RandomBetween(Random, -HomingOff, HomingOff);
			const float OffY = Combat::RandomBetween(Random, -HomingOff, HomingOff);
			for (const bool bSecond : {false, true})
			{
				if (FRefinedShot* Shot = LaunchShot(HomingKind, Body.Motion.Position, {FacingX, 0.0f}, HomingDelay * Index))
				{
					static_cast<FHomingChain&>(*Shot).Aim(Target, Index % 2 == 1, bSecond, {OffX, OffY});
				}
			}
		}
	}
}
