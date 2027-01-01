#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/Skills.h"
#include "Simulation/Shots/RefinedShot.h"
#include "Support/StagePlay.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>
#include <map>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	constexpr ELogicalInput SkillButton = ELogicalInput::LookUp;
	/** The view the arts' films fill. */
	constexpr int32 FilmView = 43;

	/** One character's art. */
	struct FArt
	{
		int32 Character, Skill;
		/** What the player's body plays, what films fill the view, and the shots loosed, each in the order it first shows. */
		std::vector<int32> Poses, Films, Shots;
		bool bSkips;
	};

	const FArt Arts[] = {
		{PlayerCharacter::Gwendolyn, 16, {0xDE, 0xE4}, {0xDF, 0xE0, 0xE5, 0xE1, 0xE6, 0xE2, 0xE7, 0xE3}, {}, true},
		{PlayerCharacter::Cornelius, 37, {0xBC, 0xBD, 0xBE, 0xBF, 0xC0}, {}, {}, false},
		{PlayerCharacter::Mercedes, 60, {0xCC}, {0xDE, 0xDF, 0xE1, 0xE0}, {0x11B}, true},
		{PlayerCharacter::Oswald, 0x51, {}, {}, {0x1A1, 0x1A2, 0x1A3}, false},
		{PlayerCharacter::Velvet, 0x67, {0x158, 0x159}, {}, {0x207, 0x208}, false},
	};

	FRefinedObjects& ObjectsOf(FPlay& Play) { return Play.Scene->Objects()->Objects(); }

	/** Those that have come in: nothing strikes one on its way. */
	std::vector<FRefinedObject*> Foes(FPlay& Play)
	{
		constexpr uint32 OutOfPlay = 1u << 16;
		std::vector<FRefinedObject*> Here;
		for (FRefinedObject* Body : ObjectsOf(Play).Objects())
		{
			if (Body->IsEnemy() && 0 < Body->HitPoints && (Body->FrameFlags() & OutOfPlay) == 0)
			{
				Here.push_back(Body);
			}
		}
		return Here;
	}

	/** In a battle of bears, one of them come near, the art learned and on the player's button. */
	FPlay Before(const FArt& Art, const FFoundRelease& Found, EReleaseId Release)
	{
		FStageRound Round;
		Round.Character = Art.Character;
		Round.Number = 2;
		FPlay Play = FPlay::On(Found, Release, "Round/GWE/2_Elrit.orb", "MAPSTAGE08", Round);
		FRefinedPlayer& Player = Play.Player();
		Player.Progress.Acquired.Indexed[static_cast<std::size_t>(Art.Skill)] = 1;
		Player.Progress.Shortcuts[static_cast<std::size_t>(Art.Character)][0] = {Art.Skill, static_cast<int32>(SkillButton), false};
		Player.RefreshSkills();
		Player.PhozonPoints = 1000.0f;
		const auto Near = [&]
		{
			return std::ranges::any_of(Foes(Play), [&](const FRefinedObject* Foe)
			{
				return std::fabs(Foe->DrawnPlace()[0] - Player.DrawnPlace()[0]) < 160.0f;
			});
		};
		for (int32 Frame = 0; Frame < 1500 && !Near(); ++Frame)
		{
			Play.Run(1);
		}
		REQUIRE(Near());
		return Play;
	}

	void Note(std::vector<int32>& Seen, int32 Number)
	{
		if (std::ranges::find(Seen, Number) == Seen.end())
		{
			Seen.push_back(Number);
		}
	}

	/** What an art showed from its first frame to its last. */
	struct FSeen
	{
		/** Its frames, those the cockpit stood in, and the first the foes moved in again. */
		int32 Frames = 0, FramesShown = 0, HeldUntil = 0;
		std::vector<int32> Poses, Films, Shots;
	};

	FSeen PlayOut(FPlay& Play, std::initializer_list<ELogicalInput> Held = {})
	{
		constexpr std::size_t CockpitView = 49;
		FSeen Seen;
		const std::size_t Standing = Play.Frame.Views()[CockpitView].Items.size();
		FRefinedPlayer& Player = Play.Player();
		// A blow of theirs may still hold the player up.
		for (int32 Frame = 0; Frame < 200 && !Player.HoldsForArt(); ++Frame)
		{
			Play.Run(1, Frame % 10 == 0 ? std::initializer_list<ELogicalInput>{SkillButton}
				: std::initializer_list<ELogicalInput>{});
		}
		REQUIRE(Player.HoldsForArt());
		const auto Shots = [&]
		{
			for (const FRefinedObject* Body : ObjectsOf(Play).Objects())
			{
				const FRefinedShot* Shot = Body->AsShot();
				if (Shot != nullptr && Shot->Owner() == &Player)
				{
					Note(Seen.Shots, Shot->Kind());
				}
			}
		};
		// Those there before are watched: a blow that lands sets its body back at once, else none moves.
		struct FStood
		{
			std::array<float, 2> Place{};
			int32 HitPoints = 0;
		};
		std::map<const FRefinedObject*, FStood> Stood;
		while (Player.InFinishingArt() && Seen.Frames < 3000)
		{
			++Seen.Frames;
			Seen.FramesShown += Play.Frame.Views()[CockpitView].Items.size() * 2 < Standing ? 0 : 1;
			Note(Seen.Poses, Player.Sprite().Animation);
			for (const std::shared_ptr<FStageEffect>& Effect : ObjectsOf(Play).HitEffects().All())
			{
				if (Effect->View == FilmView && !Effect->Ended())
				{
					Note(Seen.Films, Effect->Sprite().Animation);
				}
			}
			Shots();
			bool bStand = Seen.HeldUntil == Seen.Frames - 1;
			// The stage is held from the art's third frame on.
			if (2 < Seen.Frames && bStand)
			{
				for (const FRefinedObject* Foe : Foes(Play))
				{
					if (Seen.Frames == 3)
					{
						Stood[Foe] = {Foe->Body.Motion.Position, Foe->HitPoints};
					}
					if (const auto Known = Stood.find(Foe); Known != Stood.end())
					{
						bStand = bStand && (Known->second.HitPoints != Foe->HitPoints
							|| Known->second.Place == Foe->Body.Motion.Position);
						Known->second = {Foe->Body.Motion.Position, Foe->HitPoints};
					}
				}
			}
			Seen.HeldUntil += bStand ? 1 : 0;
			Play.Run(1, Held);
		}
		Shots();
		return Seen;
	}

	/** The foes there are, with their hit points. */
	std::map<const FRefinedObject*, int32> Healths(FPlay& Play)
	{
		std::map<const FRefinedObject*, int32> Points;
		for (const FRefinedObject* Foe : Foes(Play))
		{
			Points[Foe] = Foe->HitPoints;
		}
		return Points;
	}

	/** Whether any of those there were has lost hit points, or fallen. */
	bool Hurt(FPlay& Play, const std::map<const FRefinedObject*, int32>& Before)
	{
		const std::map<const FRefinedObject*, int32> Now = Healths(Play);
		return std::ranges::any_of(Before, [&](const auto& Foe)
		{
			const auto Left = Now.find(Foe.first);
			return Left == Now.end() || Left->second < Foe.second;
		});
	}
}

TEST_CASE("A finishing art holds the stage, plays its scene and lets all go", "[FinishingArts][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	const auto& Art = GENERATE(from_range(std::begin(Arts), std::end(Arts)));
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	CAPTURE(Art.Character);
	FPlay Play = Before(Art, Found, Release);
	FRefinedPlayer& Player = Play.Player();
	const std::map<const FRefinedObject*, int32> Whole = Healths(Play);
	const int32 Own = Player.HitPoints;
	const float Points = Player.PhozonPoints;

	const FSeen Seen = PlayOut(Play);
	CHECK(60 < Seen.Frames);
	CHECK(Seen.Frames < 1200);
	CHECK(Player.PhozonPoints < Points);
	CHECK(Seen.Films == Art.Films);
	CHECK(Seen.Shots == Art.Shots);
	std::vector<int32> Poses = Seen.Poses;
	std::erase_if(Poses, [&](int32 Pose) { return std::ranges::find(Art.Poses, Pose) == Art.Poses.end(); });
	CHECK(Poses == Art.Poses);
	CHECK(Seen.FramesShown < 3);
	CHECK(Seen.HeldUntil * 4 > Seen.Frames * 3);
	CHECK(Player.HitPoints == Own);

	// All is let go, and what it struck has felt it.
	CHECK_FALSE(Play.Screens().bCockpitAway);
	CHECK(Player.FilmsFitted().has_value() == !Art.Films.empty());
	Play.Run(120);
	CHECK_FALSE(Player.InFinishingArt());
	CHECK_FALSE(Play.Scene->Objects()->Objects().Camera().Sequence.Frozen);
	CHECK(Hurt(Play, Whole));
	const float Stood = Player.DrawnPlace()[0];
	Play.Run(30, {ELogicalInput::Right});
	CHECK(Stood < Player.DrawnPlace()[0]);
}

TEST_CASE("The films of the arts that have them are skipped by a button, their blows struck all the same",
	"[FinishingArts][GameData]")
{
	const auto& Art = GENERATE(from_range(std::begin(Arts), std::end(Arts)));
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	CAPTURE(Art.Character);
	FPlay Whole = Before(Art, Found, EReleaseId::PlayStation4Europe);
	const FSeen Played = PlayOut(Whole);
	FPlay Cut = Before(Art, Found, EReleaseId::PlayStation4Europe);
	const std::map<const FRefinedObject*, int32> Healthy = Healths(Cut);
	const FSeen Skipped = PlayOut(Cut, {ELogicalInput::MenuEquip});
	if (Art.bSkips)
	{
		CHECK(Skipped.Frames * 2 < Played.Frames);
	}
	else
	{
		CHECK(Skipped.Frames == Played.Frames);
	}
	CHECK(Skipped.Shots == Played.Shots);
	Cut.Run(120);
	CHECK(Hurt(Cut, Healthy));
}
