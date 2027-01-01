#include "Formats/Cri/SoundConfiguration.h"
#include "Formats/ItemTree.h"
#include "Formats/MessageSheet.h"
#include "Games/RefinedSceneResource.h"
#include "Games/RefinedSpriteResource.h"
#include "Presentation/DisplayList.h"
#include "Sound/Cri/AtomExCueSheet.h"
#include "Sound/Cri/AtomExLibrary.h"
#include "Sound/Cri/AtomRack.h"
#include "Sound/RefinedSound.h"
#include "Sound/SoundManager.h"
#include "Support/Outcome.h"
#include "Support/DialoguePasses.h"
#include "Support/SoundBanks.h"
#include "Support/VendorConversation.h"

#include <bit>

using namespace Psypher;
using namespace Psypher::Cri;
using namespace Psypher::Presentation;
using namespace Psypher::Tests;

TEST_CASE("Endelphia speech follows the voice player through preparation, a seek and scene exit", "[Scene][Sound][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	enum class ERun { DirectSkip, ScheduledSkip, Whole };
	const auto Run = GENERATE(ERun::DirectSkip, ERun::ScheduledSkip, ERun::Whole);
	const bool Scheduled = Run != ERun::DirectSkip;
	const bool Whole = Run == ERun::Whole;
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	auto Acf = Files->Read("Sound/os_sound.acf");
	REQUIRE(Acf);
	const auto Config = FSoundConfiguration::Parse(*Acf);
	REQUIRE(Config);
	auto Bank = OpenTestBank(Found, "npc_re");
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Read = [&](std::string_view Path) {
		auto Bytes = Files->Read(Path);
		REQUIRE(Bytes);
		return std::move(*Bytes);
	};
	const auto Platform = ReleasePlatform(Release);
	const auto Round = ReadItemTree(Read("Round/MER/5_Endelphia.orb"), Platform);
	REQUIRE(Round);
	FMapStageResources Paths;
	for (const auto& Group : Round->Root.Children)
	{
		for (const auto& Item : Group.Children)
		{
			if (Item.Label == "MAPSTAGE04") { Paths = MapStageResources(*Round, std::get<FMapStageFields>(Item.Fields)); }
		}
	}
	REQUIRE(Files->Find(Paths.Stage));
	const auto Arrangement = ReadItemTree(Read(Paths.EnemyArrangement), Platform);
	REQUIRE(Arrangement);
	const FCharacterFields* VendorDefinition = nullptr;
	const auto FindVendor = [&](auto&& Self, const FItem& Item) -> void {
		if (const auto* Chara = std::get_if<FCharacterFields>(&Item.Fields); Chara && Chara->NpcLabel == "vendor_pooka02")
		{
			VendorDefinition = Chara;
		}
		for (const auto& Child : Item.Children) { Self(Self, Child); }
	};
	FindVendor(FindVendor, Arrangement->Root);
	REQUIRE(VendorDefinition);
	const auto ScenePath = CharacterScenePath(*Arrangement, *VendorDefinition);
	REQUIRE_FALSE(ScenePath.empty());
	const auto Sheet = ReadMessageSheet(Read(Paths.DialogueSheet), Platform);
	const auto Layout = ReadBalloonLayouts(Read("Other/EventMsgInfo_RE.bin"), Platform);
	const auto Parameters = ReadRefinedParameters(Read("DbReg/DbReg.drg"), Platform);
	REQUIRE(Sheet);
	REQUIRE(Layout);
	REQUIRE(Parameters);
	const auto Style = FSceneBalloonStyle::Read(*Parameters);
	const auto VendorSprite = LoadRefinedActorSprite(*Files, *VendorDefinition);
	REQUIRE(VendorSprite);
	for (bool English : {false,true})
	{
		const auto Scene = LoadRefinedScene(*Files, ScenePath, English);
		REQUIRE(Scene);
		const auto& Page = Scene->Script.Pages.front();
		const auto Rows = PrepareSceneBalloonPlacements(*Layout, Paths.DialogueSheet, Page);
		REQUIRE(Rows);
		REQUIRE(Rows->size() == Sheet->Messages.size());
		FSceneDialogueText Text{true, Sheet->Messages, *Rows, Release, Style, EBalloonOffsets::ExtendedMarkers,
			Simulation::EMultiplyAdd::Rounded};
		if (Release == EReleaseId::PlayStation3America)
		{
			Text.Offsets = EBalloonOffsets::ExactMarkers;
			Text.Arithmetic = Simulation::EMultiplyAdd::Fused;
		}
		FVendorStage Stage;
		// The vendor's own poses and talk are held frame by frame by the stage's merchant scripts (ShopTests): here it
		// answers its talk actions and stands in its pose.
		Stage.Cast[1].Merchant = MerchantAppearance(*VendorDefinition);
		REQUIRE(Stage.Cast[1].Merchant);
		Simulation::FSprite Vendor;
		Vendor.Set = &*VendorSprite;
		Vendor.Flags = Simulation::SpriteFlags::Playing;
		Vendor.Matrix.Rows[3] = {Stage.Cast[1].Motion.Position[0],-85,0,1};
		Stage.Cast[1].Sprite = &Vendor;
		Stage.Cast[1].PlayAnimation(45, 0, ESceneAnimationMethod::Set);
		REQUIRE(Vendor.Animation == 48);
		FAtomRack Rack(AtomSpeakers, 48000, 8);
		FAtomExLibrary Library(Rack, *Config, "FX_NONE");
		FAtomExCueSheet Cues(Bank.Sheet, Bank.Stream);
		FSoundManager Manager(Library);
		Manager.Step();
		Library.Run(864, [](uint32, std::span<float* const>) {});
		Manager.RegisterSheet(Cues);
		FRefinedSound Sound(Manager, 0);
		FSceneBalloonTasks Balloons;
		Simulation::FMersenneTwister Random;
		FScenePageEntry Entry{15,0,EScenePageKind::Conversation,-1,0,false,English};
		Entry.DelayTicks = Run == ERun::ScheduledSkip ? 4 : 0;
		FSceneDialoguePage Playback(Page, Text, Stage, Balloons, Sound, Random, Entry);
		FDialoguePasses Passes(Playback,Balloons,Stage,Text,false);
		Passes.ActorLogic = [&] { Stage.Cast[1].StepMerchant(); };
		REQUIRE(Manager.Voices().Cue() == (English ? 1000636 : 636));
		REQUIRE(Sound.IsVoicePreparing());
		for (const auto& Actor : Stage.Cast) { CHECK(Actor.Scene == 15); }
		const uint32 First = Manager.Voices().Playback();
		FOutcome Out;
		bool Running = true, Replaced = false, DrewSpeech = false, HeardSpeech = false;
		for (int Tick = 0; Tick < (Whole ? 300 : 32); ++Tick)
		{
			const bool Skip = !Whole && (Tick == 9 || Tick == 26);
			if (Scheduled)
			{
				DrewSpeech |= !Passes.Frame({},false,Skip).Views()[46].Items.empty();
				Running = Passes.Running;
			}
			else
			{
				Stage.Cast[1].StepMerchant();
				Balloons.RemoveEnded();
				Running = Playback.Step(false, Skip);
				Balloons.Update();
				FDisplayList List;
				Balloons.Paint(List, Stage, 1, Style, 17, Text.Arithmetic);
				DrewSpeech |= !List.FinishFrame().Views()[46].Items.empty();
				Balloons.AdvanceText();
			}
			Out.U32(Playback.Clock());
			Out.U8(!Running);
			Out.U32(static_cast<uint32>(Manager.Voices().Cue()));
			Replaced |= Manager.Voices().Playback() != 0 && Manager.Voices().Playback() != First;
			Sound.Step(Stage.StageView());
			Manager.Step();
			Library.Run(864, [&](uint32 Frames, std::span<float* const> Speakers) {
				if (!Whole) { Out.U32(Frames); }
				for (const float* Samples : Speakers)
				{
					for (uint32 I = 0; I < Frames; ++I)
					{
						HeardSpeech |= Samples[I] != 0;
						if (!Whole) { Out.U32(std::bit_cast<uint32>(Samples[I])); }
					}
				}
			});
			if (Whole && !Running) { break; }
		}
		CHECK_FALSE(Running);
		CHECK(Replaced == !Whole);
		CHECK(DrewSpeech);
		CHECK(HeardSpeech);
		if (Whole)
		{
			Balloons.RemoveEnded();
		}
		else
		{
			CHECK(Stage.Cast[1].Actions == std::vector<uint8>{0x5a,127,0x5a,128,0x5a,127,0x5a,0x5a});
		}
		CHECK(Balloons.Tasks().empty());
		for (uint32 I = 0; I < Stage.Cast.size(); ++I)
		{
			CHECK_FALSE(Stage.Cast[I].Scene);
			CHECK(Stage.Cast[I].Layer == 45 + I);
		}
		const char* Expected = Scheduled ? (English ? "1aaac98bab9ccc17" : "571d2721b512baf5")
			: (English ? "b4cf398ddf60d319" : "9b3be259f76d4a7d");
		if (!Whole) { CHECK(Out.Digest() == Expected); }
	}
}
