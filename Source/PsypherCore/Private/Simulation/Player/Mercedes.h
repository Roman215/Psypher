#pragma once

#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Shots/MercedesShots.h"

#include <memory>

namespace Psypher
{
	/** Mercedes's own actions, by the game's numbers (her class's). */
	namespace MercedesAction
	{
		/** The charged shot from a crouch, the side attack (her boost in flight), her flight taken from a jump, her
		 * reload. Her up attack (104) only ends; she has no dive (106). */
		constexpr uint16 ChargedShot = 103, UpAttack = 104, SideAttack = 105, Fly = 107, Reload = 109;
		/** On a stage flown through: her ride in as she comes onto it, her ride off its end (its battle won before),
		 * and her landing where it runs out (its battle won). */
		constexpr uint16 RideIn = 114, FlyOut = 115, Land = 116;
	}

	/** Her skills by number: her strikes (POW), her spells and blessings (phozon points), her finishing art. */
	namespace MercedesSkill
	{
		constexpr int32 SlipSlide = 45, LunarsideShot = 46, EnergyShot = 47, PhozonBurst = 48, RoundShot = 49,
			SpreadShot = 50, HunterShot = 51, FlashShot = 52, EarthRoar = 53, BurstRain = 54, UnlimitedAmmo = 55,
			MandragoraMarch = 56, BansheeCall = 57, PixieCall = 58, SpiritCall = 59, Brionac = 60;
	}

	/**
	 * Mercedes: her crossbow's bolts (one a tap, rapid fire while square is mashed, each paid in POW), her charged shot,
	 * her flight (taken in the air, hovering, flown in eight ways, a dash and a boost of its own), and her reload, which
	 * her stillness asks for and which fills the POW gauge; her skills: strikes and spells loosed from her crossbow, the
	 * spirits and pods that answer her bolts with their own, and the blessing that frees her bolts.
	 */
	class FMercedes final : public FRefinedPlayer
	{
	public:
		FMercedes(const FSpriteAnimationSet& Body, const FRefinedParameters& Parameters,
			Simulation::FMersenneTwister& Random);

		/** She flies (her flight's flag). */
		bool Flying() const { return (FlightFlags & Flight::Flying) != 0; }
		/** Her shot charged: its wait begun anew, and the power it gathered let go. */
		void ResetShotCharge();
		/** Her shot has gathered its power: the next bolt is a power bolt. */
		bool ShotCharged() const { return (FlightFlags & Flight::PowerBolt) != 0; }
		/** A charged bolt of hers that lands bursts where it lands, jolting the view down; a mortar bursts the same; earth
		 * roar's charge looses its shockwaves along the ground both ways, and a shockwave jolts the view. */
		void ShotEnded(FRefinedShot& Shot, bool bLanded) override;
		/** With her ability that reloads from phozons, each she takes adds its share of bolts to her magazine; then the
		 * player's take. */
		void TakePhozon(FPhozon& Phozon) override;
		void Forget(const FRefinedObject& Gone) override;
		/** She has come onto a stage (her entrance, or any stage since): her spirits then keep no trail of where their
		 * leaders have been, each closing half the way to its leader each frame. */
		bool EnteredAStage() const { return (FlightFlags & Flight::Entered) != 0; }
		bool FliesThrough() const override { return OnShootingStage(); }

	protected:
		FSpriteSoundOwner SoundsAs() const override;
		bool RunCharacterAction(uint16 Action) override;
		/** Her skill: unless one moves her itself, she hangs still, slowing, as it plays; then the skill by number. */
		bool RunCharacterSkill(int32 Skill, bool bEntered) override;
		/** Some skills are refused on a shooting stage, and her pods' while both pods are about. */
		bool CharacterAllowsSkill(int32 Skill) const override;
		/** Her skill's flash: an effect of her own pose for the crossbow skills, else the common effects' second. */
		FStageEffect* MakeSkillFlash() override;
		/** What her dressing does with a shot once it is made: her crossbow's flash, turned along it, and the round
		 * shots' speeds and heavier strike. */
		void ShotLoosed(FRefinedShot& Shot) override;
		int32 CharacterChargeLevel() const override;
		int32 FirstChargeTime() const override;
		int32 FallAnimation() override;
		bool RecognizeOwnCommand(int32 Slot) override;
		int32 MapAnimation(int32 Request) override;
		int32 TimePassingPose(uint32 /*Count*/) const override { return 4; }
		int32 TimePassedPose(uint32 /*Count*/) const override { return 5; }
		/** Within the command window her rapid fire's count starts over; encased, her flight is let go. */
		void Request(uint16 Action) override;
		/** Flying, whatever ends hovers (the idle). */
		void EndAction(int32 Reason) override;
		/** After the box contacts: the flight's lock counted down, the rapid fire's grace, her flight let go when she
		 * lands or jumps; the dash's and the landing's powder ended. */
		void ClassFirstPass() override;
		/** Her crouched charge glows at her crossbow, in place of her shot's glow. */
		void RaiseThrustGlow(int32 Level) override;
		/** Her reload's wait while she stands (on Easy), her shot's charge, the landing's wait, the flight's flags. */
		void BeforeAction() override;
		/** Her aim and rapid fire read, the action, then her boost's push and the flight's flags. */
		bool StepAction() override;
		bool DashEvade(uint32 Level) override;
		/** A critical of her bolts gives her phozon points. */
		void AfterStrike(FHitRecord& Hit) override;
		/** Her shots: the common effects' bolts, each with its muzzle flash. */
		void DressShot(int32 Kind, FShotLook& Look) override;
		/** Her slide's launch and the share of its speed it loses a frame. */
		float SlideLaunch() const override;
		float SlideFriction() const override;
		/** Her flight holds the POW gauge's recovery back. */
		bool InFlight() const override { return Flying(); }
		/** On a stage flown through, her curse and freeze end, her frog form with them, and she flies it; elsewhere she
		 * comes on foot. */
		void EnteredStage() override;
		/** On a stage flown through, she rides in. */
		uint16 FirstAction(bool bFalls) const override;
		/** Her shots start the camera's look ahead too. */
		bool StartsCameraLead() const override
		{
			return FRefinedPlayer::StartsCameraLead() || (Action() & 0xFFFEu) == PlayerAction::GroundAttack;
		}

	private:
		/** Her crossbow's point: the corner of the box her pose marks it with. */
		static constexpr uint32 CrossbowBox = 0x10, CrossbowCorner = 3;

		/** Her flight's flag word, its bits as the game keeps them. */
		struct Flight
		{
			/** A refill or her shot's charge gave her a power bolt: the next bolt is one. */
			static constexpr uint32 PowerBolt = 1u << 16;
			/** She has come onto a stage (raised at every entrance, never cleared). */
			static constexpr uint32 Entered = 1u << 17;
			/** Rapid fire holds her aim (and her facing). */
			static constexpr uint32 RapidAim = 1u << 27;
			/** A skill moves her itself this frame: her skill's next frame does not hang her still. */
			static constexpr uint32 SkillMotion = 1u << 28;
			/** In the air, R1 held: the flight's free speeds. */
			static constexpr uint32 Free = 1u << 29;
			/** She flies a stage flown through (the shooting stages). */
			static constexpr uint32 Stage = 1u << 30;
			static constexpr uint32 Flying = 1u << 31;
		};
		/** What her next bolt is: up or down held, in the air, flying, crouched; a full charge. */
		struct BoltKind
		{
			static constexpr uint32 Up = 1u << 0, Down = 1u << 1, Air = 1u << 2, Flying = 1u << 3, Crouched = 1u << 4,
				Charged = 1u << 5;
		};

		// Her movement (Mercedes.cpp).
		/** Idle: standing, her reload asked for once she has stood a moment with her POW or her bolts short; flying,
		 * a hover that sinks slowly. */
		void IdleAction();
		bool WalkStep();

		// Her flight (MercedesFlight.cpp).
		/** The flight's push by the stick's way (one of eight, none: nothing): its acceleration, quickened by her
		 * abilities, its speed held within its top. Mode 0 her move, 1 her slow move, 2 her dash, 6 her boost.
		 * False when no way is held. */
		bool FlightPush(int32 Mode);
		/** Flying a stage flown through, her speeds keep 0.8 of themselves each frame before her push. */
		void KeepFlownSpeed();
		/** Her flight taken in the air: its pose, then any command. */
		void FlyAction();
		/** In flight, her side attack: a dash along the stick's way, pushed by her boost while square or R1 is
		 * pressed. */
		void SideAttack();
		/** Her flight's evade: back along her facing, slowing as it goes. */
		bool FlightEvade(uint32 Level);
		/** Her powder trail: the dash's (as square or R1 is pressed in it). */
		void RaiseDashPowder();
		std::weak_ptr<FStageEffect> DashPowder;
		void EndDashPowder(int32 Frames);

		// A stage flown through (MercedesStage.cpp).
		/** Her ride in (114): carried in from behind by her ride's effect, then flying. */
		void RideInAction();
		/** Her ride off its end (115): the scroll quickening, then carried off by her ride's effect, and the stage left by
		 * its end. */
		void FlyOutAction();
		/** Her landing (116): eased under the camera's middle until the ground of the stage's end stands, then on foot. */
		void LandAction();
		/** Her ride's effect raised and held: drawn in its own view at its origin, turned right. */
		void RaiseRide(int32 Animation);
		/** Her ride's effect played at a pace, and her speed its box's corner's step since the last frame; whether that
		 * corner stands. */
		bool RideCorner(std::size_t Pace);
		/** Her ride's effect is gone, or has marked itself ended. */
		bool RideOver() const;
		/** What ends her flight's walk or an action on a stage flown through: the battle won here, her landing; won
		 * before, her ride off its end; else nothing. Whether one was asked. */
		bool AskStageEnd();
		std::weak_ptr<FStageEffect> Ride;
		/** Her ride's corner has been counted, and where it last stood. */
		bool bRideCounted = false;
		std::array<float, 2> RideLast{};

		// Her shots (MercedesShots.cpp).
		/** The ground's and the air's shot: a bolt as it begins, then another for each tap within the rapid fire's
		 * reach. */
		void GroundShot();
		void AirShot();
		/** The shot's steps: the bolt loosed as its first step ends, then its follow-through (true once played). */
		bool ShotStep();
		/** A bolt (or a power bolt) from her crossbow's point along her aim, spread at random in rapid fire, paid in
		 * POW. */
		void LooseBolt();
		/** Whether she can loose a bolt: POW enough (and a bolt in the magazine, which her data makes endless). */
		bool CanShoot() const;
		/** What her next bolt is, as her state and the stick make it. */
		uint32 ReadBoltKind(bool bCharged) const;
		/** Down and square charged, let go: at its first level a crawler along the floor, at its second four homing
		 * bolts at the enemies about her. */
		void ChargedShot();
		/** Her reload: its pose for its frames, after which her POW and her magazine are full. */
		void ReloadAction();
		/** Her magazine and her POW full again; her next bolt a power bolt when asked. */
		void Refill(bool bPowerBolt);
		/** The enemies about her her charged shot's homing bolts are given, nearest first. */
		std::vector<FRefinedObject*> HomingQuarry() const;
		/** Her body posed at once in the animation just set, as her crossbow's point is read from it. */
		void PoseBody() { BodySprite.Pose(); }
		/** The POW a shot spends, unless her stage or a blessing makes it free. */
		void SpendPower(float Cost);
		/** Her crossbow's flash of an animation, attached at its point; none without a stage. */
		FStageEffect* RaiseCrossbowFlash(int32 Animation);
		/** Her crossbow's flash for a shot of hers just made, turned along it when it turns along its flight (or when
		 * asked). */
		void RaiseMuzzleFlash(int32 Animation, const FRefinedShot& Shot, bool bTurned = false);
		/** She flies a stage flown through. */
		bool OnShootingStage() const { return (FlightFlags & Flight::Stage) != 0; }

		// Her strikes and spells (MercedesSkills.cpp).
		/** Her gathering pose before a skill: on the ground, flying, or in the air. */
		void GatherPose(int32 OnGround);
		/** The skill's way, along (1, 0) turned by degrees: the shots that leave her crossbow take it, mirrored by her
		 * facing. */
		void AimSkill(float Degrees);
		std::array<float, 2> SkillWay() const { return {SkillAim[0] * FacingX, SkillAim[1]}; }
		/**
		 * Her cast at a level: its pose, then its glow at her crossbow growing over its frames, then its flash and the
		 * glow faded; true once held a moment past it.
		 */
		bool Cast(uint32 Level, int32 Frames);
		/** A slide along the ground loosing bolts up ahead of her. */
		void SlipSlide();
		/** A leap back, somersaulting, her bolts loosed along her turning aim. */
		void LunarsideShot();
		/** Her crossbow's skills, gathered, then loosed: the energy shot's blast, the round shot's three bolts, the
		 * hunter shot's homing bolts, the flash shot; her camera led behind her then ahead. */
		void CrossbowSkill(int32 Skill);
		/** The hunter shot's bolts, fanned from her crossbow, each a little later, homing on the enemies about her. */
		void HunterVolley(std::array<float, 2> Point, std::array<float, 2> Ahead);
		/** A burst of phozons cast from her crossbow, the stage paused about her. */
		void PhozonBurst();
		/** Bolts swept down from above ahead of her, the sweep stepping down until its end. */
		void SpreadShot();
		/** A charge along the ground that lands in shockwaves. */
		void EarthRoar();
		/** A sprinkler loosed ahead that rains bolts where it stops. */
		void BurstRain();

		// Her blessings (MercedesBlessings.cpp).
		/** The blessing that frees her bolts a while. */
		void UnlimitedAmmo();
		/** Shots fanned up from her crossbow that home on the mandragoras about her. */
		void MandragoraMarch();
		/** One of her two pods loosed (the banshee's or the pixie's), if one is free; true once played. */
		bool CallPod(int32 Kind);
		/** Her finishing art: three films over the picture, and Brionac's bolts down on the stage (FinishingArts.cpp); true
		 * once they have played. */
		void Brionac();
		bool PlayBrionac();
		void RainBrionac();
		/** Three spirits loosed in a line, the first trailing her, each the one before. */
		void SpiritCall();
		/** Her bolt answered: each spirit looses its own along it, each pod its own once its wait is out. */
		void HelpersLoose(std::array<float, 2> Way);

		/** Her flight's flags (Flight). */
		uint32 FlightFlags = 0;
		/** The action her frame began with. */
		uint16 FrameAction = 0;
		/** Frames until standing still refills her (on Easy), and what it starts at. */
		int32 ReloadWait = 0;
		/** Frames until her shot is charged again (its glow raised, her next bolt a power bolt); none counted before her
		 * first bolt. */
		int32 ShotCharge = -1;
		std::weak_ptr<FStageEffect> ChargeGlow;
		/** Frames she keeps flying after touching the ground. */
		int32 LandingWait = 0;
		/** Frames the POW gauge's recovery is held after a shot. */
		int32 RecoveryHold = 0;
		/** The flight's lock after a soft landing. */
		int32 FlightLock = 0;
		/** Frames of the rapid fire's grace after square is pressed. */
		int32 RapidGrace = 0;
		/** Bolts loosed in a row (the rapid fire's count). */
		int32 RapidCount = 0;
		/** Her aim (65,536ths of a turn) and where it turns toward. */
		int16 Aim = 0, AimTarget = 0;
		/** The rapid fire's last spread, in degrees. */
		float Spread = 0.0f;
		/** Her facing as rapid fire holds it. */
		float HeldFacing = 1.0f;
		/** Her magazine: its size, the bolts in it. */
		int32 Magazine = 0, Bolts = 0;
		uint32 NextBolt = 0;
		/** Her boost's push, added to her place each frame and slowing. */
		std::array<float, 2> Boost{};
		/** The crawler's way. */
		std::array<float, 2> CrawlerWay{};
		/** The enemy the homing bolt being loosed is given (none: it flies on its way). */
		FRefinedObject* NextQuarry = nullptr;
		/** Frames until her next powder, and its count of looks. */
		int32 PowderWait = 0, PowderFrames = 0, PowderLook = 0;

		/** Her skill's aim (unmirrored), and where her camera leads while a crossbow skill plays. */
		std::array<float, 2> SkillAim{};
		float SkillCameraTarget = 0.0f;
		/** The spread shot's sweep: its angle, and its shots so far. */
		float SpreadAngle = 0.0f;
		int32 SpreadShots = 0;
		/** Where the lunarside shot leapt from: it ends falling back past it. */
		float LeapHeight = 0.0f;
		/** Her cast's glow at her crossbow, and its flash. */
		std::weak_ptr<FStageEffect> CastGlow, CastFlash;
		/** What her skills' shots home on (the enemies about her for her hunter shot and her charged shot, the
		 * mandragoras for her march), and the shots given one so far. */
		std::vector<FRefinedObject*> Quarry;
		int32 QuarryCount = 0;
		/** Her spirits, and her two pods. */
		std::array<FSpirit*, 3> Spirits{};
		std::array<FPod*, 2> Pods{};
	};
}
