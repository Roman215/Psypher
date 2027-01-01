#include "Foundation/Sha1.h"
#include "Simulation/Classic/ClassicChat.h"
#include "Simulation/Classic/ClassicTalker.h"
#include "Support/ClassicEncounter.h"
#include "Support/ClassicTalkerCases.h"
#include "Support/Environment.h"
#include "Support/GameFiles.h"

using namespace Psypher;
using namespace Psypher::Simulation;
using Tests::FEncounter;

namespace
{
	/** Gwendolyn alone on the flat ground, and one of the townsfolk made beyond her as a stage's script makes it. */
	struct FMeeting
	{
		FEncounter Encounter;
		FClassicTalker* Talker = nullptr;

		FMeeting(std::function<FClassicArt(const FClassicArtFiles&)> FindArt, std::string_view Kind, float Radius, float Apart)
			: Encounter(std::move(FindArt), "", {0, 0}, 0, 0.0f, {0, 0})
		{
			const FClassicTalkerKind* const Found = FindClassicTalker(Kind);
			REQUIRE(Found != nullptr);
			FClassicActor& Made = Encounter.World.Add(MakeClassicTalker(Encounter.World, Encounter.Flags, *Found));
			Made.Place = {5000.0f + Apart, 1000.0f};
			Talker = Made.AsCharacter()->AsTalker();
			Talker->Settle(Radius, "", "");
		}

		std::string Line() const
		{
			const FClassicTalker& It = *Talker;
			char Text[256];
			std::snprintf(Text, sizeof(Text), " | x=%.9g y=%.9g dx=%.9g side=%.9g anim=%d state=%d part=%d mood=%d mark=%d layer=%d", It.Place[0],
				It.Place[1], It.Speed[0], It.Side, It.Animation(), It.State(), It.PartOfState(), It.Mood(), It.MarkShown(),
				It.Layer - Encounter.World.GroundLayer);
			return Tests::TellPlayer(*Encounter.Her) + Text;
		}
	};
}

TEST_CASE("One of Classic's townsfolk by Gwendolyn told step by step", "[.][ClassicTalkerTrace][GameData]")
{
	const std::optional<std::string> Number = Tests::EnvironmentValue("PSYPHER_CLASSIC_CASE");
	if (!Number) { Tests::SkipTest("no case in PSYPHER_CLASSIC_CASE"); }
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	const Tests::FClassicTalkerCase& Case = Tests::ClassicTalkerCases.at(static_cast<std::size_t>(std::stoi(*Number)));
	FMeeting Meeting(Arts.Find(), Case.Kind, Case.Radius, Case.Apart);
	Meeting.Encounter.Play(std::string(Case.Script), [&Meeting](int32) { std::printf("%s\n", Meeting.Line().c_str()); });
}

TEST_CASE("Classic's townsfolk stroll about their places, look to Gwendolyn and show her their marks as the original's", "[Simulation][ClassicTalkers][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	for (const Tests::FClassicTalkerCase& Case : Tests::ClassicTalkerCases)
	{
		INFO(Case.Name);
		FMeeting Meeting(Arts.Find(), Case.Kind, Case.Radius, Case.Apart);
		std::string Told;
		Meeting.Encounter.Play(std::string(Case.Script), [&](int32) { Told += Meeting.Line() + '\n'; });
		CHECK(FSha1::ToHex(FSha1::Hash({reinterpret_cast<const uint8*>(Told.data()), Told.size()})).substr(0, 16) == Case.Digest);
	}
}

TEST_CASE("The marks over Classic's townsfolk and over their chats are the same in every release", "[Simulation][ClassicTalkers][GameData]")
{
	struct FNoChat final : IClassicChat
	{
		bool HasHer() const override { return false; }
		uint8 HerMood() const override { return 0; }
		bool IsPlaying() const override { return false; }
		void Begin() override {}
		void ShowMarks() override {}
	};
	const auto Id = GENERATE(EReleaseId::PlayStation4Europe, EReleaseId::PlayStation3America, EReleaseId::PlayStation4America, EReleaseId::PlayStation4Japan);
	PSYPHER_REQUIRE_RELEASE(Release, Id);
	INFO("release " << ReleaseName(Id));
	Tests::FClassicArtOf Arts(Release);
	FMeeting Meeting(Arts.Find(), Tests::ClassicTalkerCases[0].Kind, 0.0f, 100.0f);
	const auto Shows = [](const FSprite& Sprite)
	{
		REQUIRE(0 <= Sprite.Animation);
		return Sprite.Set->Animations[static_cast<std::size_t>(Sprite.Animation)].Name;
	};
	CHECK(Shows(Meeting.Talker->Over()[1]->Sprite) == "TOLK_01");
	FNoChat Chat;
	const FClassicChatPlace Place(Meeting.Encounter.World, Chat, 0.0f, FClassicChatPlace::EFaces::Any);
	CHECK(Shows(Place.Picture.Sprite) == "HEAR_01");
}

TEST_CASE("Gwendolyn speaks to one of Classic's townsfolk: both come to the talk, it plays, and both go back to their ways", "[Simulation][ClassicTalkers][GameData]")
{
	struct FTalks final : IClassicTalks
	{
		bool Ready(FClassicActor& Owner, std::string_view Scene, std::string_view Words, bool) override
		{
			Asked.push_back(Owner.Name + ' ' + std::string(Scene) + ' ' + std::string(Words));
			return true;
		}
		uint8 MoodOf(std::string_view) const override { return 0; }
		void PlayTalk() override { ++Played; }
		void LeaveTalk() override { ++Left; }
		void ShowPanes(bool bShown) override { Panes.push_back(bShown); }
		void Voice(int32) override {}
		bool IsVoiceReady() const override { return true; }
		void Says(FClassicActor&, const std::array<float, 2>&, int32) override {}
		bool IsVoiced() const override { return false; }
		void Hush() override {}
		void Marks(FClassicActor&) override {}
		void MarksNoMore() override {}

		std::vector<std::string> Asked;
		std::vector<bool> Panes;
		int32 Played = 0, Left = 0;
	};
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	FMeeting Meeting(Arts.Find(), "warrior_npc", 0.0f, 120.0f);
	FTalks Talks;
	Meeting.Encounter.World.Talks = &Talks;
	Meeting.Talker->Name = "warrior";
	Meeting.Talker->Settle(0.0f, "TALK01", "WORDS01");
	FClassicPlayer& Her = *Meeting.Encounter.Her;
	FClassicTalker& It = *Meeting.Talker;
	std::vector<uint8> Hers, Its;
	const auto Tell = [&](int32)
	{
		if (Hers.empty() || Hers.back() != Her.State()) { Hers.push_back(Her.State()); }
		if (Its.empty() || Its.back() != It.State()) { Its.push_back(It.State()); }
	};
	Meeting.Encounter.Play("20 1:S 300", Tell);
	CHECK(Hers == std::vector<uint8>{FClassicActor::Idle, ClassicDoes::Speaks, FClassicActor::InScene});
	CHECK(Its == std::vector<uint8>{FClassicActor::Idle, FClassicTalker::BeginsTalk, FClassicActor::InScene});
	CHECK(Talks.Asked == std::vector<std::string>{"warrior TALK01 WORDS01"});
	CHECK(Talks.Played == 1);
	CHECK_FALSE(Talks.Panes.back());
	// Too near to it, she steps back to where it stands at nine tenths of their breadths.
	CHECK(Her.Place[0] < 5000.0f);
	CHECK(Her.Place[0] >= 5120.0f - 0.9f * 2.0f * FClassicTalker::HerBreadth);

	Her.SceneEnds();
	It.SceneEnds();
	Hers.clear();
	Its.clear();
	Meeting.Encounter.Play("200", Tell);
	CHECK(Hers == std::vector<uint8>{FClassicActor::Idle});
	CHECK(Its == std::vector<uint8>{FClassicActor::Idle});
	CHECK(Talks.Panes.back());
	CHECK(Talks.Left == 0);
}

TEST_CASE("Beside a chat that is under way she is bidden to speak though nobody hears her, or not where that is mended", "[Simulation][ClassicTalkers][GameData]")
{
	struct FChat final : IClassicChat
	{
		bool HasHer() const override { return true; }
		uint8 HerMood() const override { return 0; }
		bool IsPlaying() const override { return bPlays; }
		void Begin() override { bPlays = true; }
		void ShowMarks() override {}

		bool bPlays = false;
	};
	PSYPHER_REQUIRE_RELEASE(Release, EReleaseId::PlayStation4Europe);
	Tests::FClassicArtOf Arts(Release);
	FEncounter Encounter(Arts.Find(), "", {0, 0}, 0, 0.0f, {0, 0});
	FChat Chat;
	// She has gone somewhere and come to rest there.
	Encounter.Play("8:R 60", [](int32) {});
	Encounter.World.Add(std::make_unique<FClassicChatPlace>(Encounter.World, Chat, 0.0f, FClassicChatPlace::EFaces::Any)).Place = {5050.0f, 1000.0f};
	const auto IsBidden = [&](bool bPlays, bool bMended)
	{
		Chat.bPlays = bPlays;
		Encounter.World.Mends.bHintsWhereHeard = bMended;
		Encounter.Play("60", [](int32) {});
		return Encounter.Her->IsBidToSpeak();
	};
	CHECK(IsBidden(false, false));
	CHECK(IsBidden(false, true));
	CHECK(IsBidden(true, false));
	CHECK_FALSE(IsBidden(true, true));
}
