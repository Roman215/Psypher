#pragma once

#include "Presentation/BalloonPlacement.h"
#include "Simulation/RefinedScene.h"

namespace Psypher::Presentation
{
	struct FSceneVoiceCue
	{
		int32 Number;
		uint32 StartMilliseconds;
		std::optional<float> StageX;
	};

	PSYPHERCORE_API std::optional<FSceneVoiceCue> ScenePageVoice(int32 PageSound, uint32 Clock,
		std::optional<float> StageX);

	struct FSceneBalloonRequest
	{
		int16 Message;
		uint16 Duration;
		uint32 Flags;
		std::array<float, 2> Offset;
		bool FollowActor, Mirror, SimpleStyle;
	};

	struct FRefinedSceneLine
	{
		/** Restart before checking whether this key displays text. Start paused, place the voice, then resume. */
		std::optional<FSceneVoiceCue> Voice;
		std::optional<FSceneBalloonRequest> Balloon;
	};

	PSYPHERCORE_API FRefinedSceneLine PrepareSceneLine(const FSceneKey& Key, const FSceneCommandContext& Context,
		bool HasSheetName, std::size_t MessageCount, bool RestartVoice, int32 PageSound, uint32 Clock, float VoiceX);

	struct FSceneBalloonMetrics
	{
		/** World position for following, then the position, anchor and bounds after the speech view conversion. */
		std::array<float, 2> ActorWorld{}, ActorInView{}, AnchorInView{};
		FBalloonBounds BoundsInView{};
		std::array<float, 2> WidgetPosition{}, WidgetSize{}, WidgetScale{1,1};
	};

	PSYPHERCORE_API std::array<float, 2> PlaceSceneLine(const FSceneBalloonRequest& Request,
		const FSceneBalloonMetrics& Metrics, const FBalloonMessagePlacement* Layout, FBalloonStack& Stack,
		EBalloonOffsets Offsets, Simulation::EMultiplyAdd Arithmetic);
}
