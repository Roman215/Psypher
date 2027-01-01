#include "Presentation/ScissorDraw.h"
#include "Presentation/ShapeDraw.h"
#include "Presentation/ThrownChainView.h"
#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Enemies/Battleship.h"
#include "Simulation/Enemies/Wraith.h"
#include "Simulation/Interface/MessageDialog.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/Skills.h"
#include "Support/RoundWalk.h"
#include "Support/StagePlay.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>
#include <set>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	FRefinedObjects& ObjectsOf(FPlay& Play) { return Play.Scene->Objects()->Objects(); }

	/** The copies that add themselves over what is drawn, the oldest first. */
	std::vector<const FStageEffect*> Flashes(FPlay& Play)
	{
		std::vector<const FStageEffect*> Found;
		for (const std::shared_ptr<FStageEffect>& Effect : ObjectsOf(Play).HitEffects().All())
		{
			if (Effect->Blend == 1 && !Effect->Ended())
			{
				Found.push_back(Effect.get());
			}
		}
		return Found;
	}
}

TEST_CASE("A critical draws copies of her over her that shrink to her own size", "[SmallEffects][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FStageRound Round;
	Round.Character = PlayerCharacter::Gwendolyn;
	Round.Number = 2;
	FPlay Play = FPlay::On(Found, Release, "Round/GWE/2_Elrit.orb", "MAPSTAGE08", Round);
	// So lucky that the last strike of her first chain is one.
	Play.Player().LuckBonus = 1000000;
	for (int32 Frame = 0; Frame < 400 && Flashes(Play).empty(); ++Frame)
	{
		Play.Run(1, Frame % 12 == 0 ? std::initializer_list<ELogicalInput>{ELogicalInput::Tap}
			: std::initializer_list<ELogicalInput>{});
	}
	REQUIRE(Flashes(Play).size() == 1);

	std::set<uint16> Made;
	std::size_t Most = 0;
	const uint32 View = Play.Scene->Layout().CharacterView.value();
	std::size_t Drawn = 0;
	for (int32 Frame = 0; Frame < 60 && !Flashes(Play).empty(); ++Frame)
	{
		const std::vector<const FStageEffect*> Now = Flashes(Play);
		Most = std::max(Most, Now.size());
		const float Own = Play.Player().BodyScale()[0];
		float Last = 0.0f;
		for (const FStageEffect* Flash : Now)
		{
			Made.insert(Flash->Serial());
			// The older the smaller, from twice her size; each as much above her foot's place as it is larger.
			CHECK(Last <= Flash->Scale[0]);
			Last = Flash->Scale[0];
			CHECK(Flash->Scale[0] <= 2.0f * Own);
			CHECK(Own <= Flash->Scale[0]);
			CHECK(Flash->Sprite().Colours[0].A == 55);
			CHECK(Flash->Sprite().Animation == Play.Player().Sprite().Animation);
		}
		Drawn += static_cast<std::size_t>(std::ranges::count_if(Play.Frame.Views()[View].Items,
			[](const Presentation::FDisplayItem& Item)
			{
				const auto* Sprite = std::get_if<Presentation::FSpriteDrawItem>(&Item);
				return Sprite != nullptr && Sprite->Blend == 1 && Sprite->Colour[3] == 55;
			}));
		Play.Run(1);
	}
	CHECK(Made.size() == 6);
	CHECK(Most == 3);
	CHECK(0 < Drawn);
	CHECK(Flashes(Play).empty());
}

TEST_CASE("A castle's halls raise no dust where she lands", "[SmallEffects][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	const bool bHalls = GENERATE(false, true);
	FStageRound Round;
	Round.Character = PlayerCharacter::Gwendolyn;
	Round.Number = 1;
	FPlay Play = FPlay::On(Found, Release, "Round/GWE/1_Valentine.orb", bHalls ? "MAPSTAGE19" : "MAPSTAGE08", Round);
	Play.Run(30);
	std::set<uint16> Dusts;
	bool bLeft = false;
	for (int32 Frame = 0; Frame < 90; ++Frame)
	{
		if (Frame < 10) { Play.Run(1, {ELogicalInput::Jump}); }
		else { Play.Run(1); }
		bLeft = bLeft || !Play.Player().Grounded();
		for (const std::shared_ptr<FStageEffect>& Effect : ObjectsOf(Play).Effects().All())
		{
			constexpr int32 FirstDust = 0x106, LastDust = 0x1A5;
			const int32 Look = Effect->Sprite().Animation;
			if (FirstDust <= Look && Look <= LastDust) { Dusts.insert(Effect->Serial()); }
		}
	}
	CHECK(bLeft);
	CHECK(Dusts.empty() == bHalls);
}

TEST_CASE("The ground stirs where a wave will rise, and a bullet leaves a puff where it sets off",
	"[SmallEffects][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Gwendolyn, 2);
	const std::array<float, 2> Hers = Walk.Player().Body.Motion.Position;
	REQUIRE_FALSE(Walk.Scene->AddEnemy(*Walk.Files, Walk.Platform, FWraith::Type, 0, Hers[0] + 400.0f, Hers[1], -1.0f));
	const auto Wraith = [&]() -> FRefinedEnemy*
	{
		for (FRefinedObject* Object : Walk.Objects().Objects())
		{
			if (Object->ObjectType == FWraith::Type)
			{
				return Object->AsEnemy();
			}
		}
		return nullptr;
	};
	REQUIRE(Wraith() != nullptr);
	Walk.Run(60);

	// Waves: each stirs the ground at its place until it comes, then settles.
	Wraith()->SendInto(WraithAction::LargeArm, Wraith()->Body.Motion.Position);
	std::set<int32> Looks;
	std::set<uint16> Rumbles;
	const auto Rumble = [&](const std::shared_ptr<FStageEffect>& Effect)
	{
		const int32 Look = Effect->Sprite().Animation;
		return Effect->Sprite().Set == Wraith()->Sprite().Set && (Look == 0x2C || Look == 0x2D);
	};
	for (int32 Frame = 0; Frame < 600; ++Frame)
	{
		Walk.Run(1);
		const FStageEffects& Effects = Walk.Objects().Effects();
		for (const std::shared_ptr<FStageEffect>& Effect : Effects.All())
		{
			if (Rumble(Effect) && Effect->Step() != 0)
			{
				Looks.insert(Effect->Sprite().Animation);
				Rumbles.insert(Effect->Serial());
			}
		}
	}
	CHECK(Rumbles.size() == 2);
	CHECK(Looks == std::set<int32>{0x2C, 0x2D});
	CHECK(std::ranges::none_of(Walk.Objects().Effects().All(), Rumble));

	// Its crystal's bullets set off with one of their pair's looks.
	Wraith()->SendInto(WraithAction::SoulBullets, Wraith()->Body.Motion.Position);
	std::size_t Puffs = 0;
	for (int32 Frame = 0; Frame < 600 && Puffs == 0; ++Frame)
	{
		Walk.Run(1);
		for (const std::shared_ptr<FStageEffect>& Effect : Walk.Objects().Effects().All())
		{
			const int32 Look = Effect->Sprite().Animation;
			if (Effect->Layer == 4 && (Look & ~1) == 0x78)
			{
				++Puffs;
				CHECK(std::hypot(Effect->Direction[0], Effect->Direction[1]) > 0.99f);
			}
		}
	}
	CHECK(0 < Puffs);
}

namespace
{
	constexpr int32 LacksPower = 0xFC, LacksPoints = 0xFD;
	constexpr ELogicalInput SkillButton = ELogicalInput::LookUp;

	/** How many of a mark stand about, none of them on its way out. */
	std::size_t Marks(const FRefinedObjects& Objects, int32 Look)
	{
		return static_cast<std::size_t>(std::ranges::count_if(Objects.Effects().All(),
			[Look](const std::shared_ptr<FStageEffect>& Effect)
			{
				return Effect->Sprite().Animation == Look && Effect->Step() == 1 && !Effect->Ended();
			}));
	}

	/** A skill of the ground that costs phozon points, on her shortcut. */
	const FSkillRecord& Teach(FRefinedPlayer& Player)
	{
		constexpr int32 CycloneSkills = 24;
		for (int32 Skill = 1; Skill < CycloneSkills; ++Skill)
		{
			const FSkillRecord* Record = Skills::LevelRecord(Skill, 1);
			if (Record != nullptr && !Record->bPassive && !Record->bAirOnly && 0 < Record->PhozonCost)
			{
				Player.Progress.Acquired.Indexed[static_cast<std::size_t>(Skill)] = 1;
				Player.Progress.Shortcuts[PlayerCharacter::Gwendolyn][0] = {Skill, static_cast<int32>(SkillButton), false};
				Player.RefreshSkills();
				return *Record;
			}
		}
		FAIL("no such skill");
		return *Skills::LevelRecord(1, 1);
	}
}

TEST_CASE("A skill or a shot she lacks the points or the POW for shows its mark over her once", "[SmallEffects][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FStageRound Round;
	Round.Character = PlayerCharacter::Gwendolyn;
	Round.Number = 2;
	FPlay Play = FPlay::On(Found, Release, "Round/GWE/2_Elrit.orb", "MAPSTAGE08", Round);
	FRefinedPlayer& Her = Play.Player();
	const FRefinedObjects& Objects = ObjectsOf(Play);
	Teach(Her);
	Her.PhozonPoints = 0.0f;
	Play.Run(1, {SkillButton});
	Play.Run(3);
	CHECK(Her.Action() != PlayerAction::Skill);
	CHECK(Marks(Objects, LacksPoints) == 1);
	Play.Run(10, {SkillButton});
	CHECK(Marks(Objects, LacksPoints) == 1);
	CHECK(Marks(Objects, LacksPower) == 0);
	// With the points she uses it, and no mark is left beside it.
	Her.PhozonPoints = 1000.0f;
	Play.Run(2, {SkillButton});
	CHECK(Her.Action() == PlayerAction::Skill);
	// No curse takes hold of her while she does.
	FHitRecord Blow;
	CHECK(Her.AddStatus(StatusNumber::Curse, 1000.0f, 60.0f, 0.0f, Blow) == nullptr);
	Play.Run(300);
	CHECK(Marks(Objects, LacksPoints) == 0);
	CHECK(Her.AddStatus(StatusNumber::Curse, 1000.0f, 60.0f, 0.0f, Blow) != nullptr);

	// Mercedes's tap without POW for a bolt.
	FRoundWalk Walk = FRoundWalk::Begun(Found, PlayerCharacter::Mercedes, 2);
	Walk.Run(60);
	for (int32 Frame = 0; Frame < 6; ++Frame)
	{
		Walk.Player().Gauge.Power = 0.0f;
		Walk.Run(1, {ELogicalInput::Tap});
	}
	CHECK(Marks(Walk.Objects(), LacksPower) == 1);
}

TEST_CASE("Beside one she may talk to, and up to a door, her buttons use no skill", "[SmallEffects][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FPlay Play = FPlay::AtRest(Found, Release, 900.0f);
	FRefinedPlayer& Her = Play.Player();
	Teach(Her);
	Her.PhozonPoints = 1000.0f;
	Play.Run(30);
	const FRefinedObject* Speaker = nullptr;
	for (FRefinedObject* Object : ObjectsOf(Play).Objects())
	{
		Speaker = Speaker == nullptr && Object->AsNpc() != nullptr ? Object : Speaker;
	}
	REQUIRE(Speaker != nullptr);
	const std::array<float, 2> Theirs = Speaker->Body.Motion.Position;
	const auto Used = [&](float X)
	{
		Her.Body.Motion.Position = {X, Theirs[1]};
		Her.Body.Motion.Previous = Her.Body.Motion.Position;
		Play.Run(5);
		Play.Run(3, {SkillButton});
		const bool bUsed = Her.Action() == PlayerAction::Skill;
		Play.Run(200);
		return bUsed;
	};
	CHECK_FALSE(Used(Theirs[0] - 150.0f));
	CHECK(Used(Theirs[0] - 700.0f));
	// The doors of a stage hold them back as well, her jump with them.
	const FStageExits& Exits = *ObjectsOf(Play).Exits;
	const FStageExit* Door = nullptr;
	for (const FStageExit& Exit : Exits.All())
	{
		Door = Door == nullptr && Exit.Portal->PortalType == PortalKind::Door ? &Exit : Door;
	}
	if (Door != nullptr)
	{
		CHECK_FALSE(Used(Door->Portal->Pos[0]));
		Play.Run(3, {ELogicalInput::Jump});
		CHECK(Her.Grounded());
	}
}

TEST_CASE("Cornelius's saber wears its lightning, and leaves after-images of him", "[SmallEffects][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FStageRound Round;
	Round.Character = PlayerCharacter::Cornelius;
	Round.Number = 4;
	FPlay Play = FPlay::On(Found, Release, "Round/COR/4_Winterhorn.orb", "MAPSTAGE11", Round);
	FRefinedPlayer& Him = Play.Player();
	constexpr int32 Saber = 36, SaberEffect = 0x29;
	Him.Progress.Acquired.Indexed[Saber] = 1;
	Him.Progress.Shortcuts[PlayerCharacter::Cornelius][0] = {Saber, static_cast<int32>(SkillButton), false};
	Him.RefreshSkills();
	Him.PhozonPoints = 1000.0f;
	Play.Run(30);
	CHECK(Him.CarriedSprite() == nullptr);

	// Gathering on his sword held up, caught as it is drawn, then along the blade.
	std::vector<int32> Looks;
	bool bInItsLayer = true;
	const uint32 View = Play.Scene->Layout().CharacterView.value();
	Play.Run(1, {SkillButton});
	for (int32 Frame = 0; Frame < 400 && (Looks.empty() || Looks.back() != 0x81); ++Frame)
	{
		Play.Run(1);
		if (const Simulation::FSprite* Lightning = Him.CarriedSprite())
		{
			if (Looks.empty() || Looks.back() != Lightning->Animation)
			{
				Looks.push_back(Lightning->Animation);
			}
			bInItsLayer = bInItsLayer && Lightning->Priority == 6;
		}
	}
	CHECK(Looks == std::vector<int32>{0x7F, 0x80, 0x81});
	CHECK(bInItsLayer);
	CHECK(Him.HasEffect(SaberEffect));
	const auto Draws = [&]
	{
		const auto& Tracks = Him.CarriedSprite()->Tracks;
		return std::ranges::any_of(Play.Frame.Views()[View].Items, [&](const Presentation::FDisplayItem& Item)
		{
			const auto* Sprite = std::get_if<Presentation::FSpriteDrawItem>(&Item);
			return Sprite != nullptr && std::ranges::any_of(Tracks, [Sprite](const Simulation::FSpriteTrack& Track)
			{
				return Track.World.Rows == Sprite->World.Rows;
			});
		});
	};
	CHECK(Draws());

	// He leaves images of himself as he walks, none as he stands.
	const auto Images = [&]
	{
		return std::ranges::count_if(ObjectsOf(Play).HitEffects().All(), [](const std::shared_ptr<FStageEffect>& Effect)
		{
			return Effect->Colour == 0xC0FF2020u;
		});
	};
	Play.Run(100);
	CHECK(Images() == 0);
	Play.Run(40, {ELogicalInput::Right});
	CHECK(0 < Images());

	// Off along his angle, he leaves his likeness where he stood: a dark one, as he is himself, while the enemies do not see him.
	constexpr int32 Likeness = 0xAB;
	constexpr ELogicalInput Ahead = static_cast<ELogicalInput>(0x4B);
	for (const bool bUnseen : {false, true})
	{
		CAPTURE(bUnseen);
		Play.Run(120);
		if (bUnseen)
		{
			Him.MakeEffect(EffectKind::Unseen, 0, {60.0f});
		}
		std::shared_ptr<FStageEffect> Left;
		std::size_t Dark = 0, Plain = 0;
		// Asked for again when a foe's blow keeps him from it.
		for (int32 Frame = 0; Frame < 900 && Dark + Plain < 12; ++Frame)
		{
			Him.HitPoints = Him.MostHitPoints();
			Play.Run(1, Frame % 60 < 30 ? std::initializer_list<ELogicalInput>{ELogicalInput::Square, ELogicalInput::Guard, Ahead}
				: std::initializer_list<ELogicalInput>{});
			for (const std::shared_ptr<FStageEffect>& Effect : ObjectsOf(Play).Effects().All())
			{
				Left = Effect->Sprite().Animation == Likeness && !Effect->Ended() ? Effect : Left;
			}
			for (const Presentation::FDisplayItem& Item : Play.Frame.Views()[View].Items)
			{
				const auto* Sprite = std::get_if<Presentation::FSpriteDrawItem>(&Item);
				if (Left != nullptr && Sprite != nullptr && Sprite->Source.Sprite == Left->Sprite().Number)
				{
					const bool bDark = Sprite->FogSwitch == 1 && Sprite->FogBlend == 0xFF && Sprite->FogColours[1] == FlashColour::Unseen;
					++(bDark ? Dark : Plain);
				}
			}
		}
		REQUIRE(Left != nullptr);
		CHECK((0 < Dark) == bUnseen);
		CHECK((0 < Plain) != bUnseen);
	}
}

TEST_CASE("A blade's swing leaves its trail, one for each time its edge is posed", "[SmallEffects][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	constexpr int32 FirstTrail = 0x99, LastTrail = 0xA0;
	constexpr std::size_t AcrossScale = 0x158, DownScale = 0x159;
	struct FBlade
	{
		int32 Character, Trail;
		float Facing;
	};
	const FBlade Blade = GENERATE(FBlade{PlayerCharacter::Gwendolyn, 0x99, 1.0f}, FBlade{PlayerCharacter::Gwendolyn, 0x99, -1.0f},
		FBlade{PlayerCharacter::Cornelius, 0x99, 1.0f}, FBlade{PlayerCharacter::Oswald, 0x9B, 1.0f});
	CAPTURE(Blade.Character, Blade.Facing);
	FStageRound Round;
	Round.Character = Blade.Character;
	Round.Number = 2;
	FPlay Play = FPlay::On(Found, Release, "Round/GWE/2_Elrit.orb", "MAPSTAGE08", Round);
	FRefinedPlayer& Her = Play.Player();
	Play.Run(10, {Blade.Facing < 0.0f ? ELogicalInput::Left : ELogicalInput::Right});
	Play.Run(30);

	std::set<uint16> Made;
	int32 Raised = 0;
	bool bPosedBefore = false;
	for (int32 Frame = 0; Frame < 120; ++Frame)
	{
		// What is posed as the frame begins is what its action's end looks at.
		const bool bPosed = Her.BoxCorner(18, 0).has_value() || Her.BoxCorner(19, 0).has_value();
		Raised += bPosed && !bPosedBefore ? 1 : 0;
		bPosedBefore = bPosed;
		Play.Run(1, Frame % 12 == 0 ? std::initializer_list<ELogicalInput>{ELogicalInput::Tap}
			: std::initializer_list<ELogicalInput>{});
		for (const std::shared_ptr<FStageEffect>& Effect : ObjectsOf(Play).HitEffects().All())
		{
			const int32 Look = Effect->Sprite().Animation;
			if (Effect->Ended() || Look < FirstTrail || LastTrail < Look || !Made.insert(Effect->Serial()).second)
			{
				continue;
			}
			CHECK((Look == Blade.Trail || Look == Blade.Trail + 1));
			CHECK(Effect->Direction[0] == Her.Facing());
			CHECK(Effect->Scale[0] == ObjectsOf(Play).Parameters().Float(AcrossScale) * Her.BodyScale()[0]);
			CHECK(Effect->Scale[1] == ObjectsOf(Play).Parameters().Float(DownScale) * Her.BodyScale()[1]);
			// Near her, where her blade is, and turned the way it swings.
			CHECK(std::hypot(Effect->Offset[0], Effect->Offset[1]) < 400.0f);
			CHECK(Effect->Turn != 0.0f);
		}
	}
	CHECK(0 < Raised);
	CHECK(Made.size() == static_cast<std::size_t>(Raised));
}

TEST_CASE("A blessing glows about her as long as it holds", "[SmallEffects][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FStageRound Round;
	Round.Character = PlayerCharacter::Gwendolyn;
	Round.Number = 2;
	FPlay Play = FPlay::On(Found, Release, "Round/GWE/2_Elrit.orb", "MAPSTAGE08", Round);
	FRefinedPlayer& Her = Play.Player();
	const int32 Kind = GENERATE(EffectKind::Ward, EffectKind::PainFeather, EffectKind::StrikePower, EffectKind::UnlimitedAmmo);
	const int32 Look = FAttachedEffect::GlowOf(Kind);
	CAPTURE(Kind);
	REQUIRE(Look != -1);
	const auto Glows = [&]
	{
		std::vector<const FStageEffect*> Worn;
		for (const std::shared_ptr<FStageEffect>& Effect : ObjectsOf(Play).Effects().All())
		{
			if (!Effect->Ended() && Effect->Sprite().Animation == Look)
			{
				Worn.push_back(Effect.get());
			}
		}
		return Worn;
	};
	Play.Run(10);
	CHECK(Glows().empty());
	// Every kind here runs the seconds or the frames it is given: a second and a half.
	FAttachedEffect& Blessing = Her.MakeEffect(Kind, 90, {1.5f, 1.5f, 1.5f});
	CHECK(Blessing.Time() == 90.0f);
	Play.Run(40, {ELogicalInput::Right});
	REQUIRE(Glows().size() == 1);
	CHECK(Glows()[0]->Place[0] == Catch::Approx(Her.DrawnCentre()[0]).margin(8.0f));
	CHECK(Glows()[0]->Scale == std::array<float, 2>{1.0f, 1.0f});
	Play.Run(30);
	CHECK(Glows().size() == 1);
	Play.Run(60);
	CHECK(!Her.HasEffect(Kind));
	CHECK(Glows().empty());
	CHECK(FAttachedEffect::GlowOf(EffectKind::Burn) == -1);
}

TEST_CASE("The lesson's words on phozons have one glowing before them", "[SmallEffects][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FStageRound Round;
	Round.Character = PlayerCharacter::Gwendolyn;
	Round.Number = 2;
	FPlay Play = FPlay::On(Found, Release, "Round/GWE/2_Elrit.orb", "MAPSTAGE08", Round);
	FMessageDialog& Message = ObjectsOf(Play).Screens.Message;
	const auto Lights = [&]
	{
		std::vector<std::array<float, 2>> Places;
		constexpr std::size_t MessageView = 62;
		for (const Presentation::FDisplayItem& Item : Play.Frame.Views()[MessageView].Items)
		{
			const auto* Shape = std::get_if<Presentation::FShapeDrawItem>(&Item);
			if (Shape != nullptr && Shape->Blend == 1 && Shape->Texture && !Shape->Vertices.empty())
			{
				Places.push_back({Shape->World.Rows[3][0], Shape->World.Rows[3][1]});
			}
		}
		return Places;
	};
	constexpr int32 OnPhozons = 0x14F;
	Message.Show(OnPhozons);
	Play.Run(60);
	CHECK(Lights().empty());
	Message.Dismiss();
	Play.Run(60);
	Message.Show(OnPhozons);
	Message.LetGlow();
	Play.Run(60);
	REQUIRE(Lights().size() == 1);
	// Left of words set about the middle.
	CHECK(Lights()[0][0] < -80.0f);
	// The next message has none unless it is asked for.
	Message.Dismiss();
	Play.Run(60);
	Message.Show(OnPhozons);
	Play.Run(60);
	CHECK(Lights().empty());
}

namespace
{
	/** The links of Velvet's chain a frame draws in a view. */
	std::vector<const Presentation::FShapeDrawItem*> Links(const Presentation::FDisplayFrame& Frame, uint32 View)
	{
		std::vector<const Presentation::FShapeDrawItem*> Drawn;
		for (const Presentation::FDisplayItem& Item : Frame.Views()[View].Items)
		{
			const auto* Shape = std::get_if<Presentation::FShapeDrawItem>(&Item);
			if (Shape != nullptr && Shape->Texture && Shape->Vertices.size() == 4 && Shape->Vertices[0].Texel[0] == 3.0f
				&& Shape->Vertices[1].Texel[0] == 18.0f)
			{
				Drawn.push_back(Shape);
			}
		}
		return Drawn;
	}
}

TEST_CASE("A thrown chain hangs in links of forty from the shot back through its places", "[SmallEffects][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FStageRound Round;
	Round.Character = PlayerCharacter::Velvet;
	Round.Number = 2;
	FPlay Play = FPlay::On(Found, Release, "Round/GWE/2_Elrit.orb", "MAPSTAGE08", Round);
	constexpr uint32 View = 5, Picture = 7;
	const float X = Play.Player().DrawnPlace()[0];
	const std::array<std::array<float, 2>, 2> Places{{{X, 0.0f}, {X + 100.0f, 0.0f}}};
	FThrownChain Chain;
	Chain.Places = Places;
	Chain.Head = {X + 100.0f, 90.0f};
	Chain.Run = 20.0f;
	const auto Draw = [&]
	{
		Presentation::FDisplayList List;
		Presentation::QueueChain(List, View, Chain, ObjectsOf(Play), Picture);
		return List.FinishFrame();
	};
	{
		const Presentation::FDisplayFrame Frame = Draw();
		const auto Drawn = Links(Frame, View);
		// Two and a quarter up, two and a half back.
		REQUIRE(Drawn.size() == 6);
		CHECK(Drawn[0]->Vertices[0].Position[0] == Catch::Approx(X + 100.0f - 3.75f).margin(0.05f));
		CHECK(Drawn[0]->Vertices[0].Position[1] == Catch::Approx(50.0f).margin(0.05f));
		CHECK(Drawn[0]->Vertices[3].Position[1] == Catch::Approx(90.0f).margin(0.05f));
		CHECK(Drawn[2]->Vertices[0].Position[1] == Catch::Approx(0.0f).margin(0.05f));
		CHECK(Drawn[2]->Vertices[2].Texel[1] - Drawn[2]->Vertices[1].Texel[1] == Catch::Approx(16.0f));
		CHECK(Drawn[5]->Vertices[0].Position[0] == Catch::Approx(X).margin(0.05f));
		CHECK(Drawn[5]->Vertices[3].Position[0] == Catch::Approx(X + 20.0f).margin(0.05f));
		// The links have run on by what is left of their run by fifteen.
		CHECK(Drawn[0]->Vertices[0].Texel[1] == 42.0f);
		CHECK(Drawn[0]->Vertices[0].Colour[3] == 255);
		CHECK(Drawn[0]->Blend == 0);
	}
	Chain.Places = std::span(Places).first(1);
	Chain.Head = {X + 210.0f, 0.0f};
	Chain.bFadesToEnds = Chain.bAdded = true;
	const Presentation::FDisplayFrame Frame = Draw();
	const auto Drawn = Links(Frame, View);
	REQUIRE(Drawn.size() == 5);
	constexpr int32 Far[] = {0, 127, 255, 127, 0}, Near[] = {0, 0, 127, 255, 127};
	for (std::size_t Number = 0; Number < Drawn.size(); ++Number)
	{
		CAPTURE(Number);
		CHECK(Drawn[Number]->Vertices[0].Colour[3] == Far[Number]);
		CHECK(Drawn[Number]->Vertices[3].Colour[3] == Near[Number]);
		CHECK(Drawn[Number]->Blend == 1);
	}
}

TEST_CASE("Velvet's lasso draws its chain back to her hand", "[SmallEffects][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FStageRound Round;
	Round.Character = PlayerCharacter::Velvet;
	Round.Number = 2;
	FPlay Play = FPlay::On(Found, Release, "Round/GWE/2_Elrit.orb", "MAPSTAGE08", Round);
	FRefinedPlayer& Her = Play.Player();
	constexpr int32 Lasso = 0x5E;
	Her.Progress.Acquired.Indexed[Lasso] = 1;
	Her.Progress.Shortcuts[PlayerCharacter::Velvet][0] = {Lasso, static_cast<int32>(SkillButton), false};
	Her.RefreshSkills();
	Her.PhozonPoints = 1000.0f;
	Play.Run(30);
	const uint32 View = Play.Scene->Layout().CharacterView.value();
	Play.Run(1, {SkillButton});
	std::size_t Most = 0;
	bool bGoneWithIt = true;
	for (int32 Frame = 0; Frame < 500; ++Frame)
	{
		Play.Run(1);
		const auto Objects = ObjectsOf(Play).Objects();
		const auto Thrown = std::ranges::find_if(Objects, [](const FRefinedObject* Object) { return Object->ChainAfter().has_value(); });
		const std::size_t Drawn = Links(Play.Frame, View).size();
		Most = std::max(Most, Drawn);
		bGoneWithIt = bGoneWithIt && (Thrown != Objects.end() || Drawn == 0);
	}
	CHECK(3 < Most);
	CHECK(bGoneWithIt);
	CHECK(Links(Play.Frame, View).empty());
}

TEST_CASE("The charge of a crouching thrust glows as it comes to its levels, where her phozons gather",
	"[SmallEffects][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	struct FCharge
	{
		int32 Character;
		std::vector<int32> Glows;
	};
	const FCharge Charge = GENERATE(FCharge{PlayerCharacter::Gwendolyn, {0x105, 0x105, 0x106}},
		FCharge{PlayerCharacter::Cornelius, {}}, FCharge{PlayerCharacter::Oswald, {0x78, 0x79}},
		FCharge{PlayerCharacter::Velvet, {0x84}});
	INFO("character " << Charge.Character);
	FStageRound Round;
	Round.Character = Charge.Character;
	Round.Number = 2;
	FPlay Play = FPlay::On(Found, Release, "Round/GWE/2_Elrit.orb", "MAPSTAGE08", Round);
	FRefinedPlayer& Her = Play.Player();
	constexpr int32 OverStageView = 39;
	std::vector<std::shared_ptr<FStageEffect>> Glows;
	bool bWithHer = true;
	const auto Watch = [&]
	{
		for (const std::shared_ptr<FStageEffect>& Effect : ObjectsOf(Play).Effects().All())
		{
			if (Effect->View == OverStageView && std::ranges::find(Glows, Effect) == Glows.end())
			{
				Glows.push_back(Effect);
			}
		}
		if (!Glows.empty() && !Glows.back()->Ended() && (Glows.back()->Flags & StageEffectFlags::Hidden) == 0)
		{
			const std::array<float, 2> Place = Glows.back()->Place, Hers = Her.DrawnPlace();
			bWithHer = bWithHer && std::abs(Place[0] - Hers[0]) < 120.0f && Place[1] < Hers[1] + 30.0f && Hers[1] - 250.0f < Place[1];
		}
	};
	Play.Run(30);
	const std::initializer_list<ELogicalInput> Gathering{ELogicalInput::Square, ELogicalInput::Guard,
		ELogicalInput::DownSquare, ELogicalInput::Down, ELogicalInput::DownOnly};
	for (int32 Frame = 0; Frame < 120; ++Frame)
	{
		Play.Run(1, Gathering);
		Watch();
	}
	std::vector<int32> Looks;
	for (const std::shared_ptr<FStageEffect>& Glow : Glows)
	{
		Looks.push_back(Glow->Sprite().Animation);
		CHECK(Glow->Layer == 6);
	}
	CHECK(Looks == Charge.Glows);
	CHECK(bWithHer);
}

TEST_CASE("The charge's glow is put out of sight while she may not act", "[SmallEffects][GameData]")
{
	PSYPHER_REQUIRE_RELEASE(Found, EReleaseId::PlayStation4Europe);
	FStageRound Round;
	Round.Character = PlayerCharacter::Oswald;
	Round.Number = 2;
	FPlay Play = FPlay::On(Found, EReleaseId::PlayStation4Europe, "Round/GWE/2_Elrit.orb", "MAPSTAGE08", Round);
	const auto Glow = [&]() -> const FStageEffect*
	{
		for (const std::shared_ptr<FStageEffect>& Effect : ObjectsOf(Play).Effects().All())
		{
			if (Effect->View == 39 && !Effect->Ended())
			{
				return Effect.get();
			}
		}
		return nullptr;
	};
	Play.Run(30);
	for (int32 Frame = 0; Frame < 60 && Glow() == nullptr; ++Frame)
	{
		Play.Run(1, {ELogicalInput::Square, ELogicalInput::Guard, ELogicalInput::DownSquare, ELogicalInput::Down,
			ELogicalInput::DownOnly});
	}
	REQUIRE(Glow() != nullptr);
	CHECK((Glow()->Flags & StageEffectFlags::Hidden) == 0);
	Play.Player().MakeEffect(EffectKind::Small, 600);
	Play.Run(1);
	REQUIRE(Glow() != nullptr);
	CHECK((Glow()->Flags & StageEffectFlags::Hidden) != 0);
}

TEST_CASE("Oswald's power bursts about him once each time it fills", "[SmallEffects][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FStageRound Round;
	Round.Character = PlayerCharacter::Oswald;
	Round.Number = 2;
	FPlay Play = FPlay::On(Found, Release, "Round/GWE/2_Elrit.orb", "MAPSTAGE08", Round);
	const FSpriteAnimationSet* Interface = ObjectsOf(Play).Screens.InterfaceAnimations();
	REQUIRE(Interface != nullptr);
	std::set<uint16> Bursts;
	bool bAboutHim = true;
	int32 Drawn = 0;
	const auto Watch = [&](int32 Frames)
	{
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			Play.Run(1);
			for (const std::shared_ptr<FStageEffect>& Effect : ObjectsOf(Play).Effects().All())
			{
				if (Effect->Sprite().Set == Interface && Effect->Sprite().Animation == 0xF6)
				{
					Bursts.insert(Effect->Serial());
					bAboutHim = bAboutHim && std::abs(Effect->Place[0] - Play.Player().DrawnPlace()[0]) < 60.0f;
					const auto& Shown = Play.Frame.Views()[static_cast<std::size_t>(Effect->Sprite().DisplayList)].Items;
					Drawn += std::ranges::any_of(Shown, [Interface](const Presentation::FDisplayItem& Item)
					{
						const auto* Sprite = std::get_if<Presentation::FSpriteDrawItem>(&Item);
						return Sprite != nullptr && Sprite->Animation == Interface;
					}) ? 1 : 0;
				}
			}
		}
		return Bursts.size();
	};
	Play.Player().SetPowerUpPower(90.0f);
	CHECK(Watch(30) == 0);
	Play.Player().SetPowerUpPower(100.0f);
	CHECK(Watch(120) == 1);
	Play.Player().SetPowerUpPower(40.0f);
	CHECK(Watch(30) == 1);
	Play.Player().SetPowerUpPower(100.0f);
	CHECK(Watch(30) == 2);
	CHECK(bAboutHim);
	CHECK(0 < Drawn);
}

TEST_CASE("The battleship's cannon draws a line to where it aims and a marker there", "[SmallEffects][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America, EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found, Release);
	FStageRound Round;
	Round.Character = PlayerCharacter::Cornelius;
	Round.Number = 4;
	FPlay Play = FPlay::On(Found, Release, "Round/COR/2_Nebulapolis.orb", "MAPSTAGE05", Round);
	const auto Run = [&Play]
	{
		Play.Run(1);
		Play.Player().HitPoints = Play.Player().MostHitPoints();
	};
	FBattleship* Ship = nullptr;
	for (int32 Frame = 0; Frame < 600 && Ship == nullptr; ++Frame)
	{
		Run();
		ObjectsOf(Play).ForEach([&Ship](FRefinedObject& Object)
		{
			if (Object.ObjectType == FBattleship::Type && Object.Action() == BattleshipAction::SendDwarves)
			{
				Ship = static_cast<FBattleship*>(&Object);
			}
		});
	}
	REQUIRE(Ship != nullptr);

	// What it draws by itself: the box the line is cut to, the line's pieces, and the marker past the box's end.
	constexpr uint32 View = 5, Picture = 7;
	struct FLine
	{
		std::optional<Presentation::FScissorItem> Box;
		std::vector<Presentation::FSpriteDrawItem> Pieces, Marker;
		bool bBoxEnded = false;
	};
	const auto Beside = [&Ship]
	{
		Presentation::FDisplayList List;
		Ship->DrawBeside(List, View, Picture);
		const Presentation::FDisplayFrame Frame = List.FinishFrame();
		FLine Line;
		for (const Presentation::FDisplayItem& Item : Frame.Views()[View].Items)
		{
			if (const auto* Box = std::get_if<Presentation::FScissorItem>(&Item))
			{
				Line.bBoxEnded = Line.Box.has_value() && Box->Kind == static_cast<uint32>(Presentation::EScissorKind::View);
				Line.Box = Line.Box.value_or(*Box);
			}
			else if (const auto* Sprite = std::get_if<Presentation::FSpriteDrawItem>(&Item))
			{
				(Line.bBoxEnded ? Line.Marker : Line.Pieces).push_back(*Sprite);
			}
		}
		return Line;
	};
	CHECK_FALSE(Beside().Box);

	// A bar of its gauge broken, it raises its shield, then trains its cannon.
	for (int32 Frame = 0; Frame < 600 && Ship->Action() != ObjectAction::Idle; ++Frame)
	{
		Run();
	}
	REQUIRE(Ship->Action() == ObjectAction::Idle);
	const FBossGauge* Gauge = ObjectsOf(Play).Gauges().StandingFor(*Ship);
	REQUIRE(Gauge != nullptr);
	FHitRecord Hit;
	Hit.Attack = 0xA5;
	Hit.Damage = Gauge->Bar;
	Ship->TakeHit(Hit);
	FLine Line;
	for (int32 Frame = 0; Frame < 3000 && !Line.Box; ++Frame)
	{
		Run();
		Line = Beside();
	}
	REQUIRE(Line.Box);
	int32 Shown = 0, Last = -1;
	std::set<const FSpriteFrame*> Markers;
	for (int32 Frame = 0; Frame < 900; ++Frame)
	{
		CAPTURE(Frame, Ship->Action());
		Run();
		Line = Beside();
		if (Line.Pieces.empty() || Line.Marker.empty())
		{
			// Not while the ship turns.
			Last = -1;
			continue;
		}
		CHECK(Ship->Action() != ObjectAction::Turn);
		++Shown;
		REQUIRE(Line.bBoxEnded);
		CHECK(Line.Box->Kind == static_cast<uint32>(Presentation::EScissorKind::Units));
		// Shown more of by ten a frame, or less.
		const int32 Alpha = Line.Pieces.front().Colour[3];
		CHECK((Last < 0 || std::abs(Alpha - Last) <= 10));
		Last = Alpha;
		// The pieces follow each other along the line, whose end the marker is at.
		const auto& First = Line.Pieces.front().World.Rows;
		const auto& At = Line.Marker.front().World.Rows;
		const float Across = At[3][0] - First[3][0], Down = At[3][1] - First[3][1];
		const float Length = std::sqrt(Across * Across + Down * Down);
		const float Wide = std::sqrt(First[0][0] * First[0][0] + First[0][1] * First[0][1]);
		CHECK(First[0][0] / Wide == Catch::Approx(Across / Length).margin(0.01f));
		CHECK(First[0][1] / Wide == Catch::Approx(Down / Length).margin(0.01f));
		for (const Presentation::FSpriteDrawItem& Marker : Line.Marker)
		{
			Markers.insert(Marker.Frames[1]);
		}
	}
	CHECK(120 < Shown);
	CHECK(2 <= Markers.size());
	// The stage's own frame holds it too.
	const auto& Items = Play.Frame.Views()[Play.Scene->Layout().CharacterView.value()].Items;
	CHECK(std::ranges::any_of(Items, [](const Presentation::FDisplayItem& Item)
	{
		const auto* Box = std::get_if<Presentation::FScissorItem>(&Item);
		return Box != nullptr && Box->Kind == static_cast<uint32>(Presentation::EScissorKind::Units);
	}) == Line.Box.has_value());
}
