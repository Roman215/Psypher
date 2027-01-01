#include "Presentation/StageActorPass.h"

#include "Simulation/Math/LibraryMath.h"

namespace Psypher::Presentation
{
	void FStageActorBody::ApplyPlatformMotion(const FStageFloorCollision& Floors, float Drag, Simulation::EMultiplyAdd Arithmetic)
	{
		if (!IgnorePlatformMotion)
		{
			const bool Grounded = GroundRules.GroundedOverride.value_or((Motion.ContactFlags & 1u) != 0);
			Platform.Advance(Floors,Motion.Position,Ground,Grounded,Drag,Arithmetic);
		}
	}

	void BuildStageActorCollision(FStageCameraLayout& Layout, std::span<const FStageActorBody> Actors,
		std::span<FStageScenerySprite> Scenery, const FStageLayers* Layers, FStageObjectHold Hold)
	{
		if (Hold.Manager) { return; }
		Layout.BeginMovingCollision();
		for (const auto& A : Actors)
		{
			if (A.Participates && A.SuppliesCollision && A.Sprite)
			{
				Simulation::SubmitActorStageCollision(Layout,*A.Sprite,A.Collider);
			}
		}
		if (Layout.Floors)
		{
			for (auto& S : Scenery) { S.SubmitFloors(*Layout.Floors,Layers); }
		}
	}

	void FStageActorBody::ResolveStageContact(FStageCameraLayout& Layout, std::size_t Slot, const FActorLapChange& OnLapChange)
	{
		if (!Layout.Floors) { return; }
		auto& Floors = *Layout.Floors;
		Motion.ContactFlags &= ~0x1eu;
		const float X = Motion.Position[0];
		if (Layout.Loop && (MovementClass < 47 || MovementClass > 67) && (X < 0 || X >= Layout.StageWidth))
		{
			float Wrapped = Simulation::Fmodf(X,Layout.StageWidth);
			if (X < 0) { Wrapped += Layout.StageWidth; }
			const float Shift = Wrapped - X;
			Motion.Position[0] += Shift;
			Motion.Previous[0] += Shift;
			if (OnLapChange) { OnLapChange(Slot,Shift); }
		}
		auto Rules = MotionRules;
		const bool Grounded = GroundRules.GroundedOverride.value_or((Motion.ContactFlags & 1u) != 0);
		Rules.Support = Grounded ? Floors.SupportPlane(Ground.Contact) : std::nullopt;
		ResolveActorStageMotion(Layout,Motion,Rules);
		UpdateActorGround(Floors,Motion,Ground,Rules,GroundRules);
		Mirror.Update(Layout,Motion,Ground.Contact.Position[1],IgnoreMirror,Rules.SkipFloors);
	}

	void ResolveStageActorGround(FStageCameraLayout& Layout, std::span<FStageActorBody> Actors,
		FStageObjectHold Hold, const FActorLapChange& OnLapChange)
	{
		if (!Layout.Floors || (Hold.Manager && !Hold.Objects)) { return; }
		auto& Floors = *Layout.Floors;
		Floors.ClearOccupancy();
		for (std::size_t Slot = 0; Slot < Actors.size(); ++Slot)
		{
			auto& A = Actors[Slot];
			if (!A.Participates || (Hold.Objects && !A.IgnoresObjectPause)) { continue; }
			const float Speed = A.Ground.VerticalVelocity;
			A.ResolveStageContact(Layout,Slot,OnLapChange);
			if (A.PreserveVerticalSpeed) { A.Ground.VerticalVelocity = Speed; }
		}
	}
}
