#pragma once

#include "Simulation/Objects/RefinedObject.h"
#include "Simulation/Player/LogicalInputs.h"
#include "Simulation/Player/PowGauge.h"
#include "Simulation/PlayerCameraTracking.h"
#include "Simulation/PlayerInventory.h"

#include <array>
#include <deque>
#include <memory>
#include <vector>

namespace Psypher
{
	class FStageCameraTask;
	class FRestaurantCook;
	class FStageEffect;
	struct FStageExit;
	struct FPlayerRecord;
	class FWorldItem;
	namespace ItemUseData
	{
		struct FMeal;
	}

	/** The player's actions this port follows, by the game's own numbers (the actor's task step). */
	namespace PlayerAction
	{
		constexpr uint16 Idle = 7, Walk = 8, Jump = 9, Fall = 10, Crouch = 16, Guard = 17, Dash = 19;
		/** The attacks: the ground combo, the air combo, the crouching slide. */
		constexpr uint16 GroundAttack = 100, AirAttack = 101, Slide = 102;
		/** Gwendolyn's own: the charged crouching thrust, the rising slash, the running charge, the dive, the glide, the
		 * dive out of the glide and the guard's counter. */
		constexpr uint16 ChargedThrust = 103, RisingSlash = 104, RunningCharge = 105, Dive = 106, Glide = 107,
			GlideDive = 108, GuardCounter = 109;
		/** Righting herself in the air out of a down. */
		constexpr uint16 Recovery = 112;
		/** R1 held: phozons drawn in. */
		constexpr uint16 Absorb = 122;
		/** An item of her bag used (the item ring's choice); the item ring itself (triangle). */
		constexpr uint16 ItemAction = 123, ItemRing = 124;
		/** A skill used from its shortcut. */
		constexpr uint16 Skill = 125;
		/** In a scene, its page's to pose; her talk opening; leaving a scene; her speaking begun and ended by its
		 * commands. */
		constexpr uint16 InScene = 90, TalkOpening = 91, SceneLeaving = 92, TalkStart = 93, TalkEnd = 94;
		/** At a restaurant: seated at its table, coming in to a town's and sitting at it, sitting down at the travelling
		 * cook's, eating, walking out of a town's, getting up from the cook's. */
		constexpr uint16 Seated = 129, ComingToTable = 130, SittingDown = 131, Dining = 132, WalkingOut = 133,
			GettingUp = 134;
		/** Her things held out to a merchant, who buys them. */
		constexpr uint16 SellingItems = 128;
		/** A find that matters held up, its name shown. */
		constexpr uint16 HoldingUpReward = 135;
	}

	/**
	 * One of the player's 32 commands: an action its recognizer asks for from the inputs, the actions that allow it, and
	 * how recently it was triggered (its priority among the triggered: the lowest wins).
	 */
	struct FPlayerCommand
	{
		uint32 State = 0;
		int32 TriggeredFor = 0;
		/** Requests of its action in a row (since the counts were reset), at most its window. */
		int32 Repeats = -1;
		/** At most its window's requests in a row, and the frog's in the frog form. */
		int32 Window = 100000, FrogWindow = 100000;
		int32 Countdown = 0, CountdownCopy = 0;
		/** The mode it was last asked with. */
		uint32 Mode = 0;
	};

	/** What a frame of the stage gives the player. */
	struct FPlayerFrameInput
	{
		/** Read, and suppressed by the actions that consume a press. */
		FLogicalInputs* Inputs = nullptr;
		/** The stage manager's task in its play step: the commands are read only then (except walking). */
		bool bStageInPlay = true;
	};

	/** The playable characters, by the game's numbers (the player's variant). */
	namespace PlayerCharacter
	{
		constexpr int32 Gwendolyn = 0, Cornelius = 1, Mercedes = 2, Oswald = 3, Velvet = 4, Alice = 5;
		/** The plain forms three of them take on the stages that ask for them, variants of their own: Gwendolyn in her dress,
		 * Cornelius and Velvet unarmed. */
		constexpr int32 GwendolynInDress = 6, CorneliusUnarmed = 7, VelvetUnarmed = 8;

		/** A character's variant on a stage that asks for the plain form, or on another. */
		constexpr int32 FormOf(int32 Character, bool bPlain)
		{
			switch (bPlain ? Character : Alice)
			{
			case Gwendolyn: return GwendolynInDress;
			case Cornelius: return CorneliusUnarmed;
			case Velvet: return VelvetUnarmed;
			default: return Character;
			}
		}

		/** Whether the crystal of a character's Psypher is blue; the others' are red. */
		constexpr bool BearsBlueCrystal(int32 Character) { return Character == Gwendolyn || Character == Cornelius; }
	}

	/**
	 * The Refined player as the original's actor runs it: its action as a sequence of steps, its commands read from the
	 * logical inputs, its movement integrated each frame, its body sprite. The stage runs its passes in the task tree's
	 * order: first, logic, third (after the object manager's ground walk), final. What is the player's own is here; each
	 * character's class (MakeRefinedPlayer) adds its attacks, skills and appearance, as the original's classes override
	 * the player's.
	 */
	class FRefinedPlayer : public FRefinedObject
	{
	public:
		PSYPHERCORE_API FRefinedPlayer(int32 Character, const FSpriteAnimationSet& Body,
			const FRefinedParameters& Parameters, Simulation::FMersenneTwister& Random);

		/** The player lies down for a moment only before she gets up. */
		int32 LyingFrames() const override { return 10; }

		/**
		 * Placed and idle, as the entrance leaves the player once its appearance is bound, its status that of its level
		 * (Gwendolyn's growth table) and its hit points full.
		 */
		PSYPHERCORE_API void Enter(float X, float Y, float Facing, int32 Level = 0,
			EDifficulty Difficulty = EDifficulty::Normal);

		/** The logic pass with the frame's inputs (the manager's frames give them through SetFrame). */
		PSYPHERCORE_API void LogicPass(const FPlayerFrameInput& Frame);
		PSYPHERCORE_API void LogicPass() override;
		/** The inputs the manager's next frame gives the player. */
		void SetFrame(const FPlayerFrameInput& Frame) { Pending = Frame; }

		bool IsPlayer() const override { return true; }
		/** Her charged thrust (its action's flag 4) strikes big once it has a charge level. */
		bool StrikesBig() const override { return (ActionFlags & (1u << 4)) != 0 && 1 <= ChargeLevel(); }
		FStrikeBox PushBox() const override;
		bool KeepsColoursUnseen() const override;
		/** The object's draw pass, then the points phozons fly to gathered from her pose. */
		void DrawPass() override;

		/** She is in one of the scenes' actions (129-134), through which the stage's sheep and chickens leave off their
		 * wandering. */
		/** A scene has her: in it, entering, leaving, or at what one commands. */
		bool InScene() const { return static_cast<uint16>(Action() - 90) < 5 || static_cast<uint16>(Action() - 126) < 8; }
		bool InSceneAction() const { return static_cast<uint16>(Action() - 129) < 6; }

		// The phozons she absorbs.
		/** The nearest corner to the phozon of her absorb points' first set, or its centre; without one her centre. */
		std::array<float, 2> AbsorbPoint(const FPhozon& Phozon) const override;
		/** Where she draws phozons in to with none in question: her absorb points' first centre; without one her
		 * centre. */
		PSYPHERCORE_API std::array<float, 2> AbsorbCentre() const;
		/** She holds her absorb this frame, drawing phozons in from far off. */
		bool DrawsPhozonsIn() const { return (ActionFlags & (1u << 1)) != 0; }
		/** The object's take, then the phozon's worth to her phozon points, one more in her stock, and an enemy's heals
		 * her a little. */
		void TakePhozon(FPhozon& Phozon) override;
		int32 PhozonReach() const override { return AbsorbReach; }
		/** Her phozon points (PP), from 0 to her maximum (99 at most); the phozons in her stock, to its limit. */
		float PhozonPoints = 0.0f;
		/** The most phozon points she may hold: her status's, with what her learned skills and accessories add, at most
		 * 99. */
		float MostOfPhozonPoints() const;
		/** Her phozon points filled to her most. */
		void FillPhozonPoints() { SetPhozonPoints(MostOfPhozonPoints()); }
		int32 Stock = 0, StockLimit = 99999;
		/**
		 * One of her stock given out as a phozon of her own, every interval of frames from the ninth on while the
		 * stock lasts: from one of her absorb points (drawn), thrown up ahead of her by a drawn angle, absorbed only
		 * after a wait; with a sparkle and its glow when one may be made (also as an enemy draws them out of her).
		 * False when none is given.
		 */
		bool EmitPhozon(int32 Age, int32 Interval, int32 Wait);
		/** The buttons pressed this frame among those a struggle counts. */
		int32 StrugglePresses() const override;
		/** A command slot's requests of its action in a row (a combo's hits so far). */
		int32 CommandRepeats(int32 Slot) const { return Commands[static_cast<std::size_t>(Slot)].Repeats; }
		/** Her finishing art holds the stage, this frame or the last. */
		bool InFinishingArt() const override { return bFinishingArt || bFinishingArtBefore; }
		/** This frame's alone. */
		bool HoldsForArt() const { return bFinishingArt; }
		/** How an art's films are laid over the picture, as the last frame posed one left it (none: none has yet). */
		struct FFilmFit
		{
			float Scale = 1.0f;
			std::array<float, 2> Offset{};
		};
		const std::optional<FFilmFit>& FilmsFitted() const { return FilmFit; }
		/** Frames she is still out of play (and blinks) after righting herself or getting up. */
		int32 Invincible() const { return InvincibleFrames; }
		/** Kept out of play for some frames. */
		void Shelter(int32 Frames) { InvincibleFrames = Frames; }

		// Her skills and the POW gauge.
		/** Her character (PlayerCharacter), in whichever form: her variant tells that. */
		const int32 Character;
		/** She is in her plain form: she walks, crouches, turns and talks, and does nothing else. */
		bool InPlainForm() const { return PlayerCharacter::Alice < Variant; }
		/** Gwendolyn in her dress, whose gauges are put away as well. */
		bool InDress() const { return Variant == PlayerCharacter::GwendolynInDress; }
		/** Her POW gauge: the power her skills spend, the skills she has learned and the shortcuts that use them. */
		FPowGauge Gauge;
		/** The gauge's skills, shortcuts and bonuses made from the save's levels and shortcuts, as she is made. */
		PSYPHERCORE_API void RefreshSkills();
		/** The gauge's shortcuts made again from the save's, as the skill menu does after a change. */
		PSYPHERCORE_API void RefreshShortcuts();
		/** Whether a skill of the gauge's may be used now (allowed, on the ground or in the air as it asks, paid for);
		 * whether she falls short of its points or its power. */
		PSYPHERCORE_API bool SkillUsable(int32 Skill, bool* bShort = nullptr, int32* Lacks = nullptr);
		/** The skill menu may open: her skills are allowed, and she has learned one that is used. */
		PSYPHERCORE_API bool OffersSkillMenu() const;
		/** A skill taken from the skill menu: asked for as her shortcut asks (when she has learned it), and begun. */
		PSYPHERCORE_API void TakeSkill(int32 Skill);
		/** Her status's offence and her learned skills' first bonus. */
		float StrikeOffence() const override { return static_cast<float>(Gauge.Bonuses[0]) + CurrentStatus.Offence; }
		/** A skill's attack at the skill's level in the save, from its second (her shots' too). */
		PSYPHERCORE_API int32 LevelAttack(int32 Attack) const override;
		/** Her character's power-ups that build up a power (Oswald's berserk, and his skill's second berserk; none for
		 * the others): whether each holds, and its power out of 100. */
		struct FPowerUps
		{
			bool bFirst = false;
			float First = 0.0f;
			bool bSecond = false;
			float Second = 0.0f;
		};
		virtual FPowerUps PowerUps() const { return {}; }
		/** The first power-up's power set, held to its range. */
		virtual void SetPowerUpPower(float /*Power*/) {}
		/** Both power-ups set as they stood, their powers held to their ranges. */
		virtual void SetPowerUps(const FPowerUps& /*Stood*/) {}
		/** The skill she is using (-1 outside one), and the one her shortcut held asked for when last read. */
		int32 SkillInUse() const { return UsedSkill; }
		int32 ShortcutSkill() const { return HeldSkill; }

		/** She is made whole, as a chapter of her story begins. */
		using FRefinedObject::Restore;

		// The items she takes.
		/** Her pockets and her purse, and the save's records of what she has found. */
		FPlayerInventory Inventory;
		FInventoryProgress Progress;
		/** An item given her at a place: money to her purse, anything else to her pockets; false when she has no room. */
		PSYPHERCORE_API bool ReceiveItem(int32 Item, int8 Grade, std::array<float, 2> Place) override;
		/** She stays on her floor this frame, whatever is pressed. */
		void StayOnFloor();
		/** The item her crouch would take: the nearest she may take within her reach, else the nearest anywhere. */
		const FRefinedObject* ItemInReach() const { return ReachedItem; }
		/** It is within her reach. */
		bool ReachesItem() const { return ReachedItem != nullptr && bItemInReach; }
		/** Frames since she last took an item (20 as she takes one). */
		int32 PickupTimer = 0;
		PSYPHERCORE_API void Forget(const FRefinedObject& Gone) override;

		// What she wears and what it gives her (PlayerEquipment.cpp).
		/**
		 * An accessory of hers (by its serial) worn in a place, or taken off: her accessories counted anew, a rise from a
		 * fall for each bonus of it that gives one, and her share of hit points kept through her new most. False when
		 * it may not be (no accessory, no such place, not worn).
		 */
		PSYPHERCORE_API bool WearAccessory(uint16 Serial, int32 Place);
		PSYPHERCORE_API bool TakeOffAccessory(uint16 Serial);
		/** An accessory given her (stored with a serial of its own) and worn in a place, as her save's worn ones are
		 * put on; false when it may not be. */
		PSYPHERCORE_API bool PutOn(int32 Item, int32 Place);
		// What her items' use reads of her (PlayerItemUse.cpp; the use itself is the object's, Items/ItemUse.cpp).
		FRefinedPlayer* AsPlayer() override { return this; }
		/** A meal eaten: its experience, the most hit points it adds (to 9999); the hit points it heals, raised by her
		 * accessories for food. */
		int32 EatMeal(const ItemUseData::FMeal& Meal);
		/** What a meal adds to her most hit points, at the rate the player chose. */
		void RaiseMostHitPoints(int32 Added);
		/** A mandragora's fruit eaten: a hundredth of what her level takes to reach the next in experience, a twentieth
		 * of her most hit points healed (each at least one). */
		int32 EatFruit();
		/** A meal's heal past her most hit points kept, up to her most, while her accessories keep it. */
		void KeepHeal(int32 Healed);
		/** What her accessories have kept of her meals' healing past her most hit points: spent before them by damage, and
		 * gone once no accessory keeps it. */
		int32 KeptHeal = 0;
		int32 TakeDamageFirst(int32 Damage) override;
		void AddPhozonPoints(float Points) override;
		/** A shot of hers gone: her cursing cloud leaves its curse behind. */
		void ShotEnded(FRefinedShot& Shot, bool bLanded) override;
		/** A strike her store of sparks took: she is out of play a while. */
		void Shielded() override;
		/** What her worn accessories give of a kind, raised by her character's ability for them. */
		PSYPHERCORE_API float EquipmentBonus(int32 Kind) const;
		bool HasWornBonus(int32 Kind) const override { return Inventory.HasBonus(Kind); }
		/** Her inventory's value of a kind is hers, raised by her ability, whoever asks. */
		float WornBonus(int32 Kind) const override { return EquipmentBonus(Kind); }
		float WornResistance() const override { return Inventory.Resistance(); }
		/** Her attack (more as her hit points fall, by her accessories), her defence and her luck, with what her
		 * accessories and her blessings add. */
		float AttackPower() const override;
		float DefencePower() const override;
		float CurrentLuck() const override;
		/** Her status's most hit points, the gauge's and what she has eaten added, raised by her accessories; 9999 at
		 * most. */
		int32 MostHitPoints() const override;
		/** Her endurance, which quickens the POW gauge's recovery and spares her guard: her status's, the gauge's and
		 * her accessories'. */
		float Endurance() const;
		float GuardDamageCut() const override;
		/** What her gauge adds to her most hit points, her endurance and her luck (her skills add none of them). */
		int32 HitPointsBonus = 0, EnduranceBonus = 0, LuckBonus = 0;
		/** The most hit points her meals have added (to 9999). */
		int32 EatenHitPoints = 0;
		/** Her worn accessories' rises from a fall counted anew (as her save's accessories are put on). */
		PSYPHERCORE_API void CountRevives();
		/** At no hit points after a hit: a rescue's blessing, else an accessory's rise, raises her. */
		void RiseFromFall() override;
		/** Her damage raised by her accessories, her strike blessings and her abilities (PlayerDamage.cpp). */
		float StrikerBonuses(float Value, const FRefinedObject& Target, const FHitRecord& Hit,
			bool bByShot) const override;
		/** Her abilities that cut a strike on her, by her character. */
		float TakenBonuses(float Value) const override;
		/** Mercedes's ability that makes her marked shots stagger more. */
		int32 ShotStagger(int32 Amount, const FAttackRecord& Record) const override;
		/** Mercedes's ability that makes her strikes and her shots stagger more while her POW gauge is full. */
		int32 BodyStagger(int32 Amount) const override;
		void BlessShot(FRefinedShot& Shot) override;
		/** Her abilities in the statuses her strikes give and take (PlayerStatusBonuses.cpp). */
		int32 SkillStatus(float& Amount, float& Time, float& Extend) const override;
		void StrengthenStatus(int32 Status, const FHitRecord& Hit, float& Amount, float& Time,
			float& Extend) const override;
		void WeakenStatus(float& Amount, float& Extend) const override;
		bool HoldsOffStatuses() const override;
		bool Eating() const override;
		/** Her fortune blessing's second value (a rate), and what her accessories add above one. */
		float DropRate() const override;

		// Her growth (PlayerGrowth.cpp).

		/** The experience she has gathered, which her levels are reached at. */
		int32 Experience = 0;
		/** What her levels have given her to learn new skills with (one a level from her second to her sixty-fifth): a
		 * skill's first level is learned against it. */
		int32 SkillPoints = 0;
		/**
		 * Experience gained (none while she has no hit points): raised by her blessing and her ability for it, then
		 * added; each level it reaches in turn is hers, with a share of her most hit points back and its skill points.
		 */
		PSYPHERCORE_API void GainExperience(uint32 Amount);
		/** A kill's score: a share of what her level takes to reach the next, by the defeated body's level against hers
		 * (and by its class once the battle has started), at least one. Nothing while a scene plays or in the tenth
		 * area. */
		void ScoreDefeat(const FRefinedObject& Defeated) override;
		/** Her accessories' pull: a zone about her body as it was last drawn draws the bodies about her in. */
		void PullAbout();
		/** Her accessories' weight, then the integration. */
		void UpdatePosition() override;

		// Her strikes told back to her (PlayerStrikes.cpp).
		/** Her chain's strikes so far (counted only where the interface shows them), and Cornelius's skills used within
		 * it; the chain's and the count's upgrades read them. */
		int32 ChainCount = 0, ChainSkills = 0;
		/** The damage she has dealt within the last two seconds, as her last logic pass summed it. */
		int32 RecentDamage() const { return DamageLately; }
		/** The shares of her most hit points the blows she took have cost her, summed since she came onto the stage. */
		float DamageShareTaken() const { return ShareTaken; }
		/** Her chain broken and what it was reckoned from forgotten, as she comes onto a stage. */
		void BeginStrikes();
		/** The times she has passed the time, which choose among her character's ways. */
		uint32 TimesPassed = 0;

		// The camera.
		/** Her camera sample: where she asks the stage's camera to look (ahead of her, toward the enemies about her,
		 * where she will land) and how near. */
		FPlayerCameraTracking CameraTracking;
		/** The camera's target she offers: her sample's centre with its offset, at its zoom. */
		PSYPHERCORE_API FStageCameraPlayer CameraTarget() const;
		/** The stage camera enters the stage at her place, and her sample starts there at its confined zoom. */
		PSYPHERCORE_API void EnterCamera(FStageCameraTask& Camera);
		/**
		 * Her sample brought up to date, as the object manager's third pass does before the camera's tick (unless this
		 * frame's actions hold it): her place, speed, facing and action, the bodies her last third pass found about her,
		 * the landing ahead of her on the stage's floors, and the options' choices.
		 */
		PSYPHERCORE_API void UpdateCameraTracking(const FStageCameraSequence& Camera);
		/** The bodies about her the camera frames, nearest first, as her last third pass found them. */
		const std::vector<FRefinedObject*>& CameraTargets() const { return StageTargets; }

		// The item in her hands (PlayerItemAction.cpp).
		/** The item at a place of her bag chosen for her hands (the item ring's choice; -1 none), any item in her hand
		 * ended. */
		PSYPHERCORE_API void ChooseItem(int32 Place);
		/** The item in her hand, or none. */
		FWorldItem* ItemInHand() const { return InHand; }
		/** An item stored in her bag, its order left for later: its place there (a stack's own, else the last of the item), or
		 * -1 when its stack is full. */
		PSYPHERCORE_API int32 StoreItem(int32 Item, int8 Grade);
		/** The item at a place of her bag chosen and used (the item action), as the item ring hands one over. */
		PSYPHERCORE_API void HandItem(int32 Place);

		// The item ring (PlayerItemRing.cpp).
		/** The in-stage interface's screens her ring action opens: the item menu's, and the keys' for a door or a chest. */
		static constexpr int32 RingScreen = 5, KeyScreen = 33;
		/** Her pose has come to its event of a kind (at once when it has none). */
		PSYPHERCORE_API bool PoseReached(uint32 Event) const;
		/** The screen she asks the stage to open (her ring action, as it waits for it), or -1. */
		PSYPHERCORE_API int32 AskedScreen() const;

		// What she may turn to where she stands (PlayerInteractions.cpp).
		/** The door and the switch in her reach, by their rules' numbers (0 none: while a battle is on, neither), and the
		 * chest or bell nearest her. */
		int32 DoorInReach() const { return ReachedDoor; }
		int32 SwitchInReach() const { return ReachedSwitch; }
		/** The exit of the stage she is at (none: she is at none, or none lets her out now). */
		const FStageExit* ExitInReach() const { return ReachedExit; }
		/** The press that took her out of the stage asks for nothing else. */
		void HoldCommandsBack() { bSwitchPressed = true; }
		PSYPHERCORE_API void LeaveStage() override;
		/** What she does as a stage she is on begins (her round's first, and each she comes out on): what is still held of
		 * the presses that brought her there asks for nothing, and her decoy's mark ends; at one of the last battles all her
		 * blessings and bad states do. Her character's own beside it. */
		PSYPHERCORE_API virtual void EnteredStage();
		/** She comes out on a stage she has travelled to: entered, then set out on it. */
		void ComeOut(std::array<float, 2> Place, float Way, bool bFalls)
		{
			EnteredStage();
			SetOut(Place, Way, bFalls);
		}
		/** A round left for another, or for the world, from a stage joined to its home or not: the chest keys she has found
		 * in it stay with it (from its home they go along), and her blessings and bad states end. */
		PSYPHERCORE_API virtual void LeaveRound(int32 Number, bool bFromHome);
		/** A round come to, on a stage joined to its home or not: hers again are the chest keys it has kept (but at its
		 * home, where she has those she came with). */
		PSYPHERCORE_API virtual void ComeToRound(int32 Number, bool bAtHome);
		/** Set out on the stage she has entered: at a place, facing a way, standing, falling onto it, or as her character
		 * begins a stage flown through. */
		PSYPHERCORE_API void SetOut(std::array<float, 2> Place, float Way, bool bFalls);
		/** She flies through the stage (Mercedes on a shooting stage): down and square ask nothing of her. */
		virtual bool FliesThrough() const { return false; }
		/** What she has, recorded (PlayerRecord.cpp); and all of it as it was, but for what she has been taught since: let
		 * off a stun, a freeze and a curse, her gauge full and out of play a while. */
		PSYPHERCORE_API FPlayerRecord Record() const;
		PSYPHERCORE_API void TakeBack(const FPlayerRecord& Had, bool bFelled);
		/** Gone, for another form of hers to be made in her place: the sparks about her end with her. */
		void GiveWay();
		FRefinedObject* BodyInReach() const { return ReachedBody; }
		/** In the stage's play: the switch in her reach pressed, as she stands or walks, by the interaction's button with up
		 * held; none of her commands but the walk is read that frame. Whether it was. */
		bool PressSwitch(const FLogicalInputs& Inputs);
		/** What her accessories give counted anew, her phozon points and the healing she keeps held within their most:
		 * as the item menu closes. */
		PSYPHERCORE_API void RecountEquipment();
		/** As she is made, and as each stage she leaves is emptied: out of play no longer, her accessories' bonuses and
		 * rises counted anew, and Oswald's learned rise his again. */
		PSYPHERCORE_API void Renew();
		/** Oswald's rise from a fall, once he has learned it: by its share of his most hit points, until used up. */
		void GiveLearnedRise();
		/** The camera brought to her, a little nearer, as she opens the ring and uses an item. */
		void FrameForItem();
		/** Her ability's share in what the things she mixes give. */
		PSYPHERCORE_API float MixingShare() const;

		// Her conversations (PlayerConversation.cpp).
		/** What a talk's opening takes from her: the curse's frog form, what makes her small, her decoy. */
		PSYPHERCORE_API void LayAsideForTalk();

		// Her dealings with a merchant (PlayerShopping.cpp).
		/** She sells out of her bag; and is let go from the talk. */
		void SellItems();
		void LeaveTalk();
		/** What is left of a price by her haggling. */
		PSYPHERCORE_API float PriceShare() const;

		// What she holds up (PlayerRewards.cpp).
		/** She has taken something she is to hold up: the stage stands still until she has. */
		bool HoldsUpReward() const { return bRewardToHoldUp; }
		/** Something to hold up, its icon come home to her. */
		void QueueRewardToHoldUp(int32 Item) { RewardsToHoldUp.push_back(Item); }

		// Her meal at a restaurant (PlayerMeal.cpp).
		/** What each character's item box holds, beside her bag; and hers. */
		std::array<FBoxInventory, 5> ItemBoxes;
		FPlayerInventory& ItemBox() { return ItemBoxes[OwnBox()]; }
		const FPlayerInventory& ItemBox() const { return ItemBoxes[OwnBox()]; }
		std::size_t OwnBox() const { return std::min(static_cast<std::size_t>(Character), ItemBoxes.size() - 1); }
		/** She sits down at a cook's table; eats the dish set before her; gets up and leaves. */
		void SitDownWith(FRestaurantCook& TableCook);
		void EatServedDish();
		void LeaveTable();
		/** A town's host serves her at his table, where she sits or is coming to sit; she walks out of it. */
		void ServedBy(FRestaurantCook& Host) { Cook = &Host; }
		void WalkOut();
		/** In one of her actions at the restaurant; and sat down there, until she gets up. */
		bool AtRestaurant() const;
		bool SitsAtTable() const { return bSitsAtTable; }

		// Her frog form (PlayerFrogForm.cpp).
		/** She is a frog: a curse she took up changed her, until it ends. */
		bool InFrogForm() const override { return bFrogForm; }
		/** Her character's power-up holds, which changes her moves and her speeds (none for most). */
		virtual bool PoweredUp() const { return false; }
		/** She flies (Mercedes's flight): the POW gauge's recovery waits, and her guard floats, slowing. */
		virtual bool InFlight() const { return false; }
		/** The action she sets out on a stage with: falling onto it, coming in to a town's table, or standing. */
		virtual uint16 FirstAction(bool bFalls) const;

		/** The record of one of her character's skills at its learned level, or none while unlearned. */
		const FSkillRecord* AbilityRecord(int32 Skill) const;

	protected:
		FStatusRules StatusRules() const override;
		/** A status first put on her tells its tip. */
		void EffectMade(FAttachedEffect& Effect) override;
		void RunActions() override;
		void Request(uint16 Action) override;
		void EndAction(int32 Reason) override;
		/** A guarded strike gives the POW gauge back a measure, any other a share of her damage. */
		void AfterHit(FHitRecord& Hit) override;
		/** A strike of hers, or of a shot of hers, has landed: the chain grows, the battle's score counts it, and what
		 * heals her or brings her coins by striking does. */
		void AfterStrike(FHitRecord& Hit) override;
		/** A strike her dash evaded gives the gauge back the dodge's measure, once an action. */
		void AfterDodge(FHitRecord& Hit) override;
		/** A drain of kind 7 heals her by what it brings. */
		void DrainReturned(int32 Kind, int32 Value) override;
		/** Her third pass's own part: the bodies about her the camera frames found, and this frame's action flags kept
		 * as the last frame's and cleared. */
		void ClassThirdPass() override;

		// What each character's class gives her.
		/** Her character's own actions (100-125 but the slide, the absorb and the skill); false for another. */
		virtual bool RunCharacterAction(uint16 Action) = 0;
		/** Her character's skills by number (its flash begun as it is entered); true when it has one. */
		virtual bool RunCharacterSkill(int32 Skill, bool bEntered) = 0;
		/** The crouching thrust's charge: -1 under its first level's time, then 0, 1 or 2, by her character's times
		 * (the frog's in her frog form). */
		int32 ChargeLevel() const { return bFrogForm ? FrogChargeLevel() : CharacterChargeLevel(); }
		virtual int32 CharacterChargeLevel() const = 0;
		/** How long the first level of that charge takes: so long square, held on from her dive, slides her no more. */
		virtual int32 FirstChargeTime() const { return 0; }
		/** The glow of her body as the thrust's charge comes to a level, an animation of her own (-1 none). */
		virtual int32 ChargeGlowAnimation(int32 /*Level*/) const { return -1; }
		/** Whether she may do anything of her own now: up and herself, held by none, with nothing to hold up and in no
		 * pose of a status, a talk, a meal or a scene. */
		bool CanAct() const;
		/** The fall her landing begins with, for the animation she plays in the air. */
		virtual int32 FallAnimation() = 0;
		/** Her character's own recognizer, first: true when it has read the slot. */
		virtual bool RecognizeOwnCommand(int32 /*Slot*/) { return false; }
		/** The action's step, as her task runs it: the action's body (her character may add its own about it). */
		virtual bool StepAction() { return RunAction(Action()); }
		/** Her character's part of the frame before the action's step (none for most). */
		virtual void BeforeAction() {}
		/** The dash's evade at a level of its action: Gwendolyn's, Cornelius's and Oswald's (Evade), or the other
		 * (EvadeTurning) for Mercedes and Velvet; true once it has ended. */
		virtual bool DashEvade(uint32 Level);
		/** What her class adds as the dash's evade begins, its way and pose chosen. */
		virtual void EvadeBegun() {}
		/** Whether her character lets a skill be used now, beyond the common checks. */
		virtual bool CharacterAllowsSkill(int32 /*Skill*/) const { return true; }
		/** Powered up, her strikes jolt the camera across. */
		bool StrikeJoltsCamera() const override { return PoweredUp(); }
		/** Nothing keeps her, left standing, from passing the time: a battle, an enemy near, a power-up, a curse or her size. */
		virtual bool MayPassTime() const;
		/** How her character passes it, the count-th time: the pose, and the one that closes it (none: -1). */
		virtual int32 TimePassingPose(uint32 /*Count*/) const { return -1; }
		virtual int32 TimePassedPose(uint32 /*Count*/) const { return -1; }
		enum class ETimePassed : uint8 { Opening, BrokenOff, Closing };
		/** What goes with those poses, each frame of them and as each begins. */
		virtual void TimePassing(ETimePassed /*Part*/, bool /*bEntered*/) {}
		/** Her action starts her camera's look ahead at once: the guard, the dash and a skill (and her character's
		 * own). */
		virtual bool StartsCameraLead() const
		{
			const uint16 Number = Action();
			return Number == PlayerAction::Guard || Number == PlayerAction::Dash || Number == PlayerAction::Skill;
		}
		/** A shot of hers held the gauge's recovery back this frame; the gauge's next frame lets it go. */
		bool bGaugeRecoveryHeld = false;
		/** The gauge recovers nothing until her next action is requested (the decoy trap, Oswald's berserk call). */
		bool bGaugeHalted = false;
		/** Her movement by her character: the slide's launch and the share of its speed it loses a frame, the walk's
		 * acceleration and top speed, the jump's speed across, its lift (on the ground or in the air), and gravity
		 * rising and falling. */
		virtual float SlideLaunch() const { return 40.0f; }
		virtual float SlideFriction() const { return 0.1f; }
		virtual float MoveAcceleration() const;
		virtual float MoveTopSpeed() const;
		virtual float JumpCarry() const;
		virtual float JumpLift() const;
		virtual float JumpRiseGravity() const;
		virtual float JumpFallGravity() const;

		// The frame.
		/** The logic pass every character shares: her commands, her gauge, her action, the items about her. */
		void CommonLogicPass();
		/** The commands' clocks, and their counts begun anew by the ground. */
		void AdvanceCommands();
		/** What landing, leaving the ground and the actions after them give her back: the jumps, the attack upward, the
		 * one to a side and the glide. */
		void RenewCommands();
		/** Square held on from a dive that has landed. */
		void AdvanceSlideRefusal();
		void AdvanceCharge();
		/** The slash trail, raised once while the body poses its blade's trail boxes. */
		void RaiseSlashTrail();
		/** Her push box about her feet, renewed each frame by her logic pass: 64 wide, 150 tall at her height's scale. */
		void RenewPushShape();
		FStrikeBox PushShape{-32.0f, -150.0f, 32.0f, 0.0f, 0.0f};
		/** Out of play from an action's start until its pose first carries its strike (a box of kind 1). */
		void HoldOutOfPlayUntilStrike(bool bStarted);
		bool bStrikePosed = false;
		/** Every trigger cleared, an action requested, its steps at levels 1-3 set (each unless -1). */
		void RestartAction(uint16 Next, int16 Step1, int16 Step2, int16 Step3);

		// The actions.
		bool RunAction(uint16 Action);
		void PlayerIdleAction();
		/** Dead: her death played out, the stage is left for a retry (PlayerStages.cpp). */
		void PlayerDeathAction();
		/** The idle's step in which she passes the time, once she has stood long enough. */
		static constexpr uint16 PassingTime = 2;
		void PassTime(bool bLookUp);
		void WalkAction();
		using FRefinedObject::WalkStep;
		bool WalkStep();
		void JumpAction();
		void FallAction();
		bool Land(uint32 Level, int32 Falling, int32 Landing);
		bool LandPhases(uint32 Level, int32 Falling, int32 Landing);
		bool Touchdown(uint32 Level, int32 Landing);
		void CrouchAction();
		void GuardAction();
		bool Guard(uint32 Level);
		void DashAction();
		bool Evade(uint32 Level);
		/**
		 * The evade Mercedes and Velvet take: back from the held direction, its first pose cut short after its cancel
		 * time by a jump or a dash (in the air, a glide too), its second pose crouching when a crouch is asked, then any
		 * command in its window; in the air its second pose keeps 0.77 of its speed a frame (Velvet's differs: Open).
		 */
		bool EvadeTurning(uint32 Level);
		void AbsorbAction();
		/** Her phozon points set, held between 0 and her maximum. */
		void SetPhozonPoints(float Points);
		/** The points phozons fly to: for each set found on her body (a part of her character's own ids), its six
		 * vertices placed (its centre, its four corners, the first again), as her draw pass leaves them. */
		void GatherAbsorbPoints();
		std::vector<std::array<std::array<float, 2>, 6>> AbsorbPoints;
		/** Knocked down in the air, she may right herself (her recovery command), out of play a while for it. */
		bool DownFlight(uint32 Level) override;
		/** Righting herself: her speed held to 15, its pose, until it ends or she lands; any command may cut it. */
		void RecoveryAction();
		/** Out of play while her invincibility lasts (and the first frames R1 is held outside a dash); it blinks and
		 * counts down unless the objects are paused. */
		void Invincibility();

		// The items about her.
		/** The stage's items looked over after her logic: the one in reach, and the nearest coin within reach, which she
		 * takes at once. */
		void PollItems();
		/** She takes an item within her reach that may be taken; true when she has. */
		bool CollectItem(FRefinedObject* Item);
		/** How near an item must be for her to take it, less while she is made small. */
		float PickupReach() const;
		/** How far an item lies from her (its nearer copy round a looping stage). */
		float ItemDistance(const FRefinedObject& Item) const;
		/** The item her crouch would take, and the coin she takes by touch. */
		FRefinedObject* ReachedItem = nullptr;
		FRefinedObject* ReachedCoin = nullptr;
		/** An item lies within her reach. */
		bool bItemInReach = false;

		// The drop through a floor.
		/** Cross with down (or, by the options, a tap of down) lets her fall through a floor she could have jumped up
		 * through; not where an item is to be taken. */
		void DropThroughFloor();
		/** Cross still held from the drop asks for no jump until she has landed. */
		void HoldJumpWhileDropping();
		bool bDropping = false;
		/** Frames after a drop in which cross and down ask for no hop. */
		int32 DropFrames = 0;

		// The attacks.
		void SlideAttack();
		bool ContinueGroundAttack(bool bLast, bool bWithoutWindow, bool bChain);
		bool ContinueAirAttack(bool bLast, bool bWithoutWindow, bool bChain);
		/**
		 * An air combo's gravity, by parameters: riding the body her strike last struck while it is aloft (its rise
		 * taken once, her speed kept by the falling or rising share), else her gravity falling or rising.
		 */
		void AirComboGravity(std::size_t KeepFalling, std::size_t KeepRising, std::size_t RideGravity,
			std::size_t FallGravity, std::size_t RiseGravity, bool& bRideTaken);
		bool RollCritical();
		/**
		 * The critical strike's chain, at a level of the action: its pose (the stage's objects paused while it holds
		 * still), its pause, then its finish, the next animation, striking with its attack; true once played. Its
		 * strike holds her in place while it pauses, when asked.
		 */
		bool CriticalChain(uint32 Level, int32 Animation, int32 Attack, bool bHeld);
		void SetAttack(int32 Attack);
		/** The attack her character strikes with for one asked (a power-up may change it). */
		virtual int32 CharacterAttack(int32 Attack) const { return Attack; }
		/** The trail a charge or a dash leaves as it strikes (the common effects' animation), turned by an angle (a
		 * draw), ending the one before. */
		void RaiseChargeTrail(float Turn, int32 Animation = 0x97);
		/** The enemy her charge chases: the last ahead of her, within reach across and up and down, of no worse
		 * standing (down, alive, dead) than the one before, or the nearest with the port's fix. */
		FRefinedObject* ChargeTarget() const;
		std::weak_ptr<FStageEffect> ChargeTrailEffect;
		/** The launch speed of an attack's step, toward the held direction or the facing. */
		void Launch(float Speed);

		/** Whether a skill of her character's is learned (in the save's bank). */
		bool HasSkill(int32 Skill) const;

		// The POW gauge (PowGauge.cpp).
		/** Full, as she is made, with her skills listed. */
		void ResetGauge();
		void RefreshSkillBonuses();
		/** The skill of the last shortcut held (one of the air's only off the ground), and the way its binding turns it;
		 * -1 when none is held. */
		int32 HeldShortcut(float& Facing) const;
		/** A frame of the gauge: a while after a skill's use, its power comes back by the difficulty's measure, quickened
		 * by her endurance and her ability and, after a phozon is taken, the parameters' share. */
		void RegenerateGauge();
		/** Power given back (or taken), held between none and the most. */
		void RecoverPower(float Amount);
		void RecoverPowerOnDamage(int32 Damage);
		void RecoverPowerOnGuard();
		/** A phozon taken quickens the recovery a while. */
		void BoostGauge();
		FRatedCount StockTaken, HitPointsEaten;

		// Her skills (PlayerSkills.cpp, GwendolynSkills.cpp).
		/** Whether her state lets a skill begin: not in a skill's or the critical's busy frames, not knocked down,
		 * dying, in an event or a scene, not paused. */
		bool SkillsAllowed() const;
		/**
		 * What a skill costs, paid unless only checked: its phozon points (none under the free cast's blessing) and its
		 * power (less under the blessing that cuts it). False when either falls short (the shortfall: 2 the points, 1 the
		 * power).
		 */
		bool PayForSkill(int32 Skill, bool bCheckOnly, int32* Shortfall = nullptr);
		/** Action 125: the skill the shortcut asked for, paid and turned as it begins, then played by her character. */
		void SkillAction();
		/**
		 * The skill's flash, begun as most skills are: while she stays in the skill, the stage paused about her until her
		 * pose shows the strike's point (a box of kind 5 or 10), or a second passes (two while snared), which then stops
		 * the play a moment; it ends two frames later. Run after her logic, paused or not.
		 */
		void StartSkillFlash();
		void RunSkillFlash();
		/** Low on hit points she flashes orange, the faster the fewer she has left. */
		void WarnOfHitPoints();
		int32 WarningFrames = 0;
		/** The flash's effect, as her class makes it (the common effects' flash, at her place), which the flash then
		 * moves to the strike's point; none without a stage. */
		virtual FStageEffect* MakeSkillFlash();
		/** What her class does once her logic has run, before her skill's flash looks at her pose. */
		virtual void AfterLogic() {}
		/** What her class does as the flash's stop begins. */
		virtual void SkillFlashed() {}
		/** A value of the skill in use's record at its learned level (its first: frames, a count; its second), outside
		 * a skill none. */
		int32 SkillValue(std::size_t Index = 0) const;
		// Her spells and blessings (PlayerSpells.cpp, GwendolynSpells.cpp).
		/**
		 * A spell's cast at a level of the action: its wind-up (an animation, or none) held still under the objects'
		 * pause; its hold (frames under the pause, or without them until its least hold is out or square is pressed);
		 * its release, turned the way her shortcut or the stick gives and held still until her pose shows the spell's
		 * point (a box of kind 3 or 16); its follow-through; then every command in its window. Its step: 3 the frame the
		 * spell is loosed, 6 the frame the cast ends.
		 */
		int32 CastSpell(uint32 Level, int32 HoldFrames, int32 WindUp, int32 Release, int32 FollowThrough,
			int32 LeastHold);
		/**
		 * A blessing's pose at a level: still under the objects' pause until its box of kind 5 is posed (its step 1 that
		 * frame), played out, then every command in its window (its step 3), the action ended when asked.
		 */
		int32 PoseBlessing(uint32 Level, int32 Animation, bool bEnds);
		/** The blessing of the skill in use: its pose, and as it is posed an effect of a kind attached with the skill's
		 * three values, for its first value's seconds. */
		int32 Bless(uint32 Level, int32 Kind);
		/** The way an angle in degrees points, ahead of her. */
		std::array<float, 2> WayAhead(float Degrees) const;
		/** The stage stands still about her, as she runs through its pause. */
		void PauseObjects();

		// What her finishing art is made of (PlayerFinishingArt.cpp); each character's own follows its steps.
		/** A frame of it: no strike meets her, nothing else of hers begins, and of what sounds only the art goes on. */
		void HoldForArt();
		/** She moves as the art has her, her camera's sample kept where it is. */
		void HangForArt();
		/** Its first frame: the camera is hers again and what the stage sounded pauses. */
		void BeginArt();
		void HoldSoundEffects(bool bHold);
		void PutCockpitAway(bool bAway);
		/** A film of it, one of her own animations in a view over the picture; whether it has played out; ended. */
		void PlayFilm(std::weak_ptr<FStageEffect>& Film, int32 Animation);
		static bool FilmOver(const std::weak_ptr<FStageEffect>& Film);
		static void EndFilm(std::weak_ptr<FStageEffect>& Film);
		/** Square held skips its films. */
		void ReadArtSkip();
		/** The films' view laid as the frame posed has it (left as it is without one). */
		void FitFilms(const std::weak_ptr<FStageEffect>& Frame);
		/** The film waited for and the one beside it; she has asked past them. */
		std::weak_ptr<FStageEffect> ArtFilm, ArtSecond;
		bool bArtSkipped = false;
		bool bFinishingArt = false, bFinishingArtBefore = false;
		std::optional<FFilmFit> FilmFit;
		/** The strike's end lets her chain: the slots of the up attack and the side attack, at once. */
		void ChainFromSkill();
		/** The same, once the animation's cancel window has opened, every command in its window; true when one is taken. */
		bool FinishSkill();

		// Homing on enemies.
		/**
		 * Where across to stand to reach the nearest enemy above her (a negative rate) or below her (a positive one)
		 * that lies within the reach ahead or behind, measured from her body (or from her attack's and body's inner
		 * edges); 100000 when none, or when the difficulty refuses the homing.
		 */
		float TargetX(float Front, float Back, float Rate, bool bBoxes);
		/** Moves her toward the place TargetX finds, at a share of the way and a top speed, turning to face it when
		 * asked; false when there is none. */
		bool HomeOnTarget(float Rate, bool bTurn, bool bBoxes);

		// The commands.
		bool AskCommands(bool bTake, uint32 Mask, uint32 Mode);
		bool CommandReady(int32 Slot, uint32 Mode);
		bool CommandReleased(int32 Slot, uint32 Mode);
		/** Her character's recognizer first, then (unless it has read the slot) the common one. */
		void Recognize(int32 Slot);
		void RecognizeCommon(int32 Slot);
		bool TurnAsked(uint32 Mode);
		void ClearTriggers();
		/** While the stage is paused about her, each command her last actions allowed (and the skill's) read, the most
		 * recent triggered kept with the skill her shortcut holds. */
		void ReadCommandsUnderPause();
		/** As the pause ends, a dash so kept is taken (with the skill it held); the buffer is emptied. */
		void TakeBufferedCommand();
		/** The command kept while the stage was paused: its slot (-1 none), priority and mode, and the held skill. */
		struct FBufferedCommand
		{
			int32 Slot = -1;
			int32 Priority = 100000;
			uint32 Mode = 0;
			int32 HeldSkill = -1;
		};
		FBufferedCommand Buffered;
		float HeldDirection(float Fallback) const;
		EInputSector Sector() const { return Current->Inputs->Sector(Parameters); }

		// The item in her hands (PlayerItemAction.cpp).
		/** The item action (123): the chosen item made in her hand and used by its kind, each a level of its own: eaten,
		 * drunk, held up, thrown, thrown apart or planted; then a while with an item still in hand. */
		void ItemAction();
		/** The item ring's action (124): she reaches for the ring, the stage opens the item menu, and she waits on what
		 * it tells her: an item taken or thrown away (the item action), or the ring let go. */
		void ItemRingAction();
		/** One of her conversation's actions (91 to 94), by the stage's conversations. */
		void ConversationAction(uint16 Number);
		/** The item menu opened for her to sell from, until she is done. */
		void SellItemsAction();
		/** She has just taken it: what ails her is lifted. */
		void TakeRewardToHoldUp();
		/** Each frame until she holds it up: nothing strikes her and the objects stand still (nothing comes of it without
		 * hit points). */
		void AwaitHoldingUp();
		/** Something to hold up has come home to her: the action asked, from a scene to go back to it after. */
		bool AsksToHoldUp();
		/** Each she took held up in turn. */
		void HoldUpRewardAction();
		/** What her character does as she begins to hold things up; before the first, and after the last, true when done. */
		virtual void BeginHoldingUp() {}
		virtual bool ReadyToHoldUp() { return true; }
		virtual bool DoneHoldingUp() { return true; }
		bool bRewardToHoldUp = false;
		std::deque<int32> RewardsToHoldUp;
		int32 RewardHeldUp = 0;
		bool bHeldUpInScene = false;
		std::weak_ptr<FStageEffect> RewardShown;
		/** One of her actions at a restaurant's table. */
		void TableAction(uint16 Number);
		void SitDownAction();
		void DineAction();
		void ComeToTableAction();
		void WalkOutAction();
		/** Mercedes's and Velvet's shadows are not drawn at a town's table. */
		void HideShadowAtTable();
		/** She settles on her seat and sits. */
		void SettleAtTable();
		/** A bite of the dish before her, its steps at the second level of her action; true when another is to follow. */
		bool TakeBite(bool bPlaysOut);
		/** Where the restaurant's seat stands across the stage. */
		float SeatPlace() const;
		/** The cook whose table she sits at. */
		FRestaurantCook* Cook = nullptr;
		bool bSitsAtTable = false;
		/** Her character's own part of what a talk's opening takes from her. */
		virtual void DismissDecoy() {}
		/** The item in her hand thrown away: left to drop where her hand is, one taken from her bag, the ring made
		 * anew; done at her pose's end. */
		bool DiscardItem(uint32 Level);
		/** The stage reads her commands: its manager is in its play step. */
		bool StageInPlay() const;
		bool EatItem(uint32 Level);
		bool DrinkItem(uint32 Level);
		bool HoldUpItem(uint32 Level);
		bool ThrowItem(uint32 Level, std::array<float, 2> Speed, bool bApart);
		bool PlantItem(uint32 Level);
		/** The seeds of their pallet planted in a row, each from her hands onto the floor she stands on. */
		bool PlantRow(uint32 Level);
		/** An item set within the floor she stands on. */
		void HoldWithinFloor(FWorldItem& Item) const;
		/** The food laid out to eat in turn, or none left of it. */
		class FFoodPallet* FoodInTurn() const;
		/** The next of it chosen and eaten; false with none. */
		bool EatNextInTurn();
		void EndFoodInTurn();
		/** Every blessing of hers ended, her bad states with them, and what she has laid out to eat put back. */
		void EndBlessingsAndStates();
		/** Struck (a flinch or a down asked) in the item action: a thrown kind in her hand thrown at once, an eaten or
		 * drunk one used; false for another. */
		bool QuickUseItem();
		/** The chosen item made and taken in her hand (none without one). */
		FWorldItem* TakeItemInHand();
		/** The item in her hand ended. */
		void EndItemInHand();
		/** The chosen record copied into an item. */
		void CopyChosenToHand(FWorldItem& Item);
		/** The chosen item turned into what it leaves once used, copied into her hand; false when it leaves nothing or
		 * her hand is empty. */
		bool TurnChosenItem();
		/** The objects paused while she uses an item, on the easier difficulties. */
		void PauseForItem();
		/** Her hand's box's corner (Mercedes's own but in her frog form), or none while it is not posed. */
		std::optional<std::array<float, 2>> ItemHand() const;
		void EndItemFocus();
		/** The POW an eaten item gives back, and Cornelius's meal blessing. */
		void RecoverPowerOnEat();
		void UseItemInHand(FWorldItem& Item);
		FWorldItem* InHand = nullptr;
		/** The key in her hand given to what it was asked for: the door's rule acts and takes as many as it asks for, the
		 * locked chest opens (and takes its key itself). How many are to leave her bag. */
		int32 GiveKey(int32 Item);
		/** The item taken from the keys' ring is what the door (or the chest) in reach asks for, and enough of it; else she
		 * is told. */
		bool KeyFits(const FInventoryItem& Record);
		/** The chosen item's frames of use, taken as it is chosen. */
		int32 ItemFrames = 0;
		/** Her button held through a bite (she eats on), and the bite taken. */
		bool bKeepEating = false, bBitten = false;
		/** Where her hand last let an item fly from. */
		std::array<float, 2> ThrowFrom{};
		std::optional<uint64> ItemFocus;

		// Her frog form (PlayerFrogForm.cpp).
		/** A curse she takes up changes her into a frog: on the ground her action ends, in the air she is knocked down. */
		void CurseTakenUp() override;
		/** Her body changed into the frog's, or back into her own, with the change's smoke. */
		void SetFrogForm(bool bOn);
		/** What her character has called up ends as she is changed into a frog. */
		virtual void BecameFrog() {}
		/** Her curse over, she comes back with its smoke: knocked down with no hit points left, else her action ends. */
		void EndLiftedFrogForm();
		/** The frog's animation for a request, as every character maps it in her frog form; and its fall. */
		int32 FrogAnimation(int32 Request);
		int32 FrogFallAnimation();
		/** The frog's moves in place of her character's attacks (100, 101 and 103-105): false for another action. */
		bool RunFrogAction(uint16 Number);
		/** The frog's leap's charge: -1 under its first level's time, then 0, 1 or 2. */
		int32 FrogChargeLevel() const;
		/** Its tongue on the ground and in the air, its leap, its lift up and its dash. */
		void FrogTongue();
		void FrogAirTongue();
		void FrogLeap();
		void FrogUp();
		void FrogDash();
		bool bFrogForm = false;

		// The appearance.
		bool IsCrouchPose();
		/** Her character's own crouching poses, beside every character's. */
		virtual bool IsCrouchPoseOwn() const { return false; }
		/** The body plays one of the crouch's animations. */
		bool IsCrouchAnimation();

		const FPlayerFrameInput* Current = nullptr;
		FPlayerFrameInput Pending;

		// The camera.
		/** The bodies within her camera's reach of her that the camera may frame, nearest first. */
		void RefreshStageTargets();
		std::vector<FRefinedObject*> StageTargets;
		void RefreshInteractions();
		/** The button is another's: a door she stands up to, or, where speakers answer her, one of them (or only one with a
		 * part in a scene that plays) within so far across and down, each a parameter. */
		bool ButtonTaken(std::size_t Across, std::size_t Down, bool bInSceneOnly) const;
		int32 ReachedDoor = 0, ReachedSwitch = 0;
		const FStageExit* ReachedExit = nullptr;
		FRefinedObject* ReachedBody = nullptr;
		/** The door the item in her hand was taken for. */
		int32 KeptDoor = 0;
		/** The screen her ring opens, as her command asked for it. */
		int32 RingAsked = RingScreen;
		/** She has just pressed a switch; and the jump's button has stayed held since. */
		bool bSwitchPressed = false, bJumpHeldBack = false;
		FPlayerCameraStyle CameraStyle;

		std::array<FPlayerCommand, 32> Commands{};
		float SpeedScale = 1, RunScale = 1, RunAnimationScale = 1;
		float JumpSpeed = 0, DirectionOverride = 0;
		int32 JumpCount = 0;
		bool bWalkStarting = false;
		/** This frame's action flags, which her third pass clears, and the last frame's. */
		uint32 ActionFlags = 0, ActionHistory = 0;
		/** The attack step's launches so far (100000 while a chain holds it). */
		int32 Launches = 0;
		/** The combo's last hit is the critical strike. */
		bool bCritical = false;
		/** The thrust's level, as its request kept the charge's. */
		int32 ThrustLevel = 0;
		/** Frames left in which a guard's counter may follow a guarded strike (-1: none yet), and the side the strike's
		 * guard faced (1 right, -1 left). */
		int32 CounterWindow = -1;
		int32 CounterSide = 0;
		/** Strikes since the last critical, which raise its odds. */
		int32 CriticalMisses = 0;
		/** Frames down and square have been held together, and the frames the charge outlasts their letting go. */
		int32 ChargeTicks = 0, ChargeGrace = 0;
		/** The frames for which square, held on from a dive that has landed, does not slide her as it is let go. */
		int32 SlideRefused = 0;
		/** The slash trail is up. */
		bool bTrailRaised = false;
		/** How far the absorb draws phozons in while it is held, else 0. */
		int32 AbsorbReach = 0;
		/** Frames left of her invincibility. */
		int32 InvincibleFrames = 0;
		/** The skill the shortcut held asks for (-1 none) and the way its binding turns it; the skill in use. */
		int32 HeldSkill = -1;
		float HeldSkillFacing = 0.0f;
		int32 UsedSkill = -1;
		/** A skill's buttons have stayed held since it began: no other until they are let go. */
		bool bSkillButtonsHeld = false;
		/** The marks over her that she lacks the POW, or the phozon points, for what she asked. */
		std::weak_ptr<FStageEffect> PowerMark, PointsMark;
		static constexpr int32 LacksPower = 0xFC, LacksPoints = 0xFD;
		/** One of them shown, sounded, unless it still is; and one fading out. */
		void Refuse(std::weak_ptr<FStageEffect>& Mark, int32 Look);
		static void FadeMark(std::weak_ptr<FStageEffect>& Mark);
		/** The glow of her thrust's charge, at her first absorb point while she may act. */
		std::weak_ptr<FStageEffect> ThrustGlow;
		virtual void RaiseThrustGlow(int32 Level);
		void FollowThrustGlow();
		/** The height a skill began at (100000 before one). */
		float SkillStartY = 100000.0f;
		/** The skill's flash: its steps, the action it watches, whether it runs. */
		FTaskSequence SkillFlash;
		uint16 SkillFlashAction = 0;
		bool bSkillFlashRunning = false;
		/** Frames a spell's open hold lasted (the frozen spear grows with it). */
		int32 CastHeld = 0;

		/** A strike of hers counted into her chain and the battle's score. */
		void CountStrike(const FHitRecord& Hit);
		/** A skill of hers begun counted into her chain and the score. */
		void CountSkill();
		/** A blow she has taken counted into the score. */
		void CountBlow(const FHitRecord& Hit);
		/** A frame nearer the chain's break. */
		void RunChainClock();
		void BreakChain(bool bAtOnce);
		/** The frame's sum of what she has dealt lately, and a frame less until a shot's strike counts again. */
		void SumDamage();
		/** The coin struck out of a foe flies up from where it was struck. */
		void DropStruckCoin();
		/** The frames left of her chain, and those before another shot's strike counts. */
		int32 ChainBreaksIn = 0, ShotCountWait = 0;
		/** What she has dealt in each of the last hundred and twenty frames, the place of this one's, and their sum. */
		std::array<int32, 120> DamageFrames{};
		std::size_t DamageFrame = 0;
		int32 DamageLately = 0;
		float ShareTaken = 0.0f;
		/** A coin struck out of a foe this frame (0 none), and where. */
		int32 StruckCoin = 0;
		std::array<float, 2> CoinPlace{};
	};

	/** The player of a character or a plain form (PlayerCharacter), as the factory makes her class; none for another. */
	PSYPHERCORE_API std::unique_ptr<FRefinedPlayer> MakeRefinedPlayer(int32 Form, const FSpriteAnimationSet& Body,
		const FRefinedParameters& Parameters, Simulation::FMersenneTwister& Random);
}
