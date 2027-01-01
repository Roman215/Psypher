#pragma once

#include "Presentation/SceneBalloon.h"
#include "Simulation/TaskTree.h"

namespace Psypher::Presentation
{
	enum class EShortSpeechLifetime { AuthoredCountdown, UntilNextLine };

	struct FSceneBalloonTask
	{
		std::string Speaker;
		FSceneBalloon Widget;
		int32 Age = 0;
		bool Ready = false, Ended = false, CloseOnNextLine = false;
	};

	class ISceneBalloonSpeakers
	{
	public:
		/** Resolve the scene name at paint time, including the current player fallback. */
		virtual std::optional<FBalloonActorSample> SampleSpeaker(std::string_view Name, bool WithBounds,
			Simulation::EMultiplyAdd Arithmetic) = 0;

	protected:
		~ISceneBalloonSpeakers() = default;
	};

	/** Refined speech tasks in registration order. Each pass visits all eligible widgets. */
	class PSYPHERCORE_API FSceneBalloonTasks
	{
	public:
		std::span<const FSceneBalloonTask> Tasks() const { return Entries; }
		void Open(FSceneBalloon Widget, std::optional<std::string_view> Speaker,
			EShortSpeechLifetime ShortLines = EShortSpeechLifetime::UntilNextLine);
		void EndAll();
		void RemoveEnded();
		void Update();
		void Paint(FDisplayList& List, ISceneBalloonSpeakers& Speakers, uint8 Theme, const FSceneBalloonStyle& Style,
			std::optional<uint32> FontPicture, Simulation::EMultiplyAdd Arithmetic);
		void AdvanceText();
		/** Dispatch the UI branch's callback after frame cleanup. Ordinary draw publishes reveal completion. */
		void RunPass(ETaskEvent Event, FDisplayList& List, ISceneBalloonSpeakers& Speakers, uint8 Theme,
			const FSceneBalloonStyle& Style, std::optional<uint32> FontPicture, Simulation::EMultiplyAdd Arithmetic);

	private:
		std::vector<FSceneBalloonTask> Entries;
	};
}
