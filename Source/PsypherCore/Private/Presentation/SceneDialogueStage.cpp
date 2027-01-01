#include "Presentation/SceneDialoguePage.h"

namespace Psypher::Presentation
{
	namespace
	{
		FBalloonActorSample Sample(FSceneDialogueActor& Actor, FRefinedView View, Simulation::EMultiplyAdd Arithmetic,
			bool RefreshPose)
		{
			const auto XY = Actor.Motion.Position;
			View.X = XY[0];
			FSceneSpeaker Speaker;
			if (auto* Sprite = Actor.PrimarySprite())
			{
				if (RefreshPose) { Sprite->Pose(); }
				Speaker = ReadPosedSceneSpeaker(*Sprite, View, {}, Arithmetic);
			}
			if (!Speaker.Corners) { Speaker.Anchor = Actor.SpeechFallback(); }
			return {XY, Speaker};
		}
	}

	FSceneBalloonMetrics ISceneDialogueStage::MeasureSpeaker(uint32 Id, Simulation::EMultiplyAdd Arithmetic)
	{
		auto& Performer = Actor(Id);
		const auto Speaker = Sample(Performer, StageView(), Arithmetic, true);
		FSceneBalloonMetrics Metrics;
		ProjectSceneSpeaker(Metrics, Speaker.Position, Speaker.Speaker, SpeechPixels(), InversePixels(Performer.Layer), Arithmetic);
		return Metrics;
	}

	std::optional<FBalloonActorSample> ISceneDialogueStage::SampleSpeaker(std::string_view Name, bool WithBounds,
		Simulation::EMultiplyAdd Arithmetic)
	{
		const auto Id = FindActor(Name);
		if (!Id) { return std::nullopt; }
		auto& Performer = Actor(*Id);
		if (!WithBounds) { return FBalloonActorSample{Performer.Motion.Position, {}}; }
		return Sample(Performer, StageView(), Arithmetic, false);
	}
}
