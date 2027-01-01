#include "Simulation/Shots/RefinedShot.h"
#include "Support/RoundWalk.h"
#include "Support/StagePlay.h"

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	constexpr int32 Volkenon = 5, PictureView = 49;

	/** A stage of the story whose player is in her plain form. */
	struct FPlainStage
	{
		int32 Character, Number;
		const char* Label;
		int32 Form;
	};
	constexpr FPlainStage PlainStages[] = {
		{PlayerCharacter::Gwendolyn, 4, "MAPSTAGE12", PlayerCharacter::GwendolynInDress},
		{PlayerCharacter::Gwendolyn, Volkenon, "MAPSTAGE00", PlayerCharacter::GwendolynInDress},
		{PlayerCharacter::Gwendolyn, 6, "MAPSTAGE13", PlayerCharacter::GwendolynInDress},
		{PlayerCharacter::Gwendolyn, 7, "MAPSTAGE14", PlayerCharacter::GwendolynInDress},
		{PlayerCharacter::Cornelius, 4, "MAPSTAGE12", PlayerCharacter::CorneliusUnarmed},
		{PlayerCharacter::Velvet, 2, "MAPSTAGE17", PlayerCharacter::VelvetUnarmed},
	};

	/** The sprites in the picture's upper left corner, where her gauge stands. */
	std::size_t InHerCorner(const FPlay& Play)
	{
		return static_cast<std::size_t>(std::ranges::count_if(Play.Frame.Views()[PictureView].Items, [](const auto& Item)
		{
			const auto* Sprite = std::get_if<Presentation::FSpriteDrawItem>(&Item);
			return Sprite != nullptr && Sprite->World.Rows[3][0] < -200.0f && Sprite->World.Rows[3][1] < -140.0f;
		}));
	}
}

TEST_CASE("Six stages of the story have her in her plain form, who walks and crouches and does no more", "[Games][GameData]")
{
	using enum ELogicalInput;
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	for (const FPlainStage& Stage : PlainStages)
	{
		INFO(RoundFile(Stage.Character, Stage.Number) << " " << Stage.Label);
		FRoundWalk Walk = FRoundWalk::Begun(Found, Stage.Character, Stage.Number, Stage.Label);
		const FRefinedPlayer& Player = Walk.Player();
		CHECK(Player.Variant == Stage.Form);
		CHECK(Player.Character == Stage.Character);
		CHECK(Player.InPlainForm());
		CHECK(Player.InDress() == (Stage.Character == PlayerCharacter::Gwendolyn));
		REQUIRE(Walk.Until([&] { return Player.Action() == PlayerAction::Idle; }, 600));
		for (const std::initializer_list<ELogicalInput>& Buttons : {std::initializer_list<ELogicalInput>{Square, Guard, Tap},
			{Cross, Jump}, {Dash, Absorb}, {DashTap}, {Triangle}, {Square, Guard, Tap, Up}})
		{
			Walk.Run(6, Buttons);
			CHECK(Player.Action() == PlayerAction::Idle);
			Walk.Run(6);
		}
		CHECK_FALSE(Player.OffersSkillMenu());
		Walk.Run(20, {Down, DownOnly});
		CHECK(Player.Action() == PlayerAction::Crouch);
		Walk.Run(40);
		const float From = Player.Body.Motion.Position[0];
		Walk.Run(30, {Right});
		CHECK(Player.Action() == PlayerAction::Walk);
		CHECK(From < Player.Body.Motion.Position[0]);
	}
}

TEST_CASE("Out of her dress and into it again she keeps all she has", "[Games][GameData]")
{
	using enum ELogicalInput;
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, Volkenon, "MAPSTAGE00");
	Walk.WinAll();
	REQUIRE(Walk.Until([&] { return Walk.Player().Action() == PlayerAction::Idle; }, 600));
	constexpr int32 PowerStone = 252, CircleSpark = 0x57, HitPoints = 40, Phozons = 17;
	REQUIRE(0 <= Walk.Player().StoreItem(PowerStone, 1));
	Walk.Player().HitPoints = HitPoints;
	Walk.Player().Stock = Phozons;
	Walk.Player().MakeEffect(EffectKind::SparkCircle, -1, {100.0f, 600.0f});
	Walk.Run(30);
	const auto HasAll = [&]
	{
		const FRefinedPlayer& Player = Walk.Player();
		CHECK(Walk.Objects().Player() == &Player);
		CHECK(std::ranges::count_if(Walk.Objects().Objects(), &FRefinedObject::IsPlayer) == 1);
		CHECK(Player.HitPoints == HitPoints);
		CHECK(Player.Stock == Phozons);
		CHECK(Player.Inventory.CountItem(PowerStone) == 1);
		// The sparks about her are made anew with her, none left without an owner.
		Walk.Run(30);
		std::size_t Hers = 0;
		for (const FRefinedObject* Object : Walk.Objects().Objects())
		{
			const FRefinedShot* Shot = Object->AsShot();
			if (Shot != nullptr && Shot->Kind() == CircleSpark)
			{
				CHECK(Shot->Owner() == &Player);
				++Hers;
			}
		}
		CHECK(Hers == 3);
	};
	HasAll();

	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL00")));
	CHECK(Walk.Label() == "MAPSTAGE03");
	CHECK(Walk.Player().Variant == PlayerCharacter::Gwendolyn);
	HasAll();
	REQUIRE(Walk.Until([&] { return Walk.Player().Action() == PlayerAction::Idle; }, 600));
	CHECK(Walk.Until([&] { return Walk.Player().Action() == PlayerAction::GroundAttack; }, 10, {Square, Guard, Tap}));
	Walk.Run(120);

	REQUIRE(Walk.GoOut(Walk.Exit("PORTAL01")));
	CHECK(Walk.Label() == "MAPSTAGE00");
	CHECK(Walk.Player().Variant == PlayerCharacter::GwendolynInDress);
	HasAll();
}

TEST_CASE("In her dress alone her gauge and her purse are put away", "[Games][Interface][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	struct FCase
	{
		const char *File, *Label;
		int32 Character, Number;
		bool bAway;
	};
	const FCase Case = GENERATE(FCase{"Round/GWE/5_Volkenon.orb", "MAPSTAGE00", PlayerCharacter::Gwendolyn, Volkenon, true},
		FCase{"Round/GWE/2_Elrit.orb", "MAPSTAGE00", PlayerCharacter::Gwendolyn, 2, false},
		FCase{"Round/COR/2_Nebulapolis.orb", "MAPSTAGE12", PlayerCharacter::Cornelius, 4, false});
	FStageRound Round;
	Round.Character = Case.Character;
	Round.Number = Case.Number;
	FPlay Play = FPlay::On(Found, EReleaseId::PlayStation4Europe, Case.File, Case.Label, Round);
	Play.Run(60);
	Play.Player().Inventory.Gold = 12345;
	Play.Player().HitPoints -= 1;
	Play.Run(60);
	INFO(Case.File);
	CHECK((InHerCorner(Play) == 0) == Case.bAway);
	CHECK((Play.Shown(PictureView, "12345G", EGameFont::C) == 0) == Case.bAway);
}
