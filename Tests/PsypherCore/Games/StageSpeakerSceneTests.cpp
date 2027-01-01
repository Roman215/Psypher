#include "Games/RefinedStageScene.h"
#include "Games/RefinedStageTalk.h"
#include "Simulation/Npcs/SceneSwitch.h"
#include "Support/InterfaceTexts.h"
#include "Support/RoundWalk.h"

#include <array>
#include <cmath>
#include <set>

using namespace Psypher;

namespace
{
	/** What a frame draws in the speakers' view. */
	struct FSpeechDraws
	{
		std::size_t Sprites = 0, Shapes = 0, Letters = 0;
		bool bPictured = true;
		/** The colours its letters and their shadows are drawn in. */
		std::set<std::array<uint8, 4>> Inks;
	};

	FSpeechDraws SpeechDraws(const Presentation::FDisplayFrame& Frame, const FScenePictures& Pictures)
	{
		using namespace Presentation;
		FSpeechDraws Found;
		for (const FDisplayItem& Item : Frame.Views()[FNpcIndicatorFrame::View].Items)
		{
			Found.Sprites += std::holds_alternative<FSpriteDrawItem>(Item) ? 1 : 0;
			Found.Shapes += std::holds_alternative<FShapeDrawItem>(Item) ? 1 : 0;
			if (const auto* Text = std::get_if<FTextDrawItem>(&Item))
			{
				Found.Letters += Text->Glyphs.size();
				Found.Inks.insert(Text->Colour);
				Found.bPictured = Found.bPictured && Text->Picture && *Text->Picture < Pictures.Sets.size();
			}
		}
		return Found;
	}

	FRefinedNpc* Speaker(const FRefinedStageScene& Scene, std::string_view Name)
	{
		for (const auto& Made : Scene.Objects()->Arrangement()->Issued())
		{
			if (FRefinedNpc* Npc = Made->AsNpc(); Npc != nullptr && Npc->SceneName() == Name)
			{
				return Npc;
			}
		}
		return nullptr;
	}
}

TEST_CASE("A round's map stage stands its speaker up, marks it as she comes near and plays their talk in balloons",
	"[Games][Npc][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Platform = ReleasePlatform(Release);
	// Gwendolyn in Valentine, her first chapter: the stage of the brigand by the way in.
	const auto Enter = [&](std::optional<float> X) {
		auto Scene = FRefinedStageScene::LoadMapStage(*Files, Platform, "Round/GWE/1_Valentine.orb", "MAPSTAGE19", {});
		REQUIRE(Scene);
		const FStageCameraBounds& Bounds = (*Scene)->Layout().Bounds;
		REQUIRE_FALSE((*Scene)->AddPlayer(*Files, Platform, 0, X.value_or(Bounds.Left + 300.0f), Bounds.Bottom, 1.0f));
		return std::move(*Scene);
	};
	float Place = 0.0f;
	{
		const auto Scene = Enter(std::nullopt);
		const FRefinedNpc* Placed = Speaker(*Scene, "brigand");
		REQUIRE(Placed != nullptr);
		Place = Placed->Body.Motion.Position[0];
	}
	const auto Scene = Enter(Place - 120.0f);
	FRefinedNpc* Brigand = Speaker(*Scene, "brigand");
	REQUIRE(Brigand != nullptr);
	const FRefinedPlayer& Player = *Scene->Player();
	const Presentation::FStageConversations* Talks = Scene->Objects()->Conversations();
	REQUIRE(Talks != nullptr);
	FLogicalInputs::FHeld Talk;
	Talk.set(static_cast<std::size_t>(ELogicalInput::Interact));
	Talk.set(static_cast<std::size_t>(ELogicalInput::Talk));

	// In reach, not spoken to: the mark comes up over the speaker, and nothing more.
	FSpeechDraws Marked;
	for (int Tick = 0; Tick < 30; ++Tick)
	{
		Marked = SpeechDraws(Scene->Tick({}), Scene->Pictures());
	}
	CHECK(Brigand->Action() == ObjectAction::Idle);
	CHECK(0 < Marked.Sprites);
	CHECK(Marked.Letters == 0);
	// She is drawn before a speaker she stands at.
	CHECK(Brigand->SortKey() < Player.SortKey());

	// Spoken to: both in the scene, its lines in balloons, one after another, until its page has ended.
	Scene->Tick({}, Talk);
	CHECK(Brigand->Action() == NpcAction::Opening);
	std::size_t Balloons = 0, Letters = 0, Shapes = 0;
	std::set<std::array<uint8, 4>> Inks;
	bool bBothInScene = false, bPictured = true, bOpen = false;
	int Ticks = 0;
	for (; Ticks < 4000 && (Ticks < 30 || Player.Action() != ObjectAction::Idle); ++Ticks)
	{
		const FSpeechDraws Draws = SpeechDraws(Scene->Tick({}), Scene->Pictures());
		const bool bShown = !Talks->OpenBalloons().empty();
		Balloons += bShown && !bOpen ? 1 : 0;
		bOpen = bShown;
		Letters = std::max(Letters, Draws.Letters);
		Shapes = std::max(Shapes, Draws.Shapes);
		Inks.insert(Draws.Inks.begin(), Draws.Inks.end());
		bPictured = bPictured && Draws.bPictured;
		bBothInScene = bBothInScene || (Player.Action() == PlayerAction::InScene && Brigand->Action() == NpcAction::InScene);
	}
	CHECK(bBothInScene);
	CHECK(1 < Balloons);
	CHECK(10 < Letters);
	CHECK(0 < Shapes);
	CHECK(bPictured);
	// The talk's two kinds of balloon, each with light letters over a dark shadow: the first colours the settings offer.
	CHECK(Inks == std::set<std::array<uint8, 4>>{{6, 6, 8, 255}, {8, 8, 16, 255}, {205, 205, 233, 255}, {222, 226, 236, 255}});
	CHECK(Ticks < 4000);
	CHECK(Talks->OpenBalloons().empty());
	// The speaker, stepped before her, lets go of the scene once it finds her standing again.
	Scene->Tick({});
	CHECK_FALSE(Talks->HoldsScene(*Brigand));

	// A stage left in the middle of a talk takes it down with it.
	auto Left = Enter(Place - 120.0f);
	Left->Tick({}, Talk);
	for (int Tick = 0; Tick < 90; ++Tick)
	{
		Left->Tick({});
	}
	CHECK(Speaker(*Left, "brigand")->Action() == NpcAction::InScene);
	Left.reset();
}

TEST_CASE("A stage's residents talk between themselves as she passes, and for her once she asks to listen",
	"[Games][Npc][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	auto Files = FGameFiles::Open(Found, ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Platform = ReleasePlatform(Release);
	const auto Enter = [&](const char* Round, const char* Stage, float X) {
		auto Scene = FRefinedStageScene::LoadMapStage(*Files, Platform, Round, Stage, {});
		REQUIRE(Scene);
		REQUIRE_FALSE((*Scene)->AddPlayer(*Files, Platform, 0, X, (*Scene)->Layout().Bounds.Bottom, 1.0f));
		return std::move(*Scene);
	};
	const auto Chatter = [](const FRefinedStageScene& Scene, std::string_view Name) {
		const FRefinedNpc* Placed = Speaker(Scene, Name);
		REQUIRE(Placed != nullptr);
		REQUIRE(Placed->AsSwitch() != nullptr);
		return Placed->AsSwitch();
	};

	SECTION("as she passes")
	{
		const auto Scene = Enter("Round/GWE/1_Valentine.orb", "MAPSTAGE19", 2200.0f);
		const FSceneSwitch& Dwarfs = *Chatter(*Scene, "switch");
		const FRefinedPlayer& Player = *Scene->Player();
		const Presentation::FStageConversations& Talks = *Scene->Objects()->Conversations();

		// From afar, only the mark over where they stand.
		for (int Tick = 0; Tick < 30; ++Tick)
		{
			Scene->Tick({});
		}
		CHECK(0 < SpeechDraws(Scene->Tick({}), Scene->Pictures()).Sprites);
		CHECK_FALSE(Talks.ScenePlays(Dwarfs));

		// She walks past: they talk on as she goes, and she is never held.
		FLogicalInputs::FHeld Right;
		Right.set(static_cast<std::size_t>(ELogicalInput::Right));
		std::size_t Balloons = 0;
		bool bOpen = false, bHeld = false, bPlayed = false;
		int Ticks = 0;
		for (; Ticks < 3000 && (!bPlayed || Talks.ScenePlays(Dwarfs)); ++Ticks)
		{
			const bool bWalks = !bPlayed || std::abs(Player.Body.Motion.Position[0] - 2600.0f) < 60.0f;
			Scene->Tick({}, bWalks ? Right : FLogicalInputs::FHeld{});
			const bool bShown = !Talks.OpenBalloons().empty();
			Balloons += bShown && !bOpen ? 1 : 0;
			bOpen = bShown;
			bPlayed = bPlayed || Talks.ScenePlays(Dwarfs);
			bHeld = bHeld || Player.InScene();
		}
		CHECK(bPlayed);
		CHECK(Ticks < 3000);
		CHECK(1 < Balloons);
		CHECK_FALSE(bHeld);
		// She is still there: they say it once.
		for (int Tick = 0; Tick < 60; ++Tick)
		{
			Scene->Tick({});
		}
		CHECK_FALSE(Talks.ScenePlays(Dwarfs));
	}

	SECTION("once she asks")
	{
		const auto Scene = Enter("Round/GWE/2_Elrit.orb", "MAPSTAGE17", 330.0f);
		const FSceneSwitch& Dwarfs = *Chatter(*Scene, "dramaSwitch");
		const FRefinedPlayer& Player = *Scene->Player();
		const Presentation::FStageConversations& Talks = *Scene->Objects()->Conversations();
		for (int Tick = 0; Tick < 30; ++Tick)
		{
			Scene->Tick({});
		}
		// The two who would speak are marked, the spot itself not.
		CHECK(0.0f < Speaker(*Scene, "dwarfA")->Mark.Opacity);
		CHECK(0.0f < Speaker(*Scene, "dwarfB")->Mark.Opacity);
		CHECK(Dwarfs.Mark.Opacity == 0.0f);
		CHECK_FALSE(Talks.ScenePlays(Dwarfs));

		FLogicalInputs::FHeld Talk;
		Talk.set(static_cast<std::size_t>(ELogicalInput::Interact));
		Talk.set(static_cast<std::size_t>(ELogicalInput::Talk));
		Scene->Tick({}, Talk);
		bool bPlayed = false;
		int Ticks = 0;
		for (; Ticks < 4000 && (Ticks < 30 || Player.Action() != ObjectAction::Idle); ++Ticks)
		{
			Scene->Tick({});
			bPlayed = bPlayed || (Talks.ScenePlays(Dwarfs) && Player.Action() == PlayerAction::InScene);
		}
		CHECK(bPlayed);
		CHECK(Ticks < 4000);
		CHECK_FALSE(Talks.ScenePlays(Dwarfs));
	}
}

TEST_CASE("Her own lines stand by her in a talk, as the speaker's by the speaker", "[Games][Npc][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	// Oswald at his home in Elrit's forest, where Mercedes waits: she has the first word, he the other three.
	constexpr int32 Elrit = 2;
	Tests::FRoundWalk Walk = Tests::FRoundWalk::Begun(Found, PlayerCharacter::Oswald, Elrit, "MAPSTAGE03");
	const FRefinedNpc* Mercedes = Speaker(*Walk.Scene, "mercedes");
	REQUIRE(Mercedes != nullptr);
	const std::array<float, 2> Place = Mercedes->Body.Motion.Position;
	Walk.Player().ComeOut({Place[0] - 100.0f, Place[1]}, 1.0f, false);
	Walk.Run(40);
	Walk.Run(1, {ELogicalInput::Interact, ELogicalInput::Talk});
	REQUIRE(Mercedes->Action() == NpcAction::Opening);

	const Presentation::FStageConversations& Talks = *Walk.Scene->Objects()->Conversations();
	std::vector<std::string> Said;
	std::size_t Open = 0;
	for (int32 Frames = 0; Frames < 2000 && (Frames < 30 || Walk.Player().Action() != ObjectAction::Idle); ++Frames)
	{
		Walk.Run(1);
		const std::span<const Presentation::FSceneBalloonTask> Balloons = Talks.OpenBalloons();
		if (Open < Balloons.size())
		{
			Said.push_back(Balloons.back().Speaker);
		}
		Open = Balloons.size();
		if (Balloons.size() != 1 || !Balloons.front().Ready)
		{
			continue;
		}
		const bool bHers = Balloons.front().Speaker == "mercedes";
		const std::array<float, 2> From = bHers ? Mercedes->Body.Motion.Position : Walk.Player().Body.Motion.Position;
		for (const Presentation::FTextDrawItem& Line : Tests::TextsOf(Walk.Frame, Presentation::FNpcIndicatorFrame::View))
		{
			INFO(Balloons.front().Speaker << " at " << Frames);
			CHECK(std::abs(Line.World.Rows[3][0] - From[0]) < 200.0f);
			CHECK(Line.World.Rows[3][1] < From[1]);
		}
	}
	CHECK(Said == std::vector<std::string>{"mercedes", "player", "player", "player"});
	CHECK(Walk.Player().Action() == ObjectAction::Idle);
}

TEST_CASE("Meril holds up each coin her talk names, in her hand while her pose holds one", "[Games][Npc][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	// Cornelius in Valentine, where Meril stands by the way.
	constexpr int32 Valentine = 1;
	Tests::FRoundWalk Walk = Tests::FRoundWalk::Begun(Found, PlayerCharacter::Cornelius, Valentine, "MAPSTAGE19");
	FRefinedNpc* Meril = nullptr;
	for (const auto& Made : Walk.Scene->Objects()->Arrangement()->Issued())
	{
		FRefinedNpc* Npc = Made->AsNpc();
		Meril = Meril == nullptr && Npc != nullptr && Npc->ShowsCoins() ? Npc : Meril;
	}
	REQUIRE(Meril != nullptr);
	const std::array<float, 2> Place = Meril->Body.Motion.Position;
	Walk.Player().ComeOut({Place[0] - 100.0f, Place[1]}, 1.0f, false);
	Walk.Run(40);
	CHECK(Meril->CarriedSprite() == nullptr);
	Walk.Run(1, {ELogicalInput::Interact, ELogicalInput::Talk});
	REQUIRE(Meril->Action() == NpcAction::Opening);

	// The frame each coin is first in her hand, and every frame it is: at her hand's box, over her body in its view.
	std::vector<std::pair<int32, int32>> Shown;
	bool bAtHand = true;
	int32 Frames = 0;
	for (; Frames < 4000 && (Frames < 30 || Walk.Player().Action() != ObjectAction::Idle); ++Frames)
	{
		Walk.Run(1);
		const Simulation::FSprite* Coin = Meril->CarriedSprite();
		if (Coin == nullptr)
		{
			continue;
		}
		if (Shown.empty() || Shown.back().second != Coin->Animation)
		{
			Shown.emplace_back(Frames, Coin->Animation);
		}
		const std::optional<std::array<float, 2>> Hand = Meril->BoxCorner(16, 0);
		bAtHand = bAtHand && Hand && Coin->Matrix.Rows[3][0] == (*Hand)[0] && Coin->Matrix.Rows[3][1] == (*Hand)[1]
			&& Coin->DisplayList == Meril->Sprite().DisplayList && Coin->Priority == Meril->Sprite().Priority + 1;
	}
	CHECK(Frames < 4000);
	CHECK(bAtHand);
	std::string Told;
	for (const auto& [Frame, Animation] : Shown) { Told += std::to_string(Frame) + ":" + std::to_string(Animation) + " "; }
	INFO(Told);
	// The scene's three coins, the first, the second and the third, as the original's draws them.
	REQUIRE(Shown.size() == 3);
	CHECK(Shown[0].second == 713);
	CHECK(Shown[1].second == 716);
	CHECK(Shown[2].second == 719);
	CHECK(Shown[1].first - Shown[0].first == 742 - 533);
	CHECK(Shown[2].first - Shown[1].first == 1217 - 742);
	CHECK(Meril->CarriedSprite() == nullptr);
}

TEST_CASE("With cross to take it begins a talk, and is no jump there nor as it ends it", "[Games][Npc][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	constexpr int32 Elrit = 2;
	Tests::FRoundWalk Walk = Tests::FRoundWalk::Begun(Found, PlayerCharacter::Oswald, Elrit, "MAPSTAGE03");
	Walk.Scene->Objects()->Settings().Options.Port.CrossTakes = true;
	const FRefinedNpc* Mercedes = Speaker(*Walk.Scene, "mercedes");
	REQUIRE(Mercedes != nullptr);
	const std::array<float, 2> Place = Mercedes->Body.Motion.Position;
	const auto Hold = [&Walk](std::optional<EPadButton> Button, int32 Frames)
	{
		FPadState Pad;
		if (Button)
		{
			Pad.Hold(*Button);
		}
		Walk.Play(Frames, Pad);
	};
	const auto Jumps = [&]
	{
		Walk.Player().ComeOut({Place[0] - 700.0f, Place[1]}, 1.0f, false);
		Hold(std::nullopt, 40);
		const float From = Walk.Player().Body.Motion.Position[1];
		float Highest = From;
		for (int32 Frame = 0; Frame < 30; ++Frame)
		{
			Hold(EPadButton::Cross, 1);
			Highest = std::min(Highest, Walk.Player().Body.Motion.Position[1]);
		}
		return Highest < From;
	};
	CHECK(Jumps());
	Walk.Player().ComeOut({Place[0] - 100.0f, Place[1]}, 1.0f, false);
	Hold(std::nullopt, 40);
	const float Floor = Walk.Player().Body.Motion.Position[1];
	Hold(EPadButton::Circle, 1);
	Hold(std::nullopt, 5);
	CHECK(Mercedes->Action() != NpcAction::Opening);
	Hold(EPadButton::Cross, 1);
	REQUIRE(Mercedes->Action() == NpcAction::Opening);
	const Presentation::FStageConversations& Talks = *Walk.Scene->Objects()->Conversations();
	// Cross pressed again and again, until she has her own way again.
	const auto IsFree = [&] { return Talks.OpenBalloons().empty() && !Walk.Player().InScene() && Walk.Player().Action() == ObjectAction::Idle; };
	bool bFree = false;
	for (int32 Frame = 0; Frame < 3000 && !bFree; ++Frame)
	{
		Hold(Frame % 8 < 4 ? std::optional(EPadButton::Cross) : std::nullopt, 1);
		CHECK(Walk.Player().Body.Motion.Position[1] == Floor);
		bFree = 60 < Frame && IsFree();
	}
	REQUIRE(bFree);
	for (int32 Frame = 0; Frame < 30; ++Frame)
	{
		Hold(EPadButton::Cross, 1);
		CHECK(Walk.Player().Body.Motion.Position[1] == Floor);
	}
	// The press that ended it is held on: it stays no jump. Let go and pressed again where nobody is to speak to, it is.
	Hold(std::nullopt, 10);
	CHECK(IsFree());
	CAPTURE(Walk.Player().Action());
	CHECK(Jumps());
}
