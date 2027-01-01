#include "Sound/Cri/AtomExLibrary.h"
#include "Sound/Cri/AtomRack.h"

#include "Simulation/Math/SingleFloat.h"
#include "Support/AtomCueDigests.h"
#include "Support/Outcome.h"
#include "Support/SoundBanks.h"
#include "Support/XorShift32.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Cri;
using namespace Psypher::Tests;

namespace
{
	constexpr uint32 CaseSeed = 0x41544558u;
	/** The most server calls of a case of Cues. */
	constexpr uint32 DrawnCalls = 16;
	constexpr uint32 FramesACall = 864;
	/** The game's effect players and its stream players' own, made at start-up in that order. */
	constexpr uint32 EffectPlayers = 64;
	constexpr uint32 StreamPlayers = 6;

	struct FCueCase
	{
		const char* Bank;
		uint32 Cue;
	};

	/**
	 * Refined's: a loop released over 250 ms; short ones with a random pitch, plain, and of 60 ms; two tracks with
	 * random volumes, an attack and sends of their own; two tracks with random pitches; a fixed pitch; two tracks; two
	 * with decay and sustain; three with an attack; two with random pitches, decay and sustain; one plain; a short one of
	 * 170 ms; a looping pair with attacks and releases; a hold; a random volume of the 1-less kind; three tracks with
	 * pans; a stereo one; a stereo loop with a fixed pitch and its envelope. Classic's: a short one with a random pitch;
	 * two tracks with sends of their own; a plain one; three tracks with pans; a stereo one with three sends. Then waits:
	 * Refined's tracks waiting 10, 15, 20 (three tracks), 20 (one), 28 and 30 ms (three) before they play; tracks of one
	 * voice limit group past its limit, waiting 77, 125, 160 and 196 ms; Classic's waiting 30 ms, and 248 ms in a group
	 * past its limit.
	 */
	constexpr std::array<FCueCase, 36> Cues = {{
		{"all_re", 1000}, {"all_re", 100556}, {"all_re", 100641}, {"all_re", 100807}, {"all_re", 120103},
		{"all_re", 130260}, {"all_re", 150100}, {"all_re", 301752}, {"all_re", 492918}, {"all_re", 550106},
		{"all_re", 632205}, {"all_re", 651918}, {"all_re", 1140317}, {"all_re", 100618}, {"all_re", 100603},
		{"all_re", 100680}, {"all_re", 100617}, {"all_re", 100693}, {"all_re", 100684},
		{"all_or", 100554}, {"all_or", 120102}, {"all_or", 140320}, {"all_or", 462704}, {"all_or", 100805},
		{"all_re", 150351}, {"all_re", 100524}, {"all_re", 100814}, {"all_re", 100855}, {"all_re", 100523},
		{"all_re", 241451}, {"all_re", 100687}, {"all_re", 100826}, {"all_re", 150382}, {"all_re", 150384},
		{"all_or", 540110}, {"all_or", 150392},
	}};

	struct FSound
	{
		float Volume = 1.0f;
		float Pitch = 0.0f;
		float Pan = 0.0f;

		/** As the game's effect player may give them, each exact in single precision. */
		static FSound Draw(FXorShift32& Random)
		{
			FSound Sound;
			Sound.Volume = static_cast<float>(Random.Below(65)) / 64.0f;
			Sound.Pitch = Random.Below(2) == 0 ? 0.0f : static_cast<float>(static_cast<int32>(Random.Below(49)) - 24) * 50.0f;
			const uint32 Pick = Random.Below(4);
			Sound.Pan = Pick == 0 ? 0.0f
				: Pick < 3 ? static_cast<float>(static_cast<int32>(Random.Below(241)) - 120) / 4.0f
				: static_cast<float>(static_cast<int32>(Random.Below(361)) - 180);
			return Sound;
		}
	};

	/** A scripted call on the effect player of its place in the script. */
	constexpr uint32 OwnPlayer = ~0u;
	/** Scripted calls other than a start (whose cue is a cue id, from 1000): a stop (with a fade-out time, the fader's
	 * set first), a playing effect given a new volume, pan and pitch and updated, a pause and a resume. */
	constexpr uint32 Stop = 0;
	constexpr uint32 Move = 1;
	constexpr uint32 Pause = 2;
	constexpr uint32 Resume = 3;
	constexpr uint32 FirstCue = 1000;
	/** The DSP setting a case runs under, and the game's own. */
	constexpr const char* Plain = "FX_NONE";
	constexpr const char* GameSetting = "FX_DEFAULT";

	/** A snapshot of the DSP setting applied before a server call. */
	struct FScriptedSnapshot
	{
		uint32 Call = 0;
		const char* Name = "";
	};

	/** Every category's volume set from a level (0-127) before a server call. */
	struct FScriptedVolume
	{
		uint32 Call = 0;
		uint32 Level = 0;
	};

	/** The configuration's categories, by id. */
	constexpr uint32 Categories = 7;

	/** A case's options: whether it does what the game's effect manager does every frame, its DSP setting, the
	 * snapshots it applies and the categories' volumes it sets. */
	struct FScriptOptions
	{
		bool bStep = false;
		const char* Setting = Plain;
		std::vector<FScriptedSnapshot> Snapshots;
		std::vector<FScriptedVolume> Volumes;
	};

	const FScriptOptions Step{true};

	struct FScriptedStart
	{
		uint32 Call = 0;
		uint32 Cue = 0;
		uint32 Player = OwnPlayer;
		/** A start's fade-in time (a fader attached first) or a stop's fade-out time; -1 for none. */
		int32 Fade = -1;
	};

	struct FScript
	{
		const char* Bank;
		std::vector<FScriptedStart> Starts;
		uint32 Calls = 0;
		FScriptOptions Options;
	};

	/** A case as the game plays it: its every-frame step, its DSP setting, the snapshots it applies and the categories'
	 * volumes it sets. */
	FScriptOptions Game(std::vector<FScriptedSnapshot> Snapshots, std::vector<FScriptedVolume> Volumes = {})
	{
		return {true, GameSetting, std::move(Snapshots), std::move(Volumes)};
	}

	/**
	 * Cases of given starts over given calls: by chance with weights, two tracks of 50 each started three times, four of
	 * 25 twice; without repeat, five tracks started four times, Classic's twice, one track (the giant's death) twice;
	 * combos, of 500 ms with each track stopped by its end after 650 ms, started at once, quickly again twice (past its
	 * last track, back to its loop's) and again after its time, and of 300 ms without ends; ends, a looping wave stopped
	 * after 200 ms and released over 250, a stereo one stopped after 650 ms; loops, of waits alone after the sound, of
	 * plays on two tracks returning after 800 ms, Classic's of 33 ms waits after 918 ms, one with code 81; a group of one
	 * voice, a sound keeping its voice against a newer one (code 34) then one taking it, and the other way about; local
	 * AISACs, a track's pan swept over 300 ms after its events have ended (stereo), the other way started twice, a
	 * sequence's fade of 80 to 274 ms on a track chosen by chance, a track's fade from 160 ms, a track's fade to silence
	 * and its end, a track's rise from its start, two tracks' graphs (a fade, a pan) among four tracks with waits and
	 * ends, a fade after a wait of 233 ms and the end, a sequence's fade from 260 ms on a looping wave with a pitch, and
	 * Classic's two tracks each with its own fade from 0; a chance to play of 0, a track never played after its draw,
	 * with its sequence's AISAC, and the other cue so; stops, a loop released over 250 ms stopped after ten calls, a
	 * track's pan sweep stopped as it sweeps, loops of plays on two tracks stopped mid-loop, a cue stopped before it was
	 * ever served, the chance's cue stopped and, once it has ended, a cue whose random pitch its player draws after the
	 * chance's draw; updates, every call as the game's step does, a loop moved twice, stopped and released, a track's pan
	 * sweep moved as it sweeps, a short one ended, its player freed and started again; pauses, across a track's wait of
	 * 233 ms, and a loop paused, resumed, paused again, stopped while paused and resumed; faders, a loop faded in over
	 * 100 ms and stopped before its fade began, Classic's loop faded in over no time and out over 1,501 ms, a fade out
	 * over a track still waiting, a player's fader kept for its next start, which it holds and fades out over the last
	 * time set, a fade in paused, resumed and stopped over no time, a loop faded in over 100 ms and out over 300, and a
	 * second start on the player while the first plays; the game's DSP setting, Classic's two tracks with sends started
	 * twice (the first at volume 0) under TYPE1 changed to TYPE3 the call after, a loop sending to BUS2 under the
	 * stage's reverb changed by snapshots (TYPE2, TYPE4, then the setting's own) and stopped, Classic's stereo cue with
	 * three sends under TYPE5, and two tracks with sends of their own after the snapshot DEFAULT; the categories' volumes,
	 * a track's pan sweep as they change, and a loop sending to BUS2 under the game's setting as they change, are set to
	 * the same again, come back whole, fall to silence, and it is stopped.
	 */
	const std::vector<FScript>& Scripts()
	{
		static const std::vector<FScript> List = {
			{"all_re", {{0, 1058}, {2, 1058}, {5, 1058}}, 16},
			{"all_re", {{0, 100518}, {1, 100518}}, 16},
			{"all_re", {{0, 1050}, {1, 1050}, {2, 1050}, {3, 1050}}, 16},
			{"all_or", {{0, 603302}, {2, 603302}}, 16},
			{"all_re", {{0, 1083}, {4, 1083}}, 16},
			{"all_re", {{0, 100685}, {3, 100685}, {6, 100685}, {40, 100685}}, 48},
			{"all_re", {{0, 120236}, {2, 120236}, {30, 120236}}, 36},
			{"all_re", {{0, 100610}}, 32},
			{"all_re", {{0, 100683}}, 48},
			{"all_re", {{0, 100867}}, 24},
			{"all_re", {{0, 110268}}, 60},
			{"all_or", {{0, 362051}}, 64},
			{"all_re", {{0, 100850}}, 64},
			{"all_re", {{0, 110171}, {3, 110167}, {6, 110172}}, 32},
			{"all_re", {{0, 110167}, {3, 110171}, {6, 110169}}, 32},
			{"all_re", {{0, 100702}}, 30},
			{"all_re", {{0, 100703}, {4, 100703}}, 30},
			{"all_re", {{0, 100730}}, 48},
			{"all_re", {{0, 140349}}, 30},
			{"all_re", {{0, 150398}}, 30},
			{"all_re", {{0, 503014}}, 40},
			{"all_re", {{0, 100829}}, 96},
			{"all_re", {{0, 201050}}, 40},
			{"all_re", {{0, 100716}}, 60},
			{"all_or", {{0, 331915}}, 40},
			{"all_or", {{0, 100613}}, 30},
			{"all_or", {{0, 100637}}, 30},
			{"all_re", {{0, 1000}, {10, Stop, 0}}, 34},
			{"all_re", {{0, 100702}, {4, Stop, 0}}, 16},
			{"all_re", {{0, 110268}, {20, Stop, 0}}, 40},
			{"all_re", {{0, 100641}, {0, Stop, 0}}, 10},
			{"all_or", {{0, 100613}, {6, Stop, 0}, {28, 100554, 0}}, 44},
			{"all_re", {{0, 1000}, {4, Move, 0}, {9, Move, 0}, {14, Stop, 0}}, 40, Step},
			{"all_re", {{0, 100702}, {3, Move, 0}}, 30, Step},
			{"all_re", {{0, 100641}, {14, 100556, 0}}, 30, Step},
			{"all_re", {{0, 201050}, {2, Pause, 0}, {10, Resume, 0}}, 40, Step},
			{"all_re", {{0, 1000}, {3, Pause, 0}, {6, Resume, 0}, {9, Pause, 0}, {11, Stop, 0}, {14, Resume, 0}}, 40},
			{"all_re", {{0, 1000, 0, 100}, {0, Stop, 0, 300}}, 10},
			{"all_or", {{0, 100109, 0, 0}, {20, Stop, 0, 1501}}, 160, Step},
			{"all_re", {{0, 201050, 0, 0}, {3, Stop, 0, 1000}}, 10},
			{"all_re", {{0, 100610, 0, 0}, {8, Stop, 0, 100}, {62, 1000, 0}, {66, Stop, 0}}, 124, Step},
			{"all_re", {{0, 1000, 0, 200}, {4, Pause, 0}, {8, Resume, 0}, {14, Stop, 0, 0}}, 50},
			{"all_re", {{0, 1000, 0, 100}, {6, Stop, 0, 300}}, 80, Step},
			{"all_re", {{0, 1000, 0, 200}, {8, 100702, 0}}, 70},
			{"all_or", {{0, 120102}, {2, 120102}}, 40, Game({{0, "Snapshot_TYPE1"}, {1, "Snapshot_TYPE3"}})},
			{"all_re", {{0, 1000}, {60, Stop, 0}}, 80,
				Game({{10, "Snapshot_TYPE2"}, {30, "Snapshot_TYPE4"}, {50, ""}})},
			{"all_or", {{2, 100805}}, 40, Game({{0, "Snapshot_TYPE5"}})},
			{"all_re", {{0, 120103}}, 40, Game({{0, "Snapshot_DEFAULT"}})},
			{"all_re", {{0, 100702}}, 30, {false, Plain, {}, {{2, 90}, {6, 127}}}},
			{"all_re", {{0, 1000}, {40, Stop, 0}}, 60, Game({}, {{3, 63}, {5, 63}, {8, 127}, {20, 0}})},
		};
		return List;
	}

	struct FStart
	{
		uint32 Call = 0;
		uint32 Slot = 0;
		uint32 Cue = 0;
		FSound Sound;
		int32 Fade = -1;
	};

	struct FCase
	{
		std::string Bank;
		std::vector<FStart> Starts;
		uint32 Calls = DrawnCalls;
		FScriptOptions Options;

		/** A case of Cues (its cue and, half the time, a second of the same bank zero to three calls later), or of
		 * Scripts after them; each start on the effect player it names, else that of its place. */
		static FCase Draw(uint32 Index)
		{
			FXorShift32 Random(CaseSeed + Index);
			FCase Case;
			if (Index >= Cues.size())
			{
				const FScript& Script = Scripts()[Index - Cues.size()];
				Case.Bank = Script.Bank;
				Case.Calls = Script.Calls;
				Case.Options = Script.Options;
				for (const FScriptedStart& Start : Script.Starts)
				{
					const uint32 Slot = Start.Player == OwnPlayer ? static_cast<uint32>(Case.Starts.size()) : Start.Player;
					const bool bSounds = Start.Cue == Move || Start.Cue >= FirstCue;
					Case.Starts.push_back({Start.Call, Slot, Start.Cue, bSounds ? FSound::Draw(Random) : FSound{},
						Start.Fade});
				}
				return Case;
			}
			Case.Bank = Cues[Index].Bank;
			Case.Starts.push_back({0, 0, Cues[Index].Cue, FSound::Draw(Random)});
			if (Random.Below(2) == 0)
			{
				std::vector<uint32> SameBank;
				for (const FCueCase& Other : Cues)
				{
					if (Case.Bank == Other.Bank)
					{
						SameBank.push_back(Other.Cue);
					}
				}
				const uint32 Other = SameBank[Random.Below(static_cast<uint32>(SameBank.size()))];
				const uint32 Call = Random.Below(4);
				Case.Starts.push_back({Call, 1, Other, FSound::Draw(Random)});
			}
			return Case;
		}
	};

	/** As the game's effect player starts a cue (with a fade-in time, attaching a fader first). */
	uint32 PlayEffect(FAtomExPlayer& Player, FAtomExCueSheet& Sheet, const FStart& Start)
	{
		Player.ResetParameters();
		if (Start.Fade >= 0)
		{
			Player.AttachFader();
			Player.SetFadeInTime(Start.Fade);
		}
		Player.SetCue(Sheet, Start.Cue);
		Player.SetVolume(Start.Sound.Volume);
		Player.SetPanAngle(Start.Sound.Pan);
		Player.SetPitch(Start.Sound.Pitch);
		Player.Update();
		Player.SetVoicePool(FAtomExLibrary::EffectPool);
		const uint32 Playback = Player.Start();
		Player.Pause(false);
		return Playback;
	}

	/** One of the game's calls other than a start on an effect player. */
	void CallEffect(FAtomExPlayer& Player, const FStart& Call)
	{
		switch (Call.Cue)
		{
		case Stop:
			if (Call.Fade >= 0)
			{
				Player.SetFadeOutTime(Call.Fade);
			}
			Player.Stop();
			break;
		case Move:
			Player.SetVolume(Call.Sound.Volume);
			Player.SetPanAngle(Call.Sound.Pan);
			Player.SetPitch(Call.Sound.Pitch);
			Player.Update();
			break;
		default:
			Player.Pause(Call.Cue == Pause);
			break;
		}
	}

	/** What the game's effect manager does every frame: each player started and not yet freed updated, and freed once
	 * its sound is over (stopped or ended): its parameters reset, its volume whole and its pitch none, updated. */
	void StepEffects(std::vector<uint32>& Active, const std::vector<FAtomExPlayer*>& Effects)
	{
		for (const uint32 Slot : std::vector<uint32>(Active))
		{
			FAtomExPlayer& Player = *Effects[Slot];
			Player.Update();
			const EAtomExPlayerStatus Status = Player.Status();
			if (Status == EAtomExPlayerStatus::Stopped || Status == EAtomExPlayerStatus::PlayEnded)
			{
				std::erase(Active, Slot);
				Player.ResetParameters();
				Player.SetVolume(1.0f);
				Player.SetPitch(0.0f);
				Player.Update();
			}
		}
	}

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

	std::string DigestCase(uint32 Index, std::map<std::string, FTestBank>& Banks, const FFoundRelease& Release,
		const FSoundConfiguration& Configuration)
	{
		const FCase Case = FCase::Draw(Index);
		auto Found = Banks.find(Case.Bank);
		if (Found == Banks.end())
		{
			Found = Banks.emplace(Case.Bank, OpenTestBank(Release, Case.Bank)).first;
		}
		// Loaded afresh for each case, as the original's library loads it.
		FAtomExCueSheet Sheet(Found->second.Sheet);

		FAtomRack Rack(AtomSpeakers, 48000, 8);
		FAtomExLibrary Library(Rack, Configuration, Case.Options.Setting);
		std::vector<FAtomExPlayer*> Effects;
		for (uint32 Player = 0; Player < EffectPlayers + StreamPlayers; ++Player)
		{
			FAtomExPlayer& Made = Library.CreatePlayer();
			if (Player < EffectPlayers)
			{
				Effects.push_back(&Made);
			}
			else
			{
				// The stream players' faders, as the game attaches them at start-up.
				Made.AttachFader();
				Made.SetFadeInTime(0);
				Made.SetFadeOutTime(0);
			}
		}

		std::vector<uint32> Named;
		for (const FStart& Start : Case.Starts)
		{
			if (std::find(Named.begin(), Named.end(), Start.Slot) == Named.end())
			{
				Named.push_back(Start.Slot);
			}
		}
		std::sort(Named.begin(), Named.end());

		FOutcome Out;
		std::vector<uint32> Active;
		std::vector<uint32> Playbacks;
		std::vector<uint32> Chunks;
		for (uint32 Call = 0; Call < Case.Calls; ++Call)
		{
			for (const FScriptedSnapshot& Snapshot : Case.Options.Snapshots)
			{
				if (Snapshot.Call == Call)
				{
					Library.ApplySnapshot(Snapshot.Name);
				}
			}
			for (const FScriptedVolume& Volume : Case.Options.Volumes)
			{
				for (uint32 Category = 0; Volume.Call == Call && Category < Categories; ++Category)
				{
					Library.SetCategoryVolume(Category, static_cast<float>(Volume.Level) / 127.0f);
				}
			}
			for (const FStart& Start : Case.Starts)
			{
				if (Start.Call != Call)
				{
					continue;
				}
				if (Start.Cue < FirstCue)
				{
					CallEffect(*Effects[Start.Slot], Start);
					continue;
				}
				Playbacks.push_back(PlayEffect(*Effects[Start.Slot], Sheet, Start));
				if (std::find(Active.begin(), Active.end(), Start.Slot) == Active.end())
				{
					Active.push_back(Start.Slot);
				}
			}
			if (Case.Options.bStep)
			{
				StepEffects(Active, Effects);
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
			bool bAllEnded = true;
			for (const uint32 Playback : Playbacks)
			{
				const EAtomExPlaybackStatus Status = Library.Status(Playback);
				Out.U8(static_cast<uint32>(Status));
				bAllEnded = bAllEnded && Status == EAtomExPlaybackStatus::Ended;
			}
			for (const uint32 Slot : Case.Options.bStep ? Named : std::vector<uint32>{})
			{
				Out.U8(static_cast<uint32>(Effects[Slot]->Status()));
			}
			for (const uint32 Word : Chunks)
			{
				Out.U32(Word);
			}
			if (Playbacks.size() == static_cast<std::size_t>(std::count_if(Case.Starts.begin(), Case.Starts.end(),
				[](const FStart& Start) { return Start.Cue >= FirstCue; })) && bAllEnded)
			{
				break;
			}
		}
		return Out.Digest();
	}
}

TEST_CASE("CRI's library plays the effects' cues the game starts, frame by frame as the original does", "[Sound][Cri]")
{
	const FFoundRelease Release = RequireSoundRelease();
	const FSoundConfiguration Configuration = ReadConfiguration(Release);
	std::map<std::string, FTestBank> Banks;
	for (uint32 Index = 0; Index < AtomCueDigests::Cue.size(); ++Index)
	{
		const FCase Case = FCase::Draw(Index);
		INFO("case " << Index << ": cue " << Case.Starts.front().Cue << " of " << Case.Bank);
		CHECK(DigestCase(Index, Banks, Release, Configuration) == AtomCueDigests::Cue[Index]);
	}
}

TEST_CASE("CRI's library starts every cue of the effects' banks", "[Sound][Cri]")
{
	const FFoundRelease Release = RequireSoundRelease();
	const FSoundConfiguration Configuration = ReadConfiguration(Release);
	for (const char* Name : {"all_re", "all_or"})
	{
		const FTestBank Bank = OpenTestBank(Release, Name);
		FAtomExCueSheet Sheet(Bank.Sheet);
		const std::vector<FCue>& BankCues = Bank.Sheet.Cues();
		// A library for as many playbacks as it holds at once.
		for (std::size_t First = 0; First < BankCues.size(); First += FAtomExLibrary::MostPlaybacks)
		{
			FAtomRack Rack(AtomSpeakers, 48000, 8);
			FAtomExLibrary Library(Rack, Configuration, "FX_NONE");
			FAtomExPlayer& Player = Library.CreatePlayer();
			Player.SetVoicePool(FAtomExLibrary::EffectPool);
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
