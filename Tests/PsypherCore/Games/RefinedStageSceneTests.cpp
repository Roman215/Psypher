#include "Games/RefinedStageScene.h"
#include "Simulation/Enemies/AxeKnight.h"
#include "Simulation/Enemies/Battleship.h"
#include "Simulation/Enemies/Belial.h"
#include "Simulation/Enemies/Berserker.h"
#include "Simulation/Enemies/Bugbear.h"
#include "Simulation/Enemies/Alraune.h"
#include "Simulation/Enemies/FrostGiant.h"
#include "Simulation/Enemies/Wraith.h"
#include "Simulation/Enemies/Manticore.h"
#include "Simulation/Enemies/Gargoyle.h"
#include "Simulation/Enemies/Griffon.h"
#include "Simulation/Enemies/GyroDwarf.h"
#include "Simulation/Enemies/KingOoze.h"
#include "Simulation/Enemies/Boltergeist.h"
#include "Simulation/Enemies/Myconid.h"
#include "Simulation/Enemies/VelvetEnemy.h"
#include "Simulation/Enemies/MercedesEnemy.h"
#include "Simulation/Enemies/Ooze.h"
#include "Simulation/Enemies/Onyx.h"
#include "Simulation/Enemies/ElfCaster.h"
#include "Simulation/Enemies/ElfHunter.h"
#include "Simulation/Enemies/ElfKnight.h"
#include "Simulation/Enemies/OswaldEnemy.h"
#include "Simulation/Enemies/Penitent.h"
#include "Simulation/Enemies/PhoenixRider.h"
#include "Simulation/Enemies/UnicornKnight.h"
#include "Simulation/Enemies/Vulcan.h"
#include "Simulation/Enemies/Skulldy.h"
#include "Simulation/Enemies/Wagner.h"
#include "Simulation/Items/RewardChest.h"
#include "Simulation/Props/Breakable.h"
#include "Simulation/Props/Butterfly.h"
#include "Presentation/SpriteDraw.h"
#include "Support/GameFiles.h"
#include "Support/Outcome.h"
#include "Support/TipsTold.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <iterator>
#include <map>
#include <set>
#include <vector>

using namespace Psypher;
using namespace Psypher::Presentation;

namespace
{
	struct FFrameCount
	{
		uint32 Sprites = 0;
		uint32 Views = 0;
	};

	FFrameCount Record(Tests::FOutcome& Out, const FDisplayFrame& Frame, const FScenePictures& Pictures)
	{
		FFrameCount Count;
		for (uint32 View = 0; View < Frame.Views().size(); ++View)
		{
			bool Used = false;
			for (const FDisplayItem& Item : Frame.Views()[View].Items)
			{
				const auto* Sprite = std::get_if<FSpriteDrawItem>(&Item);
				if (!Sprite) { continue; }
				REQUIRE(Sprite->Animation);
				REQUIRE(Sprite->Picture < Pictures.Sets.size());
				Used = true;
				++Count.Sprites;
				Out.U32(View);
				Out.U32(Sprite->Picture);
				for (const auto& Row : Sprite->World.Rows)
				{
					for (float V : Row) { Out.U32(std::bit_cast<uint32>(V)); }
				}
			}
			Count.Views += Used;
		}
		return Count;
	}
}

TEST_CASE("A Refined stage draws its scenery's lane copies through its moving camera", "[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Run = [&] {
		auto Scene = FRefinedStageScene::Load(*Files, ReleasePlatform(Release), "Stage/Valentine/Area54_18.osb");
		REQUIRE(Scene);
		REQUIRE((*Scene)->SceneryCount() > 0);
		Tests::FOutcome Out;
		FFrameCount Total;
		for (int Tick = 0; Tick < 90; ++Tick)
		{
			const auto Frame = (*Scene)->Tick({{static_cast<float>(Tick) * 24.0f, 0.0f, 1.0f}, {}});
			const FFrameCount Count = Record(Out, Frame, (*Scene)->Pictures());
			Total.Sprites += Count.Sprites;
			Total.Views = std::max(Total.Views, Count.Views);
		}
		CHECK(Total.Sprites > 90);
		CHECK(Total.Views > 1);
		return Out.Digest();
	};
	// The same stage and camera draw the same frames: the scene is deterministic.
	CHECK(Run() == Run());
}

TEST_CASE("A round's map stage brings its arrangement's enemies into play as the player walks in", "[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Platform = ReleasePlatform(Release);
	const auto Run = [&] {
		// Velvet in Ringford, her second chapter: a stage of elf knights and casters.
		FStageRound Round;
		Round.Character = 4;
		Round.Number = 6;
		auto Scene = FRefinedStageScene::LoadMapStage(*Files, Platform, "Round/VEL/2_Ringford.orb", "MAPSTAGE30", Round);
		REQUIRE(Scene);
		const FStageCameraBounds& Bounds = (*Scene)->Layout().Bounds;
		REQUIRE_FALSE((*Scene)->AddPlayer(*Files, Platform, 4, Bounds.Left + 300.0f, Bounds.Bottom, 1.0f));
		const FStageEncounter* Arrangement = (*Scene)->Objects()->Arrangement();
		REQUIRE(Arrangement != nullptr);
		Tests::FOutcome Out;
		FLogicalInputs::FHeld Right;
		Right.set(static_cast<std::size_t>(ELogicalInput::Right));
		std::size_t Most = 0;
		for (int Tick = 0; Tick < 900; ++Tick)
		{
			(*Scene)->Tick({}, Tick < 600 ? Right : FLogicalInputs::FHeld{});
			Most = std::max(Most, Arrangement->Issued().size());
			for (const auto& Enemy : Arrangement->Issued())
			{
				// Each is linked to its wave, made at the round's level, in the arrangement's order.
				REQUIRE(Enemy->Arrangement != nullptr);
				Out.U32(static_cast<uint32>(Enemy->ObjectType));
				Out.U32(static_cast<uint32>(Enemy->Level()));
				Out.U32(std::bit_cast<uint32>(Enemy->Body.Motion.Position[0]));
				Out.U32(std::bit_cast<uint32>(Enemy->Body.Motion.Position[1]));
				Out.U32(Enemy->Action());
			}
			for (const FArrangementWave& Wave : Arrangement->State().Waves)
			{
				Out.U32(Wave.Issued);
			}
		}
		CHECK(0 < Most);
		return Out.Digest();
	};
	// The same stage and walk bring in the same enemies the same way: the arrangement is deterministic.
	CHECK(Run() == Run());
}

TEST_CASE("A round's map stage places its chest, the things that break and a butterfly, which her strikes break",
	"[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Platform = ReleasePlatform(Release);
	const auto Run = [&] {
		// Gwendolyn in Valentine, her first chapter: a stage of pots, a chest and a butterfly.
		FStageRound Round;
		Round.Character = 0;
		Round.Number = 1;
		auto Scene = FRefinedStageScene::LoadMapStage(*Files, Platform, "Round/GWE/1_Valentine.orb", "MAPSTAGE08", Round);
		REQUIRE(Scene);
		const FStageCameraBounds& Bounds = (*Scene)->Layout().Bounds;
		REQUIRE_FALSE((*Scene)->AddPlayer(*Files, Platform, 0, Bounds.Left + 300.0f, Bounds.Bottom, 1.0f));
		Tests::TellEveryTip(*(*Scene)->Player());
		const FStageEncounter* Arrangement = (*Scene)->Objects()->Arrangement();
		REQUIRE(Arrangement != nullptr);
		// The stage's own entries are made and placed as she enters, each where its row puts it.
		std::set<int32> Types;
		for (const auto& Made : Arrangement->Issued())
		{
			Types.insert(Made->ObjectType);
		}
		CHECK(Types == std::set<int32>{FRewardChest::Type, FBreakable::Type, FButterfly::Type});
		Tests::FOutcome Out;
		// She walks on, striking every twelve frames (square pressed two frames, then let go).
		FLogicalInputs::FHeld Walk, Strike, Release;
		Walk.set(static_cast<std::size_t>(ELogicalInput::Right));
		Strike = Walk;
		Strike.set(static_cast<std::size_t>(ELogicalInput::Square));
		Strike.set(static_cast<std::size_t>(ELogicalInput::Guard));
		Release = Walk;
		Release.set(static_cast<std::size_t>(ELogicalInput::Tap));
		bool bBroke = false;
		for (int Tick = 0; Tick < 1200; ++Tick)
		{
			const int Beat = Tick % 12;
			(*Scene)->Tick({}, Beat < 2 ? Strike : Beat == 2 ? Release : Walk);
			for (const auto& Made : Arrangement->Issued())
			{
				bBroke = bBroke || (Made->ObjectType == FBreakable::Type && Made->Action() == ObjectAction::Death);
				Out.U32(static_cast<uint32>(Made->ObjectType));
				Out.U32(std::bit_cast<uint32>(Made->Body.Motion.Position[0]));
				Out.U32(std::bit_cast<uint32>(Made->Body.Motion.Position[1]));
				Out.U32(Made->Action());
			}
		}
		CHECK(bBroke);
		return Out.Digest();
	};
	CHECK(Run() == Run());
}

TEST_CASE("What a map stage's arrangement places stands as far behind her way as its row has it", "[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	// Winterhorn's snowmen, five on two ledges.
	FStageRound Round;
	Round.Character = 0;
	Round.Number = 3;
	auto Scene = FRefinedStageScene::LoadMapStage(*Files, ReleasePlatform(Release), "Round/GWE/3_Winterhorn.orb", "MAPSTAGE08", Round);
	REQUIRE(Scene);
	const FStageCameraBounds& Bounds = (*Scene)->Layout().Bounds;
	REQUIRE_FALSE((*Scene)->AddPlayer(*Files, ReleasePlatform(Release), 0, Bounds.Left + 300.0f, Bounds.Bottom, 1.0f));
	for (int Tick = 0; Tick < 10; ++Tick) { (*Scene)->Tick({}, {}); }
	const FRefinedPlayer& Her = *(*Scene)->Player();
	CHECK(Her.DrawnPlace()[1] == Her.Body.Motion.Position[1]);
	const std::map<int32, float> Behind{{11, 8.0f}, {12, 10.0f}, {13, 25.0f}, {16, 10.0f}, {18, 25.0f}};
	std::set<int32> Seen;
	for (const auto& Snowman : (*Scene)->Objects()->Arrangement()->Issued())
	{
		REQUIRE(Snowman->ObjectType == FBreakable::Type);
		REQUIRE(Behind.contains(Snowman->Variant));
		CHECK(Snowman->Body.Motion.Position[1] - Snowman->DrawnPlace()[1] == Catch::Approx(Behind.at(Snowman->Variant)));
		CHECK(Snowman->SortKey() < Her.SortKey());
		Seen.insert(Snowman->Variant);
	}
	CHECK(Seen.size() == Behind.size());
}

TEST_CASE("A round's map stage brings in its griffon, which rises, strikes and comes down, and its wandering penitents",
	"[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Platform = ReleasePlatform(Release);
	// Cornelius walks into a stage for a while, then stands, never falling; each character of the given type is followed.
	const auto Run = [&](std::string_view RoundPath, std::string_view MapLabel, int32 Number, int32 Type,
						 std::set<uint16>& Actions, float& Travel, bool& bAloft) {
		FStageRound Round;
		Round.Character = 1;
		Round.Number = Number;
		auto Scene = FRefinedStageScene::LoadMapStage(*Files, Platform, RoundPath, MapLabel, Round);
		REQUIRE(Scene);
		const FStageCameraBounds& Bounds = (*Scene)->Layout().Bounds;
		REQUIRE_FALSE((*Scene)->AddPlayer(*Files, Platform, 1, Bounds.Left + 300.0f, Bounds.Bottom, 1.0f));
		Tests::TellEveryTip(*(*Scene)->Player());
		const FStageEncounter* Arrangement = (*Scene)->Objects()->Arrangement();
		REQUIRE(Arrangement != nullptr);
		Tests::FOutcome Out;
		FLogicalInputs::FHeld Right;
		Right.set(static_cast<std::size_t>(ELogicalInput::Right));
		std::vector<float> Start;
		FRefinedPlayer* Player = (*Scene)->Player();
		REQUIRE(Player != nullptr);
		const int32 Whole = Player->HitPoints;
		for (int Tick = 0; Tick < 4800; ++Tick)
		{
			(*Scene)->Tick({}, Tick < 600 ? Right : FLogicalInputs::FHeld{});
			// She is kept standing, so that the stage's enemies go on choosing their attacks at her.
			Player->HitPoints = Whole;
			std::size_t Seen = 0;
			for (const auto& Made : Arrangement->Issued())
			{
				if (Made->ObjectType != Type)
				{
					continue;
				}
				if (Start.size() <= Seen)
				{
					Start.push_back(Made->Body.Motion.Position[0]);
				}
				Travel = std::max(Travel, std::abs(Made->Body.Motion.Position[0] - Start[Seen]));
				++Seen;
				Actions.insert(Made->Action());
				bAloft = bAloft || Made->Floats();
				Out.U32(std::bit_cast<uint32>(Made->Body.Motion.Position[0]));
				Out.U32(std::bit_cast<uint32>(Made->Body.Motion.Position[1]));
				Out.U32(Made->Action());
			}
		}
		return Out.Digest();
	};
	{
		// Cornelius in Winterhorn, his fourth chapter: the griffon among elementals.
		std::set<uint16> Actions, Again;
		float Travel = 0.0f, TravelAgain = 0.0f;
		bool bAloft = false, bAloftAgain = false;
		const auto First = Run("Round/COR/4_Winterhorn.orb", "MAPSTAGE26", 3, FGriffon::Type, Actions, Travel, bAloft);
		CHECK(First ==
			Run("Round/COR/4_Winterhorn.orb", "MAPSTAGE26", 3, FGriffon::Type, Again, TravelAgain, bAloftAgain));
		// Its time on the ground up, it rose striking; its time aloft up, it came down or dived from the sky.
		CHECK(bAloft);
		CHECK(Actions.contains(GriffonAction::RisingStrike));
		CHECK((Actions.contains(GriffonAction::Land) || Actions.contains(GriffonAction::SkyDive)));
		CHECK(4 < Actions.size());
	}
	{
		// Cornelius in Endelphia, his first chapter: penitents wandering among geists.
		std::set<uint16> Actions, Again;
		float Travel = 0.0f, TravelAgain = 0.0f;
		bool bAloft = false, bAloftAgain = false;
		const auto First = Run("Round/COR/1_Endelphia.orb", "MAPSTAGE03", 7, FPenitent::Type, Actions, Travel, bAloft);
		CHECK(First ==
			Run("Round/COR/1_Endelphia.orb", "MAPSTAGE03", 7, FPenitent::Type, Again, TravelAgain, bAloftAgain));
		CHECK(Actions.contains(PenitentAction::Wander));
		CHECK(100.0f < Travel);
	}
}

TEST_CASE("A round's map stage brings in its gargoyles, which wake from stone, its oozes, which catch the player, "
	"its unicorn knights, which thrust and charge, its axe knights, its manticores, its berserkers, its bugbears, its "
	"wraiths, its alraunes, its frost giants, its vulcans, its phoenix riders, its battleships, its King Oozes, its "
	"boltergeists, its myconids, Velvet, Mercedes, Belial, Wagner, Skulldy, Valdo, Onyx and Oswald",
	"[Games][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Platform = ReleasePlatform(Release);
	// Cornelius enters a stage at a place and walks on for a while, then stands, never falling; each character of the
	// given type is followed, and when asked the first one's course of actions kept and the frames it (and he) spent
	// beyond the view (its draw passes' contact bits 12 to 15) counted.
	constexpr uint32 OutOfView = 0xF000u;
	const auto Run = [&](std::string_view RoundPath, std::string_view MapLabel, int32 Number, int32 Type,
						 std::array<float, 2> Start, int Walk, std::set<uint16>& Actions,
						 std::vector<uint16>* Course = nullptr, std::array<int32, 2>* Beyond = nullptr) {
		FStageRound Round;
		Round.Character = 1;
		Round.Number = Number;
		auto Scene = FRefinedStageScene::LoadMapStage(*Files, Platform, RoundPath, MapLabel, Round);
		REQUIRE(Scene);
		const FStageCameraBounds& Bounds = (*Scene)->Layout().Bounds;
		REQUIRE_FALSE((*Scene)->AddPlayer(*Files, Platform, 1, Bounds.Left + Start[0], Start[1], 1.0f));
		Tests::TellEveryTip(*(*Scene)->Player());
		const FStageEncounter* Arrangement = (*Scene)->Objects()->Arrangement();
		REQUIRE(Arrangement != nullptr);
		FRefinedPlayer* Player = (*Scene)->Player();
		REQUIRE(Player != nullptr);
		const int32 Whole = Player->HitPoints;
		Tests::FOutcome Out;
		FLogicalInputs::FHeld Right;
		Right.set(static_cast<std::size_t>(ELogicalInput::Right));
		for (int Tick = 0; Tick < 2400; ++Tick)
		{
			(*Scene)->Tick({}, Tick < Walk ? Right : FLogicalInputs::FHeld{});
			Player->HitPoints = Whole;
			if (Beyond != nullptr && (Player->Body.Motion.ContactFlags & OutOfView) != 0)
			{
				++(*Beyond)[1];
			}
			for (const auto& Made : Arrangement->Issued())
			{
				if (Made->ObjectType != Type)
				{
					continue;
				}
				Actions.insert(Made->Action());
				if (Course != nullptr && Made == Arrangement->Issued().front()
					&& (Course->empty() || Course->back() != Made->Action()))
				{
					Course->push_back(Made->Action());
				}
				if (Beyond != nullptr && Made == Arrangement->Issued().front()
					&& (Made->Body.Motion.ContactFlags & OutOfView) != 0)
				{
					++(*Beyond)[0];
				}
				Out.U32(std::bit_cast<uint32>(Made->Body.Motion.Position[0]));
				Out.U32(std::bit_cast<uint32>(Made->Body.Motion.Position[1]));
				Out.U32(Made->Action());
			}
		}
		return Out.Digest();
	};
	{
		// Cornelius in Nebulapolis, his second chapter: a gargoyle on a ledge among the stage's things that break; he
		// starts on the ledge short of it and stands.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Ledge{929.0f, 300.0f};
		const auto First = Run("Round/COR/2_Nebulapolis.orb", "MAPSTAGE13", 4, FGargoyle::Type, Ledge, 0, Actions);
		CHECK(First == Run("Round/COR/2_Nebulapolis.orb", "MAPSTAGE13", 4, FGargoyle::Type, Ledge, 0, Again));
		// It stood as stone, woke as he came near, and went on to choose its attacks.
		CHECK(Actions.contains(GargoyleAction::Statue));
		CHECK(3 < Actions.size());
	}
	{
		// Cornelius in Titania, his seventh chapter: oozes among the stage's other enemies, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/7_Titania.orb", "MAPSTAGE05", 8, FOoze::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/COR/7_Titania.orb", "MAPSTAGE05", 8, FOoze::Type, Entry, 600, Again));
		// They crept up on him and lunged.
		CHECK(Actions.contains(ObjectAction::Walk));
		CHECK(Actions.contains(OozeAction::Catch));
	}
	{
		// Cornelius in Valentine, his fifth chapter: a unicorn knight alone, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/5_Valentine.orb", "MAPSTAGE12", 1, FUnicornKnight::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/COR/5_Valentine.orb", "MAPSTAGE12", 1, FUnicornKnight::Type, Entry, 600, Again));
		// It went on choosing among its own moves.
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) { return UnicornKnightAction::SlideStep <= Number; })
			> 2);
	}
	// A leap out of sight ends: the action that follows it in a course.
	const auto Ends = [](const std::vector<uint16>& Course, uint16 Leap)
	{
		const auto Found = std::ranges::find(Course, Leap);
		return Found != Course.end() && std::next(Found) != Course.end();
	};
	{
		// Cornelius in Titania, his seventh chapter: an axe knight alone, he walking in.
		std::set<uint16> Actions, Again;
		std::vector<uint16> Course;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/7_Titania.orb", "MAPSTAGE46", 8, FAxeKnight::Type, Entry, 600, Actions,
			&Course);
		CHECK(First == Run("Round/COR/7_Titania.orb", "MAPSTAGE46", 8, FAxeKnight::Type, Entry, 600, Again));
		// It took up an item and went on to its own strikes.
		CHECK(Actions.contains(EnemyAction::UseItem));
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) { return AxeKnightAction::Slash <= Number; }) > 2);
		// Its hip press rose out of the view and came down again.
		if (Actions.contains(AxeKnightAction::HipPress))
		{
			CHECK(Ends(Course, AxeKnightAction::HipPress));
		}
	}
	{
		// Cornelius in Elrit, his third chapter: a manticore alone, he walking in.
		std::set<uint16> Actions, Again;
		std::vector<uint16> Course;
		std::array<int32, 2> Beyond{};
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/3_Elrit.orb", "MAPSTAGE13", 2, FManticore::Type, Entry, 600, Actions, &Course,
			&Beyond);
		CHECK(First == Run("Round/COR/3_Elrit.orb", "MAPSTAGE13", 2, FManticore::Type, Entry, 600, Again));
		// It went on choosing among its own moves; it was beyond the view for a while (walking in), he never.
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) { return ManticoreAction::Bite <= Number; }) > 2);
		CHECK(0 < Beyond[0]);
		CHECK(Beyond[1] == 0);
		if (Actions.contains(ManticoreAction::JumpPress))
		{
			CHECK(Ends(Course, ManticoreAction::JumpPress));
		}
	}
	{
		// Cornelius in Nebulapolis, his second chapter: a berserker alone, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/2_Nebulapolis.orb", "MAPSTAGE11", 4, FBerserker::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/COR/2_Nebulapolis.orb", "MAPSTAGE11", 4, FBerserker::Type, Entry, 600, Again));
		// It went on choosing among its own moves.
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) { return BerserkerAction::GuardedMove <= Number; }) > 2);
	}
	{
		// Cornelius in Winterhorn, his fourth chapter: a bugbear alone, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/4_Winterhorn.orb", "MAPSTAGE27", 3, FBugbear::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/COR/4_Winterhorn.orb", "MAPSTAGE27", 3, FBugbear::Type, Entry, 600, Again));
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) { return BugbearAction::Dive <= Number; }) > 2);
	}
	{
		// Cornelius in Endelphia, his first chapter: a wraith alone, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/1_Endelphia.orb", "MAPSTAGE09", 7, FWraith::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/COR/1_Endelphia.orb", "MAPSTAGE09", 7, FWraith::Type, Entry, 600, Again));
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) { return WraithAction::Dive <= Number; }) > 2);
	}
	{
		// Cornelius in Elrit, his third chapter: an alraune alone, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/3_Elrit.orb", "MAPSTAGE29", 2, FAlraune::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/COR/3_Elrit.orb", "MAPSTAGE29", 2, FAlraune::Type, Entry, 600, Again));
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) { return AlrauneAction::Swipe <= Number; }) > 2);
	}
	{
		// Cornelius in Winterhorn, his fourth chapter: a frost giant among troll kids, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/4_Winterhorn.orb", "MAPSTAGE34", 3, FFrostGiant::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/COR/4_Winterhorn.orb", "MAPSTAGE34", 3, FFrostGiant::Type, Entry, 600, Again));
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) { return FrostGiantAction::Swing <= Number; }) > 1);
	}
	{
		// Cornelius in Volkenon, his sixth chapter: a vulcan alone, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/6_Volkenon.orb", "MAPSTAGE14", 5, FVulcan::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/COR/6_Volkenon.orb", "MAPSTAGE14", 5, FVulcan::Type, Entry, 600, Again));
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) { return VulcanAction::Slash <= Number; }) > 1);
	}
	{
		// Cornelius in Volkenon, his sixth chapter: two phoenix riders, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/6_Volkenon.orb", "MAPSTAGE12", 5, FPhoenixRider::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/COR/6_Volkenon.orb", "MAPSTAGE12", 5, FPhoenixRider::Type, Entry, 600, Again));
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) { return PhoenixRiderAction::TakeWing <= Number; }) > 1);
	}
	{
		// Cornelius in Nebulapolis, his second chapter: gyro dwarves, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/2_Nebulapolis.orb", "MAPSTAGE19", 4, FGyroDwarf::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/COR/2_Nebulapolis.orb", "MAPSTAGE19", 4, FGyroDwarf::Type, Entry, 600, Again));
		CHECK(Actions.contains(GyroDwarfAction::Cannon));
	}
	{
		// Cornelius in Nebulapolis: a battleship, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/2_Nebulapolis.orb", "MAPSTAGE05", 4, FBattleship::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/COR/2_Nebulapolis.orb", "MAPSTAGE05", 4, FBattleship::Type, Entry, 600, Again));
		CHECK(Actions.contains(BattleshipAction::SendDwarves));
	}
	{
		// Cornelius in Titania, his seventh chapter: a King Ooze, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/7_Titania.orb", "MAPSTAGE19", 8, FKingOoze::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/COR/7_Titania.orb", "MAPSTAGE19", 8, FKingOoze::Type, Entry, 600, Again));
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) { return KingOozeAction::Leap <= Number; }) > 1);
	}
	{
		// Cornelius in Endelphia, his first chapter: the boltergeist, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/1_Endelphia.orb", "MAPSTAGE18", 7, FBoltergeist::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/COR/1_Endelphia.orb", "MAPSTAGE18", 7, FBoltergeist::Type, Entry, 600, Again));
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) { return BoltergeistAction::UpperTentacle <= Number; })
			> 1);
	}
	{
		// Velvet's Ringford, her second chapter: a giant myconid and a floating one, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/VEL/2_Ringford.orb", "MAPSTAGE26", 6, FMyconid::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/VEL/2_Ringford.orb", "MAPSTAGE26", 6, FMyconid::Type, Entry, 600, Again));
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) { return MyconidAction::Change <= Number; }) > 1);
	}
	{
		// Cornelius's Elrit, his third chapter: Velvet fought, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/3_Elrit.orb", "MAPSTAGE44", 2, FVelvetEnemy::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/COR/3_Elrit.orb", "MAPSTAGE44", 2, FVelvetEnemy::Type, Entry, 600, Again));
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) {
			return VelvetEnemyAction::ChainJump <= Number && Number <= VelvetEnemyAction::GroundChain;
		}) > 1);
	}
	{
		// Cornelius's Valentine, his fifth chapter: Mercedes fought, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/5_Valentine.orb", "MAPSTAGE01", 1, FMercedesEnemy::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/COR/5_Valentine.orb", "MAPSTAGE01", 1, FMercedesEnemy::Type, Entry, 600, Again));
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) {
			return MercedesEnemyAction::Bolts <= Number && Number <= MercedesEnemyAction::BigGrenade;
		}) > 1);
	}
	{
		// Gwendolyn's Valentine, her first chapter: Belial fought, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/GWE/1_Valentine.orb", "MAPSTAGE01", 1, FBelial::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/GWE/1_Valentine.orb", "MAPSTAGE01", 1, FBelial::Type, Entry, 600, Again));
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) {
			return BelialAction::SideBite <= Number && Number <= BelialAction::Spew;
		}) > 1);
	}
	{
		// Cornelius's Winterhorn, his fourth chapter: Wagner fought, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/COR/4_Winterhorn.orb", "MAPSTAGE11", 3, FWagner::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/COR/4_Winterhorn.orb", "MAPSTAGE11", 3, FWagner::Type, Entry, 600, Again));
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) {
			return WagnerAction::TakeOff <= Number && Number <= WagnerAction::TornadoRow;
		}) > 1);
	}
	const auto MageMoves = [](const std::set<uint16>& Actions)
	{
		return std::ranges::count_if(Actions, [](uint16 Number) {
			return MageAction::Teleport <= Number && Number <= MageAction::LastSpell;
		});
	};
	{
		// Oswald's Titania, his sixth chapter: Skulldy fought beside a bugbear, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/OSW/6_Titania.orb", "MAPSTAGE02", 8, FSkulldy::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/OSW/6_Titania.orb", "MAPSTAGE02", 8, FSkulldy::Type, Entry, 600, Again));
		CHECK(MageMoves(Actions) > 1);
	}
	{
		// Mercedes's Titania, her fourth chapter: Valdo fought beside an axe knight, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/MER/4_Titania.orb", "MAPSTAGE02", 8, FSkulldy::ValdoType, Entry, 600, Actions);
		CHECK(First == Run("Round/MER/4_Titania.orb", "MAPSTAGE02", 8, FSkulldy::ValdoType, Entry, 600, Again));
		CHECK(MageMoves(Actions) > 1);
	}
	{
		// Oswald's Volkenon, his seventh chapter: Onyx fought under the stage's stalactites, he walking in. His jump
		// press rises through them and comes down again.
		std::set<uint16> Actions, Again;
		std::vector<uint16> Course;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/OSW/7_Volkenon.orb", "MAPSTAGE17", 5, FOnyx::Type, Entry, 600, Actions, &Course);
		CHECK(First == Run("Round/OSW/7_Volkenon.orb", "MAPSTAGE17", 5, FOnyx::Type, Entry, 600, Again));
		const auto Press = std::ranges::find(Course, OnyxAction::JumpPress);
		REQUIRE(Press != Course.end());
		CHECK(std::next(Press) != Course.end());
	}
	{
		// Mercedes's Ringford, her second chapter: Oswald fought as the round's boss, he walking in.
		std::set<uint16> Actions, Again;
		const std::array<float, 2> Entry{300.0f, 0.0f};
		const auto First = Run("Round/MER/2_Ringford.orb", "MAPSTAGE04", 6, FOswaldEnemy::Type, Entry, 600, Actions);
		CHECK(First == Run("Round/MER/2_Ringford.orb", "MAPSTAGE04", 6, FOswaldEnemy::Type, Entry, 600, Again));
		CHECK(std::ranges::count_if(Actions, [](uint16 Number) {
			return OswaldEnemyAction::Appeal <= Number && Number <= OswaldEnemyAction::ThreeKnives;
		}) > 1);
		// His call begins at full health: his elf soldiers come in from the view's edges at once, on his own stage as on
		// a lane.
		FStageRound Round;
		Round.Character = 1;
		Round.Number = 6;
		auto Scene = FRefinedStageScene::LoadMapStage(*Files, Platform, "Round/MER/2_Ringford.orb", "MAPSTAGE04", Round);
		REQUIRE(Scene);
		const float Left = (*Scene)->Layout().Bounds.Left;
		REQUIRE_FALSE((*Scene)->AddPlayer(*Files, Platform, 1, Left + Entry[0], Entry[1], 1.0f));
		Tests::TellEveryTip(*(*Scene)->Player());
		int32 Elves = 0;
		for (int Tick = 0; Tick < 120 && Elves == 0; ++Tick)
		{
			(*Scene)->Tick({}, FLogicalInputs::FHeld{});
			const auto& Bodies = (*Scene)->Objects()->Objects().Objects();
			Elves = static_cast<int32>(std::ranges::count_if(Bodies, [](const FRefinedObject* Body) {
				return Body->ObjectType == FElfKnight::Type || Body->ObjectType == FElfHunter::Type
					|| Body->ObjectType == FElfCaster::Type;
			}));
		}
		CHECK(0 < Elves);
	}
}

TEST_CASE("A body across a looping stage's seam is drawn at its copy nearer the camera", "[Games][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	// Oswald's Volkenon, his seventh chapter: Onyx's stage loops. Cornelius walks left to the seam and stands by it.
	// Whenever Onyx, who starts and lands about the stage's ends, is in view by his own measure (its contact bits 12 to 15
	// clear), nothing of his is drawn at the copy most of a lap from the camera (a fist off the screen may lie a little
	// past half a lap, the middle of its extent within it), and his blows (those that stop Cornelius a moment, not the
	// stage's heat) reach Cornelius from across the seam as from this side.
	constexpr uint32 OutOfView = 0xF000u;
	FStageRound Round;
	Round.Character = 1;
	Round.Number = 5;
	auto Scene = FRefinedStageScene::LoadMapStage(*Files, EPlatform::PlayStation4, "Round/OSW/7_Volkenon.orb",
		"MAPSTAGE17", Round);
	REQUIRE(Scene);
	const FStageCameraLayout& Layout = (*Scene)->Layout();
	REQUIRE(Layout.Loop);
	REQUIRE_FALSE((*Scene)->AddPlayer(*Files, EPlatform::PlayStation4, 1, Layout.Bounds.Left + 300.0f, 0.0f, 1.0f));
	Tests::TellEveryTip(*(*Scene)->Player());
	const FStageEncounter* Arrangement = (*Scene)->Objects()->Arrangement();
	REQUIRE(Arrangement != nullptr);
	FRefinedPlayer* Player = (*Scene)->Player();
	REQUIRE(Player != nullptr);
	const int32 Whole = Player->HitPoints;
	const float Half = Layout.StageWidth * 0.5f;
	FLogicalInputs::FHeld Left;
	Left.set(static_cast<std::size_t>(ELogicalInput::Left));
	int32 Across = 0, Drawn = 0, Far = 0, StruckAcross = 0;
	for (int Tick = 0; Tick < 2400; ++Tick)
	{
		const float Standing = Player->Body.Motion.Position[0];
		const bool bWalks = Layout.Bounds.Left + 60.0f < Standing && Standing < Half;
		const FDisplayFrame Frame = (*Scene)->Tick({}, bWalks ? Left : FLogicalInputs::FHeld{});
		const bool bStruck = Player->HitPoints < Whole && 0 < Player->StopTimer;
		Player->HitPoints = Whole;
		const float Camera = (*Scene)->Objects()->Objects().Camera().Pose().X;
		for (const auto& Made : Arrangement->Issued())
		{
			if (Made->ObjectType != FOnyx::Type)
			{
				continue;
			}
			if ((Made->Body.Motion.ContactFlags & OutOfView) != 0)
			{
				continue;
			}
			const float X = Made->Body.Motion.Position[0];
			const bool bAcross = Half < std::fabs(X - Camera);
			StruckAcross += bStruck && Half < std::fabs(X - Player->Body.Motion.Position[0]) ? 1 : 0;
			for (const FDisplayView& View : Frame.Views())
			{
				for (const FDisplayItem& Item : View.Items)
				{
					const auto* Sprite = std::get_if<FSpriteDrawItem>(&Item);
					if (Sprite == nullptr || Sprite->Animation != Made->Sprite().Set)
					{
						continue;
					}
					++Drawn;
					Across += bAcross ? 1 : 0;
					Far += Half * 1.5f < std::fabs(Sprite->World.Rows[3][0] - Camera) ? 1 : 0;
				}
			}
		}
	}
	INFO("drawn " << Drawn << ", across the seam " << Across << ", far " << Far << ", struck across " << StruckAcross);
	CHECK(0 < Across);
	CHECK(Far == 0);
	CHECK(0 < StruckAcross);
}
