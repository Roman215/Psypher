#include "Presentation/SceneBalloonTasks.h"

#include <bit>

namespace Psypher::Presentation
{
	void FSceneBalloonTasks::Open(FSceneBalloon Widget, std::optional<std::string_view> Speaker,
		EShortSpeechLifetime ShortLines)
	{
		constexpr uint32 NoTail = 0xf0000;
		const bool HasTail = Speaker && (Widget.Flags & NoTail) != NoTail;
		for (auto& Other : Entries)
		{
			if (Other.CloseOnNextLine && Other.Widget.RevealFinished) { Other.Ended = true; }
			if (HasTail && Other.Speaker == *Speaker) { Other.Widget.Flags |= NoTail; }
		}
		const bool Short = ShortLines == EShortSpeechLifetime::UntilNextLine && (Widget.Flags & 2) && Widget.Remaining < 0;
		Entries.push_back({std::string(Speaker.value_or("")), std::move(Widget), 0, false, false, Short});
	}

	void FSceneBalloonTasks::EndAll()
	{
		for (auto& Task : Entries) { Task.Ended = true; }
	}

	void FSceneBalloonTasks::RemoveEnded()
	{
		std::erase_if(Entries, [](const auto& Task) { return Task.Ended; });
	}

	void FSceneBalloonTasks::Update()
	{
		for (auto& Task : Entries)
		{
			if (Task.Ended) { continue; }
			Task.Ended = Task.Widget.StepLifetime(false);
			Task.Ready = true;
			Task.Age = std::bit_cast<int32>(static_cast<uint32>(Task.Age) + 1u);
		}
	}

	void FSceneBalloonTasks::Paint(FDisplayList& List, ISceneBalloonSpeakers& Speakers, uint8 Theme,
		const FSceneBalloonStyle& Style, std::optional<uint32> FontPicture, Simulation::EMultiplyAdd Arithmetic)
	{
		for (auto& Task : Entries)
		{
			if (Task.Ended || !Task.Ready) { continue; }
			const auto Actor = Task.Speaker.empty() ? std::nullopt :
				Speakers.SampleSpeaker(Task.Speaker, Task.Widget.NeedsSpeakerBounds(), Arithmetic);
			Task.Widget.Queue(List, Actor ? &*Actor : nullptr, Task.Age, Theme, Style, FontPicture, Arithmetic);
		}
	}

	void FSceneBalloonTasks::AdvanceText()
	{
		for (auto& Task : Entries)
		{
			if (Task.Ready && !Task.Ended) { Task.Widget.StepText(); }
		}
	}

	void FSceneBalloonTasks::RunPass(ETaskEvent Event, FDisplayList& List, ISceneBalloonSpeakers& Speakers,
		uint8 Theme, const FSceneBalloonStyle& Style, std::optional<uint32> FontPicture, Simulation::EMultiplyAdd Arithmetic)
	{
		switch (Event)
		{
		case ETaskEvent::Logic: Update(); break;
		case ETaskEvent::Draw: Paint(List, Speakers, Theme, Style, FontPicture, Arithmetic); break;
		case ETaskEvent::Final: AdvanceText(); break;
		case ETaskEvent::End: EndAll(); break;
		default: break;
		}
	}
}
