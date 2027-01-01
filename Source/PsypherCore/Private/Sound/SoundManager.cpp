#include "Sound/SoundManager.h"

#include "Simulation/Pace.h"
#include "Sound/Cri/AtomExCueSheet.h"
#include "Sound/Cri/AtomExLibrary.h"

#include "Data/OutputMatrixData.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		std::span<const float, Cri::AtomSpeakers * Cri::AtomSpeakers> MatrixOf(const float (&Matrix)[8][8])
		{
			return std::span<const float, Cri::AtomSpeakers * Cri::AtomSpeakers>(&Matrix[0][0], 64);
		}
	}

	FSoundManager::FSoundManager(Cri::FAtomExLibrary& Library)
		: AtomLibrary(Library)
		, EffectSlots(*this)
		, MusicPlayer(*this)
		, StageMusicPlayer(*this)
		, VoicePlayer(*this)
	{
		// The DSP setting, attached as the library starts, leaves the output's matrix to be set again.
		AtomLibrary.SetOutputMatrix(MatrixOf(OutputMatrixData::Stereo));
	}

	void FSoundManager::RegisterSheet(Cri::FAtomExCueSheet& Sheet)
	{
		if (std::find(Sheets.begin(), Sheets.end(), &Sheet) == Sheets.end())
		{
			Sheets.push_back(&Sheet);
		}
	}

	Cri::FAtomExCueSheet* FSoundManager::FindSheet(int32 Cue) const
	{
		if (Cue < 0)
		{
			return nullptr;
		}
		for (Cri::FAtomExCueSheet* Sheet : Sheets)
		{
			if (Sheet->Sheet().FindCue(static_cast<uint32>(Cue)))
			{
				return Sheet;
			}
		}
		return nullptr;
	}

	int32 FSoundManager::CueLength(int32 Cue) const
	{
		const Cri::FAtomExCueSheet* Sheet = FindSheet(Cue);
		return Sheet ? static_cast<int32>(Sheet->Sheet().FindCue(static_cast<uint32>(Cue))->Length) : 0;
	}

	bool FSoundManager::IsLoop(int32 Cue) const { return CueLength(Cue) < 0; }

	float FSoundManager::CueSteps(int32 Cue) const
	{
		Cri::FAtomExCueSheet* Sheet = FindSheet(Cue);
		const Cri::FWaveform* Waveform = Sheet ? Sheet->CueWaveform(static_cast<uint32>(Cue)) : nullptr;
		if (!Waveform)
		{
			return 0.0f;
		}
		const auto [Samples, Rate] = Sheet->Length(*Waveform);
		return static_cast<float>(static_cast<int64>(Samples)) * Simulation::StepsPerSecond / static_cast<float>(Rate);
	}

	bool FSoundManager::IsOverBudget() const
	{
		// Ten virtual voices are kept back, and as many as the streams' pools hold.
		constexpr int32 KeptBack = 10;
		const int32 InUse = static_cast<int32>(std::max(VoiceCounts.Effects, VoiceCounts.Virtual));
		return static_cast<int32>(VoiceCounts.MostVirtual) - KeptBack - static_cast<int32>(VoiceCounts.StereoStreams)
			- static_cast<int32>(VoiceCounts.MonoStreams) <= InUse;
	}

	void FSoundManager::SetCategoryVolume(uint32 Category, uint8 Level)
	{
		AtomLibrary.SetCategoryVolume(Category, std::min(static_cast<float>(Level) / 127.0f, 1.0f));
	}

	void FSoundManager::ApplySnapshot(std::string_view Name)
	{
		AtomLibrary.ApplySnapshot(Name);
	}

	void FSoundManager::SetOutput(ESoundOutput Output, bool bForce)
	{
		if (!bForce && OutputChosen == static_cast<uint8>(Output))
		{
			return;
		}
		OutputChosen = static_cast<uint8>(Output);
		AtomLibrary.SetOutputMatrix(MatrixOf(Output == ESoundOutput::Mono ? OutputMatrixData::Mono
			: OutputMatrixData::Stereo));
	}

	void FSoundManager::Step()
	{
		EffectSlots.Step();
		MusicPlayer.Step();
		StageMusicPlayer.Step();
		VoicePlayer.Step();
		VoiceCounts.Effects = AtomLibrary.VoiceCount(Cri::FAtomExLibrary::EffectPool).Used;
		const Cri::FAtomVoiceCount Virtual = AtomLibrary.VirtualVoices();
		VoiceCounts.Virtual = Virtual.Used;
		VoiceCounts.MostVirtual = Virtual.Voices;
		VoiceCounts.StereoStreams = AtomLibrary.VoiceCount(Cri::FAtomExLibrary::StereoStreamPool).Voices;
		VoiceCounts.MonoStreams = AtomLibrary.VoiceCount(Cri::FAtomExLibrary::MonoStreamPool).Voices;
	}
}
