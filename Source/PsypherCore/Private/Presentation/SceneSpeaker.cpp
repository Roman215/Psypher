#include "Presentation/SceneSpeaker.h"

#include "Presentation/SceneSpeech.h"
#include "Presentation/ViewDraw.h"
#include "Simulation/Sprites/PosedBox.h"

namespace Psypher::Presentation
{
	std::array<float, 2> ActorDamageCentre(std::array<float, 2> Position, FBalloonBounds LocalBounds)
	{
		const auto Empty = [](const FBalloonBounds& B) {
			return B.Left == 100000 && B.Top == 100000 && B.Right == -100000 && B.Bottom == -100000;
		};
		if (Empty(LocalBounds)) { return Position; }
		const FBalloonBounds World{LocalBounds.Left + Position[0], LocalBounds.Top + Position[1],
			LocalBounds.Right + Position[0], LocalBounds.Bottom + Position[1]};
		if (Empty(World)) { return Position; }
		return {(World.Right + World.Left) * 0.5f, (World.Bottom + World.Top) * 0.5f};
	}

	FSceneSpeaker MeasureSceneSpeaker(Simulation::FSprite& Sprite, const FRefinedView& ActorView,
		std::array<float, 2> FallbackAnchor, Simulation::EMultiplyAdd Arithmetic)
	{
		Sprite.Pose();
		return ReadPosedSceneSpeaker(Sprite, ActorView, FallbackAnchor, Arithmetic);
	}

	FSceneSpeaker ReadPosedSceneSpeaker(const Simulation::FSprite& Sprite, const FRefinedView& ActorView,
		std::array<float, 2> FallbackAnchor, Simulation::EMultiplyAdd Arithmetic)
	{
		for (const auto Kind : {12u, 32u})
		{
			if (const auto Box = Simulation::FindPosedBox(Sprite, Kind, Simulation::ESpriteSpace::World))
			{
				auto First = Box->Corner(0, Arithmetic);
				auto Last = Box->Corner(2, Arithmetic);
				First[0] = ActorView.NearerX(First[0]);
				Last[0] = ActorView.NearerX(Last[0]);
				return {{(First[0] + Last[0]) * 0.5f, (First[1] + Last[1]) * 0.5f}, std::array{First, Last}};
			}
		}
		return {FallbackAnchor, std::nullopt};
	}

	void ProjectSceneSpeaker(FSceneBalloonMetrics& Metrics, std::array<float, 2> ActorPosition,
		const FSceneSpeaker& Speaker, const Simulation::FMatrix44& SpeechPixels,
		const Simulation::FMatrix44& InverseActorPixels, Simulation::EMultiplyAdd Arithmetic)
	{
		const auto Convert = [&](std::array<float, 2> Point) {
			return ConvertViewPoint(Point, SpeechPixels, InverseActorPixels, Arithmetic);
		};
		const auto Corners = Speaker.Corners.value_or(std::array<std::array<float, 2>, 2>{});
		const auto& [A, B] = Corners;
		const auto First = Convert({Simulation::MinimumOf(A[0], B[0]), Simulation::MinimumOf(A[1], B[1])});
		const auto Last = Convert({Simulation::MaximumOf(A[0], B[0]), Simulation::MaximumOf(A[1], B[1])});
		Metrics.ActorWorld = ActorPosition;
		Metrics.ActorInView = Convert(ActorPosition);
		Metrics.AnchorInView = Convert(Speaker.Anchor);
		Metrics.BoundsInView = {First[0], First[1], Last[0], Last[1]};
	}
}
