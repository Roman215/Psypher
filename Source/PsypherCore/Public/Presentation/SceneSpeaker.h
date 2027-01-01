#pragma once

#include "Presentation/BalloonPlacement.h"
#include "Simulation/Math/Matrix44.h"
#include "Simulation/RefinedView.h"

#include <optional>

namespace Psypher::Simulation { struct FSprite; }

namespace Psypher::Presentation
{
	struct FSceneSpeaker
	{
		std::array<float, 2> Anchor{};
		/** The posed box's corners zero and two, before ordering or projection. */
		std::optional<std::array<std::array<float, 2>, 2>> Corners;
	};

	PSYPHERCORE_API std::array<float, 2> ActorDamageCentre(std::array<float, 2> Position, FBalloonBounds LocalBounds);

	/** Refresh the speaker's pose at the current time. The stage lap is chosen relative to the actor's X. */
	PSYPHERCORE_API FSceneSpeaker MeasureSceneSpeaker(Simulation::FSprite& Sprite, const FRefinedView& ActorView,
		std::array<float, 2> FallbackAnchor, Simulation::EMultiplyAdd Arithmetic);
	PSYPHERCORE_API FSceneSpeaker ReadPosedSceneSpeaker(const Simulation::FSprite& Sprite, const FRefinedView& ActorView,
		std::array<float, 2> FallbackAnchor, Simulation::EMultiplyAdd Arithmetic);

	struct FSceneBalloonMetrics;

	PSYPHERCORE_API void ProjectSceneSpeaker(FSceneBalloonMetrics& Metrics, std::array<float, 2> ActorPosition,
		const FSceneSpeaker& Speaker, const Simulation::FMatrix44& SpeechPixels,
		const Simulation::FMatrix44& InverseActorPixels, Simulation::EMultiplyAdd Arithmetic);
}
