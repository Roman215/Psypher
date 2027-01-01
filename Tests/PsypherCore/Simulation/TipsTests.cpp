#include "Formats/Fmbs.h"
#include "Games/GameFiles.h"
#include "Games/RefinedSpriteResource.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Random/LibraryRandom.h"
#include "Simulation/StageGeometry.h"
#include "Support/GameFiles.h"

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	FStageCameraLayout FlatStage()
	{
		FStageFields Fields;
		Fields.CamLimitMin = {-3000, -1500};
		Fields.CamLimitMax = {3000, 400};
		Fields.MasterLoopTimes = 1;
		Fields.MinCameraZoom = 0.8f;
		FFloorFields Floor;
		Floor.Material = 3;
		Floor.Point0 = {-3000, 0};
		Floor.Point1 = {3000, 0};
		Floor.LinkXL = Floor.LinkXR = 100000;
		std::vector<FItem> Items = {{EItemKind::Floor, {}, 0, Floor, {}}};
		FItemTree Tree{{}, {EItemKind::StageTree, {}, 0, FStageTreeFields{}, {{EItemKind::Stage, {}, 0, Fields,
			std::move(Items)}}}};
		auto Layout = BuildStageGeometry(Tree, {});
		REQUIRE(Layout);
		Layout->Walls = FStageWallCollision{};
		return std::move(*Layout);
	}

	/** Gwendolyn on a flat stage of her second chapter's round, the stage played frame by frame. */
	struct FTipStage
	{
		std::optional<FGameFiles> Files;
		std::optional<FRefinedParameters> Parameters;
		std::optional<FSpriteAnimationSet> Body;
		FStageCameraLayout Geometry = FlatStage();
		Simulation::FMersenneTwister Random;
		Simulation::FLibraryRand LibraryRandom{Simulation::ELibraryRand::Wide};
		std::unique_ptr<FRefinedPlayer> Player;
		std::unique_ptr<FRefinedObjects> Objects;
		FLogicalInputs Inputs;

		explicit FTipStage(const FFoundRelease& Found)
		{
			auto Opened = FGameFiles::Open(Found, ELanguage::English);
			REQUIRE(Opened);
			Files.emplace(std::move(*Opened));
			REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
			const auto Data = Files->Read("DbReg/DbReg.drg");
			REQUIRE(Data);
			auto Read = ReadRefinedParameters(*Data, EPlatform::PlayStation4);
			REQUIRE(Read);
			Parameters.emplace(std::move(*Read));
			FCharacterFields Row;
			Row.ObjType = 2;
			const auto File = Files->Read(RefinedActorAssets(Row)->Animation);
			REQUIRE(File);
			auto Fmbs = ReadFmbs(*File);
			REQUIRE(Fmbs);
			Body.emplace(std::move(*Fmbs));
			Player = MakeRefinedPlayer(0, *Body, *Parameters, Random);
			Objects = std::make_unique<FRefinedObjects>(Geometry, *Parameters, Random, LibraryRandom);
			Objects->Add(*Player);
			Player->Enter(0, 0, 1, 5);
			Objects->MenuInputs = &Inputs;
			FCombatSettings& Settings = Objects->Settings;
			Settings.Round = 1;
			Settings.StageMode = 0;
			Settings.StageLevel = 2;
			Settings.GwendolynChapter = 2;
			Settings.bStoryBossHere = true;
			Run(2);
		}

		void Run(int32 Frames, bool bPress = false)
		{
			for (int32 Frame = 0; Frame < Frames; ++Frame)
			{
				FLogicalInputs::FHeld Held;
				if (bPress && Frame == 0)
				{
					Held.set(static_cast<std::size_t>(ELogicalInput::MenuConfirm));
				}
				Inputs.Advance(Held);
				Player->SetFrame({&Inputs, true});
				Objects->Frame();
			}
		}

		bool Told(int32 Number) const { return Player->Progress.TutorialsDone.test(32 + static_cast<std::size_t>(Number)); }
		const FMessageDialog& Message() const { return Objects->Screens.Message; }
	};
}

TEST_CASE("A tip waits its moment in its turn, is told once in a message closed by a button, and never again",
	"[Tips][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FTipStage Stage(Found);
	FTips& Tips = Stage.Objects->Tips;

	REQUIRE(Tips.Ask(*Stage.Objects, Tip::Poison));
	// Asked again while it waits, it is refused; another waits behind it.
	CHECK_FALSE(Tips.Ask(*Stage.Objects, Tip::Poison));
	CHECK(Tips.Ask(*Stage.Objects, Tip::Burn));
	Stage.Run(36);
	CHECK(Tips.Current() == Tip::Poison);
	CHECK(Stage.Message().Message() == -1);
	Stage.Run(1);
	CHECK(Stage.Message().Message() == 0x182);
	CHECK(Stage.Message().Waits());
	CHECK(Stage.Message().HoldsStage());
	CHECK(Stage.Told(Tip::Poison));

	// A button closes it once it has been up a moment; the next waits its own moment after.
	Stage.Run(40);
	Stage.Run(4, true);
	CHECK(Stage.Message().Gone());
	CHECK(Tips.Current() == Tip::Burn);
	Stage.Run(36);
	CHECK(Stage.Message().Message() == 0x183);
	Stage.Run(40);
	Stage.Run(4, true);
	CHECK(Tips.Idle());

	// Told, it is never told again.
	CHECK(Tips.Ask(*Stage.Objects, Tip::Poison));
	CHECK(Tips.Idle());
}

TEST_CASE("A tip with no moment to wait is told at once, with its pages and its picture", "[Tips][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FTipStage Stage(Found);
	FTips& Tips = Stage.Objects->Tips;

	REQUIRE(Tips.Ask(*Stage.Objects, Tip::ScoreRank));
	CHECK(Stage.Message().Message() == 0x18A);
	CHECK_FALSE(Stage.Message().Picture());
	Stage.Run(40);
	Stage.Run(4, true);
	CHECK(Stage.Message().Message() == 0x18B);
	Stage.Run(40);
	Stage.Run(4, true);
	CHECK(Stage.Message().Gone());
	CHECK(Stage.Told(Tip::ScoreRank));

	// The item box's tip waits its moment, then shows the box beside its words.
	REQUIRE(Tips.Ask(*Stage.Objects, Tip::ItemBox));
	Stage.Run(31);
	REQUIRE(Stage.Message().Picture());
	CHECK(Stage.Message().Picture()->Sheet == FDialogPicture::ESheet::ItemBox);
	CHECK(Stage.Message().Picture()->Scale == 0.45f);
	CHECK(Stage.Message().Picture()->bKeepsOpacity);

	// The page after it has the words alone.
	Stage.Run(40);
	Stage.Run(4, true);
	CHECK(Stage.Message().Message() == 0x18E);
	CHECK_FALSE(Stage.Message().Picture());
}

TEST_CASE("The tip of a stage worth fighting over is told only once asked for three times", "[Tips][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FTipStage Stage(Found);
	FTips& Tips = Stage.Objects->Tips;

	CHECK_FALSE(Tips.Ask(*Stage.Objects, Tip::StageInformation));
	CHECK_FALSE(Tips.Ask(*Stage.Objects, Tip::StageInformation));
	CHECK(Tips.Ask(*Stage.Objects, Tip::StageInformation));
	// It has no moment to wait: told at once, its picture fading with its words.
	CHECK(Stage.Message().Message() == 0x19B);
	REQUIRE(Stage.Message().Picture());
	CHECK_FALSE(Stage.Message().Picture()->bKeepsOpacity);
}

TEST_CASE("The chapter's aim comes aside as a round begins, letter by letter, and goes by itself", "[Tips][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FTipStage Stage(Found);
	FTips& Tips = Stage.Objects->Tips;
	constexpr float RevealEnd = 30.0f;
	Tips.RevealEnd = [](int32) { return RevealEnd; };

	Tips.BeginRound(*Stage.Objects);
	Stage.Run(31);
	REQUIRE(Stage.Message().Aside());
	// Gwendolyn's aim for her second chapter; the stage plays on under it.
	CHECK(Stage.Message().Message() == 0x154 + 2);
	CHECK_FALSE(Stage.Message().HoldsStage());
	CHECK_FALSE(Stage.Message().Waits());
	CHECK(Stage.Told(Tip::ChapterAim));
	// Its letters come at 0.6 a frame once it has opened; then it stands 180 frames.
	Stage.Run(60);
	CHECK(RevealEnd <= Stage.Message().RevealClock());
	Stage.Run(170);
	CHECK_FALSE(Stage.Message().Closed());
	Stage.Run(20);
	CHECK(Stage.Message().Gone());

	// A new round tells it again.
	Tips.BeginRound(*Stage.Objects);
	CHECK_FALSE(Stage.Told(Tip::ChapterAim));
	Stage.Run(31);
	CHECK(Stage.Message().Aside());

	// Another tip asked once it has opened lets it go.
	Stage.Run(3);
	CHECK(Tips.Ask(*Stage.Objects, Tip::Freeze));
	Stage.Run(5);
	CHECK(Stage.Message().Gone());
	CHECK(Tips.Current() == Tip::Freeze);
}

TEST_CASE("The chapter's aim counts as told without a word before the story's first chapter", "[Tips][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FTipStage Stage(Found);
	Stage.Objects->Settings.StageLevel = 0;
	Stage.Objects->Tips.BeginRound(*Stage.Objects);
	Stage.Run(31);
	CHECK(Stage.Message().Message() == -1);
	CHECK(Stage.Told(Tip::ChapterAim));
	CHECK(Stage.Objects->Tips.Idle());
}
