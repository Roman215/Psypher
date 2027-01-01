#include "Sound/Cri/AtomExLibrary.h"
#include "Sound/Cri/AtomRack.h"

#include "Formats/Cri/HcaHeader.h"
#include "Foundation/BigEndian.h"
#include "Simulation/Math/SingleFloat.h"
#include "Support/AtomStreamDigests.h"
#include "Support/Outcome.h"
#include "Support/SoundBanks.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Cri;
using namespace Psypher::Tests;

namespace
{
	constexpr uint32 FramesACall = 864;
	/** The game's effect players and its stream players' own, made at start-up in that order. */
	constexpr uint32 EffectPlayers = 64;
	constexpr uint32 StreamPlayers = 3;
	constexpr uint32 Categories = 7;

	enum class EAction : uint8
	{
		Play,
		Stop,
		Pause,
		Resume,
		Fades,
	};

	/** One of the game's calls on a stream player (0, 1, 2: the manager's three) before a server call: a play of a cue
	 * (from a start time, perhaps paused), a stop (with a fade-out time, -1 for the player's own), a pause or resume, or
	 * the player's own fade times (in, out). */
	struct FStreamCall
	{
		uint32 Call = 0;
		uint32 Stream = 0;
		EAction Action = EAction::Play;
		const char* Bank = "";
		uint32 Cue = 0;
		uint32 StartTime = 0;
		bool bPaused = false;
		int32 FadeIn = 0;
		int32 FadeOut = -1;
	};

	FStreamCall Play(uint32 Call, uint32 Stream, const char* Bank, uint32 Cue, uint32 StartTime = 0, bool bPaused = false)
	{
		return {Call, Stream, EAction::Play, Bank, Cue, StartTime, bPaused};
	}

	FStreamCall Stop(uint32 Call, uint32 Stream, int32 FadeOut)
	{
		return {Call, Stream, EAction::Stop, "", 0, 0, false, 0, FadeOut};
	}

	FStreamCall Pause(uint32 Call, uint32 Stream, bool bPause)
	{
		return {Call, Stream, bPause ? EAction::Pause : EAction::Resume};
	}

	FStreamCall Fades(uint32 Call, uint32 Stream, int32 In, int32 Out)
	{
		return {Call, Stream, EAction::Fades, "", 0, 0, false, In, Out};
	}

	struct FScriptedSnapshot
	{
		uint32 Call = 0;
		const char* Name = "";
	};

	struct FScriptedVolume
	{
		uint32 Call = 0;
		uint32 Level = 0;
	};

	struct FStreamCase
	{
		std::vector<const char*> Banks;
		std::vector<FStreamCall> Calls;
		uint32 Count = 0;
		const char* Setting = "FX_NONE";
		std::vector<FScriptedSnapshot> Snapshots;
		std::vector<FScriptedVolume> Volumes;
	};

	/**
	 * The music: a loop on the stage music's player; a piece of 51 s started 50,500 ms in, played to its end; a loop
	 * continued 30,000 ms in, faded in over 1,000 ms; another loop played over the first, each fading over 500 ms; the
	 * same loop on each stream player in turn, the third start stopping the oldest by the cue's limit; a loop stopped and
	 * faded out over its player's own 300 ms; a loop paused and resumed. The scenes' voices: one while the music plays
	 * (both of the stereo pool); one started 73,600 ms in, played to its end; one started paused and resumed. The
	 * characters' voices, of the mono pool's one voice: a second played over the first, taking its voice; the cue of two
	 * waves started 8,900 ms in and 10,000 ms in. The music cross-faded into itself 20,000 ms on; and the game's setting:
	 * a loop and a character's voice of Classic's under a stage's snapshot as the options' volumes change.
	 */
	const std::vector<FStreamCase>& Cases()
	{
		static const std::vector<FStreamCase> List = {
			{{"bgm"}, {Play(0, 1, "bgm", 3)}, 24},
			{{"bgm"}, {Play(0, 1, "bgm", 2, 50500)}, 48},
			{{"bgm"}, {Fades(0, 1, 1000, 0), Play(0, 1, "bgm", 4, 30000)}, 72},
			{{"bgm"}, {Fades(0, 1, 500, 500), Play(0, 1, "bgm", 5), Play(20, 1, "bgm", 6)}, 96},
			{{"bgm"}, {Play(0, 0, "bgm", 7), Play(2, 1, "bgm", 7), Play(4, 2, "bgm", 7)}, 24},
			{{"bgm"}, {Fades(0, 1, 0, 300), Play(0, 1, "bgm", 8), Stop(16, 1, -1)}, 72},
			{{"bgm"}, {Play(0, 1, "bgm", 9), Pause(8, 1, true), Pause(16, 1, false)}, 32},
			{{"bgm", "event_us"}, {Play(0, 1, "bgm", 3), Play(2, 2, "event_us", 1000201)}, 24},
			{{"event_us"}, {Play(0, 2, "event_us", 1000201, 73600)}, 48},
			{{"event_us"}, {Play(0, 2, "event_us", 1000203, 0, true), Pause(8, 2, false)}, 24},
			{{"npc_re"}, {Play(0, 2, "npc_re", 501), Play(10, 2, "npc_re", 503)}, 40},
			{{"npc_re"}, {Play(0, 2, "npc_re", 502, 8900)}, 24},
			{{"npc_re"}, {Play(0, 2, "npc_re", 502, 10000)}, 20},
			{{"bgm"}, {Fades(0, 1, 200, 200), Play(0, 1, "bgm", 3), Play(10, 1, "bgm", 3, 20000)}, 48},
			{{"bgm", "npc_or"}, {Play(0, 1, "bgm", 3), Play(4, 2, "npc_or", 501)}, 32, "FX_DEFAULT",
				{{0, "Snapshot_TYPE2"}}, {{0, 100}, {12, 50}, {20, 127}}},
		};
		return List;
	}

	/** The channels of the first wave a cue's tracks play, as the game asks the sheet for its waveform. */
	uint32 CueChannels(const FCueSheet& Sheet, uint32 CueId)
	{
		const FCue* Cue = Sheet.FindCue(CueId);
		REQUIRE(Cue);
		for (const uint16 Track : Sheet.Sequences()[Cue->ReferenceIndex].Tracks)
		{
			const std::vector<uint8>& Events = Sheet.CommandLists()[Sheet.Tracks()[Track].Event];
			for (std::size_t At = 0; At + 3 <= Events.size(); At += 3 + Events[At + 2])
			{
				constexpr uint16 PlayItem = 2000;
				if (BigEndian::ReadU16(Events, At) == PlayItem)
				{
					const FSynth& Synth = Sheet.Synths()[BigEndian::ReadU16(Events, At + 5)];
					return Sheet.Waveforms()[Synth.Items[0].Index].Channels;
				}
			}
		}
		FAIL("a cue playing no wave");
		return 0;
	}

	/** One of the manager's stream players: its two players (the one that plays first), its playback, its fade times. */
	struct FStreamPlayer
	{
		FAtomExPlayer* Current = nullptr;
		FAtomExPlayer* Other = nullptr;
		uint32 Playback = 0;
		int32 FadeIn = 0;
		int32 FadeOut = 0;

		/** As the game's stream player plays a cue: what plays faded out, the two players swapped, the cue started on
		 * the other with its start time, fade times, the voice pool for its channels, a whole volume and its pause. */
		uint32 Play(FAtomExLibrary& Library, FAtomExCueSheet& Sheet, const FStreamCall& Call)
		{
			if (Playback != 0)
			{
				Current->SetFadeOutTime(FadeOut);
				Current->Stop();
			}
			std::swap(Current, Other);
			FAtomExPlayer& Player = *Current;
			Player.SetStartTime(Call.StartTime);
			Player.SetCue(Sheet, Call.Cue);
			Player.SetFadeInTime(FadeIn);
			Player.SetFadeOutTime(FadeOut);
			Player.SetVoicePool(CueChannels(Sheet.Sheet(), Call.Cue) == 2 ? FAtomExLibrary::StereoStreamPool
				: FAtomExLibrary::MonoStreamPool);
			Player.ResetParameters();
			Player.SetVolume(1.0f);
			Playback = Player.Start();
			Player.Pause(Call.bPaused);
			Library.PausePlayback(Playback, Call.bPaused);
			return Playback;
		}

		/** As the game's stream player stops: while its playback prepares or plays, faded out over the time given or its
		 * own. */
		void Stop(FAtomExLibrary& Library, int32 Fade)
		{
			const EAtomExPlaybackStatus Status = Library.Status(Playback);
			if (Status == EAtomExPlaybackStatus::Preparing || Status == EAtomExPlaybackStatus::Playing)
			{
				Current->SetFadeOutTime(Fade >= 0 ? Fade : FadeOut);
				Current->Stop();
			}
			Playback = 0;
		}
	};

	FSoundConfiguration ReadConfiguration(const FFoundRelease& Release)
	{
		TResult<FGameFiles> Files = FGameFiles::Open(Release, ELanguage::English);
		REQUIRE(Files);
		TResult<std::vector<uint8>> Bytes = Files->Read("Sound/os_sound.acf");
		REQUIRE(Bytes);
		TResult<FSoundConfiguration> Configuration = FSoundConfiguration::Parse(*Bytes);
		REQUIRE(Configuration);
		return std::move(*Configuration);
	}

	std::string DigestCase(const FStreamCase& Case, std::map<std::string, FTestBank>& Banks, const FFoundRelease& Release,
		const FSoundConfiguration& Configuration)
	{
		// Each bank loaded afresh, with its stream archive, as the original's library loads it.
		std::map<std::string, std::unique_ptr<FAtomExCueSheet>> Sheets;
		for (const char* Name : Case.Banks)
		{
			auto Found = Banks.find(Name);
			if (Found == Banks.end())
			{
				Found = Banks.emplace(Name, OpenTestBank(Release, Name)).first;
			}
			Sheets.emplace(Name, std::make_unique<FAtomExCueSheet>(Found->second.Sheet, Found->second.Stream));
		}

		FAtomRack Rack(AtomSpeakers, 48000, 8);
		FAtomExLibrary Library(Rack, Configuration, Case.Setting);
		for (uint32 Player = 0; Player < EffectPlayers; ++Player)
		{
			Library.CreatePlayer();
		}
		// Each stream player's two, made and given faders as the game's start-up does.
		std::vector<FStreamPlayer> Streams(StreamPlayers);
		for (FStreamPlayer& Stream : Streams)
		{
			for (FAtomExPlayer** Made : {&Stream.Current, &Stream.Other})
			{
				*Made = &Library.CreatePlayer();
				(*Made)->AttachFader();
				(*Made)->SetFadeInTime(0);
				(*Made)->SetFadeOutTime(0);
			}
		}
		std::vector<uint32> Named;
		for (const FStreamCall& Call : Case.Calls)
		{
			if (std::find(Named.begin(), Named.end(), Call.Stream) == Named.end())
			{
				Named.push_back(Call.Stream);
			}
		}
		std::sort(Named.begin(), Named.end());

		FOutcome Out;
		std::vector<uint32> Playbacks;
		std::vector<uint32> Chunks;
		for (uint32 Call = 0; Call < Case.Count; ++Call)
		{
			for (const FScriptedSnapshot& Snapshot : Case.Snapshots)
			{
				if (Snapshot.Call == Call)
				{
					Library.ApplySnapshot(Snapshot.Name);
				}
			}
			for (const FScriptedVolume& Volume : Case.Volumes)
			{
				for (uint32 Category = 0; Volume.Call == Call && Category < Categories; ++Category)
				{
					Library.SetCategoryVolume(Category, static_cast<float>(Volume.Level) / 127.0f);
				}
			}
			for (const FStreamCall& Scripted : Case.Calls)
			{
				if (Scripted.Call != Call)
				{
					continue;
				}
				FStreamPlayer& Stream = Streams[Scripted.Stream];
				switch (Scripted.Action)
				{
				case EAction::Play:
					Playbacks.push_back(Stream.Play(Library, *Sheets.at(Scripted.Bank), Scripted));
					break;
				case EAction::Stop:
					Stream.Stop(Library, Scripted.FadeOut);
					break;
				case EAction::Pause:
				case EAction::Resume:
					Stream.Current->Pause(Scripted.Action == EAction::Pause);
					break;
				case EAction::Fades:
					Stream.FadeIn = Scripted.FadeIn;
					Stream.FadeOut = Scripted.FadeOut;
					break;
				}
			}
			Chunks.clear();
			Library.Run(FramesACall, [&](uint32 Frames, std::span<float* const> Speakers)
				{
					Chunks.push_back(Frames);
					for (float* Speaker : Speakers)
					{
						for (uint32 Frame = 0; Frame < Frames; ++Frame)
						{
							Chunks.push_back(Simulation::FloatBits(Speaker[Frame]));
						}
					}
				});
			for (const uint32 Playback : Playbacks)
			{
				Out.U8(static_cast<uint32>(Library.Status(Playback)));
			}
			for (const uint32 Stream : Named)
			{
				Out.U8(static_cast<uint32>(Streams[Stream].Current->Status()));
			}
			for (const uint32 Word : Chunks)
			{
				Out.U32(Word);
			}
		}
		return Out.Digest();
	}
}

TEST_CASE("CRI's library plays the music's and voices' cues on the game's stream players as the original does",
	"[Sound][Cri]")
{
	const FFoundRelease Release = RequireSoundRelease();
	const FSoundConfiguration Configuration = ReadConfiguration(Release);
	std::map<std::string, FTestBank> Banks;
	REQUIRE(Cases().size() == AtomStreamDigests::Stream.size());
	for (std::size_t Index = 0; Index < Cases().size(); ++Index)
	{
		INFO("case " << Index);
		CHECK(DigestCase(Cases()[Index], Banks, Release, Configuration) == AtomStreamDigests::Stream[Index]);
	}
}

TEST_CASE("A streamed wave is read in pieces, what plays first before the rest", "[Sound][Cri]")
{
	constexpr std::size_t Piece = FAtomExStreamWave::PieceSize;
	constexpr std::size_t Before = 100;
	std::vector<uint8> Bytes(Before + Piece * 5 + 1000);
	for (std::size_t At = 0; At < Bytes.size(); ++At)
	{
		Bytes[At] = static_cast<uint8>(At % 251 + 1);
	}
	const std::vector<uint8> Whole(Bytes.begin() + Before, Bytes.end());
	const FByteSourcePtr Archive = MakeHeldSource(std::move(Bytes));

	FAtomExStreamWave Wave(Archive, Before, Whole.size());
	REQUIRE(Wave.Bytes().size() == Whole.size());
	REQUIRE(Wave.ReadFor(0));
	CHECK(std::equal(Whole.begin(), Whole.begin() + Piece * 2, Wave.Bytes().begin()));
	CHECK(Wave.Bytes()[Piece * 2] == 0);
	CHECK_FALSE(Wave.IsWhole());
	uint32 More = 0;
	while (Wave.ReadOn())
	{
		++More;
	}
	CHECK(More == 4);
	CHECK(Wave.IsWhole());
	CHECK(std::equal(Whole.begin(), Whole.end(), Wave.Bytes().begin(), Wave.Bytes().end()));

	FAtomExStreamWave AtOnce(Archive, Before, Whole.size());
	CHECK(AtOnce.ReadAll());
	CHECK(std::equal(Whole.begin(), Whole.end(), AtOnce.Bytes().begin(), AtOnce.Bytes().end()));

	FAtomExStreamWave Short(Archive, Before, Whole.size() + 1);
	CHECK(Short.ReadFor(0));
	CHECK_FALSE(Short.ReadAll());
	CHECK_FALSE(FAtomExStreamWave(Archive, Before + Whole.size(), 10).ReadFor(0));
}

TEST_CASE("Music read in pieces sounds as music read whole, over its loop's end and wherever it starts", "[Sound][Cri]")
{
	const FFoundRelease Release = RequireSoundRelease();
	const FSoundConfiguration Configuration = ReadConfiguration(Release);
	const FTestBank Bank = OpenTestBank(Release, "bgm");
	constexpr uint32 Cue = 3;
	const auto Heard = [&](bool bWhole, uint32 StartTime, uint32 Calls)
	{
		FAtomExCueSheet Sheet(Bank.Sheet, Bank.Stream);
		const std::shared_ptr<FAtomExStreamWave> Wave = Sheet.StreamWave(*Sheet.CueWaveform(Cue));
		REQUIRE(Wave);
		REQUIRE(FAtomExStreamWave::PieceSize * 6 < Wave->Bytes().size());
		if (bWhole)
		{
			REQUIRE(Wave->ReadAll());
		}
		FAtomRack Rack(AtomSpeakers, 48000, 8);
		FAtomExLibrary Library(Rack, Configuration, "FX_NONE");
		FAtomExPlayer& Player = Library.CreatePlayer();
		Player.SetStartTime(StartTime);
		Player.SetCue(Sheet, Cue);
		Player.SetVoicePool(FAtomExLibrary::StereoStreamPool);
		REQUIRE(Player.Start() != 0);
		FOutcome Out;
		bool bSounds = false;
		for (uint32 Call = 0; Call < Calls; ++Call)
		{
			Library.Run(FramesACall, [&](uint32 Frames, std::span<float* const> Speakers)
				{
					for (const float* Speaker : Speakers)
					{
						for (uint32 Frame = 0; Frame < Frames; ++Frame)
						{
							Out.U32(Simulation::FloatBits(Speaker[Frame]));
							bSounds = bSounds || Speaker[Frame] != 0.0f;
						}
					}
				});
			CHECK((Call != 0 || Wave->IsWhole() == bWhole));
		}
		CHECK(Wave->IsWhole());
		CHECK(bSounds);
		return Out.Digest();
	};

	FAtomExCueSheet Sheet(Bank.Sheet, Bank.Stream);
	const std::shared_ptr<FAtomExStreamWave> Wave = Sheet.StreamWave(*Sheet.CueWaveform(Cue));
	REQUIRE(Wave);
	REQUIRE(Wave->ReadFor(0));
	const TResult<FHcaHeader> Header = FHcaHeader::Parse(Wave->Bytes());
	REQUIRE(Header);
	REQUIRE(Header->bHasLoop);
	const auto LoopEnd = static_cast<uint32>(Header->LoopEndSample() * 1000 / Header->Rate);
	for (const uint32 StartTime : {uint32{0}, LoopEnd / 2, LoopEnd - 200, LoopEnd + 5000})
	{
		INFO("from " << StartTime << " ms");
		CHECK(Heard(false, StartTime, 60) == Heard(true, StartTime, 60));
	}
}

TEST_CASE("CRI's library starts every cue of the music's and voices' banks", "[Sound][Cri]")
{
	const FFoundRelease Release = RequireSoundRelease();
	const FSoundConfiguration Configuration = ReadConfiguration(Release);
	for (const char* Name : {"bgm", "event", "event_us", "npc_re", "npc_or"})
	{
		const FTestBank Bank = OpenTestBank(Release, Name);
		FAtomExCueSheet Sheet(Bank.Sheet, Bank.Stream);
		const std::vector<FCue>& BankCues = Bank.Sheet.Cues();
		for (std::size_t First = 0; First < BankCues.size(); First += FAtomExLibrary::MostPlaybacks)
		{
			FAtomRack Rack(AtomSpeakers, 48000, 8);
			FAtomExLibrary Library(Rack, Configuration, "FX_NONE");
			FAtomExPlayer& Player = Library.CreatePlayer();
			const std::size_t End = std::min<std::size_t>(BankCues.size(), First + FAtomExLibrary::MostPlaybacks);
			for (std::size_t Index = First; Index < End; ++Index)
			{
				INFO(Name << " cue " << BankCues[Index].Id);
				Player.SetCue(Sheet, BankCues[Index].Id);
				CHECK(Player.Start() != 0);
			}
		}
	}
}
