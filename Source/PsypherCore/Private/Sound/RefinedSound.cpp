#include "Sound/RefinedSound.h"

#include "Simulation/Math/EasedProgress.h"
#include "Simulation/Math/SingleFloat.h"
#include "Sound/SoundManager.h"
#include "Sound/SoundNumbers.h"

#include <array>

namespace Psypher
{
	namespace
	{
		/** The sound library's categories, by their ids in the game's configuration. */
		namespace Category
		{
			constexpr uint32 Music = 0;
			constexpr uint32 Effects = 1;
			constexpr uint32 Characters = 2;
			constexpr uint32 Ambience = 3;
			constexpr uint32 Scenes = 4;
			constexpr uint32 Voices = 5;
			constexpr uint32 Interface = 6;
		}

		constexpr float AmbienceFadeStep = 0.011111111f;
		constexpr int32 MusicEasingFrames = 60;

		uint32 LevelOf(uint8 Option)
		{
			return static_cast<uint32>(Option) * 127u / 10u;
		}

		/** A level of 127 as the music's and effects' categories take it: never below a quarter of the whole. */
		float RaisedLevel(float Level)
		{
			return Level * 0.75f + 31.75f;
		}

		uint8 LevelByte(float Level)
		{
			return static_cast<uint8>(Simulation::TruncateToInt32(Level) & 0xFF);
		}
	}

	FRefinedSound::FRefinedSound(FSoundManager& InManager, int32 InContinueFadeIn)
		: Manager(InManager)
		, ContinueFadeIn(InContinueFadeIn)
	{
	}

	void FRefinedSound::ReadOptions(const FRefinedSoundOptions& Options)
	{
		MusicLevel = LevelOf(Options.Music);
		EffectsLevel = LevelOf(Options.Effects);
		VoicesLevel = LevelOf(Options.Voices);
		SceneVoicesLevel = LevelOf(Options.SceneVoices);
		Manager.SetOutput(Options.bMono ? ESoundOutput::Mono : ESoundOutput::Stereo, false);
	}

	void FRefinedSound::Step(const FRefinedView& View)
	{
		ApplyVolumes();
		if (bPlacingVoices)
		{
			const FSoundPoint Point{View.NearerX(VoicesAt) - View.X, 0.0f, 0.0f};
			Manager.Voices().Place(&Point);
		}
	}

	void FRefinedSound::ApplyVolumes()
	{
		if ((Requests & HoldAmbienceRequest) == 0)
		{
			if (Ambience < 1.0f)
			{
				Ambience = Ambience + AmbienceFadeStep;
			}
			if (1.0f < Ambience)
			{
				Ambience = 1.0f;
			}
		}
		else
		{
			if (0.0f < Ambience)
			{
				Ambience = Ambience - AmbienceFadeStep;
			}
			if (Ambience < 0.0f)
			{
				Ambience = 0.0f;
			}
		}

		// Lowered, the music aims at its level less half the voices' volume of it.
		const uint32 Lowering = static_cast<uint32>(Simulation::TruncateToInt64(
			Manager.Voices().Volume() * 0.5f * static_cast<float>(MusicLevel)));
		const int32 LoweredLevel = static_cast<int32>(MusicLevel - (Lowering < 128u ? Lowering : 127u));
		float LoweredTarget = 0.0f;
		if (LoweredLevel >= 0)
		{
			LoweredTarget = LoweredLevel < 128 ? static_cast<float>(LoweredLevel) : 127.0f;
		}

		const bool bAsked = (Requests & (LowerMusicRequest | HoldAmbienceRequest)) != 0;
		Requests &= ~(LowerMusicRequest | HoldAmbienceRequest);
		const bool bLower = Manager.Voices().IsPlaying() || bAsked;
		if (bLower != bMusicLowered)
		{
			LoweringFrames = 0;
		}
		bMusicLowered = bLower;
		// Without an easing out, every build's arithmetic is the same.
		const float Progress = Simulation::EasedProgress(LoweringFrames, 0, MusicEasingFrames, 0, 0,
			Simulation::EMultiplyAdd::Rounded);
		++LoweringFrames;
		const float Target = bLower ? LoweredTarget : static_cast<float>(MusicLevel);
		EasedMusic = static_cast<uint32>(Simulation::TruncateToInt32(Progress * (Target - static_cast<float>(EasedMusic))))
			+ EasedMusic;

		const float EffectsVolume = RaisedLevel(static_cast<float>(EffectsLevel));
		Manager.SetCategoryVolume(Category::Music, LevelByte(RaisedLevel(static_cast<float>(EasedMusic))));
		Manager.SetCategoryVolume(Category::Effects, LevelByte(EffectsVolume));
		Manager.SetCategoryVolume(Category::Interface, LevelByte(EffectsVolume));
		Manager.SetCategoryVolume(Category::Ambience, LevelByte(EffectsVolume * Ambience));
		Manager.SetCategoryVolume(Category::Characters, static_cast<uint8>(VoicesLevel));
		Manager.SetCategoryVolume(Category::Voices, static_cast<uint8>(VoicesLevel));
		Manager.SetCategoryVolume(Category::Scenes, static_cast<uint8>(SceneVoicesLevel));
	}

	int32 FRefinedSound::PlayEffect(int32 Number, const FSoundPoint* Point, int32 Level)
	{
		int32 Cue = Number;
		if (Number < SoundNumbers::Records)
		{
			Cue = SoundNumbers::RefinedCue(Number, -1, -1, 0, -1);
			if (Cue < 0)
			{
				return 0;
			}
		}
		return Manager.Effects().Play(Cue, -1, Point, Level, 0, false);
	}

	void FRefinedSound::PauseEffects(bool bPause)
	{
		Manager.Effects().PauseAll(bPause);
	}

	void FRefinedSound::PlayMusic(int32 Cue, uint32 StartTime)
	{
		FStreamPlayer& Player = Manager.Music();
		if (Player.Cue() == Cue)
		{
			return;
		}
		Player.SetFadeInTime(StartTime != 0 ? ContinueFadeIn : 0);
		Player.Play(Cue, false, StartTime);
	}

	void FRefinedSound::StopMusic(int32 FadeOutTime)
	{
		Manager.Music().Stop(FadeOutTime);
	}

	void FRefinedSound::PlayClassicMusic(int32 Number, bool bPaused) { PlayClassicMusic(Number, SoundNumbers::ClassicMusicOf(Number).Music, bPaused); }

	void FRefinedSound::PlayClassicMusic(int32 Number, int32 Cue, bool bPaused)
	{
		if (0 < Cue)
		{
			Manager.Music().SetFadeInTime(0);
			Manager.Music().Play(Cue, bPaused, 0);
		}
		if (const int32 Along = SoundNumbers::ClassicMusicOf(Number).Ambience; 0 < Along) { Manager.StageMusic().Play(Along, bPaused, 0); }
	}

	void FRefinedSound::PauseMusic(bool bPause)
	{
		Manager.Music().Pause(bPause);
		Manager.StageMusic().Pause(bPause);
	}

	int32 FRefinedSound::MusicCue() const { return Manager.Music().Cue(); }
	uint32 FRefinedSound::MusicTime() const { return Manager.Music().Time(); }
	int32 FRefinedSound::MusicLength() const { return Manager.CueLength(MusicCue()); }
	bool FRefinedSound::IsMusicPlaying() const { return Manager.Music().IsPlaying(); }
	bool FRefinedSound::IsMusicPreparing() const { return Manager.Music().IsPreparing(); }

	void FRefinedSound::PlayVoice(int32 Number, bool bPaused, uint32 StartTime, bool bEnglish)
	{
		const int32 Cue = Number < SoundNumbers::Voices ? SoundNumbers::VoiceCue(Number) : Number;
		Manager.Voices().Play((bEnglish && bHasEnglish ? SoundNumbers::English : 0) + Cue, bPaused, StartTime);
	}

	void FRefinedSound::StopVoice(int32 FadeOutTime)
	{
		Manager.Voices().Stop(FadeOutTime);
	}

	void FRefinedSound::PauseVoice() { Manager.Voices().Pause(true); }

	void FRefinedSound::ResumeVoice()
	{
		Manager.Voices().Pause(false);
	}

	bool FRefinedSound::IsVoicePlaying() const
	{
		return Manager.Voices().IsPlaying();
	}

	bool FRefinedSound::IsVoicePreparing() const
	{
		return Manager.Voices().IsPreparing();
	}

	int32 FRefinedSound::VoiceSteps() const
	{
		const int32 Cue = Manager.Voices().Cue();
		return Cue >= 0 ? Simulation::TruncateToInt32(Manager.CueSteps(Cue)) : 0;
	}

	void FRefinedSound::StopAmbience() { Manager.StageMusic().Stop(-1); }

	void FRefinedSound::EnterStage(std::string_view Stage)
	{
		// The game takes at most 259 characters of the name, then cuts it at its first '-'.
		Stage = Stage.substr(0, 259);
		Stage = Stage.substr(0, Stage.find('-'));
		SoundNumbers::FStageSound Sound;
		std::string_view Snapshot = "DEFAULT";
		if (SoundNumbers::FindStageSound(Stage, Sound))
		{
			if (Manager.StageMusic().Cue() != Sound.Music)
			{
				Manager.StageMusic().Play(Sound.Music, false, 0);
			}
			Snapshot = Sound.Snapshot;
		}
		else
		{
			Manager.StageMusic().Stop(-1);
		}
		// The table's snapshots' names are a few letters each.
		std::array<char, 32> Name{};
		constexpr std::string_view Prefix = "Snapshot_";
		Prefix.copy(Name.data(), Prefix.size());
		const size_t Length = Prefix.size() + Snapshot.copy(Name.data() + Prefix.size(), Name.size() - Prefix.size());
		Manager.ApplySnapshot(std::string_view(Name.data(), Length));
	}
}
