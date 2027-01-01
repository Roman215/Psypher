#include "Simulation/Objects/RefinedObject.h"

#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/Enemies/Frog.h"
#include "Simulation/Objects/ObjectFlags.h"
#include "Simulation/Objects/RefinedObjects.h"

#include <algorithm>

namespace Psypher
{
	using namespace ObjectFlags;

	namespace
	{
		/** The common effects' smoke of a change under a curse. */
		constexpr int32 ChangeSmoke = 0x1E0;
		/** The frog a cursed body is changed into: the common frog. */
		constexpr int32 CurseFrogVariant = 0;
		/** The statuses a changed body and its frog hand over as the body comes back. */
		constexpr int32 HandedBack[] = {StatusNumber::Burn, StatusNumber::Poison, StatusNumber::Stun};
		/** The status gauge a handed-over status fills. */
		constexpr float FullGauge = 100.0f;
	}

	void FRefinedObject::EndTask()
	{
		if (bTaskEnded)
		{
			return;
		}
		TaskEnding();
		bTaskEnded = true;
	}

	void FRefinedObject::CurseTakenUp()
	{
		Request(ObjectAction::Cursed);
	}

	FStageEffect* FRefinedObject::RaiseChangeSmoke()
	{
		FStageEffect* Smoke = RaiseCommonEffect(ChangeSmoke);
		if (Smoke != nullptr)
		{
			Smoke->Layer = 4;
			Smoke->Place = Body.Motion.Position;
		}
		return Smoke;
	}

	void FRefinedObject::TakeHitPassedOn(FHitRecord& Hit)
	{
		ObjectFlags[0] &= ~Object::Sixteen;
		TakeHit(Hit);
		ObjectFlags[0] |= Object::Sixteen;
	}

	void FRefinedObject::GiveHolderTo(FRefinedObject& Other)
	{
		FRefinedObject* Holder = HolderObject;
		if (Holder == nullptr || Holder->HeldObject != this)
		{
			return;
		}
		Holder->ReleaseHeld(0.0f, {0.0f, 0.0f});
		Holder->Seize(Other);
	}

	void FRefinedObject::GiveStatus(FRefinedObject& To, int32 Status) const
	{
		const FAttachedEffect* Effect = FindEffect(StatusNumber::EffectOf(Status));
		if (Effect == nullptr)
		{
			return;
		}
		FHitRecord Hit;
		To.AddStatus(Status, FullGauge, static_cast<float>(static_cast<int32>(Effect->Time())), 0.0f, Hit);
	}

	void FRefinedObject::GiveEffect(FRefinedObject& To, int32 Kind) const
	{
		const FAttachedEffect* Effect = FindEffect(Kind);
		if (Effect == nullptr)
		{
			return;
		}
		const auto Whole = [](float Value) { return static_cast<float>(static_cast<int32>(Value)); };
		To.MakeEffect(Kind, static_cast<int32>(Effect->Time()),
			{Whole(Effect->Values[0]), Whole(Effect->Values[1]), Whole(Effect->Values[2])});
	}

	void FRefinedObject::CursedAction()
	{
		// Hidden, held where it is, out of play and unpushed while the change lasts.
		ObjectFlags[2] |= Object2::Hidden;
		ObjectFlags[0] |= Object::OwnMotion | Object::TwentyFour | Object::Sixteen | Object::NoPush;
		ObjectFlags[1] |= 1u << 11;
		if (Sequence.Steps()[1] != 0)
		{
			return;
		}
		if (Sequence.OnEntry(1, true))
		{
			const int32 Pose = MapAnimation(10061);
			SetAnimation(Pose != -1 ? Pose : MapAnimation(10000));
			RaiseChangeSmoke();
			// A frog in its place: on its side, at its level and place, carrying its mark.
			FRefinedEnemy* Frog = Objects != nullptr ? Objects->MakeInPlaceOf(FFrog::Type, CurseFrogVariant, *this)
				: nullptr;
			CurseFrog = Frog;
			if (Frog != nullptr)
			{
				static_cast<FFrog*>(Frog)->StandFor(*this);
				GiveEffect(*Frog, EffectKind::VelvetMark);
			}
		}
		// It follows its frog; with none, or once the frog has fallen, its curse ends.
		FRefinedObject* Frog = CurseFrog;
		if (Frog != nullptr)
		{
			Body.Motion.Position = Frog->Body.Motion.Position;
			FacingX = Frog->FacingX;
			SetVelocity(Frog->Velocity());
		}
		if (Frog == nullptr || Frog->HitPoints == 0)
		{
			if (FAttachedEffect* Curse = FindEffect(EffectKind::Curse))
			{
				Curse->End();
			}
		}
		if (HasEffect(EffectKind::Curse))
		{
			return;
		}
		// The curse over, it comes back where its frog was, taking back what its frog carries.
		EndAction(0);
		if (Frog != nullptr)
		{
			for (const int32 Status : HandedBack)
			{
				Frog->GiveStatus(*this, Status);
			}
			Frog->GiveEffect(*this, EffectKind::VelvetMark);
			Frog->EndTask();
		}
	}
}
