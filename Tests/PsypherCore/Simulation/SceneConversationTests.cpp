#include "Formats/ItemTree.h"
#include "Formats/Fmbs.h"
#include "Formats/MessageSheet.h"
#include "Games/GameFiles.h"
#include "Games/RefinedSceneResource.h"
#include "Presentation/SceneSpeech.h"
#include "Presentation/SceneSpeaker.h"
#include "Support/SceneSpeakerViews.h"
#include "Support/SceneBalloonRecord.h"
#include "Simulation/SceneActorPlayback.h"
#include "Simulation/ScenePagePlayback.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"

#include <bit>

using namespace Psypher;
using namespace Psypher::Presentation;

namespace
{
	/** Record actor and voice requests and the lettering of each balloon opened by the page. */
	class FConversation final : public IScenePageActors, public ISceneActorAnimations
	{
	public:
		FConversation(const FScenePage& Page, const FMessageSheet& Sheet, std::span<const FBalloonMessagePlacement> Rows,
			EBalloonOffsets Rule) : Page(Page), Sheet(Sheet), Rows(Rows), Rule(Rule) {}

		std::vector<FSceneBalloon> Opened;
		FSceneBalloonStyle Style{};
		EReleaseId Release{};
		Simulation::FMersenneTwister Random;
		Simulation::FSprite Vendor;
		std::vector<uint8> Events;

		void RecordOpened(Tests::FOutcome& Out)
		{
			const auto Arithmetic = Rule == EBalloonOffsets::ExactMarkers ?
				Simulation::EMultiplyAdd::Fused : Simulation::EMultiplyAdd::Rounded;
			const FBalloonActorSample Actor{{75,-85}, MeasureSceneSpeaker(Vendor, {75}, {75,-85}, Arithmetic)};
			for (auto& Widget : Opened)
			{
				Tests::RecordBalloon(Out, Widget);
				for (const float Age : {0.f,8.f,65.f})
				{
					Widget.Text.RevealClock = Age;
					FDisplayList List;
					for (int L = 0; L < 4; ++L) { List.Queue(46,L,0,ERenderTarget::Stage); }
					Widget.Queue(List,&Actor,static_cast<int32>(Age),1,Style,17,Arithmetic);
					const auto Frame = List.FinishFrame();
					const auto& Items = Frame.Views()[46].Items;
					int Layer = -1;
					for (const auto& Item : Items)
					{
						if (std::holds_alternative<ERenderTarget>(Item)) { ++Layer; }
						else if (auto* Shape = std::get_if<FShapeDrawItem>(&Item)) { Tests::RecordBalloonShape(Out,*Shape,Layer); }
						else { Tests::RecordSpeechText(Out,std::get<FTextDrawItem>(Item),Layer); }
					}
				}
			}
			Opened.clear();
		}

		std::optional<uint32> FindActor(std::string_view Name) override
		{
			constexpr std::array<FSceneActorBinding, 2> Cast{{{1, "vendor_pooka02"}, {2, "dramaman"}}};
			return FindRefinedSceneActor(Cast, Name, 0);
		}
		void ResumePageVoice() override { Events.push_back(8); }
		void CloseBalloonsAndStopVoice() override { Events.insert(Events.end(), {5,9}); }
		void SetDeferredAnimation(uint32, int16 Animation, bool KeepFrame) override
		{
			ApplyDeferredSceneAnimation(*this, Animation, KeepFrame);
		}
		Simulation::FSprite* PrimarySprite() override { return nullptr; }
		void PlayAnimation(int32, float, ESceneAnimationMethod) override { FAIL("This conversation has no animation keys"); }
		void StepTrack(uint32 Actor, uint16 TrackIndex, const FSceneTrack& Data, FSceneTrackPlayback& State,
			const FSceneTrackTick& Tick) override
		{
			if (!Tick.Key) { return; }
			const auto& Key = Data.Keys[*Tick.Key];
			FSceneCommandContext Context;
			Context.ActorFacing = 1;
			Context.Direction = -1;
			Context.ActorIsPlayer = Actor == 0;
			Context.PlayerLayer = 46;
			const auto Result = ApplyRefinedSceneActorKey(Data, {0,TrackIndex,*Tick.Key}, State, Motion, *this,
				Actor == 0 ? ESceneCommandTable::Player : ESceneCommandTable::Npc, Context);
			if (Result.Action)
			{
				Events.push_back(Actor == 1 ? 10 : 11);
				Events.push_back(*Result.Action);
			}
			const auto Line = PrepareSceneLine(Key, Context, true, Sheet.Messages.size(), Tick.RestartVoice,
				Page.Sound, Tick.Clock, 0);
			if (Line.Voice)
			{
				Events.insert(Events.end(), {4,1});
				Word(Line.Voice->Number, 4);
				Word(Line.Voice->StartMilliseconds, 4);
				Events.insert(Events.end(), {5,7,8});
			}
			if (Line.Balloon)
			{
				REQUIRE(Line.Balloon->Message >= 0);
				const auto Index = static_cast<std::size_t>(Line.Balloon->Message);
				REQUIRE(Index < Rows.size());
				REQUIRE_FALSE(Sheet.Messages[Index].empty());
				const auto Arithmetic = Rule == EBalloonOffsets::ExactMarkers ?
					Simulation::EMultiplyAdd::Fused : Simulation::EMultiplyAdd::Rounded;
				FSceneBalloonMetrics Metrics;
				const auto Speaker = MeasureSceneSpeaker(Vendor, {75}, {75,-85}, Arithmetic);
				ProjectSceneSpeaker(Metrics, {75,-85}, Speaker, Tests::SpeechPixels, Tests::ActorInversePixels, Arithmetic);
				auto& Widget = Opened.emplace_back(OpenSceneBalloon(*Line.Balloon, Sheet.Messages[Index],
					Release, Style, 0.8f, Random, Arithmetic));
				Widget.Place(*Line.Balloon, Metrics, &Rows[Index], Stack, Rule, Arithmetic);
			}
		}

	private:
		const FScenePage& Page;
		const FMessageSheet& Sheet;
		std::span<const FBalloonMessagePlacement> Rows;
		EBalloonOffsets Rule;
		FBalloonStack Stack;
		FSceneActorMotion Motion;
		void Word(uint32 Value, unsigned Width)
		{
			for (unsigned I = 0; I < Width; ++I) { Events.push_back(static_cast<uint8>(Value >> (I*8))); }
		}
	};
}

TEST_CASE("Mercedes's Endelphia vendor plays both voiced conversations through the last line", "[Scene][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Platform = ReleasePlatform(Release);
	auto ArrangementBytes = Files->Read("EnemyArrange/MER/5_Endelphia_HOME05.oeb");
	REQUIRE(ArrangementBytes);
	const auto Arrangement = ReadItemTree(*ArrangementBytes, Platform);
	REQUIRE(Arrangement);
	std::string_view StagePath;
	const auto Visit = [&](auto&& Self, const FItem& Item) -> void {
		if (const auto* C = std::get_if<FCharacterFields>(&Item.Fields); C && C->NpcLabel == "vendor_pooka02")
		{
			StagePath = CharacterScenePath(*Arrangement, *C);
		}
		for (const auto& Child : Item.Children) { Self(Self, Child); }
	};
	Visit(Visit, Arrangement->Root);
	REQUIRE_FALSE(StagePath.empty());
	auto Text = Files->Read("msgsheet/DramaMsg_MER5.fms");
	REQUIRE(Text);
	const auto Sheet = ReadMessageSheet(*Text, Platform);
	REQUIRE(Sheet);
	auto LayoutBytes = Files->Read("Other/EventMsgInfo_RE.bin");
	REQUIRE(LayoutBytes);
	const auto Layout = ReadBalloonLayouts(*LayoutBytes, Platform);
	REQUIRE(Layout);
	const auto It = Layout->Sheets.find("MER5");
	REQUIRE(It != Layout->Sheets.end());
	const auto SpriteBytes = Files->Read("Character/REHD_Pooka_Vender02.mbs");
	REQUIRE(SpriteBytes);
	const auto VendorSet = ReadFmbs(*SpriteBytes);
	REQUIRE(VendorSet);
	const auto TuningBytes = Files->Read("DbReg/DbReg.drg");
	REQUIRE(TuningBytes);
	const auto Tuning = ReadRefinedParameters(*TuningBytes, Platform);
	REQUIRE(Tuning);
	for (const bool English : {false, true})
	{
		const auto Scene = LoadRefinedScene(*Files, StagePath, English);
		REQUIRE(Scene);
		const auto* Page = SelectRefinedScenePage(Scene->Script, EScenePageSource::Resource, -1, false, 0);
		REQUIRE(Page);
		const auto Rows = PrepareBalloonPlacements(It->second, *Page);
		REQUIRE(Rows);
		FConversation Actors(*Page, *Sheet, *Rows, Release == EReleaseId::PlayStation3America ?
			EBalloonOffsets::ExactMarkers : EBalloonOffsets::ExtendedMarkers);
		Actors.Vendor.Set = &*VendorSet;
		Actors.Style = FSceneBalloonStyle::Read(*Tuning);
		Actors.Style.Shapes.CopyOpacity = EBalloonCopyOpacity::SharedFinal;
		Actors.Release = Release;
		Actors.Vendor.Matrix.Rows[3] = {75,-85,0,1};
		REQUIRE(Actors.Vendor.SetAnimation(45, 0, nullptr));
		FScenePagePlayback Playback(*Page);
		for (auto& State : Playback.TrackStates()) { State.Layer = 46; }
		Tests::FOutcome Out;
		for (int Tick = 0; Tick < 260; ++Tick)
		{
			const bool Playing = Playback.Step(Actors, {false, Tick == 0 || Tick == 2, English && Tick == 18});
			Out.U32(Playback.Clock);
			for (auto Event : Actors.Events) { Out.U8(Event); }
			if (!Playing) { Out.U8(0xff); }
			if (!Actors.Opened.empty()) { Actors.RecordOpened(Out); }
			Out.U8(0);
			Actors.Events.clear();
			if (!Playing) { break; }
		}
		CHECK(Playback.Clock == 255);
		CHECK(Out.Digest() == (English ? "febc25cead80afd0" : "dfa71aa19a6af7a2"));
	}
}
