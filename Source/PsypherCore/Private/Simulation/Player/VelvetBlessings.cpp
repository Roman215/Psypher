#include "Simulation/Player/Velvet.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Combat/VelvetMark.h"
#include "Simulation/Effects/Phozons.h"
#include "Simulation/Objects/ActorQuery.h"
#include "Simulation/Objects/ObjectGroups.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/PlayerFlags.h"
#include "Simulation/Player/PlayerMotion.h"
#include "Simulation/Player/VelvetDecoy.h"
#include "Simulation/Player/VelvetParameters.h"
#include "Simulation/Shots/RefinedShot.h"

#include <vector>

namespace Psypher
{
	using namespace PlayerFlags;
	using namespace PlayerMotion;

	namespace
	{
		/** The chain her mark raises under a marked body as it lands from a down she struck. */
		constexpr int32 MarkBurstShot = 0x206;
		/** The frames her mark lasts. */
		constexpr int32 MarkFrames = 1200;
		/** The frames her blessing's pose gathers before it calls. */
		constexpr uint32 BlessingGather = 60;
		/** The frames her decoy lasts unlearned, and the frames her leap rises before it may land or be cut. */
		constexpr int32 DecoyFrames = 420;
		constexpr uint32 LeapRise = 0x11;

		/** The types her mark passes over (0x24, 0x26-0x28, 0x2F, 0x42), counted from 0x24. */
		bool Unmarkable(int32 Type)
		{
			constexpr uint32 Passed = 0x4000081Du;
			const uint32 FromFirst = static_cast<uint32>(Type - 0x24);
			return FromFirst <= 30u && ((Passed >> FromFirst) & 1u) != 0;
		}
	}

	bool FVelvet::Bless(uint32 Level)
	{
		ObjectFlags[0] |= Object::OwnMotion;
		if (Objects != nullptr)
		{
			Objects->Phozons().RemoveAbsorber(*this);
		}
		float& Rise = Body.Ground.VerticalVelocity;
		if (!Grounded())
		{
			VelocityX = Keep(VelocityX, 0.98f);
			Rise = Keep(Rise, 0.9f);
			Drag = 0.0f;
			Gravity = 0.0f;
		}
		switch (Sequence.Steps()[Level])
		{
		case 0:
			// She gathers, held nearly still in the air.
			if (Sequence.OnEntry(Level, true))
			{
				PullStart = {VelocityX, Rise};
				SetAnimation(Grounded() ? 0xD0 : 0xD2);
			}
			if (BlessingGather < Sequence.Ages()[Level])
			{
				Sequence.SetStep(Level, 1);
			}
			return false;
		case 1:
			// The call: the play stops a moment, the view jolts, and the enemies in sight are marked.
			if (Sequence.OnEntry(Level, true))
			{
				SetAnimation(BodySprite.Animation == 0xD0 ? 0xD1 : 0xD3);
				if (Objects != nullptr)
				{
					Objects->Camera().Sequence.Shake.QueuePreset(ECameraShakeAxis::Horizontal, 0);
					Objects->RequestHitStop(13);
				}
				MarkEnemies();
			}
			if (!AnimationEnded())
			{
				return false;
			}
			if (!Grounded())
			{
				VelocityX = PullStart[0];
				Rise = PullStart[1];
			}
			return true;
		default:
			return false;
		}
	}

	void FVelvet::MarkEnemies()
	{
		if (Objects == nullptr)
		{
			return;
		}
		FActorQuery Query;
		Query.Source = this;
		Query.Side = EQuerySide::Enemies;
		Query.Facing = EQueryFacing::Either;
		Query.Admits = FActorQuery::Airborne | FActorQuery::Down | FActorQuery::OffView | FActorQuery::Status5
			| FActorQuery::Attached | FActorQuery::Status3;
		std::vector<FRefinedObject*> Found;
		Objects->Query(Query, &Found);
		for (FRefinedObject* Marked : Found)
		{
			if (Marked->HitPoints == 0 || Marked->AsShot() != nullptr || Marked->AsEnemy() == nullptr
				|| Unmarkable(Marked->ObjectType) || !ObjectGroups::Hostile(Group, Marked->Group, false))
			{
				continue;
			}
			static_cast<FVelvetMark&>(Marked->MakeEffect(EffectKind::VelvetMark, MarkFrames)).MarkedBy(*this);
		}
	}

	bool FVelvet::BurstMark(std::array<float, 2> Place, float Facing)
	{
		FRefinedShot* Burst = LaunchGroundShot(MarkBurstShot, Place, {Facing, 0.0f}, 0, 1.0f);
		if (Burst == nullptr)
		{
			return false;
		}
		// Larger by her skill's share; unlearned, it may burst again the same down.
		const FSkillRecord* Record = AbilityRecord(VelvetSkill::Mark);
		if (Record == nullptr)
		{
			return false;
		}
		const float Scale = static_cast<float>(Record->Values[0]) * 0.01f + 1.0f;
		Burst->SetScale({Scale, Scale});
		return true;
	}

	void FVelvet::DecoyLeap()
	{
		namespace Parameter = VelvetParameter;
		ObjectFlags[0] |= Object::OwnMotion | Object::Sixteen | Object::Walking;
		const uint16 Step = Sequence.Steps()[1];
		switch (Step)
		{
		case 0:
			Drag = 0.0f;
			if (Sequence.OnEntry(1, true))
			{
				// She turns from the way held (as she faces, with none), to leap back along it.
				FacingX = -HeldDirection(-FacingX);
				Sequence.SetStep(1, Grounded() ? 1 : 2);
			}
			return;
		case 1:
		case 2:
		{
			const bool bFromGround = Step == 1;
			ObjectFlags[0] |= Object::Evading;
			Gravity = Parameters.Float(bFromGround ? Parameter::DecoyLandGravity : Parameter::DecoyAirGravity);
			if (Sequence.OnEntry(1, true))
			{
				VelocityX = -(Parameters.Float(bFromGround ? Parameter::DecoyLandAcross : Parameter::DecoyAirAcross)
					* FacingX);
				Body.Ground.VerticalVelocity = Parameters.Float(
					bFromGround ? Parameter::DecoyLandRise : Parameter::DecoyAirRise);
				SetAnimation(20011);
			}
			if (Sequence.Steps()[2] == 0)
			{
				if (LeapRise < Sequence.Ages()[2])
				{
					Sequence.SetStep(2, 1);
				}
				return;
			}
			if (Sequence.Steps()[2] != 1)
			{
				return;
			}
			if (bFromGround)
			{
				VelocityX = Keep(VelocityX, 0.99f);
			}
			if (Grounded())
			{
				Sequence.SetStep(1, 3);
				return;
			}
			// In the air she may attack out of it, or else jump, dash or use an item.
			if (!AskCommands(true, 0x2000000u, 0))
			{
				AskCommands(true, 0xC000040u, 2);
			}
			return;
		}
		case 3:
		{
			constexpr uint32 SlowEvent = 1u << 5;
			if (!Sequence.OnEntry(1, true) && (BodyEvents.Flags & SlowEvent) != 0)
			{
				VelocityX = Keep(VelocityX, 0.77f);
			}
			if (Touchdown(2, 10020))
			{
				EndAction(0);
				return;
			}
			FinishSkill();
			return;
		}
		default:
			return;
		}
	}

	FRefinedObject& FVelvet::BattleTarget()
	{
		return Decoy != nullptr ? static_cast<FRefinedObject&>(*Decoy) : *this;
	}

	void FVelvet::SkillFlashed()
	{
		if (Action() != PlayerAction::Skill || UsedSkill != VelvetSkill::Decoy || Objects == nullptr)
		{
			return;
		}
		int32 Frames = DecoyFrames;
		if (const FSkillRecord* Record = AbilityRecord(VelvetSkill::Decoy))
		{
			Frames = Record->Values[0];
		}
		// An older decoy goes as the new one comes.
		if (Decoy != nullptr)
		{
			Decoy->Dismiss();
		}
		auto Fresh = std::make_unique<FVelvetDecoy>(Animations, Parameters, Random);
		Decoy = Fresh.get();
		Objects->Adopt(std::move(Fresh));
		Decoy->Enter(*this, Body.Motion.Position, StatusLevel, Frames);
		// For as long she goes unseen.
		MakeEffect(EffectKind::Decoy, Frames, {static_cast<float>(Frames), 0.0f, 0.0f});
	}

	void FVelvet::DismissDecoy()
	{
		if (Decoy != nullptr)
		{
			Decoy->Dismiss();
		}
	}
}
