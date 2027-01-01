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
#include "Support/VendorConversation.h"

using namespace Psypher;
using namespace Psypher::Presentation;

TEST_CASE("A short translated Titania line can retire when the next line opens", "[Scene][GameData]")
{
	constexpr auto Release = EReleaseId::PlayStation4Europe;
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	const auto Language = GENERATE(ELanguage::German, ELanguage::Italian);
	auto Files = FGameFiles::Open(Found, Language);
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
	const auto Sheet = ReadMessageSheet(Read("msgsheet/DramaMsg_COR7.fms"), EPlatform::PlayStation4);
	const auto Layout = ReadBalloonLayouts(Read("Other/EventMsgInfo_RE.bin"), EPlatform::PlayStation4);
	const auto Parameters = ReadRefinedParameters(Read("DbReg/DbReg.drg"), EPlatform::PlayStation4);
	REQUIRE(Scene);
	REQUIRE(Sheet);
	REQUIRE(Layout);
	REQUIRE(Parameters);
	const auto& Page = Scene->Script.Pages.at(0);
	const auto Rows = PrepareSceneBalloonPlacements(*Layout, "msgsheet/DramaMsg_COR7.fms", Page);
	REQUIRE(Rows);
	FSceneDialogueText Text{true,Sheet->Messages,*Rows,Release,FSceneBalloonStyle::Read(*Parameters),
		EBalloonOffsets::ExtendedMarkers,Simulation::EMultiplyAdd::Rounded};
	for (const auto Rule : {EShortSpeechLifetime::AuthoredCountdown, EShortSpeechLifetime::UntilNextLine})
	{
		Text.ShortLines = Rule;
		Tests::FVendorStage Stage;
		Stage.Cast[1].Name = "npc02_npc";
		Cri::FAtomRack Rack(Cri::AtomSpeakers, 48000, 8);
		Cri::FAtomExLibrary Library(Rack, *Config, "FX_NONE");
		FSoundManager Manager(Library);
		FRefinedSound Sound(Manager, 0);
		FSceneBalloonTasks Balloons;
		Simulation::FMersenneTwister Random;
		FSceneDialoguePage Dialogue(Page, Text, Stage, Balloons, Sound, Random,
			{7,0,EScenePageKind::Conversation,-1,0,false,false});
		for (int Tick = 0; Tick <= 109; ++Tick)
		{
			Balloons.RemoveEnded();
			REQUIRE(Dialogue.Step(false,false));
			Balloons.Update();
			FDisplayList List;
			Balloons.Paint(List, Stage, 1, Text.Style, 17, Text.Arithmetic);
			Balloons.AdvanceText();
			const auto Tasks = Balloons.Tasks();
			REQUIRE_FALSE(Tasks.empty());
			if (Tick == 0) { CHECK(Tasks.front().Widget.Remaining == (Language == ELanguage::German ? -1 : -5)); }
			if (Tick == 97)
			{
				REQUIRE(Tasks.size() == 1);
				CHECK(Tasks.front().Widget.Remaining == -54);
				CHECK(Tasks.front().Widget.RevealFinished);
			}
			if (Tick == 98)
			{
				REQUIRE(Tasks.size() == 2);
				CHECK(Tasks.front().Ended == (Rule == EShortSpeechLifetime::UntilNextLine));
				CHECK(((Tasks.front().Widget.Flags >> 16) & 15) == 15);
				CHECK_FALSE(Tasks.back().Ended);
			}
			if (Tick == 109)
			{
				REQUIRE(Tasks.size() == (Rule == EShortSpeechLifetime::UntilNextLine ? 1 : 2));
				if (Rule == EShortSpeechLifetime::AuthoredCountdown) { CHECK(Tasks.front().Widget.Remaining == -66); }
			}
		}
		Dialogue.End();
		Balloons.RemoveEnded();
		CHECK(Balloons.Tasks().empty());
	}
}
