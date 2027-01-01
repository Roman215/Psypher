#include "Presentation/StageConversations.h"

#include "Simulation/Npcs/RefinedNpc.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Sound/RefinedSound.h"

#include <algorithm>

// A speaker's lines outside scenes, of the game's own sheet: its voice made ready, then its balloon opened with it.
namespace Psypher::Presentation
{
	namespace
	{
		/** A balloon of the plain body that keeps beside its speaker. */
		constexpr uint32 PlainBody = 0x100;
	}

	void FStageConversations::BeginLine(const FRefinedNpc& Speaker, int32 Voice)
	{
		Balloons.EndAll();
		if (Voice < 0)
		{
			Sound.StopVoice(-1);
			return;
		}
		Sound.PlayVoice(Voice, true, 0, Objects.Settings.Options.bEnglishVoices);
		Sound.PlaceVoicesAt(Speaker.Body.Motion.Position[0]);
	}

	std::optional<int32> FStageConversations::OpenLine(FRefinedNpc& Speaker, std::array<float, 2> Offset, int32 Line,
		int32 Voice, int32 SilentLength)
	{
		if (Sound.IsVoicePreparing())
		{
			return std::nullopt;
		}
		Sound.ResumeVoice();
		const auto Index = static_cast<std::size_t>(Line);
		FSceneBalloonRequest Request{};
		Request.Message = static_cast<int16>(Line);
		Request.Flags = PlainBody;
		Request.Offset = Offset;
		FSceneBalloon Widget = OpenSceneBalloon(Request, Index < Files.GameLines.size() ? Files.GameLines[Index] : std::string{},
			Files.Letters, Files.Style, CameraZoom(), Objects.Random(), Simulation::EMultiplyAdd::Rounded);
		const int32 Length = std::max(Voice < 0 ? SilentLength : Sound.VoiceSteps(), 0);
		Widget.SetDuration(static_cast<uint16>(Length));
		Balloons.Open(std::move(Widget), Speaker.SceneName(), EShortSpeechLifetime::AuthoredCountdown);
		return Length;
	}

	bool FStageConversations::LineSounds() const { return Sound.IsVoicePlaying(); }

	void FStageConversations::EndLines(bool bStopVoice)
	{
		if (bStopVoice)
		{
			Sound.StopVoice(-1);
		}
		Balloons.EndAll();
	}
}
