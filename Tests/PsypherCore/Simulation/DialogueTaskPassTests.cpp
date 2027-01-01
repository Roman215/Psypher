#include "Formats/Cri/SoundConfiguration.h"
#include "Formats/MessageSheet.h"
#include "Games/GameFiles.h"
#include "Games/RefinedSceneResource.h"
#include "Presentation/DisplayList.h"
#include "Sound/Cri/AtomExLibrary.h"
#include "Sound/Cri/AtomRack.h"
#include "Sound/RefinedSound.h"
#include "Sound/SoundManager.h"
#include "Support/GameFiles.h"
#include "Support/DialoguePasses.h"
#include "Support/Outcome.h"
#include "Support/VendorConversation.h"

#include <bit>

using namespace Psypher;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;

TEST_CASE("A scheduled scene opens its real speech before or after the UI's update", "[Simulation][Scene][Tasks][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America,EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	const bool Us = Release == EReleaseId::PlayStation3America;
	const auto Platform = ReleasePlatform(Release);
	auto Files = FGameFiles::Open(Found, Us ? ELanguage::English : ELanguage::German);
	REQUIRE(Files);
	const auto Read = [&](std::string_view Path) {
		auto Bytes = Files->Read(Path);
		REQUIRE(Bytes);
		return std::move(*Bytes);
	};
	const auto Config = Cri::FSoundConfiguration::Parse(Read("Sound/os_sound.acf"));
	REQUIRE(Config);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Scene = LoadRefinedScene(*Files, "EventTxt/B7_1_3.ODB", false);
	const auto Sheet = ReadMessageSheet(Read("msgsheet/DramaMsg_COR7.fms"), Platform);
	const auto Layout = ReadBalloonLayouts(Read("Other/EventMsgInfo_RE.bin"), Platform);
	const auto Parameters = ReadRefinedParameters(Read("DbReg/DbReg.drg"), Platform);
	REQUIRE(Scene);
	REQUIRE(Sheet);
	REQUIRE(Layout);
	REQUIRE(Parameters);
	const auto& Page = Scene->Script.Pages.front();
	const auto Rows = PrepareSceneBalloonPlacements(*Layout, "msgsheet/DramaMsg_COR7.fms", Page);
	REQUIRE(Rows);
	FSceneDialogueText Text{true,Sheet->Messages,*Rows,Release,FSceneBalloonStyle::Read(*Parameters),
		Us ? EBalloonOffsets::ExactMarkers : EBalloonOffsets::ExtendedMarkers,
		Us ? Simulation::EMultiplyAdd::Fused : Simulation::EMultiplyAdd::Rounded};
	Text.ShortLines = EShortSpeechLifetime::AuthoredCountdown;
	Cri::FAtomRack Rack(Cri::AtomSpeakers,48000,8);
	Cri::FAtomExLibrary Library(Rack,*Config,"FX_NONE");
	FSoundManager Manager(Library);
	FRefinedSound Sound(Manager,0);
	FVendorStage Stage;
	Stage.Cast[1].Name = "npc02_npc";
	for (bool UiFirst : {false,true})
	{
		FSceneBalloonTasks Balloons;
		Simulation::FMersenneTwister Random;
		FSceneDialoguePage Dialogue(Page,Text,Stage,Balloons,Sound,Random,
			{5,0,EScenePageKind::Conversation,-1,0,false,false});
		FDialoguePasses Passes(Dialogue,Balloons,Stage,Text,UiFirst);
		FOutcome Out;
		for (int Tick = 0; Tick < 114; ++Tick)
		{
			if (Tick == 111) { Dialogue.End(); }
			FTaskFrame Frame;
			if (Tick == 3) { Frame.Passes ^= TaskPass::Logic; }
			if (Tick == 6) { Frame.Passes ^= TaskPass::Final; }
			Frame.AlternateDraw = Tick == 1 || Tick == 48 || Tick == 49;
			Passes.Frame(Frame, Tick == 2 || Tick == 4, false);
			Out.U32(Dialogue.Clock());
			Out.U16(Dialogue.TaskSequence().Steps()[0]);
			for (const auto& Task : Balloons.Tasks())
			{
				Out.U8(1);
				Out.U32(Task.Age);
				Out.U8(Task.Ready);
				Out.U8(Task.Widget.RevealFinished);
				Out.U32(Task.Widget.Remaining);
				Out.U32(std::bit_cast<uint32>(Task.Widget.Text.RevealClock));
			}
			Out.U8(0);
		}
		CHECK(Out.Digest() == (Us ? (UiFirst ? "1071670d5a9c96b7" : "6f9cd415f3a4584b")
			: (UiFirst ? "48d7f9832f5e5d4e" : "9cb207ab3d3742e1")));
	}

	SECTION("Entry delay counts logic passes before the page tests its voice gate")
	{
		const auto VendorPage = LoadRefinedScene(*Files, "EventTxt/C5_1_6.ODB", true);
		REQUIRE(VendorPage);
		Stage.Cast[1].Name = "vendor_pooka02";
		Text.HasSheetName = false;
		for (auto [Delay, Expected] : {std::pair{-2,"ac58764b45a1eb65"}, {0,"afbe9fd0e17e0c34"},
			{4,"81cdbc7bf6822599"}, {2147483647,"ac58764b45a1eb65"}})
		{
			FSceneBalloonTasks Balloons;
			Simulation::FMersenneTwister Random;
			FScenePageEntry Entry{5,0,EScenePageKind::Conversation,-1,0,false,true};
			Entry.DelayTicks = Delay;
			FSceneDialoguePage Dialogue(VendorPage->Script.Pages.front(),Text,Stage,Balloons,Sound,Random,Entry);
			FOutcome Out;
			for (int Tick = 0; Tick < 32; ++Tick)
			{
				if (Tick != 3) { Dialogue.UpdateTask(Tick < 2 || Tick == 5, Tick == 9 || Tick == 26); }
				const auto& Sequence = Dialogue.TaskSequence();
				Out.U32(Dialogue.Clock());
				Out.U16(Sequence.Steps()[0]);
				Out.U32(Sequence.Ages()[0]);
				Out.U8(Sequence.Repeats());
			}
			CHECK(Out.Digest() == Expected);
		}
	}
}
