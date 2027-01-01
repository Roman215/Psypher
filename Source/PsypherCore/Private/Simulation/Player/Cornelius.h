#pragma once

#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Player/SaberLightning.h"

namespace Psypher
{
	/** Cornelius's own actions, by the game's numbers (his class's). */
	namespace CorneliusAction
	{
		/** The charged crouching leap, the upper slash, the dash attack, the plunge, the helicopter spin, the streak
		 * saber (the guard's counter) and the hop off enemies' heads. */
		constexpr uint16 ChargedLeap = 103, UpperSlash = 104, DashAttack = 105, Plunge = 106, Helicopter = 107,
			StreakSaber = 109, Hop = 110;
	}

	/** Cornelius's skills by number: his strikes (POW), his spells and blessings (phozon points), his finishing art. */
	namespace CorneliusSkill
	{
		constexpr int32 SpiralClaw = 23, ReverseClaw = 24, SpiralFall = 25, ArcWheel = 26, StreakSlash = 27,
			WhirlingBlade = 28, SparkBolt = 29, Tempest = 30, PlasmaCircle = 31, BraveHurl = 32, MegaSpark = 33,
			StrikeRay = 34, Thundercloud = 35, LightningSaber = 36, Caladbolg = 37;
	}

	/** The effect his lightning saber attaches while it is drawn. */
	constexpr int32 LightningSaberEffect = 0x29;

	/** Cornelius: his sword's combos, his charged leap, upper slash, rolling dash, plunge, spin and hop, his counter; his
	 * strikes, spells and blessings, and his lightning saber, drawn, which quickens him and changes his moves. */
	class FCornelius : public FRefinedPlayer
	{
	public:
		FCornelius(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

	protected:
		bool RunCharacterAction(uint16 Action) override;
		bool RunCharacterSkill(int32 Skill, bool bEntered) override;
		int32 CharacterChargeLevel() const override;
		int32 FirstChargeTime() const override;
		int32 FallAnimation() override;
		bool RecognizeOwnCommand(int32 Slot) override;
		int32 MapAnimation(int32 Request) override;
		int32 TimePassingPose(uint32 Count) const override { return 0x145 + static_cast<int32>(Count & 3); }
		/** Leaving the dash attack, its chain starts over and its teleport's shots are let go; a jump holds the hop back
		 * until it is asked anew. After the request, the shot a skill held is ended. */
		void Request(uint16 Action) override;
		void Forget(const FRefinedObject& Gone) override;
		/** The action, his saber's light about him first, then his teleport's shots drawn out from where it began to
		 * him. */
		bool StepAction() override;
		/** His saber's lightning takes its passes with him, though he is held. */
		void ThirdPass() override;
		void DrawPass() override;
		void FinalPass() override;
		const Simulation::FSprite* CarriedSprite() const override { return Lightning.Drawn(); }
		/** His lightning saber is not drawn again while a skill plays. */
		bool CharacterAllowsSkill(int32 Skill) const override;
		/** His shots: his own body's (the whirlwinds, the teleport's streaks, the cross slashes, the brave hurl, the
		 * thundercloud) and the common effects' sparks. */
		void DressShot(int32 Kind, FShotLook& Look) override;

		/** His lightning saber is drawn (its effect is attached). */
		bool PoweredUp() const override { return HasEffect(LightningSaberEffect); }
		/** His movement, faster with his lightning sword drawn. */
		float SlideLaunch() const override;
		float SlideFriction() const override;
		float MoveAcceleration() const override;
		float MoveTopSpeed() const override;
		float JumpCarry() const override;
		float JumpLift() const override;
		float JumpRiseGravity() const override;
		float JumpFallGravity() const override;

	private:
		// His combos (CorneliusAttacks.cpp).
		void GroundAttack();
		void AirAttack();
		/** His lightning saber drawn, a spark ball loosed the frame a slash first makes contact. */
		void SparkOnContact();

		// His other moves (CorneliusMoves.cpp).
		/** Down and square charged, let go: a leap up and a plunge down, longer and harder by the charge's level. */
		void ChargedLeap();
		/** Up and square: a slash that lifts him, homing on an enemy above (on the easy difficulties). */
		void UpperSlash();
		/** A direction and square: on the ground a rolling slash he may chain twice more, in the air a leaping one. */
		void DashAttack();
		void GroundRoll();
		void AirLeap();
		/** Down and square in the air: a plunge that turns to the enemy below and homes on it as it falls. */
		void Plunge();
		/** The enemy below that the plunge turns to: the nearest within its chase's reach, ahead of him when asked. */
		bool FindPlungeTarget(bool bAhead);
		/** Cross held in the air: he spins his sword overhead and floats down, turning while asked. */
		void Helicopter();
		/** The guard's counter: a dash slashing through the striker. */
		void StreakSaber();
		/** Cross and down in the air: he bounces off what he lands on, steered across. */
		void Hop();

		// His lightning saber (CorneliusSaber.cpp).
		/** Its lightning shown unless he is out of sight, and the after-images he leaves while it is drawn. */
		void ShowSaber();
		FSaberLightning Lightning;
		/** Drawn: a wait, its two poses and its effect for the skill's frames; drawn already, put away again. */
		void LightningSaber();
		void PutSaberAway();
		void BecameFrog() override { PutSaberAway(); }
		/**
		 * The dash attack while it is drawn: from where he stands a streak of light to him (two shots), and he is
		 * thrown along his teleport's angle a few frames; again while square stays held and a direction is.
		 */
		void Teleport(uint16 Step);
		/** Square held with one of eight directions: his teleport's angle turned an eighth toward it, and the side
		 * attack triggered. */
		void ReadTeleportDirection();
		/** The teleport's two shots drawn out each step from where it began to him. */
		void AimTeleportShots();
		/** A spark ball loosed from his sword's point (or his centre), a little lower. */
		FRefinedShot* LooseSparkBall(int32 Kind);

		// His strikes (CorneliusSkills.cpp).
		/** A spinning lunge, steered up and down, that a jump or a dash ends early. */
		void SpiralClaw();
		/** A leap to the edge of the view ahead, then a dive back across it from behind. */
		void ReverseClaw();
		/** A leap straight up, a hang, and a plunge onto what lies below. */
		void SpiralFall();
		/** A rolling leap forward and down, slowed or quickened by the stick. */
		void ArcWheel();
		/** A dash through the enemies ahead, then slashes left along its path. */
		void StreakSlash();
		/** The streak slash's cross slashes strewn back along its path, each a little later than the last. */
		void LooseCrossSlashes();
		/** A whirlwind about him, steered across, that grows and strikes as it ends. */
		void WhirlingBlade();
		/** The shot a skill holds about him: its place kept at his, or at a point of his pose. */
		void FollowHeldShot(std::array<float, 2> Place);
		/** The shot a skill holds ended and forgotten. */
		void EndHeldShot();

		// His spells (CorneliusSpells.cpp).
		/** A spark ball cast from his sword's point, drifting down slowly as he casts. */
		void SparkBolt();
		/** He spins, his blade fading in about him for its last second, then looses it the way he turns. */
		void Tempest();
		/** A spark ball held to grow, larger the longer the cast is held. */
		void MegaSpark();
		/** His finishing art: five slashes across the whole view, the stage standing still (FinishingArts.cpp). */
		void Caladbolg();
		/** His blessing of a ring of sparks about him. */
		void PlasmaCircle();
		/** A blade cast along the ground, growing as it runs. */
		void BraveHurl();
		/** A ray gathered at his hand and held from his sword's point, thrusting him back; it ends with his pose. */
		void StrikeRay();
		/** The strike ray's frame; true once it has ended. */
		bool StrikeRayStep();
		/** The screen whitened under the ray, or cleared again as it ends; and the flash gone with the action. */
		void FlashUnderRay(bool bWhitens);
		void EndRayFlash();
		uint32 RayFlash = 0;
		/** A cloud cast above him that follows the nearest enemy and strikes it with lightning. */
		void Thundercloud();

		/** The body below the plunge turns to. */
		const FRefinedObject* PlungeTarget = nullptr;
		/** The dash attack's rolls chained so far (0-2). */
		int32 RollChain = 0;
		/** His speed across as the dash attack, the helicopter or the hop began (their speed's limit). */
		float EntrySpeed = 0.0f;
		/** The air combo has taken the struck body's rise. */
		bool bRideTaken = false;
		/** The hop's speed across from its bound, and its steering added to it; his speed as it began. */
		float HopSpeed = 0.0f, HopSteer = 0.0f, HopEntrySpeed = 0.0f;

		/** The teleport: where it began (his place, 50 above his feet), its angle in degrees, the direction it heads (0-7,
		 * -1 none), square held since the dash attack began; its two shots. */
		std::array<float, 2> TeleportStart{};
		float TeleportAngle = 0.0f;
		int32 TeleportDirection = -1;
		bool bTeleportHeld = false;
		FRefinedShot* TeleportStreak = nullptr;
		FRefinedShot* TeleportTrail = nullptr;
		/** The shot a skill holds about him (a whirlwind, the strike ray), ended as he leaves the skill. */
		FRefinedShot* HeldShot = nullptr;
		/** The spiral claw's rise or fall added by the stick so far. */
		float ClawSteer = 0.0f;
		/** The streak slash's start, where its slashes are strewn back from; where it leads his camera across. */
		std::array<float, 2> SlashStart{};
		float SlashCameraTarget = 0.0f;
		/** Which of the cross slash's three looks the next one wears (the game keeps one count for every slash). */
		int32 CrossSlashLook = 0;
		/** The strike ray: where it is held from his place, once known; the frames until it thrusts him back again. */
		std::array<float, 2> RayOffset{};
		bool bRayOffsetKept = false;
		int32 RayPause = 0;
	};
}
