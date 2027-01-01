#include "Sound/Cri/AtomExLibrary.h"

#include "AtomCueLists.h"
#include "AtomExAisacs.h"
#include "Sound/Cri/AtomCueCommands.h"

#include <algorithm>
#include <utility>

namespace Psypher::Cri
{
	using namespace CueLists;

	namespace
	{
		/** The game's voice pools: their voices, channels and greatest rate; the effects' for sounds in memory, the
		 * others for streamed sounds. */
		constexpr uint32 MonoVoices = 32;
		constexpr uint32 StereoVoices = 23;
		constexpr uint32 MostRate = 96000;
		constexpr uint32 StereoStreamVoices = 4;
		constexpr uint32 MonoStreamVoices = 1;
		constexpr uint32 MostStreamRate = 48000;
		constexpr uint32 ServerRate = 60;
		constexpr int32 GreatestSeed = 0x7FFFFFFF;
	}

	FAtomExPlayer::FAtomExPlayer(FAtomExLibrary& Owner, uint32 FirstSeed, uint32 SecondSeed)
		: Library(Owner)
		, Random{FAtomRandom::Seeded(FirstSeed), FAtomRandom::Seeded(SecondSeed)}
	{
	}

	void FAtomExPlayer::SetCue(FAtomExCueSheet& CueSheet, uint32 CueId)
	{
		Sheet = &CueSheet;
		Cue = CueId;
	}

	uint32 FAtomExPlayer::Start()
	{
		return Library.Start(*this);
	}

	void FAtomExPlayer::Stop()
	{
		Library.Stop(*this);
	}

	void FAtomExPlayer::Update()
	{
		Library.Update(*this);
	}

	void FAtomExPlayer::Pause(bool bPause)
	{
		Library.Pause(*this, bPause);
	}

	void FAtomExPlayer::AttachFader()
	{
		Library.AttachFader(*this);
	}

	void FAtomExPlayer::SetFadeInTime(int32 Milliseconds)
	{
		if (Fader)
		{
			Fader->InTime = Milliseconds;
		}
	}

	void FAtomExPlayer::SetFadeOutTime(int32 Milliseconds)
	{
		if (Fader)
		{
			Fader->OutTime = Milliseconds;
		}
	}

	EAtomExPlayerStatus FAtomExPlayer::Status() const
	{
		// Its fader keeps it preparing while it waits to fade in what it started.
		if (OwnStatus == EAtomExPlayerStatus::Playing && Fader && Fader->Current != FAtomExFader::FadedOut
			&& Fader->Status == FAtomExFader::EStatus::Starting)
		{
			return EAtomExPlayerStatus::Preparing;
		}
		return OwnStatus;
	}

	FAtomExLibrary::FAtomExLibrary(FAtomRack& Rack, const FSoundConfiguration& Settings, std::string_view DspSetting)
		: Mixer(Rack)
		, Configuration(Settings)
		, Server(Rack)
		, MonoPool(Rack, EffectPool, false, MonoVoices, 1, MostRate, ServerRate)
		, StereoPool(Rack, EffectPool, false, StereoVoices, 2, MostRate, ServerRate)
		, StereoStreams(Rack, StereoStreamPool, true, StereoStreamVoices, 2, MostStreamRate, ServerRate)
		, MonoStreams(Rack, MonoStreamPool, true, MonoStreamVoices, 1, MostStreamRate, ServerRate)
		, Pools{&MonoPool, &StereoPool, &MonoStreams, &StereoStreams}
		, GroupSounds(Settings.VoiceLimitGroups().size(), 0)
	{
		if (const FDspSetting* Setting = Configuration.FindDspSetting(DspSetting))
		{
			Buses = Setting->Buses;
			if (FAtomExDspSetting::Carried(*Setting, Rack.BusCount()))
			{
				Dsp.emplace(Rack, *Setting);
			}
		}
		// Served in the order they were made.
		for (const FAtomVoicePool* Pool : {&MonoPool, &StereoPool, &StereoStreams, &MonoStreams})
		{
			for (const std::unique_ptr<FAtomPlayer>& Player : Pool->Players())
			{
				Server.Add(*Player);
			}
		}
		for (const FSoundCategory& Category : Configuration.Categories())
		{
			FAtomExParameters Parameters;
			Parameters.Set(EAtomExParameter::CategoryPaused, 0.0f);
			Categories.emplace_back(Category.Id, Parameters);
		}
		Playbacks.reserve(MostPlaybacks);
		Sounds.reserve(MostPlaybacks);
	}

	FAtomExPlayer& FAtomExLibrary::CreatePlayer()
	{
		const uint32 First = static_cast<uint32>(Random.Draw(0, GreatestSeed));
		const uint32 Second = static_cast<uint32>(Random.Draw(0, GreatestSeed));
		Players.push_back(std::make_unique<FAtomExPlayer>(*this, First, Second));
		return *Players.back();
	}

	EAtomExPlaybackStatus FAtomExLibrary::Status(uint32 Id) const
	{
		return StatusOf(Id);
	}

	FAtomVoiceCount FAtomExLibrary::VoiceCount(uint32 Identifier) const
	{
		FAtomVoiceCount Count;
		for (const FAtomVoicePool* Pool : Pools)
		{
			if (Pool->Identifier() == Identifier)
			{
				Count.Used += Pool->UsedVoices();
				Count.Voices += static_cast<uint32>(Pool->Players().size());
			}
		}
		return Count;
	}

	FAtomVoiceCount FAtomExLibrary::VirtualVoices() const
	{
		return {static_cast<uint32>(std::max(Playbacks.size(), Sounds.size())), MostPlaybacks};
	}

	void FAtomExLibrary::ApplySnapshot(std::string_view Name)
	{
		if (Dsp)
		{
			Dsp->ApplySnapshot(Name);
		}
	}

	void FAtomExLibrary::SetOutputMatrix(std::span<const float, AtomSpeakers * AtomSpeakers> Matrix)
	{
		constexpr uint32 Master = 0;
		Mixer.Bus(Master).Routing.SetMatrix(AtomSpeakers, AtomSpeakers, Matrix);
	}

	void FAtomExLibrary::SetCategoryVolume(uint32 Category, float Volume)
	{
		for (auto& [Id, Parameters] : Categories)
		{
			if (Id == Category && Parameters.Store(EAtomExParameter::Volume, Volume))
			{
				ChangedCategories.push_back(Id);
			}
		}
	}

	bool FAtomExLibrary::CategoryChanged(const FPlayback& Playback) const
	{
		return Playback.Category
			&& std::find(ChangedCategories.begin(), ChangedCategories.end(), *Playback.Category) != ChangedCategories.end();
	}

	EAtomExPlaybackStatus FAtomExLibrary::StatusOf(uint32 Id) const
	{
		const FPlayback* Playback = FindPlayback(Id);
		return Playback ? StatusOf(*Playback) : EAtomExPlaybackStatus::Ended;
	}

	EAtomExPlaybackStatus FAtomExLibrary::StatusOf(const FPlayback& Playback) const
	{
		if (Playback.bEnded)
		{
			return EAtomExPlaybackStatus::Ended;
		}
		if (!Playback.bServed)
		{
			return EAtomExPlaybackStatus::Preparing;
		}
		// Preparing while its first sound waits to be set up.
		for (const FSound& Sound : Sounds)
		{
			if (Sound.Playback == Playback.Id)
			{
				return Sound.Stage == FSound::EStage::Playing ? EAtomExPlaybackStatus::Playing
					: EAtomExPlaybackStatus::Preparing;
			}
		}
		return EAtomExPlaybackStatus::Playing;
	}

	void FAtomExLibrary::PausePlayback(uint32 Id, bool bPause)
	{
		if (FPlayback* Playback = FindPlayback(Id))
		{
			SetPaused(*Playback, bPause ? PausedByPlayer : PausedByAll, bPause);
		}
	}

	void FAtomExLibrary::Update(const FAtomExPlayer& Player)
	{
		for (FPlayback& Playback : Playbacks)
		{
			if (Playback.Player == &Player && !Playback.bEnded)
			{
				Playback.Own = Player.Parameters;
				Playback.bUpdated = true;
			}
		}
	}

	void FAtomExLibrary::Pause(FAtomExPlayer& Player, bool bPause)
	{
		Player.bPaused = bPause;
		for (FPlayback& Playback : Playbacks)
		{
			if (Playback.Player == &Player && !Playback.bEnded)
			{
				SetPaused(Playback, bPause ? PausedByPlayer : PausedByAll, bPause);
			}
		}
	}

	void FAtomExLibrary::SetPaused(FPlayback& Playback, uint32 By, bool bPause)
	{
		Playback.Paused = bPause ? Playback.Paused | By : Playback.Paused & ~By;
		// The fader pauses with the playback its player started last (or with any, once that one is gone).
		FAtomExPlayer& Player = *Playback.Player;
		const FPlayback* Latest = FindPlayback(Player.LastStarted);
		if (Player.Fader && (!Latest || Latest == &Playback))
		{
			Player.Fader->bPaused = static_cast<uint8>(Playback.Paused & PausedByAll) != 0;
		}
	}

	void FAtomExLibrary::PlaySynth(FPlayback& Playback, uint32 TrackIndex, uint16 SynthIndex, int32 StartTime)
	{
		const FCueSheet& Sheet = Playback.Sheet->Sheet();
		const FSynth& Synth = Sheet.Synths()[SynthIndex];
		const FWaveform& Waveform = *WaveformOf(Sheet, SynthIndex);
		FAtomExParameters SynthParameters;
		// The play gives its synth's sound how far into its wave it starts.
		SynthParameters.Set(EAtomExParameter::StartTime, static_cast<float>(StartTime));
		FAtomCueSettings Settings;
		if (!ApplyCueCommands(ListOf(Sheet, Synth.Command), Sheet.StringValues(), Buses, Playback.Player->Random[1],
			SynthParameters, Settings) || Sounds.size() >= MostPlaybacks)
		{
			return;
		}
		if (Settings.VoiceControl)
		{
			Playback.VoiceControl = *Settings.VoiceControl;
		}
		uint8 Driven = 0;
		const FAtomExParameters Merged = MergeSources(Playback, TrackIndex, SynthParameters, Driven);

		const int32 Group = GroupOf(Synth);
		const uint32 Limit = Group >= 0 ? Configuration.VoiceLimitGroups()[static_cast<std::size_t>(Group)].Limit : 0;
		if (Group >= 0 && Limit == 0)
		{
			return;
		}
		const uint32 Serial = NextSerial++;
		const int32 Priority = Merged.Priority();
		// A sound refused a voice is still its track's until the voices' pass lets it go.
		const auto Refuse = [&Playback]
			{
				++Playback.Sounds;
				++Playback.Refused;
			};
		FSound* Replaced = nullptr;
		if (Group >= 0 && GroupSounds[static_cast<std::size_t>(Group)] >= Limit)
		{
			Replaced = SoundToReplace([Group](const FSound& Other) { return Other.Group == Group; }, Serial, Priority,
				Playback.VoiceControl);
			if (!Replaced)
			{
				Refuse();
				return;
			}
		}
		// A wave that is not the sheet's own to keep is kept by its sound, then by its voice's player as long as it reads it.
		std::span<const uint8> Wave;
		std::shared_ptr<const void> Owner;
		std::shared_ptr<FAtomExStreamWave> Stream;
		if (const std::shared_ptr<const std::vector<uint8>> Given = Playback.Sheet->ReplacedWave(Waveform))
		{
			Wave = *Given;
			Owner = Given;
		}
		else if (Waveform.bStreamed)
		{
			Stream = Playback.Sheet->StreamWave(Waveform);
			if (!Stream || !Stream->ReadFor(static_cast<uint32>(Merged.Find(EAtomExParameter::StartTime).value_or(0.0f))))
			{
				Refuse();
				return;
			}
			Wave = Stream->Bytes();
			Owner = Stream;
		}
		else
		{
			Wave = Sheet.MemoryWave(Waveform);
		}
		const uint32 Identifier = Playback.Player->VoicePool;
		FAtomVoicePool* Pool = nullptr;
		FAtomPlayer* Voice = AcquireVoice(Identifier, Waveform.Channels, Waveform.Rate, Waveform.bStreamed, Pool);
		if (!Voice)
		{
			// No voice free: the one of the lowest priority among the pools, of those the oldest, taken.
			FSound* Taken = SoundToReplace([&](const FSound& Other)
				{
					return Other.Pool->Fits(Identifier, Waveform.Channels, Waveform.Rate, Waveform.bStreamed);
				}, Serial, Priority, Playback.VoiceControl);
			if (!Taken)
			{
				Refuse();
				return;
			}
			if (Replaced && Replaced != Taken)
			{
				TakeVoice(*Replaced);
			}
			Replaced = nullptr;
			TakeVoice(*Taken);
			Voice = AcquireVoice(Identifier, Waveform.Channels, Waveform.Rate, Waveform.bStreamed, Pool);
		}
		if (Replaced)
		{
			TakeVoice(*Replaced);
		}
		Voice->Voice().Mixer().EnableModule(EAtomVoiceModule::Envelope, false);
		Voice->Stop();
		if (Stream && !Stream->IsWhole())
		{
			Reading.push_back(Stream);
		}
		FSound Sound{FAtomExVoice(*Voice, Wave, Waveform.Channels, Merged, std::move(Owner)), Pool, Playback.Id, TrackIndex,
			SynthParameters};
		Sound.Group = Group;
		Sound.Serial = Serial;
		Sound.Priority = Priority;
		Sounds.push_back(Sound);
		++Playback.Sounds;
		if (Group >= 0)
		{
			++GroupSounds[static_cast<std::size_t>(Group)];
		}
	}

	void FAtomExLibrary::ReadStreams()
	{
		std::erase_if(Reading, [](const std::weak_ptr<FAtomExStreamWave>& Read)
			{
				const std::shared_ptr<FAtomExStreamWave> Wave = Read.lock();
				return !Wave || !Wave->ReadOn();
			});
	}

	FAtomExParameters FAtomExLibrary::MergeSources(const FPlayback& Playback, uint32 TrackIndex,
		const FAtomExParameters& Synth, uint8& Given) const
	{
		const FCueSheet& Sheet = Playback.Sheet->Sheet();
		const FTrackPlay& Track = Playback.Tracks[TrackIndex];
		const FAtomExParameters* Category = CategoryParameters(Playback.Category);
		const std::array<const FAtomExParameters*, 5> Sources = {&Playback.SequenceParameters, &Track.Parameters,
			&Synth, &Playback.Own, Category};
		FAtomExParameters Merged;
		Merged.Merge(Playback.SequenceParameters);
		Given |= Aisacs::Apply(Sheet, Playback.Sequence->LocalAisacs, Sources, Merged);
		Merged.Merge(Track.Parameters);
		Given |= Aisacs::Apply(Sheet, Track.Track->LocalAisacs, Sources, Merged);
		Merged.Merge(Synth);
		Merged.Merge(Playback.Own);
		if (Category)
		{
			Merged.Merge(*Category);
		}
		return Merged;
	}

	template <typename FTakes>
	FAtomExLibrary::FSound* FAtomExLibrary::SoundToReplace(FTakes&& Takes, uint32 Serial, int32 Priority,
		uint8 VoiceControl)
	{
		// The lowest priority, of those the oldest (by the distance of its number from the new sound's, unsigned).
		FSound* Chosen = nullptr;
		uint32 Age = 0;
		for (FSound& Sound : Sounds)
		{
			if (Sound.bLost || !Takes(std::as_const(Sound)))
			{
				continue;
			}
			const uint32 Its = Serial - Sound.Serial;
			if (!Chosen || Sound.Priority < Chosen->Priority || (Sound.Priority == Chosen->Priority && Its >= Age))
			{
				Chosen = &Sound;
				Age = Its;
			}
		}
		constexpr uint8 PreferFirst = 1;
		if (!Chosen || (VoiceControl == PreferFirst ? Priority <= Chosen->Priority : Priority < Chosen->Priority))
		{
			return nullptr;
		}
		return Chosen;
	}

	void FAtomExLibrary::TakeVoice(FSound& Sound)
	{
		Sound.Voice.Player().Stop();
		Sound.Pool->Release(Sound.Voice.Player());
		Sound.bLost = true;
		if (Sound.Group >= 0)
		{
			--GroupSounds[static_cast<std::size_t>(Sound.Group)];
		}
	}

	int32 FAtomExLibrary::GroupOf(const FSynth& Synth) const
	{
		if (Synth.VoiceLimitGroup.empty())
		{
			return -1;
		}
		const std::vector<FVoiceLimitGroup>& Groups = Configuration.VoiceLimitGroups();
		for (std::size_t Index = 0; Index < Groups.size(); ++Index)
		{
			if (Groups[Index].Name == Synth.VoiceLimitGroup)
			{
				return static_cast<int32>(Index);
			}
		}
		return -1;
	}

	void FAtomExLibrary::ServeSounds()
	{
		for (FPlayback& Playback : Playbacks)
		{
			Playback.Sounds -= Playback.Refused;
			Playback.Refused = 0;
		}
		for (std::size_t Index = 0; Index < Sounds.size();)
		{
			FSound& Sound = Sounds[Index];
			const FPlayback* Playback = FindPlayback(Sound.Playback);
			const bool bPaused = Playback && Playback->Paused != 0;
			if (!Sound.bLost && Sound.Stage != FSound::EStage::Playing)
			{
				if (!AdvanceStage(Index))
				{
					++Index;
				}
				continue;
			}
			// A sound whose sources changed merges them again: after its player's update it gives all of them, after
			// its fader's the volume, after its category's the volume and its sends, after its AISACs' controls what
			// they drove and its sends. Each sound is updated before its player's end is seen.
			if (!Sound.bLost)
			{
				uint8 Given = 0;
				const bool bTimeChanged = Playback
					&& (Playback->bTimeChanged || Playback->Tracks[Sound.Track].bTimeChanged);
				const bool bCategoryChanged = Playback && CategoryChanged(*Playback);
				if (Playback && (bTimeChanged || bCategoryChanged || Playback->bUpdated || Playback->bFaderChanged))
				{
					Sound.Voice.SetParameters(MergeSources(*Playback, Sound.Track, Sound.Synth, Given));
					Given |= (bTimeChanged ? AtomExGiven::Sends : 0)
						| (bCategoryChanged ? AtomExGiven::Volume | AtomExGiven::Sends : 0)
						| (Playback->bFaderChanged ? AtomExGiven::Volume : 0) | (Playback->bUpdated ? AtomExGiven::All : 0);
				}
				Sound.Voice.Update(Given, bPaused);
			}
			const EAtomPlayerStatus Status = Sound.Voice.Player().Status();
			// A stopping sound is let go once its player has stopped as well as ended.
			if (!Sound.bLost && Status != EAtomPlayerStatus::Ended
				&& !(Sound.bStopping && Status == EAtomPlayerStatus::Stopped))
			{
				if (Sound.bStopping)
				{
					Sound.Voice.Player().Stop();
				}
				++Index;
				continue;
			}
			LetGo(Index);
		}
		for (FPlayback& Playback : Playbacks)
		{
			Playback.bUpdated = false;
			Playback.bFaderChanged = false;
		}
		ChangedCategories.clear();
	}

	bool FAtomExLibrary::AdvanceStage(std::size_t Index)
	{
		using EStage = FSound::EStage;
		FSound& Sound = Sounds[Index];
		// A sound stopped before its first update (awaiting the voice it took, or preparing) is let go at once.
		if (Sound.bStopping)
		{
			LetGo(Index);
			return true;
		}
		const FPlayback& Playback = *FindPlayback(Sound.Playback);
		while (Sound.Stage != EStage::Playing)
		{
			const EAtomPlayerStatus Status = Sound.Voice.Player().Status();
			if (Status == EAtomPlayerStatus::Ended || Status == EAtomPlayerStatus::Failed)
			{
				LetGo(Index);
				return true;
			}
			if (Status == EAtomPlayerStatus::Stopped)
			{
				// Set up (again, should its player have stopped since): readied and prepared, paused.
				const bool bWaited = Sound.Stage == EStage::Preparing;
				uint8 Driven = 0;
				Sound.Voice.SetParameters(MergeSources(Playback, Sound.Track, Sound.Synth, Driven));
				Sound.Voice.SetUp();
				Sound.Stage = EStage::Preparing;
				if (bWaited)
				{
					return false;
				}
				continue;
			}
			if (Sound.Stage == EStage::AwaitVoice || Status == EAtomPlayerStatus::Preparing)
			{
				return false;
			}
			// Prepared: its first update merges its sources again and gives it every parameter, and its pause, which
			// resumes it.
			uint8 Driven = 0;
			Sound.Voice.SetParameters(MergeSources(Playback, Sound.Track, Sound.Synth, Driven));
			Sound.Voice.Update(AtomExGiven::All, Playback.Paused != 0);
			Sound.Stage = EStage::Playing;
		}
		return false;
	}

	void FAtomExLibrary::SetUpWaitingSounds()
	{
		for (std::size_t Index = 0; Index < Sounds.size();)
		{
			if (Sounds[Index].bLost || Sounds[Index].Stage == FSound::EStage::Playing || !AdvanceStage(Index))
			{
				++Index;
			}
		}
	}

	void FAtomExLibrary::LetGo(std::size_t Index)
	{
		FSound& Sound = Sounds[Index];
		if (!Sound.bLost)
		{
			Sound.Pool->Release(Sound.Voice.Player());
			if (Sound.Group >= 0)
			{
				--GroupSounds[static_cast<std::size_t>(Sound.Group)];
			}
		}
		if (FPlayback* Owner = FindPlayback(Sound.Playback))
		{
			--Owner->Sounds;
		}
		Sounds.erase(Sounds.begin() + static_cast<std::ptrdiff_t>(Index));
	}

	void FAtomExLibrary::FinishPlaybacks()
	{
		// A playback let go gives back its place in its cue's limit.
		for (const FPlayback& Playback : Playbacks)
		{
			if (Playback.bServed && Playback.Id == Playback.Player->LastStarted)
			{
				Playback.Player->LastTime = Playback.Time;
			}
			if (Playback.bEnded)
			{
				Playback.Sheet->ReleaseCueLimit(Playback.Id);
			}
		}
		std::erase_if(Playbacks, [](const FPlayback& Playback) { return Playback.bEnded; });
		SettlePlayers();
	}

	void FAtomExLibrary::SettlePlayers()
	{
		for (const std::unique_ptr<FAtomExPlayer>& Each : Players)
		{
			FAtomExPlayer& Player = *Each;
			if (Player.OwnStatus == EAtomExPlayerStatus::Stopped)
			{
				continue;
			}
			bool bAny = false;
			bool bServed = false;
			for (const FPlayback& Playback : Playbacks)
			{
				if (Playback.Player == &Player)
				{
					bAny = true;
					bServed = bServed || Playback.bServed;
				}
			}
			if (bAny)
			{
				if (Player.OwnStatus == EAtomExPlayerStatus::Preparing && bServed)
				{
					Player.OwnStatus = EAtomExPlayerStatus::Playing;
				}
			}
			else if (Player.bStarted)
			{
				Player.OwnStatus = EAtomExPlayerStatus::PlayEnded;
			}
			else if (Player.StopCalls < 1)
			{
				Player.OwnStatus = EAtomExPlayerStatus::Stopped;
			}
			else
			{
				--Player.StopCalls;
			}
		}
	}

	FAtomExLibrary::FPlayback* FAtomExLibrary::FindPlayback(uint32 Id)
	{
		for (FPlayback& Playback : Playbacks)
		{
			if (Playback.Id == Id)
			{
				return &Playback;
			}
		}
		return nullptr;
	}

	const FAtomExLibrary::FPlayback* FAtomExLibrary::FindPlayback(uint32 Id) const
	{
		for (const FPlayback& Playback : Playbacks)
		{
			if (Playback.Id == Id)
			{
				return &Playback;
			}
		}
		return nullptr;
	}

	const FAtomExParameters* FAtomExLibrary::CategoryParameters(std::optional<uint32> Category) const
	{
		if (Category)
		{
			for (const auto& [Id, Parameters] : Categories)
			{
				if (Id == *Category)
				{
					return &Parameters;
				}
			}
		}
		return nullptr;
	}

	FAtomPlayer* FAtomExLibrary::AcquireVoice(uint32 Identifier, uint32 Channels, uint32 Rate, bool bStreamed,
		FAtomVoicePool*& From)
	{
		for (FAtomVoicePool* Pool : Pools)
		{
			if (Pool->Fits(Identifier, Channels, Rate, bStreamed))
			{
				if (FAtomPlayer* Voice = Pool->Acquire())
				{
					From = Pool;
					return Voice;
				}
			}
		}
		return nullptr;
	}
}
