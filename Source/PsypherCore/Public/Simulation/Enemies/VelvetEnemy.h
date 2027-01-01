#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

#include <optional>

namespace Psypher
{
	/** Velvet's actions as an enemy, above the common ones, by the game's own numbers. */
	namespace VelvetEnemyAction
	{
		/** Her chain jump; her strikes (on the ground or in the air); her upper; her dash strike; her slide; her chain
		 * cast to seize; her charged strike; her skills: the tornado, the drill chain, the flame road, the flame
		 * pillars, the small and the large circle chain, her lost arts, the ground chain. */
		constexpr uint16 ChainJump = 100, Strikes = 101, Upper = 102, DashStrike = 103, Slide = 104, HoldChain = 105,
			ChargedStrike = 106, Tornado = 107, DrillChain = 108, FlameRoad = 109, FlamePillars = 110,
			SmallCircleChain = 111, LargeCircleChain = 112, LostArts = 113, GroundChain = 114;
	}

	/** The shots she looses as an enemy, by the game's own numbers. */
	namespace VelvetEnemyShot
	{
		/** The seizing chain's (unloosed by her), her strikes' (unloosed), her held body's chain, the slam's ground
		 * burst; her tornadoes (on the ground, in the air, each both ways); her flame road; her flame pillars; her lost
		 * arts; her ground chain. */
		constexpr int32 HeldChain = 0x20D, SlamBurst = 0x20E, Tornado = 0x20F, AirTornado = 0x211, FlameRoad = 0x213,
			FlamePillar = 0x214, LostArts = 0x215, GroundChain = 0x216;
	}

	/**
	 * Velvet fought as an enemy (type 32): she chain-jumps about and rushes her target, strikes, uppers, dashes,
	 * slides, casts her chain to seize her target and slam it, charges a strike, and (worn enough) chants
	 * her skills: tornadoes, the drill chain, the flame road, flame pillars, circle chains, her lost arts and the
	 * ground chain. With enough phozons about her she draws them in; worn she takes up items.
	 */
	class FVelvetEnemy : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FVelvetEnemy(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

		static constexpr std::string_view BodyFile = "character/REHD_Velbet.mbs";
		static constexpr int32 Type = 32;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		bool MayChooseAfter(uint16 Action) const override;
		void ClassBeforeStep() override;
		void ClassAction(uint16 Action) override;
		/** Her counter: on the ground a strike; aloft her last strike in the air without gravity, then her fall. */
		bool CounterStep(uint32 Level) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		void SeizedBody() override;
		bool HoldStep(uint32 Level) override;
		void ScriptedList(int32 Index) override;
		void ChooseScriptedMode() override;
		bool AbsorbDone(uint32 Age) const override;
		const std::array<float, 4>* Zone(int32 Index) const override;
		std::array<float, 4> Ranges() const override;
		FMoveSpeeds WalkSpeeds() const override;
		std::array<float, 2> DashSpeed() const override;
		std::array<float, 2> DashSlowing() const override;
		void BeforeDash() override;
		void ClassSetUp() override;

	private:
		/** Her choices: a skill (worn enough, her phozons to spend: -1 none), an item (worn enough), and her moves on
		 * the ground or in the air. */
		int32 ChooseSkill(const FTargetMeasure& Of);
		int32 ChooseItem(const FTargetMeasure& Of);
		int32 ChooseOnGround(const FTargetMeasure& Of);
		int32 ChooseInAir(const FTargetMeasure& Of);
		/** The phozons about her within a zone of hers. */
		int32 PhozonsAbout(int32 Zone) const;

		/** Her chain jump at a level: her crouch (none in the air: a leap or a swing by her height), her leap, then her
		 * chain's swing. True once played. */
		bool ChainJumpSteps(uint32 Level);
		/** Her chain's swing at a level: a hold; carried by her pose's swing (unstoppable, repelling) until its second
		 * window; then sent off. True once played. */
		bool ChainMoveSteps(uint32 Level);
		/** Her strikes on the ground (three, cut short by their windows, and a last) and in the air (four, then her
		 * fall). */
		bool GroundStrikes(uint32 Level);
		void AirStrikes(uint32 Level);
		bool UpperSteps(uint32 Level);
		bool DashStrikeSteps(uint32 Level, bool bAir);
		bool SlideSteps(uint32 Level);
		void ChargedStrikeSteps(uint32 Level);
		/** Her chant before a skill (on the ground or in the air), or held a while; true once over, her skill's wait
		 * set and its phozons spent. */
		bool Chant(uint32 Level, bool bAir);
		bool HeldChant(uint32 Level, uint32 Frames);
		/** Her chant's end: the wait before another skill and its phozons spent, by the skill she chants. */
		void SkillSpent();
		bool TornadoSteps(uint32 Level, bool bAir);
		bool DrillChainSteps(uint32 Level, bool bAir);
		bool FlameRoadSteps(uint32 Level);
		bool FlamePillarSteps(uint32 Level, bool bAir);
		bool CircleChainSteps(uint32 Level, bool bLarge);
		bool LostArtsSteps(uint32 Level);
		bool GroundChainSteps(uint32 Level);
		/** Her seizing chain's slam at a level of her hold, the body she holds flung over her; true once played. Once
		 * its burst has risen, Slammed is raised every frame. */
		bool HoldSlam(uint32 Level, bool* bSlammed);

		/** Frames before she may chain-jump again. */
		int32 ChainJumpWait = 0;
		/** Her chain's swing as her pose last placed it (across, down). */
		std::array<float, 2> ChainHold{};
		/** The skill her third list draws as it begins. */
		uint16 ListSkill = 0;
		/** The camera's focus on her slam, ended as she lets go. */
		std::optional<uint64> FocusTask;
	};
}
