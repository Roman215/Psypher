#pragma once

#include "Simulation/Enemies/RefinedEnemy.h"

namespace Psypher
{
	class FLeventhanLaser;
	class FRefinedShot;

	/** Leventhan's actions above the common ones, by the game's own numbers. */
	namespace LeventhanAction
	{
		/** It comes down to the ground, or rises from it into the air. */
		constexpr uint16 LandOrRise = 100;
		constexpr uint16 TailSwipe = 101, Kick = 102, Smash = 103, Roll = 104, Somersault = 105, Tackle = 106;
		constexpr uint16 Fireball = 107, ShortLaser = 108, LongLaser = 109, SweptLaser = 110, Glide = 111;
	}

	/** The shots Leventhan looses, by the game's own numbers. */
	namespace LeventhanShot
	{
		/** The wave its kick raises along the ground; its fireball. */
		constexpr int32 KickWave = 0x100, Fireball = 0x101;
		/** Its short laser, each piece it stretches by and its head; the long laser's the same. */
		constexpr int32 Laser = 0x102, LaserPiece = 0x103, LaserHead = 0x104;
		constexpr int32 LongLaser = 0x105, LongLaserPiece = 0x106, LongLaserHead = 0x107;
		/** The egg it drops as it is knocked down. */
		constexpr int32 Egg = 0x108;
	}

	/**
	 * Leventhan (type 34, the egg-bearing dragon of the Volkenon): a flier that also fights on the ground, in three
	 * states by its own clock. In the air it lashes its tail, kicks down to the ground, smashes, rolls, spits a fireball,
	 * fires its laser straight ahead or sweeps it along the ground, glides at its target, or floats back to its height;
	 * on the ground it somersaults back into the air, tackles, or rises. Knocked down, it drops its egg and is weakened:
	 * it lies crying and calls two salamanders, then fights warily until its time is out, when it seeks its egg; catching
	 * it with its glide or tackle, it goes berserk (red, faster, its lasers longer) for a while.
	 */
	class FLeventhan final : public FRefinedEnemy
	{
	public:
		PSYPHERCORE_API FLeventhan(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = 0);

		/** The game's file of its body's animations. */
		static constexpr std::string_view BodyFile = "Character/REHD_LeavanthanEgg.mbs";
		static constexpr int32 Type = 34;
		/** Its states: as it starts, weakened once it has dropped its egg, berserk once it has caught it again. */
		enum class EState : int32 { Normal, Weak, Berserk };

		bool Floats() const override { return bFlying; }
		/** Weakened, its egg is gone from its body. */
		uint16 HiddenParts() const override { return Hidden; }
		ERadarSign RadarSign() const override { return Current == EState::Weak ? ERadarSign::Broken : ERadarSign::Shape; }
		/** Its sounds, as its own map gives them: weakened, it makes none of one. */
		FSpriteSoundOwner SoundsAs() const override;
		EState State() const { return Current; }
		/** Its egg struck by its own glide or tackle: its state made normal (its clock set anew when it was not), then
		 * berserk at its next choice. */
		void EggCaught();
		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		bool ChooseAttacking() override;
		FRefinedObject* ThinkTarget() override;
		void ClassAction(uint16 Action) override;
		/**
		 * Its counter: aloft, a draw of three among its kick, its smash and its roll (toward its short range ahead, or
		 * onto a target ahead within its middle range); on the ground, its somersault. Its roll and somersault wind for
		 * half their frames.
		 */
		bool CounterStep(uint32 Level) override;
		void ClassBeforeStep() override;
		void AfterStep() override;
		void ActionChanging(uint16 Next) override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		bool DownFlight(uint32 Level) override;
		bool GetUpStep(uint32 Level) override;
		bool DashAction() override;
		std::array<float, 4> Ranges() const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		FMoveSpeeds WalkSpeeds() const override;
		FMoveSpeeds RunSpeeds() const override;
		std::array<float, 2> DashSpeed() const override;
		std::array<float, 2> DashSlowing() const override;
		bool Hovers() const override { return false; }

	private:
		/** Its state set, its clock to the state's seconds. */
		void SetState(EState To, std::size_t Seconds);
		/** Its choice by the measure: on the ground, weakened on the ground, in the air (and in the air by its state). */
		int32 ChooseOnGround(const FTargetMeasure& Of);
		int32 ChooseWeakOnGround(const FTargetMeasure& Of);
		int32 ChooseInAir(const FTargetMeasure& Of);
		int32 ChooseInAirNormal(const FTargetMeasure& Of);
		int32 ChooseInAirWeak(const FTargetMeasure& Of);
		int32 ChooseInAirBerserk(const FTargetMeasure& Of);

		/** Its descent to the ground at a level: down to the floor, its landing played; true once landed. */
		bool LandStep(uint32 Level);
		/** Its kick at a level: up and back, then down at an angle until it lands, a wave raised; true once played. */
		bool KickStep(uint32 Level);
		/** Its smash at a level: sent off along its facing, unpushed, through the attack sequence; true once played. */
		bool SmashStep(uint32 Level);
		/** Its roll at a level, toward its point after some frames' wind; true once stopped. */
		bool RollStep(uint32 Level, uint32 Wind);
		/** Its somersault at a level, up into the air after some frames' wind; true once played. */
		bool SomersaultStep(uint32 Level, uint32 Wind);
		/** Its tackle at a level, across at its point until past it or there; true once played. */
		bool TackleStep(uint32 Level);
		/** Its fireball at a level: up to its height, the fireball spat, sent back from it; true once played. */
		bool FireballStep(uint32 Level);
		/** Its laser straight ahead (short or long) at a level; true once played. */
		bool LineLaserStep(uint32 Level, bool bLong);
		/** Its laser swept along the ground below it at a level; true once played. */
		bool SweptLaserStep(uint32 Level);
		/** Its glide at its target at a level; true once played. */
		bool GlideStep(uint32 Level);
		/** Its cry (its getting up once weakened) at a level: salamanders called as it cries; true once played. */
		bool CryStep(uint32 Level);
		/** The salamanders its cry calls, while fewer than its number of its friends are about. */
		void CallSalamanders();
		/** Its laser placed at its mouth (none there: left where it was). */
		void HoldLaserAtMouth();

		/** Its state, and its state as its last step ended. */
		EState Current = EState::Normal, Stepped = EState::Normal;
		/** Frames left of its state's time, and the most it was given. */
		int32 StateFrames = 1, StateMost = 1;
		/** It goes berserk at its next choice; it cries as it gets up. */
		bool bBerserkAsked = false, bCries = false;
		/** It is in the air. */
		bool bFlying = true;
		/** Its fireball, its laser, its egg, and the glow about it while berserk. */
		FRefinedShot* FireballShot = nullptr;
		FLeventhanLaser* LaserShot = nullptr;
		FRefinedShot* EggShot = nullptr;
		FStageEffectLink Aura;
		/** Where its move goes (its roll's, tackle's, glide's and swept laser's point), and where its lasers rise to. */
		std::array<float, 2> Point{};
		std::array<float, 2> LaserRise{};
		/** Its body's part groups hidden. */
		uint16 Hidden = 0;
	};
}
