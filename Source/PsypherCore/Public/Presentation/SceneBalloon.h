#pragma once

#include "Formats/RefinedParameters.h"
#include "Presentation/SceneSpeech.h"
#include "Presentation/SceneSpeaker.h"
#include "Presentation/BalloonShape.h"
#include "Simulation/Random/MersenneTwister.h"
#include "Text/GameTables.h"

namespace Psypher::Presentation
{
	class FDisplayList;

	struct FSceneBalloonStyle
	{
		float Scale, TextOffsetY, FontSize;
		uint16 Fade, Step;
		int32 ThemeOverride;
		FBalloonShapeStyle Shapes{};
		/** A paper is the wide one when, this much less, it is wider than eleven letters; and how far its edges swell. */
		float PaperMargin = 6, PaperSwell = 7;
		/** The view its words are drawn in, as its body's are in its shapes'. */
		uint32 TextView = 46;
		static PSYPHERCORE_API FSceneBalloonStyle Read(const FRefinedParameters& Parameters);
	};

	struct FBalloonActorSample
	{
		std::array<float, 2> Position;
		FSceneSpeaker Speaker;
	};

	struct FBalloonTailTarget
	{
		std::array<float, 2> Anchor;
		/** The actor's two corners retain their authored order. */
		std::array<std::array<float, 2>, 2> Corners;
		bool FromFallback;
	};

	struct FSceneBalloonFrame
	{
		std::array<float, 2> TextOrigin;
		/** Left, top, width and height for the balloon outline. */
		std::optional<std::array<float, 4>> Body;
		std::optional<FBalloonTailTarget> Tail;
	};

	struct FSceneBalloon
	{
		FTextLayout Text;
		std::array<float, 2> Position{};
		float Scale = 1;
		uint32 Flags = 0, Seed = 0, RandomState = 0;
		int32 Remaining = 0;
		uint16 FadeLength = 16, FadeRemaining = 16;
		uint8 Opacity = 255;
		bool RevealFinished = false;

		PSYPHERCORE_API void SetDuration(uint16 Ticks);
		/** Step the lettering independently of paint. Paint publishes reveal completion to the lifetime check. */
		PSYPHERCORE_API void StepText();
		/** Queue body and speaker tail, interleaving their fill and border in each drawing pass. */
		PSYPHERCORE_API void QueueGeometry(FDisplayList& List, const FSceneBalloonFrame& Frame, int32 Age,
			uint8 Theme, const FSceneBalloonStyle& Style);
		/** Check once per sequence update. A repeated step transition in that update leaves the timer alone. */
		PSYPHERCORE_API bool StepLifetime(bool RepeatedStep);
		bool NeedsSpeakerBounds() const
		{
			return (Flags & 0xf00) && (Flags & 0xf0000) != 0xf0000 && (!(Flags & 8) || !SavedTarget);
		}
		PSYPHERCORE_API FSceneBalloonFrame PrepareFrame(const FBalloonActorSample* Actor, const FSceneBalloonStyle& Style,
			Simulation::EMultiplyAdd Arithmetic);
		PSYPHERCORE_API void Place(const FSceneBalloonRequest& Request, FSceneBalloonMetrics Speaker,
			const FBalloonMessagePlacement* Layout, FBalloonStack& Stack, EBalloonOffsets Offsets,
			Simulation::EMultiplyAdd Arithmetic);
		PSYPHERCORE_API void QueueText(FDisplayList& List, std::array<float, 2> BoxOrigin, uint8 Theme,
			const FSceneBalloonStyle& Style, std::optional<uint32> FontPicture, Simulation::EMultiplyAdd Arithmetic);
		PSYPHERCORE_API void Queue(FDisplayList& List, const FBalloonActorSample* Actor, int32 Age, uint8 Theme,
			const FSceneBalloonStyle& Style, std::optional<uint32> FontPicture, Simulation::EMultiplyAdd Arithmetic);

	private:
		bool Attached = false;
		std::optional<FBalloonTailTarget> SavedTarget;
		std::array<float, 2> SavedActorPosition{};
		std::array<FBalloonPoint,2> LastTailCorners{};
	};

	/** Message is the sheet text after interface token substitution. A missing message still opens a timed balloon. */
	PSYPHERCORE_API FSceneBalloon OpenSceneBalloon(const FSceneBalloonRequest& Request, std::string Message,
		const FLettering& Letters, const FSceneBalloonStyle& Style, float Zoom, Simulation::FMersenneTwister& Random,
		Simulation::EMultiplyAdd Arithmetic, std::span<const std::array<uint8, 4>> Palette = {});
}
