#include "Simulation/Classic/ClassicFoe.h"

#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicItems.h"
#include "Simulation/Classic/ClassicTurning.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/StageCameraShake.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr float NoLength = 1.1920929e-07f;

		/** The foes there are: the scripts' name for each, its number, its art and its icon. */
		struct FKnownFoe
		{
			std::string_view Name;
			uint16 Kind = 0;
			FClassicArtFiles Art;
			FClassicIconFiles Icon;
			/** Other variants', and of what it lets go. */
			std::array<FClassicArtFiles, 4> Others{};
		};
		constexpr FKnownFoe KnownFoes[] = {
			{"belial", ClassicFoeKinds::Belial, ClassicFoeData::Belials[0].Art, {{"BELIAL_ICON.MBS", "BELIAL_ICON.FTX"}, -13}},
			{"unicornknight", ClassicFoeKinds::UnicornKnight, ClassicFoeData::UnicornKnights[0].Art,
				{{"UNICORNKNIGHT_ICON.MBS", "UNICORNKNIGHT_ICON.FTX"}, -12}},
			{"elfknight", ClassicFoeKinds::ElfKnight, ClassicFoeData::ElfKnights[0].Art, {{"ELFKNIGHT_ICON.MBS", "ELFKNIGHT_ICON.FTX"}, -9}},
			{"butterfly", ClassicFoeKinds::Butterfly, {"EFFECT.MBS", "EFFECT.FTX"}, {{"ONMEMORY_ICON.MBS", "ONMEMORY_ICON.FTX"}, 0}},
			{"elfhunter", ClassicFoeKinds::ElfHunter, ClassicFoeData::FlyingElves[0].Art, {{"ELFHUNTER_ICON.MBS", "ELFHUNTER_ICON.FTX"}, -11}},
			{"elfwitch", ClassicFoeKinds::ElfWitch, ClassicFoeData::FlyingElves[1].Art, {{"ELFHUNTER_ICON.MBS", "ELFHUNTER_ICON.FTX"}, -12}},
			{"paladin", ClassicFoeKinds::Paladin, ClassicFoeData::ElfKnights[1].Art, {{"ELFKNIGHT_ICON.MBS", "ELFKNIGHT_ICON.FTX"}, -9}},
			{"goblin", ClassicFoeKinds::Goblin, ClassicFoeData::Goblins[0].Art, {{"GOBLIN_ICON.MBS", "GOBLIN_ICON.FTX"}, 0}},
			{"ooze", ClassicFoeKinds::Ooze, ClassicFoeData::Oozes[0].Art, {{"ONMEMORY_ICON.MBS", "ONMEMORY_ICON.FTX"}, 0}},
			{"frogger", ClassicFoeKinds::Frogger, ClassicFoeData::Froggers[0].Art, {{"ONMEMORY_ICON.MBS", "ONMEMORY_ICON.FTX"}, -16}},
			{"grizzly", ClassicFoeKinds::Grizzly, ClassicFoeData::Grizzlies[0].Art, {{"GRIZZLY_ICON.MBS", "GRIZZLY_ICON.FTX"}, -12}},
			{"beehive", ClassicFoeKinds::Beehive, ClassicFoeData::Bees[0].Art, {{"BEEHIVE_ICON.MBS", "BEEHIVE_ICON.FTX"}, 0}},
			{"manticora", ClassicFoeKinds::Manticora, ClassicFoeData::Manticoras[0].Art, {{"MANTICORA_ICON.MBS", "MANTICORA_ICON.FTX"}, -14}},
			{"velbet_enemy", ClassicFoeKinds::Velvet, ClassicFoeData::VelvetFoes[0].Art, {{"VELBET_ENEMY_ICON.MBS", "VELBET_ENEMY_ICON.FTX"}, -14}},
			{"troll", ClassicFoeKinds::Troll, ClassicFoeData::Trolls[0].Art, {{"TROLL_ICON.MBS", "TROLL_ICON.FTX"}, 0}},
			{"trolls", ClassicFoeKinds::SmallTroll, ClassicFoeData::SmallTrolls[0].Art, {{"TROLLS_ICON.MBS", "TROLLS_ICON.FTX"}, -13}},
			{"griffon", ClassicFoeKinds::Griffon, ClassicFoeData::Griffons[0].Art, {{"GRIFFON_ICON.MBS", "GRIFFON_ICON.FTX"}, -15}},
			{"valkyrie", ClassicFoeKinds::Valkyrie, ClassicFoeData::Valkyries[0].Art, {{"VALKYIE_ICON.MBS", "VALKYIE_ICON.FTX"}, -13},
				{ClassicFoeData::Valkyries[1].Art}},
			{"bugbear", ClassicFoeKinds::Bugbear, ClassicFoeData::Bugbears[0].Art, {{"BUGBEAR_ICON.MBS", "BUGBEAR_ICON.FTX"}, 0}},
			{"berserker", ClassicFoeKinds::Berserker, ClassicFoeData::Berserkers[0].Art, {{"BERSERKER_ICON.MBS", "BERSERKER_ICON.FTX"}, -11}},
			{"brigand", ClassicFoeKinds::Brigand, ClassicFoeData::Brigands[0].Art, {{"BRIGAND_ICON.MBS", "BRIGAND_ICON.FTX"}, -10},
				{{{"BRIGAND.MBS", "BRIGAND.FTX"}}}},
			{"valkyrie_a", ClassicFoeKinds::BrigandValkyrie, ClassicFoeData::Brigands[1].Art, {{"VALKYIE_ANOTHER_ICON.MBS", "VALKYIE_ANOTHER_ICON.FTX"}, -13}},
			{"dwarf", ClassicFoeKinds::Dwarf, ClassicFoeData::Dwarfs[0].Art, {{"DWARF_ICON.MBS", "DWARF_ICON.FTX"}, -7}},
			{"*dwarfbomb", ClassicFoeKinds::DwarfBomb, ClassicFoeData::Dwarfs[1].Art, {{"DWARF_ICON.MBS", "DWARF_ICON.FTX"}, 0}},
			{"gargoyle", ClassicFoeKinds::Gargoyle, ClassicFoeData::Gargoyles[0].Art, {{"GARGOYLE_ICON.MBS", "GARGOYLE_ICON.FTX"}, -12}},
			{"creeps", ClassicFoeKinds::Creeps, {"GHOULS.MBS", "GHOULS.FTX"}, {{"GHOULS_ICON.MBS", "GHOULS_ICON.FTX"}, -1}},
			{"axeknight", ClassicFoeKinds::AxeKnight, ClassicFoeData::AxeKnights[0].Art, {{"AXEKNIGHT_ICON.MBS", "AXEKNIGHT_ICON.FTX"}, -12}},
			{"warrior", ClassicFoeKinds::Warrior, ClassicFoeData::Warriors[0].Art, {{"WARRIOR_ICON.MBS", "WARRIOR_ICON.FTX"}, -14}},
			{"*warrior_parts", ClassicFoeKinds::WarriorAxe, {"WARRIOR.MBS", "WARRIOR.FTX"}, {{"WARRIOR_ICON.MBS", "WARRIOR_ICON.FTX"}, 0}},
			{"darkstalker", ClassicFoeKinds::Darkstalker, ClassicFoeData::Geists[0].Art, {{"GEIST_ICON.MBS", "GEIST_ICON.FTX"}, 0}},
			{"geist", ClassicFoeKinds::Geist, ClassicFoeData::Geists[1].Art, {{"GEIST_ICON.MBS", "GEIST_ICON.FTX"}, 0}},
			{"ordyne", ClassicFoeKinds::Ordyne, ClassicFoeData::Ordynes[0].Art, {{"ORDYNE_ICON.MBS", "ORDYNE_ICON.FTX"}, -11}},
			{"volcane", ClassicFoeKinds::Volcane, ClassicFoeData::Volcanes[0].Art, {{"VOLCANE_ICON.MBS", "VOLCANE_ICON.FTX"}, 0}},
			{"burning", ClassicFoeKinds::Burning, ClassicFoeData::Burnings[0].Art, {{"ONMEMORY_ICON.MBS", "ONMEMORY_ICON.FTX"}, -3}},
			{"vulcan", ClassicFoeKinds::Vulcan, ClassicFoeData::Vulcans[0].Art, {{"VULCAN00_ICON.MBS", "VULCAN00_ICON.FTX"}, -12},
				{{{"VULCAN.MBS", "VULCAN.FTX"}}}},
			{"wagner", ClassicFoeKinds::Wagner, ClassicFoeData::Wagners[0].Art, {{"WAGNER_ICON.MBS", "WAGNER_ICON.FTX"}, 0},
				{{{"WAGNER.MBS", "WAGNER.FTX"}, {"EFFECT.MBS", "EFFECT.FTX"}}}},
			{"*wagner_effect", ClassicFoeKinds::WagnerThing, {"WAGNER.MBS", "WAGNER.FTX"}, {{"WAGNER_ICON.MBS", "WAGNER_ICON.FTX"}, 0}},
			{"galon", ClassicFoeKinds::Galon, ClassicFoeData::Galons[0].Art, {},
				{{{"GALON.MBS", "GALON.FTX"}, {"GALON_1.MBS", "GALON.FTX"}, {"EFFECT.MBP", "EFFECT.FTP"}, ClassicFoeData::Wraiths[0].Art}}},
			{"darkover", ClassicFoeKinds::Darkover, {"DARKOVER.MBS", "DARKOVER.FTX"}, {}, {{ClassicFoeData::Darkovers[0].Art, {"EFFECT.MBS", "EFFECT.FTX"}}}},
			{"onyx", ClassicFoeKinds::Onyx, ClassicFoeData::Onyxes[0].Art, {{"ONYX_ICON.MBS", "ONYX_ICON.FTX"}, 0}, {{{"ONYX.MBS", "ONYX.FTX"}}}},
			{"*onyx_", ClassicFoeKinds::OnyxThing, ClassicFoeData::Onyxes[1].Art, {{"ONYX_ICON.MBS", "ONYX_ICON.FTX"}, 0}},
			{"leavanthan", ClassicFoeKinds::Leavanthan, ClassicFoeData::Leavanthans[0].Art, {},
				{{{"EFFECT.MBS", "EFFECT.FTX"}, ClassicFoeData::Leavanthans[1].Art}}},
			{"cauldron", ClassicFoeKinds::Cauldron, ClassicFoeData::Cauldrons[0].Art, {}, {{ClassicFoeData::Cauldrons[1].Art, {"EFFECT.MBS", "EFFECT.FTX"}}}},
			{"salamander", ClassicFoeKinds::Salamander, ClassicFoeData::Salamanders[0].Art, {{"SALAMANDER_ICON.MBS", "SALAMANDER_ICON.FTX"}, 0},
				{{ClassicFoeData::Salamanders[1].Art, {"SALAMANDER.MBS", "SALAMANDER.FTX"}, {"SALAMANDERELDER.MBS", "SALAMANDERELDER.FTX"}}}},
			{"leavanthan_egg", ClassicFoeKinds::LeavanthanEgg, ClassicFoeData::LeavanthanEggs[0].Art, {{"LEAVANTHANEGG_ICON.MBS", "LEAVANTHANEGG_ICON.FTX"}, -15},
				{{{"LEAVANTHANEGG.MBS", "LEAVANTHANEGG.FTX"}}}},
			{"mercedes_enemy", ClassicFoeKinds::Mercedes, ClassicFoeData::MercedesFoes[0].Art, {{"MERCEDES_ENEMY_ICON.MBS", "MERCEDES_ENEMY_ICON.FTX"}, 0},
				{{{"ONMEMORY.MBS", "ONMEMORY.FTX"}}}},
			{"ghouls_dog", ClassicFoeKinds::GhoulDog, ClassicFoeData::Ghouls[0].Art, {{"GHOULS_ICON.MBS", "GHOULS_ICON.FTX"}, -13}},
			{"ghouls_bird", ClassicFoeKinds::GhoulBird, ClassicFoeData::Ghouls[1].Art, {{"GHOULS_ICON.MBS", "GHOULS_ICON.FTX"}, 0}},
			{"ghouls_fish", ClassicFoeKinds::GhoulFish, ClassicFoeData::Ghouls[2].Art, {{"GHOULS_ICON.MBS", "GHOULS_ICON.FTX"}, 1}},
			{"oswald_enemy", ClassicFoeKinds::Oswald, ClassicFoeData::OswaldFoes[0].Art, {{"OSWALD_ENEMY_ICON.MBS", "OSWALD_ENEMY_ICON.FTX"}, -12},
				{{{"OSWALD_ENEMY.MBS", "OSWALD_ENEMY.FTX"}, {"ONMEMORY.MBS", "ONMEMORY.FTX"}}}},
			{"penitente", ClassicFoeKinds::Penitente, ClassicFoeData::Penitentes[0].Art, {{"PENITENTE_ICON.MBS", "PENITENTE_ICON.FTX"}, -14}},
			{"wraith", ClassicFoeKinds::Wraith, ClassicFoeData::Wraiths[0].Art, {{"WRAITH_ICON.MBS", "WRAITH_ICON.FTX"}, -12}},
			{"odet", ClassicFoeKinds::Odette, ClassicFoeData::Odettes[0].Art, {{"ODET_ICON.MBS", "ODET_ICON.FTX"}, -9}},
			{"sorcerer", ClassicFoeKinds::Sorcerer, ClassicFoeData::Skulldies[0].Art, {{"SORSAL_ICON.MBS", "SORSAL_ICON.FTX"}, -13},
				{{{"SORSAL.MBS", "SORSAL.FTX"}, {"WIZERDEYE.MBS", "WIZERDEYE.FTX"}}}},
			{"mage", ClassicFoeKinds::Mage, ClassicFoeData::Skulldies[1].Art, {{"MAGE_ICON.MBS", "MAGE_ICON.FTX"}, -13},
				{{{"SORSAL.MBS", "SORSAL.FTX"}, {"WIZERDEYE.MBS", "WIZERDEYE.FTX"}}}},
			{"verdo", ClassicFoeKinds::Verdo, ClassicFoeData::Skulldies[2].Art, {{"SORSAL_ICON.MBS", "SORSAL_ICON.FTX"}, -13},
				{{{"SORSAL.MBS", "SORSAL.FTX"}, {"WIZERDEYE.MBS", "WIZERDEYE.FTX"}}}},
			{"skulldy", ClassicFoeKinds::Skulldy, ClassicFoeData::Skulldies[3].Art, {{"MAGE_ICON.MBS", "MAGE_ICON.FTX"}, -13},
				{{{"SKULLDY.MBS", "SKULLDY.FTX"}, {"WIZERDEYE.MBS", "WIZERDEYE.FTX"}}}},
			{"wizardeye", ClassicFoeKinds::WizardEye, ClassicFoeData::WizardEyes[0].Art, {{"WIZERDEYE_ICON.MBS", "WIZERDEYE_ICON.FTX"}, 0}},
			{"flinge", ClassicFoeKinds::Flinge, ClassicFoeData::Flinges[0].Art, {{"ONMEMORY_ICON.MBS", "ONMEMORY_ICON.FTX"}, 0}},
			{"mandragora", ClassicFoeKinds::Mandragora, ClassicFoeData::Mandragoras[0].Art, {{"ONMEMORY_ICON.MBS", "ONMEMORY_ICON.FTX"}, 0}},
			{"bee", ClassicFoeKinds::Bee, ClassicFoeData::Bees[1].Art, {{"BEEHIVE_ICON.MBS", "BEEHIVE_ICON.FTX"}, -8}},
		};

		const FKnownFoe* FindKnown(uint16 Kind)
		{
			const auto Found = std::ranges::find(KnownFoes, Kind, &FKnownFoe::Kind);
			return Found == std::end(KnownFoes) ? nullptr : &*Found;
		}
	}

	FClassicWard::FClassicWard(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicArtFiles& Files, int32 Shows)
		: FClassicCharacter(InWorld, InFlags, {.Life = 0, .Firmness = 0, .Unrest = 0, .Halt = 0, .Nature = NatureOfThings})
	{
		bOfNoKind = bNoShadow = true;
		UseArt(World.FindArt(Files));
		if (0 <= Shows) { SetAnimation(Shows); }
		SetLayer(0);
	}

	FClassicFoe::FClassicFoe(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicFoeKind& InKind)
		: FClassicCharacter(InWorld, InFlags, InKind.Body), OwnKind(InKind)
	{
		SetTeam(EClassicTeam::Foe);
		bOfNoKind = InKind.Number == 0;
		UseArt(World.FindArt(InKind.Art));
		if (const FKnownFoe* const Known = FindKnown(InKind.Number); Known != nullptr && !Known->Icon.Art.Animations.empty()) { SetIcon(Known->Icon); }
	}

	const FClassicLeavings* FClassicFoe::Leavings() const { return FindClassicLeavings(Kind()); }

	void FClassicFoe::Do()
	{
		Reflect();
		bool bOver = false;
		do
		{
			bMovesOn = false;
			bOver = Carry(State());
			Now &= Lasting;
		}
		while (!bOver && bMovesOn);
		if (!bOver) { return; }
		Held = 0;
		if (!StateGiven()) { Choose(); }
	}

	void FClassicFoe::ChooseFirst()
	{
		if (!StateGiven()) { Choose(); }
	}

	uint8 FClassicFoe::PlanOf(std::size_t Row, uint32 Drawn) const
	{
		const FClassicPlans* Plans = OwnKind.Plans[Row];
		return Plans == nullptr ? uint8{0} : (*Plans)[Drawn % Plans->size()];
	}

	uint8 FClassicFoe::DrawPlan(uint8 From)
	{
		const std::size_t Row = static_cast<std::size_t>(Life() * 3 / MostLife()) + static_cast<std::size_t>(From) * FClassicFoeKind::LivesLeft;
		if (OwnKind.Plans[Row] == nullptr) { return 0; }
		SetState(PlanOf(Row, static_cast<uint32>(Draw())));
		return State();
	}

	uint8 FClassicFoe::NextPlan(uint8 From)
	{
		constexpr int32 MostDraws = 3;
		const uint8 Before = StateBefore();
		const int32 Draws = Before == State() ? MostDraws : 1;
		uint8 Plan = Before;
		for (int32 Drawn = 0; Drawn < Draws && (Drawn == 0 || Plan == Before); ++Drawn) { Plan = DrawPlan(From); }
		return Plan;
	}

	bool FClassicFoe::HasRested()
	{
		if (Begins()) { Until = RestsFor(); }
		return Until <= Steps();
	}

	bool FClassicFoe::FZone::Holds(const FPoint& Of, float Towards, const FPoint& At) const
	{
		const float Across = At[0] - Of[0], Down = At[1] - Of[1];
		const bool bWithin = 0.0f < Towards ? Left <= Across && Across <= Right : -Right <= Across && Across <= -Left;
		return bWithin && Top <= Down && Down <= Bottom;
	}

	FClassicFoe::FPoint FClassicFoe::PlaceIn(const FZone& Zone, float Towards, const FPoint& Of)
	{
		const float Across = Between(Zone.Left, Zone.Right) * Towards;
		return {Across + Of[0], (Zone.Bottom - Zone.Top <= Boundless ? Between(Zone.Top, Zone.Bottom) : 0.0f) + Of[1]};
	}

	FClassicFoe::FPoint FClassicFoe::NearGround(const FPoint& At, float Under, float From, float By)
	{
		if (Under <= At[1]) { return At; }
		const float Above = Under - At[1];
		return {At[0], At[1] + (Above <= From ? Above - Above * By / From : Above - By)};
	}

	FClassicFoe::FZone::EWhere FClassicFoe::WhereIn(const FZone& Zone) const
	{
		if (Her() == nullptr) { return FZone::OffHeight; }
		const float Off = (Her()->Place[0] - Place[0]) * Side, Down = Her()->Place[1] - Place[1];
		if (Off < Zone.Left) { return FZone::TooNear; }
		if (Zone.Right < Off) { return FZone::Beyond; }
		if (Down < Zone.Top || Zone.Bottom < Down) { return FZone::OffHeight; }
		const float Quarter = (Zone.Right - Zone.Left) * 0.25f;
		if (Quarter * 3.0f + Zone.Left < Off) { return FZone::Farthest; }
		if (Quarter * 2.0f + Zone.Left < Off) { return FZone::Far; }
		return Quarter + Zone.Left < Off ? FZone::Near : FZone::Nearest;
	}

	bool FClassicFoe::Row(std::span<const uint8> Moves)
	{
		if (Moves.size() <= Part()) { return true; }
		if (!Carry(Moves[Part()])) { return false; }
		if (Part() + 1u == Moves.size() || StateGiven()) { return true; }
		Next();
		bMovesOn = true;
		return false;
	}

	void FClassicFoe::TurnsToHer(uint8 InPart)
	{
		if (Part() == InPart && Begins() && Her() != nullptr) { Press(WayTo(HerX())); }
	}

	bool FClassicFoe::IsAhead(float X) const
	{
		const uint32 Ways = Presses() & AnyWay;
		return Ways == 0 || Ways == AnyWay || WayTo(X) == Ways;
	}

	bool FClassicFoe::TurnsTo(float Way, int32 Turning)
	{
		if (Way != 0.0f && Way != Side)
		{
			Face(Way);
			Restart(Turning);
			return false;
		}
		return Animation() != Shown(Turning) || AnimationOver();
	}

	bool FClassicFoe::TurnsToGoal(int32 Turning)
	{
		constexpr float CloseTo = 1.0f;
		const float Off = Goal[0] - Place[0];
		return TurnsTo(std::fabs(Off) <= CloseTo ? 0.0f : Off < 0.0f ? -1.0f : 1.0f, Turning);
	}

	bool FClassicFoe::TurnsAwayFromGoal(int32 Turning) { return TurnsTo(Goal[0] < Place[0] ? 1.0f : -1.0f, Turning); }

	void FClassicFoe::AimsAtHer() { Goal = Her() != nullptr ? Her()->Middle() : FPoint{}; }

	bool FClassicFoe::WalksToGoal(int32 Walking, float By, float Most)
	{
		Play(Walking);
		Push(SideOf(Goal[0]) == Side ? By : -By, std::min(std::fabs(Goal[0] - Place[0]), Most));
		return Place[0] + Speed[0] == Goal[0];
	}

	bool FClassicFoe::FliesToGoal(float By, float Most)
	{
		constexpr float IsThereWithin = 1.0f;
		const FPoint Way{Goal[0] - Place[0], Goal[1] - Place[1]};
		const float Off = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
		if (Off <= By || Off <= IsThereWithin)
		{
			Place = Goal;
			return true;
		}
		for (std::size_t Axis = 0; Axis < Way.size(); ++Axis) { Speed[Axis] += Way[Axis] * (By / Off); }
		const float Fast = std::sqrt(Speed[0] * Speed[0] + Speed[1] * Speed[1]);
		if (Most < Fast) { Speed = Fast < NoLength ? FPoint{} : FPoint{Speed[0] * (Most / Fast), Speed[1] * (Most / Fast)}; }
		return false;
	}

	float FClassicFoe::TurnsFlightTo(const FPoint& At, float Most, float Within)
	{
		constexpr float HalfTurn = std::numbers::pi_v<float>, WholeTurn = 2.0f * HalfTurn;
		const auto Angle = [](const FPoint& Way)
		{
			const float Up = Atan2f(-Way[1], Way[0]);
			return (0.0f < Up ? WholeTurn : -0.0f) - Up;
		};
		float Rest = Angle({World.Around(At[0]) - Place[0], At[1] - Place[1]}) - Angle(Speed);
		if (HalfTurn < Rest) { Rest -= WholeTurn; }
		if (Rest < -HalfTurn) { Rest += WholeTurn; }
		if (Within <= std::fabs(Rest)) { return Rest; }
		const float By = std::clamp(Rest, -Most, Most);
		Speed = ClassicTurning::Swung(Speed, By);
		TurnToFlight();
		return Rest - By;
	}

	void FClassicFoe::ShakeView(const FCameraShakeWave& Wave) const
	{
		if (World.Fight != nullptr) { World.Fight->ShakeView(Wave); }
	}

	void FClassicFoe::SteadyView() const
	{
		if (World.Fight != nullptr) { World.Fight->SteadyView(); }
	}

	FClassicCharacter* FClassicFoe::Her() const { return World.Played; }
	float FClassicFoe::HerX() const { return Her() != nullptr ? Her()->Place[0] : Place[0]; }

	bool FClassicFoe::IsAfterMercedes() const
	{
		constexpr int32 Mercedes = 0x1F;
		return Her() != nullptr && Her()->Character() == Mercedes;
	}

	int32 FClassicFoe::ShotsAbout() const
	{
		constexpr int32 ShotOfMercedes = 0x20;
		if (!IsAfterMercedes()) { return 0; }
		return static_cast<int32>(std::ranges::count_if(World.Listed(), [](const auto& Actor)
		{
			const FClassicCharacter* const Each = Actor->AsCharacter();
			return Each != nullptr && Each->Character() == ShotOfMercedes;
		}));
	}

	bool FClassicFoe::IsWithin(float Ahead, float Behind) const
	{
		if (Her() == nullptr) { return false; }
		const float X = NearerX(HerX());
		if (Side < 0.0f) { std::swap(Ahead, Behind); }
		return Place[0] - Behind < X && X < Place[0] + Ahead;
	}

	float FClassicFoe::NearerX(float X) const
	{
		if (!World.bGoesRound) { return X; }
		const float Half = World.Width * 0.5f;
		while (X < Place[0] - Half) { X += World.Width; }
		while (Place[0] + Half <= X) { X -= World.Width; }
		return X;
	}

	uint32 FClassicFoe::WaysTo(const FPoint& There) const
	{
		return (Place[0] < There[0] ? GoesRight : There[0] < Place[0] ? GoesLeft : 0u) | (Place[1] < There[1] ? GoesDown : There[1] < Place[1] ? GoesUp : 0u);
	}
	uint32 FClassicFoe::WaysPast(const FPoint& There) const
	{
		constexpr float Within = 1.0f;
		return (There[0] <= Place[0] + Within ? GoesRight : 0u) | (Place[0] - Within <= There[0] ? GoesLeft : 0u)
			| (There[1] <= Place[1] + Within ? GoesDown : 0u) | (Place[1] - Within <= There[1] ? GoesUp : 0u);
	}

	float FClassicFoe::OffTo(float X) const { return std::fabs(Place[0] - NearerX(X)); }
	float FClassicFoe::OffHer() const { return Her() != nullptr ? OffTo(HerX()) : Boundless; }
	float FClassicFoe::StraightToHer() const
	{
		const FClassicCharacter* She = Her();
		if (She == nullptr) { return Boundless; }
		const float Across = Place[0] - She->Place[0], Down = Place[1] - She->Place[1];
		return std::sqrt(Across * Across + Down * Down);
	}

	float FClassicFoe::LobAcross(float Angle, const FPoint& Way) const { return World.Within(Way[0]) + (Cosf(Angle) < 0.0f ? -World.Width : 0.0f); }

	float FClassicFoe::LobSpeed(float Angle, float Gravity, const FPoint& Way) const
	{
		const float Cosine = Cosf(Angle), Sine = Sinf(Angle), Across = LobAcross(Angle, Way);
		return std::fabs(Across * std::sqrt(Gravity / std::fabs((Cosine + Cosine) * (Across * Sine - Cosine * Way[1]))));
	}

	bool FClassicFoe::PlaysOut(std::initializer_list<int32> Animations)
	{
		if (Animations.size() <= Beat()) { return true; }
		const int32 Animation = Animations.begin()[Beat()];
		if (Beat() == 0 && BeatSteps() == 0) { Restart(Animation); }
		else { Play(Animation); }
		if (!AnimationOver()) { return false; }
		if (Beat() + 1u == Animations.size()) { return true; }
		EnterBeat(static_cast<uint8>(Beat() + 1));
		Restart(Animations.begin()[Beat()]);
		return false;
	}

	int32 FClassicFoe::LobSteps(float Angle, float Gravity, const FPoint& Way) const
	{
		const float Over = Tanf(Angle) * LobAcross(Angle, Way) - Way[1];
		return TruncateToInt32(std::sqrt((Over + Over) / Gravity));
	}

	void FClassicFoe::Play(int32 Index)
	{
		if (Animation() != Shown(Index)) { Restart(Index); }
	}

	void FClassicFoe::RestartEither(int32 Index, int32 Other, int32 OnceIn) { Restart(Draw() % OnceIn == 0 ? Other : Index); }

	void FClassicFoe::MoveBy(const FClassicFoeMotion& Motion)
	{
		const float Across = ShareOfWay(0), Down = ShareOfWay(1);
		if (Presses(FallsDown | FallsNow) && !Presses(Aloft))
		{
			if (Fall(Motion.Gravity, Motion.MostFall))
			{
				Now |= IsDown;
				if (Presses(KeepsGoing) || !Presses(SlowsDown | SlowsDownNow)) { return; }
				Slow(Across * Motion.Slows, Across * Motion.SlowsTo);
				Now = Speed[0] == 0.0f ? Now | IsAtRest : Now & ~IsAtRest;
				return;
			}
		}
		else { Hover(Down * Motion.Hovers, Down * Motion.HoversTo); }
		Now &= ~IsDown;
		if (!Presses(SlowsAloft | SlowsAloftNow) || Presses(KeepsFlying)) { return; }
		Now = Slow(Across * Motion.Slows, Across * Motion.SlowsTo) ? Now | IsAtRest : Now & ~IsAtRest;
	}

	void FClassicFoe::GoBy(const FClassicFoeMotion& Motion)
	{
		if (!Presses(AnyWay)) { return; }
		const bool bBack = Presses(GoesLeft) ? 0.0f < Side : Side < 0.0f;
		const float Share = ShareOfWay(0);
		Push(Share * (bBack ? -1.0f : 1.0f) * Motion.Gain, Share * Motion.Most);
	}

	void FClassicFoe::RiseBy(const FClassicFoeMotion& Motion)
	{
		if (!Presses(GoesUp | GoesDown)) { return; }
		const float Share = ShareOfWay(1);
		FClassicActor::Lift(Share * (Presses(GoesUp) ? -1.0f : 1.0f) * Motion.Lifts, Share * Motion.MostLift);
	}

	float FClassicFoe::ShareOfWay(std::size_t Axis) const
	{
		if (!Presses(GoesStraight)) { return 1.0f; }
		const FPoint Way{Goal[0] - Place[0], Goal[1] - Place[1]};
		const float Off = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
		return Off < NoLength ? 0.0f : std::fabs(Way[Axis] * (1.0f / Off));
	}

	bool FClassicFoe::TurnsAbout(int32 Index)
	{
		if (!BeatBegins()) { return AnimationOver(); }
		if (!PressesBack()) { return true; }
		Face(-Side);
		Restart(Index);
		return false;
	}

	bool FClassicFoe::Blown(std::span<const int16> Animations)
	{
		enum : uint8 { Flies, Rises, Falls, Lands };
		const auto Shows = [&]
		{
			if (Animations.size() <= Beat()) { return; }
			if (Beat() == Flies && BeatSteps() == 0) { Restart(Animations[Flies]); }
			else { Play(Animations[Beat()]); }
		};
		Shows();
		bool bOver = false;
		switch (Beat())
		{
			case Flies:
			case Lands: bOver = AnimationOver(); break;
			case Rises: bOver = 0.0f <= Speed[1]; break;
			case Falls: bOver = Presses(IsDown); break;
			default: break;
		}
		if (!bOver) { return false; }
		if (Beat() == Lands) { return true; }
		EnterBeat(static_cast<uint8>(Beat() + 1));
		Shows();
		return false;
	}

	std::array<float, 2> PlaceOnCurve(std::span<const FClassicBend> Bends, int32 Gone)
	{
		for (std::size_t Index = 0; Index + 1 < Bends.size(); ++Index)
		{
			const FClassicBend& One = Bends[Index];
			const FClassicBend& Next = Bends[Index + 1];
			if (One.Steps < Gone || One.Steps < 1)
			{
				Gone -= One.Steps;
				continue;
			}
			const float T = static_cast<float>(Gone) * (1.0f / static_cast<float>(One.Steps)), Square = T * T, Cube = Square * T;
			const float Here = Cube + Cube - Square * 3.0f + 1.0f, There = Square * 3.0f - (Cube + Cube);
			const float Parts = Cube - (Square + Square) + T, Comes = Cube - Square;
			std::array<float, 2> Is{};
			for (std::size_t Axis = 0; Axis < Is.size(); ++Axis)
			{
				Is[Axis] = Here * One.At[Axis] + Parts * One.Goes[Axis] + There * Next.At[Axis] + Comes * Next.Goes[Axis];
			}
			return Is;
		}
		return Bends.back().At;
	}

	float TurnedTo(float From, float To, float Most, float Near)
	{
		constexpr float Pi = std::numbers::pi_v<float>, WholeTurn = 2.0f * Pi;
		if (std::fabs(From - To) < Near) { return From; }
		const float Now = From + WholeTurn, Then = To + WholeTurn;
		const float Less = Then - Now - (Now < Then ? WholeTurn : 0.0f), More = Now - Then - (Then < Now ? WholeTurn : 0.0f);
		float Turned = To;
		if (Less <= More)
		{
			if (More + Most <= 0.0f) { Turned = From + Most; }
		}
		else if (Less + Most <= 0.0f) { Turned = From - Most; }
		if (Pi < Turned) { Turned -= WholeTurn; }
		if (Turned < -Pi) { Turned += WholeTurn; }
		return Turned;
	}

	std::optional<uint16> FindClassicFoe(std::string_view Name)
	{
		const auto Found = std::ranges::find_if(KnownFoes, [Name](const FKnownFoe& Each) { return HasClassicName(Each.Name, Name); });
		return Found == std::end(KnownFoes) ? std::nullopt : std::optional(Found->Kind);
	}

	std::vector<FClassicArtFiles> ClassicFoeArts(uint16 Kind)
	{
		const FKnownFoe* const Known = FindKnown(Kind);
		if (Known == nullptr) { return {}; }
		std::vector<FClassicArtFiles> Files{Known->Art};
		if (!Known->Icon.Art.Animations.empty()) { Files.push_back(Known->Icon.Art); }
		std::ranges::copy_if(Known->Others, std::back_inserter(Files), [](const FClassicArtFiles& Each) { return !Each.Animations.empty(); });
		return Files;
	}

	std::unique_ptr<FClassicFoe> MakeClassicFoe(FClassicWorld& World, const FClassicFlags& Flags, uint16 Kind, int32 Variant)
	{
		switch (Kind)
		{
			case ClassicFoeKinds::Belial: return MakeClassicBelial(World, Flags);
			case ClassicFoeKinds::UnicornKnight: return MakeClassicUnicornKnight(World, Flags);
			case ClassicFoeKinds::ElfKnight: return MakeClassicElfKnight(World, Flags, Variant);
			case ClassicFoeKinds::Butterfly: return MakeClassicButterfly(World, Flags);
			case ClassicFoeKinds::Ooze: return MakeClassicOoze(World, Flags, Variant);
			case ClassicFoeKinds::Paladin: return MakeClassicElfKnight(World, Flags, 1);
			case ClassicFoeKinds::ElfHunter: return MakeClassicElfHunter(World, Flags);
			case ClassicFoeKinds::ElfWitch: return MakeClassicElfWitch(World, Flags);
			case ClassicFoeKinds::Sheep: return MakeClassicSheep(World, Flags);
			case ClassicFoeKinds::Hen: return MakeClassicHen(World, Flags);
			case ClassicFoeKinds::Goblin: return MakeClassicGoblin(World, Flags, Variant);
			case ClassicFoeKinds::Frogger: return MakeClassicFrogger(World, Flags);
			case ClassicFoeKinds::Grizzly: return MakeClassicGrizzly(World, Flags);
			case ClassicFoeKinds::Beehive: return MakeClassicBeehive(World, Flags, Variant);
			case ClassicFoeKinds::Bee: return MakeClassicBee(World, Flags);
			case ClassicFoeKinds::Mandragora: return MakeClassicMandragora(World, Flags, Variant);
			case ClassicFoeKinds::Manticora: return MakeClassicManticora(World, Flags);
			case ClassicFoeKinds::Velvet: return MakeClassicVelvetFoe(World, Flags);
			case ClassicFoeKinds::Troll: return MakeClassicTroll(World, Flags, Variant);
			case ClassicFoeKinds::Griffon: return MakeClassicGriffon(World, Flags);
			case ClassicFoeKinds::Flinge: return MakeClassicFlinge(World, Flags, Variant);
			case ClassicFoeKinds::Bugbear: return MakeClassicBugbear(World, Flags);
			case ClassicFoeKinds::Berserker: return MakeClassicBerserker(World, Flags);
			case ClassicFoeKinds::Valkyrie: return MakeClassicValkyrie(World, Flags, Variant);
			case ClassicFoeKinds::Brigand: return MakeClassicBrigand(World, Flags);
			case ClassicFoeKinds::BrigandValkyrie: return MakeClassicBrigandValkyrie(World, Flags, Variant);
			case ClassicFoeKinds::AxeKnight: return MakeClassicAxeKnight(World, Flags);
			case ClassicFoeKinds::Dwarf: return MakeClassicDwarf(World, Flags);
			case ClassicFoeKinds::Gargoyle: return MakeClassicGargoyle(World, Flags, Variant);
			case ClassicFoeKinds::Creeps: return MakeClassicCreeps(World, Flags, Variant);
			case ClassicFoeKinds::Warrior:
			case ClassicFoeKinds::WarriorAxe: return MakeClassicWarrior(World, Flags, Variant);
			case ClassicFoeKinds::SmallTroll: return MakeClassicSmallTroll(World, Flags);
			case ClassicFoeKinds::Darkstalker: return MakeClassicGeist(World, Flags, Variant);
			case ClassicFoeKinds::Geist: return MakeClassicGeist(World, Flags, 1);
			case ClassicFoeKinds::Volcane: return MakeClassicVolcane(World, Flags);
			case ClassicFoeKinds::Burning: return MakeClassicBurning(World, Flags, Variant);
			case ClassicFoeKinds::Vulcan: return MakeClassicVulcan(World, Flags);
			case ClassicFoeKinds::Wagner: return MakeClassicWagner(World, Flags);
			case ClassicFoeKinds::WagnerThing: return MakeClassicWagnerThing(World, Flags, Variant);
			case ClassicFoeKinds::Galon: return MakeClassicGalon(World, Flags);
			case ClassicFoeKinds::Darkover: return MakeClassicDarkover(World, Flags, Variant);
			case ClassicFoeKinds::Onyx: return MakeClassicOnyx(World, Flags);
			case ClassicFoeKinds::Leavanthan: return MakeClassicLeavanthan(World, Flags);
			case ClassicFoeKinds::Cauldron: return MakeClassicCauldron(World, Flags);
			case ClassicFoeKinds::Salamander: return MakeClassicSalamander(World, Flags, Variant);
			case ClassicFoeKinds::LeavanthanEgg: return MakeClassicLeavanthanEgg(World, Flags);
			case ClassicFoeKinds::Mercedes: return MakeClassicMercedesFoe(World, Flags);
			case ClassicFoeKinds::Oswald: return MakeClassicOswaldFoe(World, Flags);
			case ClassicFoeKinds::Penitente: return MakeClassicPenitente(World, Flags, Variant);
			case ClassicFoeKinds::Wraith: return MakeClassicWraith(World, Flags, Variant);
			case ClassicFoeKinds::Odette: return MakeClassicOdette(World, Flags);
			case ClassicFoeKinds::Sorcerer:
			case ClassicFoeKinds::Mage:
			case ClassicFoeKinds::Verdo:
			case ClassicFoeKinds::Skulldy: return MakeClassicSkulldy(World, Flags, Kind);
			case ClassicFoeKinds::WizardEye: return MakeClassicWizardEye(World, Flags, Variant);
			case ClassicFoeKinds::GhoulDog:
			case ClassicFoeKinds::GhoulBird:
			case ClassicFoeKinds::GhoulFish: return MakeClassicGhoul(World, Flags, Kind, Variant);
			case ClassicFoeKinds::Ordyne: return MakeClassicOrdyne(World, Flags);
			case ClassicFoeKinds::OrdynePart: return MakeClassicOrdynePart(World, Flags, Variant);
			default: return nullptr;
		}
	}
}
