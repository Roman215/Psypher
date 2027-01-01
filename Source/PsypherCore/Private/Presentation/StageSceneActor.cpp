#include "Presentation/StageSceneActor.h"

#include "Simulation/Objects/RefinedObject.h"
#include "Simulation/Player/RefinedPlayer.h"

namespace Psypher::Presentation
{
	FStageSceneActor::FStageSceneActor(FRefinedObject& InObject, uint32 InStageView)
		: Performer(&InObject), StageView(InStageView)
	{
		// Every speaker's voice comes from where it stands; the player leaves a scene by an action of her own.
		CountsForVoice = true;
		UsesRecoveryAction = InObject.IsPlayer();
		Commands = InObject.IsPlayer() ? ESceneCommandTable::Player : ESceneCommandTable::Npc;
		Load();
	}

	void FStageSceneActor::LoadPose()
	{
		Animation = static_cast<int16>(Performer->BodySprite.Animation);
		AnimationMarked = Performer->AnimationEnded();
	}

	void FStageSceneActor::Load()
	{
		Motion.Position = Performer->Body.Motion.Position;
		Motion.Velocity = Performer->Velocity();
		Facing = Performer->FacingX;
		CurrentAction = Performer->Action();
		Layer = Performer->SceneView.value_or(StageView);
		LoadPose();
	}

	void FStageSceneActor::Store()
	{
		Performer->Body.Motion.Position = Motion.Position;
		Performer->SetVelocity(Motion.Velocity);
		Performer->SceneView = Layer != StageView ? std::optional(Layer) : std::nullopt;
	}

	Simulation::FSprite* FStageSceneActor::PrimarySprite() { return &Performer->BodySprite; }

	void FStageSceneActor::PlayAnimation(int32 Number, float StartTime, ESceneAnimationMethod Method)
	{
		Performer->PlayAnimation(Number, StartTime, Method == ESceneAnimationMethod::ChangeIfDifferent);
		LoadPose();
	}

	void FStageSceneActor::Turn(float NewFacing)
	{
		Facing = Performer->FacingX = NewFacing;
	}

	void FStageSceneActor::RequestAction(uint8 Action)
	{
		Store();
		Performer->Request(Action);
		Load();
	}

	std::array<float, 2> FStageSceneActor::SpeechFallback() const { return Performer->DamageCentre(); }

	void FStageSceneActor::PrepareConversationEffects()
	{
		if (FRefinedPlayer* Player = Performer->AsPlayer())
		{
			Player->LayAsideForTalk();
			LoadPose();
		}
	}
}
