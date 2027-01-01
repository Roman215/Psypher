#pragma once

#include "Simulation/Effects/LightRing.h"
#include "Simulation/Enemies/RefinedEnemy.h"

#include <optional>

namespace Psypher
{
	/** The Cauldron's actions above the common ones, by the game's own numbers: it rises out of the ground, its gauge
	 * broken it sinks with its core open, it closes the core and stands up again, it bears its eye's great shot. */
	namespace CauldronAction
	{
		constexpr uint16 Rise = 100, BreakDown = 101, Close = 102, BearGreatShot = 103;
	}

	/** Its parts', by the same numbers: withdrawn, coming out, an arm's blow or an engine's burning; then its eye's. */
	namespace CauldronPartAction
	{
		constexpr uint16 Withdrawn = 100, ComeOut = 101, Blow = 102;
		constexpr uint16 Beams = 103, MadBeams = 104, GreatShot = 105, Vacuum = 106, ReviveArms = 107, Perish = 108;
		/** Its dead eye's fall. */
		constexpr uint16 Drop = 100;
	}

	/** The shots its eye looses, by the game's own numbers. */
	namespace CauldronShot
	{
		constexpr int32 Beam = 0x45, GreatShot = 0x46;
	}

	class FCauldron;

	/** One of the bodies the Cauldron is made of: all of one type, drawn out of one file. */
	class FCauldronPart : public FRefinedEnemy
	{
	public:
		static constexpr int32 Type = 36;
		/** Its variants: the body, what is fastened to it (nine tentacles, two engines, four arms and the eye, its core),
		 * the tentacles that come up out of the ground, and the eye as it falls out dead. */
		static constexpr int32 BodyVariant = 0, TentacleVariant = 1, EngineVariant = 2, ArmVariant = 3, EyeVariant = 4;
		static constexpr int32 SunkenVariant = 5, DeadEyeVariant = 6;
		/** What is fastened to it, by number: the eye, the arms, the tentacles, the engines. */
		static constexpr int32 EyeNumber = 0, FirstArm = 1, ArmCount = 4, FirstTentacle = 5, TentacleCount = 9;
		static constexpr int32 FirstEngine = 14, EngineCount = 2, LimbCount = 16;
		/** The game's file of its animations. */
		static constexpr std::string_view BodyFile = "character/REHD_Cauldron.mbs";

		FCauldronPart(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

		bool CastsNoShadow() const override { return true; }
		void Forget(const FRefinedObject& Gone) override;

	protected:
		bool ChooseAttacking() override { return false; }
		void ClassAction(uint16 /*Action*/) override {}

		/** A ring of light raised at a place, in the stage's view. */
		void RaiseRing(FLightRing::EWay Way, std::array<float, 2> Place);
		/** Put into an action unless it is in it. */
		void RequestOnce(uint16 Action);
		/** Made whole again and put into an action, unless it is in it. */
		void RestoreInto(uint16 Action);

		/** The Cauldron it is a part of, while that is about (the body: itself). */
		FCauldron* Whole = nullptr;

		friend class FCauldron;
		friend class FCauldronEye;
	};

	/** A part fastened to the Cauldron's body: it stands where the body's pose carries it, turned as that turns it, and is
	 * struck on its own. */
	class FCauldronLimb : public FCauldronPart
	{
	public:
		FCauldronLimb(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);
		bool RiddenAloft() const override;

	protected:
		void ClassFrameFlags() override;
		void AfterStep() override;
		void ClassAction(uint16 Action) override;

		/** The body is down to its last stand. */
		bool LastStand() const;
		/** Out of sight and out of play: its body's pose has no place for it, or it is not out yet. */
		bool IsAway() const { return bNoPlace || bNotOut; }
		/** Its blow, its action 102 (its eye's: nothing). */
		virtual void AttackStep() {}
		virtual void WithdrawnStep() = 0;

		/** Its number among the body's parts. */
		int32 Number = -1;
		/** How the body's pose turns it. */
		float Angle = 0.0f;
		/** Its body's pose has no place for it; it is an arm that is not out yet. */
		bool bNoPlace = false, bNotOut = false;

		friend class FCauldron;
	};

	/** A tentacle (variant 1), one of nine: it whips at whatever comes near it while its Cauldron stands. */
	class FCauldronTentacle final : public FCauldronLimb
	{
	public:
		using FCauldronLimb::FCauldronLimb;

	protected:
		int32 MapAnimation(int32 Request) override;
		void ClassSetUp() override;
		bool IdleStep(uint32 Level) override;
		bool DownPhases(uint32 Level) override;
		void WithdrawnStep() override;

	private:
		friend class FCauldron;
		/** It has not been let out yet: it withdraws without leaving phozons. */
		bool bKeptIn = false;
	};

	/** An engine (variant 2), one of two, never struck: once its Cauldron has broken down often it burns on its side. */
	class FCauldronEngine final : public FCauldronLimb
	{
	public:
		using FCauldronLimb::FCauldronLimb;

	protected:
		int32 MapAnimation(int32 Request) override;
		void ClassFrameFlags() override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		bool ChooseAttacking() override;
		void AttackStep() override;
		void WithdrawnStep() override {}

	private:
		friend class FCauldron;
		bool bMayBurn = false;
	};

	/** An arm (variant 3), one of four; the weapon it bears changes with its Cauldron's turns. */
	class FCauldronArm final : public FCauldronLimb
	{
	public:
		FCauldronArm(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);

	protected:
		int32 MapAnimation(int32 Request) override;
		bool DownPhases(uint32 Level) override;
		bool ChooseAttacking() override;
		void AttackStep() override;
		void WithdrawnStep() override;

	private:
		friend class FCauldron;
		/** Its Cauldron's turn and round. */
		int32 Turn = 0, Round = 0;
	};

	class FCauldronDeadEye;

	/**
	 * The eye (variant 4), the Cauldron's core, with a gauge of its own: it looses beams, fans of them, a great shot and
	 * draws phozons out; out of hit points it has its Cauldron break down, and it is what is struck at the last.
	 */
	class FCauldronEye final : public FCauldronLimb
	{
	public:
		FCauldronEye(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant);
		void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		void ClassSetUp() override;
		std::array<float, 4> Ranges() const override;
		int32 IdleChoiceFrames(uint16 Ended) const override;
		bool ChooseAttacking() override;
		bool DownPhases(uint32 Level) override;
		void DeathAction() override;
		void DressShot(int32 Kind, FShotLook& Look) override;
		void ClassAction(uint16 Action) override;
		void WithdrawnStep() override;

	private:
		friend class FCauldron;

		/** It gathers its light before its beams, at a level of its action; true once that is done. */
		bool ChargeStep(uint32 Level);
		/** Its pose of readying to its end, rings closing on it meanwhile; true at that. */
		bool ReadyStep();
		/** Its beams loosed, its pose anew for each, then its next step. */
		void LooseBeams(bool bMad, float Count, uint16 Next);
		bool LooseBeam(int32 Number);
		bool LooseMadBeams();
		void BeamsStep();
		void MadBeamsStep();
		void GreatShotStep();
		void VacuumStep();
		void PerishStep();
		/** Its great shot, while that flies, goes. */
		void EndGreatShot();

		/** A beam has been loosed in this pose, and how many in all; how far its mad beams have turned. */
		bool bLoosed = false;
		int32 Loosed = 0;
		float MadTurn = 0.0f;
		FRefinedShot* Great = nullptr;
		FCauldronDeadEye* Dead = nullptr;
		FStageEffectLink Charge;
	};

	/** A sunken tentacle (variant 5): it goes under the ground toward its target, and strikes up out of it. */
	class FSunkenTentacle final : public FCauldronPart
	{
	public:
		using FCauldronPart::FCauldronPart;

	protected:
		int32 MapAnimation(int32 Request) override;
		void AfterStep() override;
		void Idle() override;
		void FlinchAction() override { SinkStep(1); }
		void DownAction() override { SinkStep(1); }
		void DeathAction() override { SinkStep(1); }

	private:
		friend class FCauldron;

		/** Toward its place under the ground; true once it is to strike there. */
		bool CreepStep();
		void SinkStep(uint32 Level);

		/** Where it creeps to, and how many moves it has made since it last struck. */
		float Goal = 0.0f;
		int32 Moves = 0;
	};

	/** The eye as it falls out of its Cauldron, dead (variant 6): it drops to the ground and lies there. */
	class FCauldronDeadEye final : public FCauldronPart
	{
	public:
		using FCauldronPart::FCauldronPart;

		bool HasFallen() const { return bFallen; }

	protected:
		int32 MapAnimation(int32 Request) override { return Request == 10000 ? FallingPose : -1; }
		void Request(uint16 Action) override;
		void Idle() override { Request(CauldronPartAction::Drop); }
		void ClassAction(uint16 Action) override;

	private:
		static constexpr int32 FallingPose = 0x3E;
		bool bFallen = false;
		/** The view's focus on it. */
		std::optional<uint64> Focus;
	};

	/**
	 * The Cauldron (type 36, the foe of Armageddon's fourth battle): it rises out of the ground and walks at its target,
	 * its eye and its arms striking for it. Its gauge broken, or its eye, it breaks down with its core open a while, and
	 * stands up again with more: arms, tentacles, engines that burn, beams that fan out; drones and wizard eyes come to
	 * its side. Left a single hit point, it makes a last stand until its eye is struck down too.
	 */
	class FCauldron final : public FCauldronPart
	{
	public:
		PSYPHERCORE_API FCauldron(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random, int32 Variant = BodyVariant);

		/** The height its drones fly at, by how it stands. */
		float DroneHeight() const;
		void Forget(const FRefinedObject& Gone) override;

	protected:
		int32 MapAnimation(int32 Request) override;
		void AnimationSet() override;
		bool KeepsAttack() const override { return true; }
		void ClassSetUp() override;
		void ClassFirstPass() override;
		void ClassFrameFlags() override;
		void AfterStep() override;
		bool IdleStep(uint32 Level) override;
		void FlinchAction() override;
		void DownAction() override;
		bool DeathSequence(uint32 Level) override;
		void ClassAction(uint16 Action) override;
		void AfterHit(FHitRecord& Hit) override;
		void GaugeBroken() override;

	private:
		friend class FCauldronLimb;
		friend class FCauldronEye;
		friend class FSunkenTentacle;

		/** On its way up; standing; broken down with its core open; at its last stand. */
		enum class EStance : uint8 { Sunken, Standing, Open, LastStand };

		FCauldronEye* Eye() const { return static_cast<FCauldronEye*>(Limbs[EyeNumber]); }
		FCauldronArm* Arm(int32 Index) const { return static_cast<FCauldronArm*>(Limbs[static_cast<std::size_t>(FirstArm + Index)]); }
		FCauldronTentacle* Tentacle(int32 Index) const
		{
			return static_cast<FCauldronTentacle*>(Limbs[static_cast<std::size_t>(FirstTentacle + Index)]);
		}
		FCauldronEngine* Engine(int32 Index) const
		{
			return static_cast<FCauldronEngine*>(Limbs[static_cast<std::size_t>(FirstEngine + Index)]);
		}
		/** The eye is alive and not withdrawn. */
		bool EyeStands() const;
		/** Its core has been open for its time, or has some frames of it left; those left. */
		int32 OpenFramesLeft() const;
		/** Its gauge has broken at least as often as a parameter says. */
		bool BrokenFrom(std::size_t Parameter) const;

		void MakeLimbs();
		/** Its arms faced: two against it, two its way. */
		void FaceArms();
		void LetArmsOut();
		/** The weapons its arms bear change for the next. */
		void TurnArms();
		/** While its eye stands: every arm that is not coming out already comes out whole. */
		void ReviveArms();
		/** Its arms, struck down or not out, come again after a while with their next weapons. */
		void BringArmsBack();
		/** Its arms, or a part of it, withdrawn unless they are or lie dead. */
		void WithdrawArms();
		static void Withdraw(FCauldronLimb* Limb);
		void FellSunken();
		/** A sunken tentacle sent at its target when that is far from it. */
		void SendSunken();
		/** Its rings of light, every so many frames, or begun anew. */
		void RingStep(bool bAnew);
		/** Its eye healed evenly, so as to be whole as its core's time is out. */
		void HealEye(int32 FramesLeft);
		void WalkOn();
		/** Drones, or wizard eyes, called in up to a most about. */
		void CallIn(int32 CalledType, std::size_t AtOnce, std::size_t Most);
		void CallDrones();
		void CallWizardEyes();
		void ShakeView(float Size, float Decay, int32 Frames);
		/** Its eye restored and put into its coming out, unless it is in it. */
		void BringEyeOut();

		void RiseStep();
		void BreakDownStep();
		void CloseStep();
		void EndClosing();
		void BearGreatShotStep();

		EStance Stance = EStance::Sunken;
		std::array<FCauldronLimb*, LimbCount> Limbs{};
		std::array<FSunkenTentacle*, 2> Sunken{};
		/** The frames its core has been open for. */
		int32 OpenFrames = 0;
		/** Its gauge broke and it has not stood up since; its core has been shown once. */
		bool bBroken = false, bCoreShown = false;
		/** Its arms' weapons and the round of them; the frames before its arms come again. */
		int32 Turn = 0, Round = 0, ArmsWait = 0;
		uint32 RingFrames = 0;
	};
}
