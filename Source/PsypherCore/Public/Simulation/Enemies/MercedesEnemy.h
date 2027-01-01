#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	/** Mercedes's actions as an enemy, above the common ones, by the game's own numbers. */
	namespace MercedesEnemyAction
	{
		/** Her take-off (or her landing, aloft); her reload; her slide; her bolts and her power bolt; her skills, each a
		 * small and a large: the spread and its burst, the hunters, the flame stream and the blaze, the lasers, the
		 * grenades. */
		constexpr uint16 Flight = 100, Reload = 101, Slide = 102, Bolts = 103, PowerBolt = 104, Spread = 105, Burst = 106,
			Hunters = 107, BigHunter = 108, FlameStream = 109, Blaze = 110, Laser = 111, BigLaser = 112, Grenade = 113,
			BigGrenade = 114;
	}

	/** The shots she looses as an enemy, by the game's own numbers. */
	namespace MercedesEnemyShot
	{
		/** Her bolt and power bolt; the spread's bolt and the burst (which breaks into spread bolts); the small and the
		 * large hunter; the flame stream's flame and the blaze's; the lasers; the grenades and their blasts. */
		constexpr int32 Bolt = 0x149, PowerBolt = 0x14A, SpreadBolt = 0x14B, Burst = 0x14C, Hunter = 0x14D,
			BigHunter = 0x14E, StreamFlame = 0x14F, BlazeFlame = 0x150, Laser = 0x151, BigLaser = 0x152, Grenade = 0x153,
			BigGrenade = 0x154, GrenadeBlast = 0x155, BigGrenadeBlast = 0x156;
	}

	/**
	 * Mercedes fought as an enemy (type 33): she shoots her crossbow on the ground or aloft from an energy of 100 each
	 * shot spends and her reload fills again: bolts, a power bolt, and (her phozons spent) her skills, each small or
	 * large: spreads, hunters that home, flame streams, lasers and grenades; she takes off and lands, slides, draws
	 * phozons in, takes up items, and calls elf soldiers to her from the view's edges. While she is on the stage every
	 * phozon's pull is weakened.
	 */
	class FMercedesEnemy final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FMercedesEnemy(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

		static constexpr std::string_view BodyFile = "character/REHD_Mercedes.mbs";
		static constexpr int32 Type = 33;

		bool Floats() const override { return bFlying; }

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		void ActionChanging(uint16 Next) override;
		void AfterStep() override;
		void ClassAction(uint16 Action) override;
		/** Her counter, aimed each frame at her target's centre (none: her own place): her bolts or her power bolt, a
		 * draw. */
		bool CounterStep(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool AbsorbDone(uint32 Age) const override;
		const std::array<float, 4>* Zone(int32 Index) const override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		std::array<float, 2> DashSpeed() const override;
		std::array<float, 2> DashSlowing() const override;
		/** She never bobs aloft. */
		bool Hovers() const override { return false; }
		float FriendsFrom() const override;
		int32 FriendsEvery() const override;
		int32 FriendsMost() const override;
		void BringInFriends(int32 Count) override;
		void ClassSetUp() override;

	private:
		/** Her choices: a skill (her phozons to spend: -1 none), an item, and her moves aloft or on the ground; the
		 * phozons about her within a zone of hers. */
		int32 ChooseSkill(const FTargetMeasure& Of, bool bGrounded) const;
		int32 ChooseItem(const FTargetMeasure& Of, bool bGrounded);
		int32 ChooseAloft(const FTargetMeasure& Of);
		int32 ChooseOnGround(const FTargetMeasure& Of, bool bGrounded);
		int32 PhozonsAbout(int32 Zone) const;
		/** Her move after a choice of a walk: away, near or up to her target, or (aloft, near it and below her) across
		 * to her middle range. */
		bool WalkChosen(const FTargetMeasure& Of);

		/** Her take-off and landing at a level; true once over. */
		bool TakeOff(uint32 Level);
		bool Land(uint32 Level);
		void ReloadAction();
		bool SlideSteps(uint32 Level);
		/** Her crossbow drawn (her own effect of a kind at her hand, -1 none) at a pace (none: unchanged); once played,
		 * her skill's wait set and its phozons spent. */
		bool Draw(uint32 Level, float Pace, int32 Effect);
		/** Her aim held toward a point, her pose by where it lies, at a pace (none: unchanged); true once played, or
		 * (when it may be) cut short by the command window. */
		bool Aim(uint32 Level, float Pace, std::array<float, 2> Point, bool bCuts);
		/** Where her shots of a pose start and the way they fly (her crossbow's box), a distance along it from her hand;
		 * none while her hand is not newly posed or the box is missing. */
		bool ShotPoint(float Along, std::array<float, 2>& Place, std::array<float, 2>& Way) const;
		/** A spread of a kind about a way: the shot ahead and pairs turned either way a further angle, each a further
		 * delay later, 80 along. */
		void LaunchFan(int32 Kind, std::array<float, 2> Place, std::array<float, 2> Way, int32 Pairs, float Angle,
			int32 Every);
		/** Her kick back from a shot along a way (across only, on the ground), and its puff. */
		void KickBack(std::array<float, 2> Way, float Speed, bool bFaced);
		/** Her point ahead at her short range for her hunters (on the ground, her far height above her) and her
		 * grenades (as far below). */
		std::array<float, 2> HunterPoint() const;
		std::array<float, 2> GrenadePoint() const;

		bool BoltSteps(uint32 Level, bool bTimeUp);
		bool PowerBoltSteps(uint32 Level);
		bool SpreadSteps(uint32 Level);
		bool BurstSteps(uint32 Level);
		bool HunterSteps(uint32 Level);
		bool BigHunterSteps(uint32 Level);
		bool StreamSteps(uint32 Level);
		bool BlazeSteps(uint32 Level, bool bTimeUp);
		bool LaserSteps(uint32 Level, bool bLarge);
		bool GrenadeSteps(uint32 Level, bool bLarge);

		/** Her crossbow's energy: what her shots spend (each its kind's share) and her reload fills to 100. */
		float Energy = 100.0f;
		bool bFlying = false;
	};
}
