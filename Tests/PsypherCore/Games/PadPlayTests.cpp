#include "Simulation/Player/PadState.h"
#include "Simulation/Player/Skills.h"
#include "Support/RoundWalk.h"

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	/** A stage of the first round's, her first skill of the ground on its button alone, and the menus' buttons as given. */
	FRoundWalk WithSkill(const FFoundRelease& Found, bool bCrossTakes, EFixesPreset Fixes)
	{
		FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1);
		FPortOptions& Port = Walk.Scene->Objects()->Settings().Options.Port;
		Port.CrossTakes = bCrossTakes;
		Port.Fixes = Fixes;
		FRefinedPlayer& Player = Walk.Player();
		constexpr int32 CycloneSkills = 24;
		for (int32 Skill = 1; Skill < CycloneSkills; ++Skill)
		{
			const FSkillRecord* Record = Skills::LevelRecord(Skill, 1);
			if (Record != nullptr && !Record->bPassive && !Record->bAirOnly && Record->PhozonCost <= 0)
			{
				Player.Progress.Acquired.Indexed[static_cast<std::size_t>(Skill)] = 1;
				Player.Progress.Shortcuts[PlayerCharacter::Gwendolyn][0] = {Skill,
					static_cast<int32>(ELogicalInput::FirstSkillCall), false};
				Player.RefreshSkills();
				break;
			}
		}
		Walk.Run(200);
		return Walk;
	}

	FPadState Holding(std::initializer_list<EPadButton> Buttons)
	{
		FPadState Pad;
		for (const EPadButton Button : Buttons)
		{
			Pad.Hold(Button);
		}
		return Pad;
	}

	/** What she has done over some frames of a pad's buttons held, then of none. */
	struct FDone
	{
		bool bSkill = false, bJump = false;
		bool operator==(const FDone&) const = default;
	};
	FDone Press(FRoundWalk& Walk, const FPadState& Pad, int32 Held)
	{
		constexpr int32 After = 200;
		FDone Done;
		Walk.Player().Gauge.Power = Walk.Player().Gauge.MaxPower;
		for (int32 Frame = 0; Frame < Held + After; ++Frame)
		{
			Walk.Play(1, Frame < Held ? Pad : FPadState());
			Done.bSkill |= Walk.Player().Action() == PlayerAction::Skill;
			Done.bJump |= Walk.Player().Action() == PlayerAction::Jump;
		}
		return Done;
	}
}

TEST_CASE("A pad's up and square strike upward each time she stands again", "[Simulation][Player][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 1);
	Walk.Run(200);
	FPadState Cross, Stick, Slanted;
	Cross.Hold(EPadButton::Up);
	Stick.Push(EPadAxis::LeftY, -1.0f);
	Slanted.Push(EPadAxis::LeftX, 0.45f);
	Slanted.Push(EPadAxis::LeftY, -0.85f);
	for (const FPadState& Up : {Cross, Stick, Slanted})
	{
		for (int32 Time = 0; Time < 3; ++Time)
		{
			INFO("time " << Time);
			Walk.Play(4, Up);
			FPadState Both = Up;
			Both.Hold(EPadButton::Square);
			Walk.Play(3, Both);
			CHECK(Walk.Player().Action() == PlayerAction::RisingSlash);
			Walk.Play(90, FPadState{});
			CHECK(Walk.Player().Grounded());
		}
	}
}

TEST_CASE("A stick let go moves nothing: each axis is nothing inside its stick's dead zone, and as pushed past it", "[Simulation][Player]")
{
	// A stick at rest seldom reads nothing at all: the right one moves the round's map by however little it is pushed.
	CHECK(PadStickAxis(EPadAxis::RightX, 0.05f) == 0.0f);
	CHECK(PadStickAxis(EPadAxis::RightY, -0.2f) == 0.0f);
	CHECK(PadStickAxis(EPadAxis::RightX, 0.5f) == 0.5f);
	CHECK(PadStickAxis(EPadAxis::RightY, -1.0f) == -1.0f);
	CHECK(PadStickAxis(EPadAxis::LeftX, -0.1f) == 0.0f);
	CHECK(PadStickAxis(EPadAxis::LeftY, 0.3f) == 0.3f);
}

TEST_CASE("The button that closes a menu or a page does nothing more until it is let go", "[Games][Player][GameData][Presses]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	const bool bCrossTakes = GENERATE(false, true);
	const EFixesPreset Fixes = GENERATE(EFixesPreset::PortEnhancements, EFixesPreset::Original);
	CAPTURE(bCrossTakes, static_cast<int32>(Fixes));
	FRoundWalk Walk = WithSkill(Found, bCrossTakes, Fixes);
	const FPadState Cancel = Holding({bCrossTakes ? EPadButton::Circle : EPadButton::Cross});
	const FPadState Take = Holding({bCrossTakes ? EPadButton::Cross : EPadButton::Circle});
	const FStageScreens& Screens = Walk.Screens();
	/** An ordinary press, and one that is held until the slowest menu has closed. */
	constexpr int32 Short = 12, Long = 40;
	constexpr FDone Nothing, Skill{true, false}, Jump{false, true};
	const FDone OfCancel = bCrossTakes ? Skill : Jump;
	const FDone Slipped = Fixes == EFixesPreset::Original ? OfCancel : Nothing;
	REQUIRE(Press(Walk, Holding({EPadButton::Circle}), Short) == Skill);
	REQUIRE(Press(Walk, Holding({EPadButton::Cross}), Short) == Jump);

	const auto Open = [&](EPadButton Button, const FInterfaceScreen& Screen)
	{
		Walk.Play(2, Holding({Button}));
		REQUIRE(Walk.Until([&] { return Screen.Running(); }, 60));
		Walk.Run(60);
	};
	Open(EPadButton::Options, Screens.Pause);
	CHECK(Press(Walk, Cancel, Long) == Slipped);
	CHECK(Screens.Pause.Closed());
	Open(EPadButton::L1, Screens.SkillMenu);
	CHECK(Press(Walk, Cancel, Long) == Slipped);
	CHECK(Screens.SkillMenu.Closed());
	Open(EPadButton::Triangle, Screens.Menu);
	CHECK(Press(Walk, Cancel, Long) == Nothing);
	CHECK(Screens.Menu.Closed());

	// A text found: its page closes within an ordinary press.
	constexpr int32 Told = 730;
	REQUIRE(Walk.Player().ReceiveItem(Told, 0, Walk.Player().Body.Motion.Position));
	REQUIRE(Walk.Until([&] { return Screens.Message.Waits(); }, 600));
	Walk.Run(60);
	Walk.Play(1, Take);
	REQUIRE(Walk.Until([&] { return Screens.TextPage != nullptr && Screens.TextPage->Running(); }, 60));
	Walk.Run(100);
	CHECK(Press(Walk, Cancel, Short) == Slipped);
	CHECK(Screens.TextPage == nullptr);

	// Let go and pressed again it is a press as any other.
	CHECK(Press(Walk, Cancel, Short) == OfCancel);

	// A way held goes on as the menu closes.
	Open(EPadButton::Options, Screens.Pause);
	FPadState Ways = Cancel;
	Ways.Hold(EPadButton::Right);
	Walk.Play(Long + 10, Ways);
	CHECK(Screens.Pause.Closed());
	CHECK((Walk.Player().Action() == PlayerAction::Walk) == (Fixes != EFixesPreset::Original || bCrossTakes));
}
