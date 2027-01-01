#include "Sound/Cri/AtomExVoice.h"

#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"
#include "Sound/Cri/AtomPanning.h"
#include "Sound/Cri/AtomPlayer.h"

#include <optional>

namespace Psypher::Cri
{
	namespace
	{
		/** The envelope's parameters by the mixer voice's numbers for them. */
		struct FEnvelopeParameter
		{
			EAtomExParameter Parameter;
			uint32 Index;
		};

		/** In the order the library gives them. */
		constexpr FEnvelopeParameter EnvelopeParameters[] = {
			{EAtomExParameter::EnvelopeAttack, 0},
			{EAtomExParameter::EnvelopeDecay, 2},
			{EAtomExParameter::EnvelopeHold, 1},
			{EAtomExParameter::EnvelopeRelease, 3},
			{EAtomExParameter::EnvelopeSustain, 4},
		};
		constexpr uint32 ReleaseIndex = 3;

		std::optional<float> FrequencyRatio(const FAtomExParameters& Parameters)
		{
			const std::optional<float> Pitch = Parameters.Find(EAtomExParameter::Pitch);
			if (!Pitch)
			{
				return std::nullopt;
			}
			return Simulation::Exp2f(*Pitch / 1200.0f) * 1.0f;
		}

		float ParameterOr(const FAtomExParameters& Parameters, EAtomExParameter Parameter, float Otherwise)
		{
			const std::optional<float> Value = Parameters.Find(Parameter);
			return Value ? *Value : Otherwise;
		}
	}

	FAtomExVoice::FAtomExVoice(FAtomPlayer& Player, std::span<const uint8> Bytes, uint32 SoundChannels,
		const FAtomExParameters& Merged, std::shared_ptr<const void> Owner)
		: Sound(&Player)
		, Wave(Bytes)
		, WaveOwner(std::move(Owner))
		, Channels(SoundChannels)
		, Parameters(Merged)
	{
	}

	void FAtomExVoice::SetUp()
	{
		using Simulation::MaximumOf;
		using Simulation::MinimumOf;

		FAtomMixerVoice& Mixer = Sound->Voice().Mixer();
		Sound->ResetParameters();
		Mixer.ResetParameters();
		Mixer.ResetSends();
		if (const std::optional<float> StartTime = Parameters.Find(EAtomExParameter::StartTime))
		{
			Sound->SetStartTime(static_cast<uint32>(*StartTime));
		}
		if (const std::optional<float> Ratio = FrequencyRatio(Parameters))
		{
			Sound->SetFrequencyRatio(MaximumOf(MinimumOf(*Ratio, MostRatio), 1.0f));
		}
		bool bEnvelope = false;
		for (const FEnvelopeParameter& Each : EnvelopeParameters)
		{
			if (const std::optional<float> Value = Parameters.Find(Each.Parameter))
			{
				Mixer.SetModuleParameter(EAtomVoiceModule::Envelope, Each.Index, *Value);
				bEnvelope = true;
			}
		}
		Mixer.EnableModule(EAtomVoiceModule::Envelope, bEnvelope);
		Sound->SetData(Wave, WaveOwner);
		Sound->Prepare();
	}

	void FAtomExVoice::Update(uint8 Given, bool bPaused)
	{
		Sound->SetPaused(bPaused || ParameterOr(Parameters, EAtomExParameter::CategoryPaused, 0.0f) == 1.0f);
		if ((Given & AtomExGiven::Volume) != 0)
		{
			Sound->SetVolume(1.0f * ParameterOr(Parameters, EAtomExParameter::Volume, 1.0f)
				* ParameterOr(Parameters, EAtomExParameter::FaderVolume, 1.0f));
		}
		if ((Given & AtomExGiven::Levels) != 0)
		{
			const FAtomSpeakerLevels Levels = PanLevels(Channels,
				ParameterOr(Parameters, EAtomExParameter::PanAngle, 0.0f),
				ParameterOr(Parameters, EAtomExParameter::CentreLevel, 0.0f),
				ParameterOr(Parameters, EAtomExParameter::LowFrequencyLevel, 0.0f));
			for (uint32 Channel = 0; Channel < Channels && Channel < Levels.size(); ++Channel)
			{
				Sound->SetLevels(Channel, Levels[Channel]);
			}
		}
		const std::optional<float> Ratio = FrequencyRatio(Parameters);
		if ((Given & AtomExGiven::FrequencyRatio) != 0 && Ratio)
		{
			Sound->SetFrequencyRatio(Simulation::MinimumOf(*Ratio, MostRatio));
		}
		FAtomMixerVoice& Mixer = Sound->Voice().Mixer();
		for (uint32 Index = 0; (Given & AtomExGiven::Sends) != 0 && Index < Parameters.SendCount(); ++Index)
		{
			const FAtomExSend& Send = Parameters.Send(Index);
			Mixer.SetSend(static_cast<int8>(Send.Bus), Send.Level, 0);
		}
		const std::optional<float> Release = Parameters.Find(EAtomExParameter::EnvelopeRelease);
		if ((Given & AtomExGiven::Release) != 0 && Release)
		{
			Mixer.SetModuleParameter(EAtomVoiceModule::Envelope, ReleaseIndex, *Release);
			Mixer.EnableModule(EAtomVoiceModule::Envelope, true);
		}
	}
}
