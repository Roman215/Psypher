#include "Formats/Fmbs.h"
#include "Games/GameFiles.h"
#include "Games/RefinedSceneResource.h"
#include "Presentation/PlayerConversationEntry.h"
#include "Simulation/Math/SingleFloat.h"
#include "Sound/Cri/AtomExLibrary.h"
#include "Sound/Cri/AtomRack.h"
#include "Sound/RefinedSound.h"
#include "Sound/SoundManager.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/VendorConversation.h"

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Simulation;
using namespace Psypher::Tests;

TEST_CASE("Winterhorn preserves Mercedes's authored track and restores the four missing English speaking intervals", "[PlayerSpeech][Scene][GameData]")
{
	const auto Id = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	const bool English = GENERATE(false, true);
	const auto Speech = GENERATE(EWinterhornSpeech::AsAuthored, EWinterhornSpeech::RestoreTalkCommands);
	PSYPHER_REQUIRE_RELEASE(Release, Id);
	auto Files = FGameFiles::Open(Release, ELanguage::English);
	REQUIRE(Files);
	const auto Acf = Files->Read("Sound/os_sound.acf");
	REQUIRE(Acf);
	const auto Config = Cri::FSoundConfiguration::Parse(*Acf);
	REQUIRE(Config);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Scene = LoadRefinedScene(*Files, "EventTxt/c3_1_4.odb", English, Speech);
	REQUIRE(Scene);
	const auto& Page = Scene->Script.Pages.front();
	const auto Art = Files->Read("Character/REHD_Mercedes.mbs");
	REQUIRE(Art);
	const auto Set = ReadFmbs(*Art);
	REQUIRE(Set);
	const auto Profile = FConversationPlayerAppearance::ForStage(EConversationPlayer::Mercedes, 0, false);
	REQUIRE(Profile);
	FVendorStage Stage;
	Stage.Cast[1].Name = "elfhunterA";
	auto& Player = Stage.Cast[0];
	FSprite Body;
	Body.Set = &*Set;
	Body.Flags = SpriteFlags::Playing;
	Player.Sprite = &Body;
	Player.PlayerAnimations = true;
	Player.PlayAnimation(239, 0, ESceneAnimationMethod::Set);
	Cri::FAtomRack Rack(Cri::AtomSpeakers, 48000, 8);
	Cri::FAtomExLibrary Library(Rack, *Config, "FX_NONE");
	FSoundManager Manager(Library);
	FRefinedSound Sound(Manager, 0);
	FSceneBalloonTasks Balloons;
	FMersenneTwister Random;
	FSceneDialogueText Text{false, {}, {}, Id, {}, EBalloonOffsets::ExtendedMarkers, EMultiplyAdd::Rounded};
	FSceneDialoguePage Playback(Page, Text, Stage, Balloons, Sound, Random, {1,0,EScenePageKind::Conversation,-1,0,false,English});
	FOutcome Out;
	int Frames = 0, Speaking = 0;
	bool Ended = false;
	while (Frames < 1500 && !Ended)
	{
		Player.DispatchTalk(*Profile);
		Ended = !Playback.UpdateTask(false, false);
		Out.U32(Playback.Clock());
		Out.U8(Ended);
		Out.U16(Player.CurrentAction);
		Out.U16(Body.Animation);
		Out.U32(FloatBits(Body.Time));
		Out.U32(FloatBits(Body.TimeSinceSet));
		Out.U16(static_cast<uint16>(Body.Tracks.size()));
		for (const auto& Track : Body.Tracks) { Out.U16(Track.Key); Out.U32(Track.Remaining); }
		if (Body.Animation == 240) { ++Speaking; }
		if (!Ended) { Body.Step(&Player.BodyEvents); }
		++Frames;
	}
	REQUIRE(Ended);
	CHECK(Frames == 1048);
	const bool Missing = Id == EReleaseId::PlayStation3America && Speech == EWinterhornSpeech::AsAuthored;
	if (English) { CHECK(Speaking == (Missing ? 0 : 227)); }
	CHECK(Out.Digest() == (!English ? "680f6a4296e64d11" : Missing ? "11cdff098d440f4e" : "a85700fad948f209"));
}
