#pragma once

#include "Simulation/Player/RefinedPlayer.h"

namespace Psypher
{
	class FLassoChain;
	class FVelvetDecoy;
	class FVelvetChain;

	/** Velvet's own actions, by the game's numbers (her class's). */
	namespace VelvetAction
	{
		/** The charged swing (its second level the grand chain), the up attack, the side attack, the dive along her
		 * chain, the chain's pull in the air. */
		constexpr uint16 ChargedSwing = 103, UpAttack = 104, SideAttack = 105, Dive = 106, ChainPull = 107;
	}

	/** Velvet's shots her moves loose: a link of the dive's chain; the grand chain's links along the floor. */
	namespace VelvetShot
	{
		constexpr int32 DiveChain = 0x1EE, GrandChain = 0x1F0, DecoyTrap = 0x202;
		/** Her finishing art's: what lies under it, and what strikes. */
		constexpr int32 ArtGround = 0x207, Art = 0x208;
	}

	/** Velvet's skills, by the game's numbers: her strikes, spells and blessings, and her finishing art. */
	namespace VelvetSkill
	{
		constexpr int32 ChainRaid = 0x59, DrillChain = 0x5A, SwingWhip = 0x5B, SwingSlam = 0x5C, CircleChain = 0x5D,
			LassoChain = 0x5E, HomingChain = 0x5F, Fire = 0x60, Tornado = 0x61, FirePillar = 0x62, FlameRoad = 0x63,
			ChainShot = 0x64, Decoy = 0x65, Mark = 0x66, FinishingArt = 0x67, DecoyTrap = 0x68;
	}

	/**
	 * Velvet: her chain's combos, whose whirling hits strike again and again and quicken while square is held; her
	 * charged swing, and at its second level the grand chain that strikes a row of links along the floor; her up
	 * attack; her side attack's lunge; her dive, which throws her chain down at a slant and pulls her along it; and in
	 * the air her chain's pull, which carries her on as her pose swings.
	 */
	class FVelvet : public FRefinedPlayer
	{
	public:
		FVelvet(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

		void Forget(const FRefinedObject& Gone) override;
		/** While her decoy stands, the enemies are set on it. */
		FRefinedObject& BattleTarget() override;
		/** Her logic pass: under the decoy's mark (status 0x34) she is out of the enemies' sight and bodies do not push
		 * her. */
		void LogicPass() override;

	protected:
		bool RunCharacterAction(uint16 Action) override;
		bool RunCharacterSkill(int32 Skill, bool bEntered) override;
		int32 CharacterChargeLevel() const override;
		int32 FirstChargeTime() const override;
		int32 ChargeGlowAnimation(int32 Level) const override;
		int32 FallAnimation() override;
		int32 MapAnimation(int32 Request) override;
		int32 TimePassingPose(uint32 Count) const override { return 4 + 2 * static_cast<int32>(Count & 1); }
		int32 TimePassedPose(uint32 Count) const override { return TimePassingPose(Count) + 1; }
		/** Her whirl's rate starts over, then the player's request. */
		void Request(uint16 Action) override;
		bool IsCrouchPoseOwn() const override;
		/** Her shots: the dive's chain and the grand chain's links, in her own looks. */
		void DressShot(int32 Kind, FShotLook& Look) override;
		/** The dive's chain is kept, its first link to loose four more. */
		void ShotLoosed(FRefinedShot& Shot) override;
		/** Her chain's pull is not snared either. */
		bool SnareExempt() const override;
		/** A body her chain seized shows her sign. */
		void SeizedBody() override;
		/** With down held and the decoy trap paid for, her evade leaves the trap where she stood. */
		void EvadeBegun() override;
		/** A body she marked lands from a down she struck: her chain bursts up under it. */
		bool BurstMark(std::array<float, 2> Place, float Facing) override;
		/** In her decoy's skill, the flash leaves the decoy where she stands. */
		void SkillFlashed() override;
		/** The slide's launch (her own) and its friction. */
		float SlideLaunch() const override { return 24.0f; }
		float SlideFriction() const override { return 0.1f; }

	private:
		// Her combos (VelvetAttacks.cpp).
		void GroundAttack();
		void AirAttack();
		/** The whirling hits' rate: quickened while square (its tap) is held, to a most; else it eases back toward 1. */
		void Whirl();
		/** A hit's launch across, by her facing (the held way's measure only). */
		void LaunchAcross(float Speed);
		/** A combo hit's attack by how many times its pose has struck again (its whirl's later attacks). */
		void CountWhirlStrikes();

		// Her other moves (VelvetMoves.cpp).
		void ChargedSwing();
		/** The grand chain at a level of the action: its swing, its slam and the row of links it strikes, its end. */
		bool GrandChain(uint32 Level, int32 Swing, int32 Slam, int32 Attack, int32 LinkKind);
		void UpAttack();
		void SideAttack();
		void Dive();
		void ChainPull();
		/** The chain's pull at a level of the action, in its struck form or not: its throw, its pull following her
		 * pose, its release; true once played. */
		bool PullOnChain(uint32 Level, bool bStruckForm);

		// Her strikes (VelvetSkills.cpp).
		void ChainRaid();
		void DrillChain();
		void CircleChain();
		/** The decoy trap's charges, given as its pose plays out. */
		void ChargeDecoyTrap();

		// Her long chains (VelvetChains.cpp).
		/** The lasso chain: thrown from her hand and held while it weaves through the enemies ahead. */
		void LassoChain();
		/** The homing chains: a crossing pair through each of the nearest enemies. */
		void HomingChains();
		void LooseHomingChains();

		// Her whip (VelvetWhip.cpp).
		/** The swing whip, or its slam: her chain thrown to catch a body, which she swings over her and down (again and
		 * again while her skill's level and the way held allow), or draws in; true once played. */
		bool SwingWhip(bool bSlam);

		// Her spells (VelvetSpells.cpp).
		void Fire();
		void Tornado();
		void FirePillar();
		void FlameRoad();
		/** The flame road's fire's size by her skill's share (none unlearned). */
		std::optional<float> RoadFireScale() const;
		void ChainShot();

		// Her blessings (VelvetBlessings.cpp).
		/** Her blessing's pose at a level of the skill's action: it gathers, then calls; true once played. */
		bool Bless(uint32 Level);
		/** Every enemy in sight that may be marked is, linked to her. */
		void MarkEnemies();
		/** Her finishing art: drawn over the view from its middle, before every layer of the stage (FinishingArts.cpp). */
		void FinishingArt();
		/** The decoy: her leap back, away from the way held, off the ground or in the air. */
		void DecoyLeap();
		void DismissDecoy() override;

		/** She was aloft as her skill began. */
		bool bSkillInAir = false;
		/** Her next chain pulls' struck form (the chain raid's), and the decoy trap's charges. */
		int32 StruckPulls = 0;
		int32 DecoyTraps = 0;

		/** The whirl's rate, and whether the combo's next hit was asked early. */
		float WhirlRate = 1.0f;
		bool bNextAsked = false;
		/** The air combo's gravity has taken a rider's rise. */
		bool bRideTaken = false;
		/** Where her side attack leads her camera's sample (it eases there). */
		std::array<float, 2> CameraLead{};
		/** Frames since a combo hit struck; times its pose has struck again. */
		int32 StruckFrames = 0;
		int32 WhirlStrikes = 0;
		/** The dive's chain: its first link, once thrown. */
		FVelvetChain* DiveChain = nullptr;
		/** The lasso chain she holds. */
		FLassoChain* Lasso = nullptr;
		/** The swing whip: another swing asked; the way she faced as the swing began; the swings added so far; the stage
		 * not clear ahead of her throw, and behind it. */
		bool bWhipAgain = false;
		float WhipFacing = 0.0f;
		int32 WhipSwings = 0;
		bool bWhipAheadBlocked = false, bWhipBehindBlocked = false;
		/** The decoy she last left. */
		FVelvetDecoy* Decoy = nullptr;
		/** The chain's pull: the speed it began with, and the point her pose's box led from. */
		std::array<float, 2> PullStart{}, PullPoint{};
	};
}
