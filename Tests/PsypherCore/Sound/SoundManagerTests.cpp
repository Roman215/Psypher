#include "Sound/SoundManager.h"

#include "Formats/Cri/SoundConfiguration.h"
#include "Sound/RefinedSound.h"
#include "Simulation/Math/SingleFloat.h"
#include "Sound/Cri/AtomExCueSheet.h"
#include "Sound/Cri/AtomExLibrary.h"
#include "Sound/Cri/AtomRack.h"
#include "Support/Outcome.h"
#include "Support/SoundBanks.h"
#include "Support/SoundEffectState.h"
#include "Support/SoundSessionDigests.h"

#include <catch_amalgamated.hpp>

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace Psypher;
using namespace Psypher::Cri;
using namespace Psypher::Tests;

namespace
{
	constexpr uint32 FramesACall = 864;
	constexpr uint32 Categories = 7;

	enum class EAction : uint8
	{
		Effect,
		Effects,
		Stop,
		Move,
		Level,
		Owner,
		Done,
		PauseAll,
		StopCue,
		StopAll,
		StopOwner,
		Find,
		StreamPlay,
		StreamStop,
		StreamPause,
		StreamResume,
		StreamPlace,
		FadeIn,
		Playing,
		Preparing,
		StreamTime,
		Volume,
		Snapshot,
		Output,
		Number,
		FindOwner,
		StopCueOwner,
		RefinedOptions,
		RefinedLower,
		RefinedHold,
		RefinedPlace,
		RefinedUnplace,
		RefinedView,
		RefinedEffect,
		RefinedPause,
		RefinedMusic,
		RefinedMusicStop,
		RefinedVoice,
		RefinedVoiceStop,
		RefinedVoiceResume,
		RefinedVoicePlaying,
		RefinedVoicePreparing,
		RefinedVoiceSteps,
		RefinedRound,
	};

	/** One of the game's calls at a frame: on the effects (a play's cue, fade-in, point, level, start time and whether
	 * undamped; a handle by its play's place among the case's plays), on a stream player (0 the music, 1 the stage's
	 * music, 2 the voices), on the manager, or on the Refined mode's sound (its options' volumes; the view as a point's
	 * place, the stage's width and reach, whether the stage loops). */
	struct FSessionCall
	{
		uint32 Frame = 0;
		EAction Action = EAction::Effect;
		int32 First = 0;
		int32 Second = -1;
		std::optional<FSoundPoint> Point;
		int32 Level = 127;
		uint32 StartTime = 0;
		bool bFlag = false;
		const char* Name = "";
		std::array<uint8, 4> Volumes{};
	};

	FSessionCall Effect(uint32 Frame, int32 Cue, std::optional<FSoundPoint> Point = std::nullopt, int32 Level = 127,
		int32 FadeIn = -1, bool bUndamped = false)
	{
		return {Frame, EAction::Effect, Cue, FadeIn, Point, Level, 0, bUndamped};
	}

	FSessionCall Effects(uint32 Frame, int32 Count, int32 Cue)
	{
		return {Frame, EAction::Effects, Count, Cue};
	}

	FSessionCall OnPlay(uint32 Frame, EAction Action, int32 Play, int32 Value = -1, std::optional<FSoundPoint> Point = {})
	{
		return {Frame, Action, Play, Value, Point};
	}

	FSessionCall Call(uint32 Frame, EAction Action, int32 First = 0, int32 Second = -1)
	{
		return {Frame, Action, First, Second};
	}

	FSessionCall StreamPlay(uint32 Frame, int32 Stream, int32 Cue, bool bPaused = false)
	{
		return {Frame, EAction::StreamPlay, Stream, Cue, std::nullopt, 127, 0, bPaused};
	}

	FSessionCall Snapshot(uint32 Frame, const char* Name)
	{
		return {Frame, EAction::Snapshot, 0, -1, std::nullopt, 127, 0, false, Name};
	}

	FSessionCall RefinedOptions(uint32 Frame, std::array<uint8, 4> Volumes, bool bMono)
	{
		return {Frame, EAction::RefinedOptions, 0, -1, std::nullopt, 127, 0, bMono, "", Volumes};
	}

	FSessionCall RefinedPlace(uint32 Frame, float Place)
	{
		return {Frame, EAction::RefinedPlace, 0, -1, FSoundPoint{Place, 0.0f, 0.0f}};
	}

	FSessionCall RefinedView(uint32 Frame, float Place, bool bLoops, float Width, float Reach)
	{
		return {Frame, EAction::RefinedView, 0, -1, FSoundPoint{Place, Width, Reach}, 127, 0, bLoops};
	}

	FSessionCall RefinedEffect(uint32 Frame, int32 Number, std::optional<FSoundPoint> Point, int32 Level)
	{
		return {Frame, EAction::RefinedEffect, Number, -1, Point, Level};
	}

	FSessionCall RefinedMusic(uint32 Frame, int32 Cue, uint32 StartTime)
	{
		return {Frame, EAction::RefinedMusic, Cue, -1, std::nullopt, 127, StartTime};
	}

	FSessionCall RefinedVoice(uint32 Frame, int32 Number, bool bPaused, bool bEnglish)
	{
		return {Frame, EAction::RefinedVoice, Number, bEnglish ? 1 : 0, std::nullopt, 127, 0, bPaused};
	}

	FSessionCall RefinedRound(uint32 Frame, const char* Name)
	{
		return {Frame, EAction::RefinedRound, 0, -1, std::nullopt, 127, 0, false, Name};
	}

	struct FSessionCase
	{
		std::vector<const char*> Banks;
		std::vector<FSessionCall> Calls;
		uint32 Frames = 0;
		const char* Setting = "FX_NONE";
		/** With the Refined mode's sound: the mode's time (ms) for music continued from a point to fade in. */
		std::optional<int32> ContinueFadeIn;
	};

	/**
	 * The damping of a marked cue, started again 1, 3, 10, 19, 20, 29 and 30 frames after its first start, placed across
	 * the screen; an unmarked cue twice in a frame, again the next frame, and undamped; loops placed far left, far right,
	 * off-centre and unplaced, moved, a new level kept; a slot keeping its fader for the next effect it plays; every
	 * loop paused, an owner's sounds and a cue's stopped, the queries; every effect stopped and the slots taken again; the
	 * voices' budget spent by loops of three tracks; every slot taken; the stream players with their fades, pools and
	 * queries; a cue no sheet holds, no cue, a voice started paused; the game's setting, a snapshot and the categories'
	 * volumes from the options' levels; the output made mono and stereo again, forced, and chosen again unchanged; the
	 * voices placed at their speaker, a new one whole again, and the music; a cue's slot found and stopped by its owner;
	 * the Refined mode's volumes (the music eased down while lowered and back, the ambience held down, a voice lowering
	 * the music, placed by its place) and its calls (sounds by the game's numbers, the music continued, a voice in
	 * English with its length, rounds' starts); a voice stopped the frame after it starts, still preparing; a voice
	 * taking the characters' one voice from another fading out, and replaced while it waits for that voice.
	 */
	/** The Refined mode's volumes: its options, the music lowered for six frames, the ambience held down for nine, a
	 * voice placed by its place round a looping stage and on one that does not loop, mono, the voices no longer placed. */
	std::vector<FSessionCall> LoweringCalls()
	{
		using A = EAction;
		std::vector<FSessionCall> Calls = {RefinedOptions(0, {6, 3, 8, 5}, false), RefinedMusic(0, 3, 0),
			RefinedEffect(0, 1000, std::nullopt, 127), RefinedPlace(0, 300.0f), RefinedView(0, 100.0f, true, 2000.0f, 1000.0f)};
		for (uint32 Frame = 4; Frame < 10; ++Frame)
		{
			Calls.push_back(Call(Frame, A::RefinedLower));
		}
		for (uint32 Frame = 12; Frame < 21; ++Frame)
		{
			Calls.push_back(Call(Frame, A::RefinedHold));
		}
		Calls.push_back(RefinedVoice(24, 5, false, false));
		Calls.push_back(RefinedOptions(30, {10, 10, 10, 10}, true));
		Calls.push_back(RefinedView(40, 1900.0f, true, 2000.0f, 1000.0f));
		Calls.push_back(RefinedView(42, -900.0f, true, 2000.0f, 1000.0f));
		Calls.push_back(RefinedView(43, -900.0f, false, 2000.0f, 1000.0f));
		Calls.push_back(Call(44, A::RefinedUnplace));
		return Calls;
	}

	/** How far into its cue the music is: none yet, played, paused, stopped with a fade, begun again from a point, another
	 * cue's after it, and the one it fades out once none follows. */
	std::vector<FSessionCall> TimedCalls()
	{
		using A = EAction;
		std::vector<FSessionCall> Calls;
		const auto Read = [&Calls](std::initializer_list<uint32> Frames)
		{
			for (const uint32 Frame : Frames)
			{
				Calls.push_back(Call(Frame, A::StreamTime, 0));
			}
		};
		Read({0});
		Calls.push_back(StreamPlay(0, 0, 3));
		Read({0, 1, 2, 3, 6});
		Calls.push_back(Call(6, A::StreamPause, 0));
		Read({8});
		Calls.push_back(Call(8, A::StreamResume, 0));
		Read({10});
		Calls.push_back(Call(10, A::StreamStop, 0, 100));
		Read({10, 11, 12});
		Calls.push_back(Call(13, A::FadeIn, 0, 2000));
		Calls.push_back({13, A::StreamPlay, 0, 3, std::nullopt, 127, 5000});
		Read({13, 14, 15, 20});
		Calls.push_back(StreamPlay(20, 0, 4));
		Read({20, 21, 26});
		Calls.push_back(StreamPlay(26, 0, -1));
		Read({26, 27, 34, 60});
		return Calls;
	}

	const std::vector<FSessionCase>& Cases()
	{
		using A = EAction;
		static const std::vector<FSessionCase> List = {
			{{"all_re"}, {Effect(0, 100110, FSoundPoint{0.0f, 0.0f, 0.0f}), Effect(1, 100110),
				Effect(3, 100110, FSoundPoint{160.0f, 0.0f, 0.0f}), Effect(10, 100110, FSoundPoint{-640.0f, 90.0f, 0.0f}, 90),
				Effect(19, 100110), Effect(20, 100110, FSoundPoint{400.0f, -30.0f, 60.0f}), Effect(29, 100110),
				Effect(30, 100110, std::nullopt, 40)}, 36},
			{{"all_re"}, {Effect(0, 100508), Effect(0, 100508), Effect(1, 100508),
				Effect(1, 100508, std::nullopt, 127, -1, true)}, 24},
			{{"all_re"}, {Effect(0, 1000, FSoundPoint{-2000.0f, 0.0f, 0.0f}), Effect(0, 1015, FSoundPoint{1500.0f, 10.0f, 0.0f}),
				Effect(0, 1021, FSoundPoint{320.0f, 100.0f, 50.0f}, 64), Effect(0, 100109, std::nullopt, 100),
				OnPlay(6, A::Move, 0, -1, FSoundPoint{100.0f, 0.0f, 0.0f}),
				OnPlay(6, A::Move, 1, -1, FSoundPoint{-300.0f, 200.0f, -20.0f}), OnPlay(6, A::Move, 3),
				OnPlay(10, A::Level, 2, 20), OnPlay(10, A::Move, 2, -1, FSoundPoint{0.0f, 0.0f, 0.0f})}, 16},
			{{"all_or"}, {Effect(0, 100109, std::nullopt, 127, 0), OnPlay(4, A::Stop, 0, 300), OnPlay(4, A::Done, 0),
				OnPlay(56, A::Done, 0), Effect(56, 100110), OnPlay(60, A::Stop, 1, -1), OnPlay(60, A::Done, 1)}, 96},
			{{"all_re"}, {Effect(0, 1000), Effect(0, 100109), Effect(0, 100704), OnPlay(0, A::Owner, 1, 77),
				Call(4, A::PauseAll, 1), Call(4, A::Find, 100109), Call(10, A::PauseAll, 0), Call(14, A::StopOwner, 77),
				OnPlay(14, A::Done, 1), Call(16, A::StopCue, 1000), OnPlay(18, A::Done, 0), OnPlay(18, A::Done, 1),
				Call(18, A::Find, 4242)}, 24},
			{{"all_re"}, {Effect(0, 1000), Effect(0, 1015), Effect(1, 100508), Call(3, A::StopAll), Effect(3, 1021),
				Effect(3, 100110), OnPlay(8, A::Stop, 0, -1), OnPlay(8, A::Done, 0), OnPlay(8, A::Done, 4)}, 14},
			{{"all_re"}, {Effects(0, 30, 1035), Effects(1, 4, 1043), Effects(2, 4, 1043), Effects(3, 4, 1043)}, 6},
			{{"all_re"}, {Effects(0, 65, 100109), OnPlay(1, A::Stop, 5, -1), OnPlay(1, A::Stop, 9, -1),
				Effects(3, 3, 100827)}, 6},
			{{"bgm", "npc_re"}, {Call(0, A::FadeIn, 0, 1000), StreamPlay(0, 0, 3), Call(0, A::Preparing, 0),
				Call(1, A::Playing, 0), StreamPlay(2, 1, 4), StreamPlay(4, 2, 501), StreamPlay(10, 2, 503),
				Call(10, A::Preparing, 2), Call(11, A::Playing, 2), Call(14, A::StreamStop, 0, -1), Call(14, A::Playing, 0),
				Call(40, A::Playing, 0)}, 44},
			{{"bgm", "event_us"}, {StreamPlay(0, 1, 3), StreamPlay(6, 1, 12345678), Call(6, A::Playing, 1),
				StreamPlay(8, 1, 5), StreamPlay(9, 2, 1000203, true), Call(12, A::StreamResume, 2),
				Call(14, A::StreamPause, 1), Call(20, A::StreamResume, 1), StreamPlay(22, 0, -1),
				Call(22, A::StreamStop, 0, 100)}, 32},
			{{"bgm", "all_re"}, {Call(0, A::Volume, 100), Snapshot(0, "Snapshot_TYPE2"), StreamPlay(0, 1, 3),
				Effect(2, 1028, FSoundPoint{-200.0f, 0.0f, 0.0f}), Call(6, A::Volume, 200), Effect(8, 100500),
				Call(12, A::Volume, 30), Effect(12, 1000), OnPlay(18, A::Stop, 2, -1)}, 24, "FX_DEFAULT"},
			{{"bgm", "all_re"}, {StreamPlay(0, 1, 3), Effect(0, 1015, FSoundPoint{-400.0f, 0.0f, 0.0f}),
				Call(3, A::Output, 1, 0), Call(9, A::Output, 2, 0), Call(12, A::Output, 2, 1), Call(15, A::Output, 1, 0),
				Call(16, A::Output, 1, 0)}, 20, "FX_DEFAULT"},
			{{"bgm", "npc_re"}, {StreamPlay(0, 2, 501), StreamPlay(0, 0, 3),
				OnPlay(2, A::StreamPlace, 2, -1, FSoundPoint{-300.0f, 0.0f, 0.0f}),
				OnPlay(4, A::StreamPlace, 0, -1, FSoundPoint{200.0f, 0.0f, 0.0f}),
				OnPlay(6, A::StreamPlace, 2, -1, FSoundPoint{900.0f, 40.0f, 0.0f}), StreamPlay(10, 2, 503),
				OnPlay(12, A::StreamPlace, 2)}, 16},
			{{"all_re"}, {Effect(0, 1000), Effect(0, 100109), Effect(0, 1015), OnPlay(0, A::Owner, 0, 5),
				OnPlay(0, A::Owner, 1, 5), OnPlay(0, A::Owner, 2, 6), OnPlay(0, A::Number, 0, 31), OnPlay(0, A::Number, 2, -1),
				Call(2, A::FindOwner, 1000, 5), Call(2, A::FindOwner, 1000, 6), Call(2, A::FindOwner, 1015, 6),
				Call(4, A::StopCueOwner, 1000, 6), Call(4, A::StopCueOwner, 100109, 5), OnPlay(6, A::Done, 1),
				Call(8, A::StopCueOwner, 1015, 6), OnPlay(10, A::Done, 2), Call(10, A::FindOwner, 1015, 6),
				Call(10, A::FindOwner, 100109, 0)}, 12},
			{{"bgm", "all_re", "npc_re"}, LoweringCalls(), 50, "FX_DEFAULT", 1500},
			{{"bgm", "all_re", "npc_re"}, {RefinedEffect(0, 31, std::nullopt, 127),
				RefinedEffect(0, 53, FSoundPoint{100.0f, 0.0f, 0.0f}, 90), RefinedEffect(0, 5000, std::nullopt, 127),
				RefinedEffect(0, 742, std::nullopt, 127), RefinedEffect(0, -1, std::nullopt, 127),
				Call(2, A::RefinedPause, 1), RefinedMusic(2, 3, 0), RefinedVoice(3, 5, true, true),
				Call(4, A::RefinedVoicePlaying), Call(4, A::RefinedVoicePreparing), Call(4, A::RefinedVoiceSteps),
				Call(4, A::RefinedPause, 0), RefinedMusic(6, 3, 0), Call(6, A::RefinedVoiceResume),
				RefinedMusic(8, 101, 2000), Call(10, A::RefinedVoiceSteps), Call(12, A::RefinedVoiceStop, 100),
				Call(13, A::RefinedVoicePlaying), Call(14, A::RefinedMusicStop, 300), RefinedVoice(14, 600, false, false),
				RefinedVoice(15, -2, false, false), RefinedRound(16, "AREA01_00_R-x"),
				RefinedRound(18, "Stage\\Volkenon\\Area58_a_06.osb"), RefinedRound(22, "AREA58_A_022"),
				RefinedRound(24, "AREA58_A_06")}, 28, "FX_DEFAULT", 1500},
			{{"npc_re"}, {StreamPlay(0, 2, 600), Call(1, A::StreamStop, 2, -1)}, 8},
			{{"npc_re"}, {StreamPlay(3, 2, 1000501, true), Call(6, A::StreamResume, 2), Call(12, A::StreamStop, 2, 100),
				StreamPlay(14, 2, 600), StreamPlay(15, 2, -1)}, 22},
			{{"bgm"}, TimedCalls(), 62},
		};
		return List;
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

	FStreamPlayer& StreamOf(FSoundManager& Manager, int32 Stream)
	{
		return Stream == 0 ? Manager.Music() : Stream == 1 ? Manager.StageMusic() : Manager.Voices();
	}

	std::string DigestCase(const FSessionCase& Case, std::map<std::string, FTestBank>& Banks, const FFoundRelease& Release,
		const FSoundConfiguration& Configuration)
	{
		FAtomRack Rack(AtomSpeakers, 48000, 8);
		FAtomExLibrary Library(Rack, Configuration, Case.Setting);
		FSoundManager Manager(Library);
		const auto Frame = [&](std::vector<uint32>* Chunks)
			{
				Manager.Step();
				Library.Run(FramesACall, [&](uint32 Frames, std::span<float* const> Speakers)
					{
						if (!Chunks)
						{
							return;
						}
						Chunks->push_back(Frames);
						for (float* Speaker : Speakers)
						{
							for (uint32 At = 0; At < Frames; ++At)
							{
								Chunks->push_back(Simulation::FloatBits(Speaker[At]));
							}
						}
					});
			};
		// The game's frames before anything plays.
		Frame(nullptr);
		std::vector<std::unique_ptr<FAtomExCueSheet>> Sheets;
		for (const char* Name : Case.Banks)
		{
			auto Found = Banks.find(Name);
			if (Found == Banks.end())
			{
				Found = Banks.emplace(Name, OpenTestBank(Release, Name)).first;
			}
			Sheets.push_back(std::make_unique<FAtomExCueSheet>(Found->second.Sheet, Found->second.Stream));
			Manager.RegisterSheet(*Sheets.back());
		}

		std::optional<FRefinedSound> Refined;
		if (Case.ContinueFadeIn)
		{
			Refined.emplace(Manager, *Case.ContinueFadeIn);
		}
		FRefinedView View;

		FSoundEffects& Effects = Manager.Effects();
		FOutcome Out;
		std::vector<int32> Handles;
		std::vector<uint32> Chunks;
		for (uint32 FrameIndex = 0; FrameIndex < Case.Frames; ++FrameIndex)
		{
			for (const FSessionCall& Scripted : Case.Calls)
			{
				if (Scripted.Frame != FrameIndex)
				{
					continue;
				}
				const auto Handle = [&] { return static_cast<uint32>(Handles.at(static_cast<std::size_t>(Scripted.First))); };
				const FSoundPoint* Point = Scripted.Point ? &*Scripted.Point : nullptr;
				switch (Scripted.Action)
				{
				case EAction::Effect:
					Handles.push_back(Effects.Play(Scripted.First, Scripted.Second, Point, Scripted.Level, Scripted.StartTime,
						Scripted.bFlag));
					Out.U32(static_cast<uint32>(Handles.back()));
					break;
				case EAction::Effects:
					for (int32 Count = 0; Count < Scripted.First; ++Count)
					{
						Handles.push_back(Effects.Play(Scripted.Second, -1, nullptr, 127, 0, true));
						Out.U32(static_cast<uint32>(Handles.back()));
					}
					break;
				case EAction::Stop:
					Effects.Stop(Handle(), Scripted.Second);
					break;
				case EAction::Move:
					Effects.Move(Handle(), Point);
					break;
				case EAction::Level:
					Effects.SetLevel(Handle(), Scripted.Second);
					break;
				case EAction::Owner:
					Effects.SetOwner(Handle(), static_cast<uint64>(Scripted.Second));
					break;
				case EAction::Done:
					Out.U32(Effects.IsDone(Handle()) ? 1 : 0);
					break;
				case EAction::PauseAll:
					Effects.PauseAll(Scripted.First != 0);
					break;
				case EAction::StopCue:
					Effects.StopCue(Scripted.First);
					break;
				case EAction::StopAll:
					Effects.StopAll();
					break;
				case EAction::StopOwner:
					Effects.StopOwner(static_cast<uint64>(Scripted.First));
					break;
				case EAction::Find:
					Out.U32(Effects.FindCue(Scripted.First));
					break;
				case EAction::StreamPlay:
					Out.U32(StreamOf(Manager, Scripted.First).Play(Scripted.Second, Scripted.bFlag, Scripted.StartTime) != 0 ? 1 : 0);
					break;
				case EAction::StreamStop:
					StreamOf(Manager, Scripted.First).Stop(Scripted.Second);
					break;
				case EAction::StreamPause:
				case EAction::StreamResume:
					StreamOf(Manager, Scripted.First).Pause(Scripted.Action == EAction::StreamPause);
					break;
				case EAction::FadeIn:
					StreamOf(Manager, Scripted.First).SetFadeInTime(Scripted.Second);
					break;
				case EAction::StreamPlace:
					StreamOf(Manager, Scripted.First).Place(Point);
					break;
				case EAction::Playing:
					Out.U32(StreamOf(Manager, Scripted.First).IsPlaying() ? 1 : 0);
					break;
				case EAction::Preparing:
					Out.U32(StreamOf(Manager, Scripted.First).IsPreparing() ? 1 : 0);
					break;
				case EAction::StreamTime:
					Out.U32(StreamOf(Manager, Scripted.First).Time());
					break;
				case EAction::Volume:
					for (uint32 Category = 0; Category < Categories; ++Category)
					{
						Manager.SetCategoryVolume(Category, static_cast<uint8>(Scripted.First));
					}
					break;
				case EAction::Snapshot:
					Manager.ApplySnapshot(Scripted.Name);
					break;
				case EAction::Output:
					Manager.SetOutput(static_cast<ESoundOutput>(Scripted.First), Scripted.Second != 0);
					break;
				case EAction::Number:
					Effects.SetNumber(Handle(), Scripted.Second);
					break;
				case EAction::FindOwner:
					Out.U32(Effects.FindCueOfOwner(Scripted.First, static_cast<uint64>(Scripted.Second)));
					break;
				case EAction::StopCueOwner:
					Effects.StopCueOfOwner(Scripted.First, static_cast<uint64>(Scripted.Second));
					break;
				case EAction::RefinedOptions:
					Refined->ReadOptions({Scripted.Volumes[0], Scripted.Volumes[1], Scripted.Volumes[2], Scripted.Volumes[3],
						Scripted.bFlag});
					break;
				case EAction::RefinedLower:
					Refined->LowerMusic();
					break;
				case EAction::RefinedHold:
					Refined->HoldAmbience();
					break;
				case EAction::RefinedPlace:
					Refined->PlaceVoicesAt(Scripted.Point->X);
					break;
				case EAction::RefinedUnplace:
					Refined->StopPlacingVoices();
					break;
				case EAction::RefinedView:
					View = {Scripted.Point->X, Scripted.bFlag, Scripted.Point->Y, Scripted.Point->Z};
					break;
				case EAction::RefinedEffect:
					Out.U32(static_cast<uint32>(Refined->PlayEffect(Scripted.First, Point, Scripted.Level)));
					break;
				case EAction::RefinedPause:
					Refined->PauseEffects(Scripted.First != 0);
					break;
				case EAction::RefinedMusic:
					Refined->PlayMusic(Scripted.First, Scripted.StartTime);
					break;
				case EAction::RefinedMusicStop:
					Refined->StopMusic(Scripted.First);
					break;
				case EAction::RefinedVoice:
					Refined->PlayVoice(Scripted.First, Scripted.bFlag, Scripted.StartTime, Scripted.Second != 0);
					break;
				case EAction::RefinedVoiceStop:
					Refined->StopVoice(Scripted.First);
					break;
				case EAction::RefinedVoiceResume:
					Refined->ResumeVoice();
					break;
				case EAction::RefinedVoicePlaying:
					Out.U32(Refined->IsVoicePlaying() ? 1 : 0);
					break;
				case EAction::RefinedVoicePreparing:
					Out.U32(Refined->IsVoicePreparing() ? 1 : 0);
					break;
				case EAction::RefinedVoiceSteps:
					Out.U32(static_cast<uint32>(Refined->VoiceSteps()));
					break;
				case EAction::RefinedRound:
					Refined->EnterStage(Scripted.Name);
					break;
				}
			}
			if (Refined)
			{
				Refined->Step(View);
			}
			Chunks.clear();
			Frame(&Chunks);
			WriteEffects(Out, Effects);
			const FSoundManager::FVoiceCounts& Counts = Manager.Counts();
			for (const uint32 Count : {Counts.Effects, Counts.StereoStreams, Counts.MonoStreams, Counts.Virtual,
				Counts.MostVirtual})
			{
				Out.U32(Count);
			}
			for (int32 Stream = 0; Stream < 3; ++Stream)
			{
				Out.U32(static_cast<uint32>(StreamOf(Manager, Stream).Cue()));
				Out.U8(StreamOf(Manager, Stream).Playback() != 0 ? 1 : 0);
				Out.U32(Simulation::FloatBits(StreamOf(Manager, Stream).Volume()));
			}
			if (Refined)
			{
				Out.U32(Refined->EasedMusicLevel());
				Out.U8(Refined->IsMusicLowered() ? 1 : 0);
				Out.U32(static_cast<uint32>(Refined->FramesSinceLowering()));
				Out.U32(Simulation::FloatBits(Refined->AmbienceFade()));
				Out.U8(Refined->IsPlacingVoices() ? 1 : 0);
				Out.U32(Simulation::FloatBits(Refined->VoicesPlace()));
			}
			for (const uint32 Word : Chunks)
			{
				Out.U32(Word);
			}
		}
		return Out.Digest();
	}
}

TEST_CASE("The game's sound plays its effects and streams on CRI's library as the original does", "[Sound]")
{
	const FFoundRelease Release = RequireSoundRelease();
	const FSoundConfiguration Configuration = ReadConfiguration(Release);
	std::map<std::string, FTestBank> Banks;
	REQUIRE(Cases().size() == SoundSessionDigests::Session.size());
	for (std::size_t Index = 0; Index < Cases().size(); ++Index)
	{
		INFO("case " << Index);
		CHECK(DigestCase(Cases()[Index], Banks, Release, Configuration) == SoundSessionDigests::Session[Index]);
	}
}

TEST_CASE("Every cue of the game's banks that plays anything names a waveform", "[Sound]")
{
	const FFoundRelease Release = RequireSoundRelease();
	uint32 Empty = 0;
	for (const char* Name : SoundBankNames)
	{
		const FTestBank Bank = OpenTestBank(Release, Name);
		const FAtomExCueSheet Sheet(Bank.Sheet, Bank.Stream);
		for (const FCue& Cue : Bank.Sheet.Cues())
		{
			INFO(Name << " cue " << Cue.Id);
			const bool bEmpty = Bank.Sheet.Sequences()[Cue.ReferenceIndex].Tracks.empty();
			CHECK((Sheet.CueWaveform(Cue.Id) == nullptr) == bEmpty);
			Empty += bEmpty ? 1 : 0;
		}
	}
	// The banks' empty cues: no tracks and no length, so nothing plays.
	CHECK(Empty == 15);
}

