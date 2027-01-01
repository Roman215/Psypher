#pragma once

#include "Simulation/Combat/BossGauge.h"
#include "Simulation/Effects/PhozonSparkles.h"
#include "Simulation/Effects/Phozons.h"
#include "Simulation/Effects/StageEffects.h"
#include "Simulation/GameOptions.h"
#include "Simulation/Objects/ActorQuery.h"
#include "Simulation/Objects/BattleDirector.h"
#include "Simulation/Objects/RefinedObject.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Items/RestaurantTable.h"
#include "Simulation/Interface/Hints.h"
#include "Simulation/Interface/Lessons.h"
#include "Simulation/Interface/Tips.h"
#include "Simulation/Objects/StageExits.h"
#include "Simulation/RefinedStagePause.h"
#include "Simulation/StageCameraTask.h"
#include "Simulation/TaskTree.h"
#include "Simulation/Trophies.h"
#include "Sound/StageMusic.h"

#include <bitset>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace Psypher
{
	struct FEncounterScore;
	class FHangingFruit;
	class FLivestock;
	struct FAttic;
	class FRefinedEnemy;
	class FRewardChest;
	class FStageEncounter;
	class FStageFixtures;
	class FStagePiece;
	class FWorldItem;
	struct FStageCameraLayout;
	namespace Presentation { class FStageConversations; }

	/**
	 * Which allies an elf caster's healing lights go to first. The original lists them with the most of their hit points
	 * left first, so with fewer lights than allies the most hurt go without, and with more the healthiest get the most.
	 * The port's fix lists the most hurt first, by default only on the Hard difficulties.
	 */
	enum class ECasterHealing : uint8 { Original, MostHurtFirst, MostHurtFirstOnHard };

	/**
	 * The enemy the player's running charge chases (and whose height it charges at). The original ranks the enemies in
	 * reach by their standing (down, standing, dying) and distance, but lets each later one of no worse standing (or any
	 * nearer one) replace the one before, so the last in reach wins. The port's fix takes the nearest of the best standing.
	 */
	enum class EChargeTarget : uint8 { Original, NearestOfBestStanding };

	/**
	 * Mercedes's bolts under her Unlimited Ammo blessing, which spend no POW. The original still refuses a bolt while her
	 * POW is below one bolt's cost; the port's fix lets her shoot whatever her POW while the blessing lasts.
	 */
	enum class EUnlimitedAmmo : uint8 { Original, AnyPower };

	/**
	 * Oswald's Rising Void in berserk. The original gives its pillars the plain void's pull and frames, though the data
	 * gives the berserk's its own wider, stronger and longer ones; the port's fix gives them those.
	 */
	enum class EBerserkVoid : uint8 { Original, Stronger };

	/**
	 * Velvet's Flame Road. The original sizes its fires by her skill's share (larger at its last level) and then sets
	 * them back to their usual size as they rise from the floor; the port's fix lets them rise at the skill's size.
	 */
	enum class EFlameRoad : uint8 { Original, Larger };

	/**
	 * Velvet's homing chains. The original aims every second pair up from under the floor and then lifts it onto the
	 * floor as it appears, so that it crosses above its enemy; the port's fix lets it start where it was aimed.
	 */
	enum class EHomingChains : uint8 { Original, AsAimed };

	/**
	 * An accessory used up to raise the player from a fall. The original takes it away without counting her worn
	 * accessories again, so its resistance and its other bonus's switch linger; the port's fix counts them at once.
	 */
	enum class EAccessoryRise : uint8 { Original, Recount };

	/**
	 * The luck a player's shot rolls its critical on. The original rolls it on the shot's own luck, her status's as it
	 * left her, so her accessories' luck and the fortune blessing never reach her shots; the port's fix rolls it on her
	 * full luck, as her swings are.
	 */
	enum class EShotLuck : uint8 { Original, Full };

	/**
	 * A warrior's count of its frames without its weapon, past which it draws another rather than fetching the thrown
	 * one. The original never counts it back, so the limit runs over its whole life; the port's fix starts it afresh
	 * each time it takes up or draws a weapon.
	 */
	enum class EWarriorBarehand : uint8 { Original, Afresh };

	/**
	 * The height above the larger salamander past which it takes its target for beyond its limit. The original reads its
	 * far height there, so its choices for a target between the two are never taken; the port's fix reads its limit.
	 */
	enum class ESalamanderLimit : uint8 { Original, Limit };

	/**
	 * The beholder's beam. Its dressing gives it the wizard eye's homing, but the original makes it a plain shot, so it
	 * flies straight; the port's fix makes it a homing shot.
	 */
	enum class EBeholderBeam : uint8 { Straight, Homing };

	/**
	 * The sorsal's swords. The original's never stop circling the point they fly to, so they never reach the step in
	 * which they wait and then have the sorsal loose a blade at a target in their range; the port's option ends a
	 * sword's flight once it reaches its point, so they do. When a sword should stop is the port's own guess, so it
	 * starts at the original.
	 */
	enum class ESorsalSwords : uint8 { Circling, Seeking };

	/**
	 * The drunk brigand's dash. Its parameters give the dash a time limit that the original never reads, so a dash that
	 * passes its target without tackling runs on round the looping stage until it comes up on her from behind; the
	 * port's fix ends it once it has run that long past her, slowing to a stop as when it reaches its point.
	 */
	enum class EDrunkDash : uint8 { Original, Limited };

	/**
	 * Oswald's fire wave, fought as an enemy. Each wave is meant to make the next wait six seconds, as his other big
	 * moves wait theirs, but the original writes that wait where it goes unread, so after his first two seconds one wave
	 * may follow another at once; the port's fix makes it wait.
	 */
	enum class EOswaldFireWave : uint8 { Original, Waits };

	/**
	 * Velvet's flame pillars cast while she is aloft (fought as an enemy). The original asks their rows either way with
	 * their measures shifted one place (the frames between pillars as the distance between them, that distance as the
	 * floor's step, the step as their scale, no frames between them), so they rise at once, close together and huge;
	 * the port's fix asks the rows as their measures mean.
	 */
	enum class EVelvetAirPillars : uint8 { Original, AsMeant };

	/**
	 * The cursing cloud's leftover on a player of its user's side. The original lifts a curse she carries, and on one who
	 * carries none falls through to the enemies' rule, cursing her into a frog; the port's fix only lifts a curse.
	 */
	enum class ECurseLeftover : uint8 { Original, CuresOnly };

	/**
	 * How long a planted seed's plant holds its fruit on Hardest. The original's table gives Hardest Normal's while,
	 * longer than Hard's, where every other table by the difficulty gives Hardest Hard's or more; the port's fix gives it
	 * Hard's.
	 */
	enum class EFruitTime : uint8 { Original, HardOnHardest };

	/**
	 * The time of a blessing that holds through her next strike while she eats. The original means it to stand still but
	 * looks for her eating in the blessing itself, past its end, and so lets it run (only food laid out to eat in turn
	 * stops it); the port's fix has it wait for any meal.
	 */
	enum class EMealBlessing : uint8 { Original, Waits };

	/**
	 * How long Mercedes's march holds a mandragora. Each of her skill's levels has its own time, but the original asks it
	 * of the shot that struck, which is no player, and so takes ten seconds at every level; the port's fix asks whose
	 * shot it is.
	 */
	enum class EMarchTime : uint8 { Original, ByLevel };

	/**
	 * How many of the things she leaves on its stages a round remembers. The original keeps 64, the next one making it
	 * forget the oldest, which is gone when she comes back for it; the port's fix keeps them all.
	 */
	enum class ELeftThings : uint8 { Original, All };

	/**
	 * The sparks of a potion's circle after a retry. The original gives back as many as she had as she entered the stage
	 * and leaves those about her standing besides, up to three more; the port's fix gives back just what she had.
	 */
	enum class ERetrySparks : uint8 { Original, AsTheyWere };

	/**
	 * What Odette counts toward the most of hers she may have about before she summons. The original counts everything
	 * of hers with hit points, her own shots among them, so while her attacks fill the stage she poses instead; the
	 * port's fix counts only the creatures she has called.
	 */
	enum class EOdetteSummons : uint8 { Original, CreaturesOnly };

	/**
	 * The layer of the Balor's ball set half clear as it takes its pose. The original's sprite sync copies the ball's
	 * own colours over it every frame, so it is drawn solid; the port's fix keeps it at half the ball's opacity.
	 */
	enum class EBalorBallLayer : uint8 { Original, SeeThrough };

	/**
	 * The Balance page: fixes of the original's slips that change how play goes (how strong a blessing, a spell or a
	 * foe is, how long a reward waits), shown on a page of their own rather than among the fixes. Each is chosen on its
	 * own, whatever the fixes' preset, and starts at the fix, all but the sorsal's swords, which start at the original.
	 */
	struct FBalanceSettings
	{
		EUnlimitedAmmo UnlimitedAmmo = EUnlimitedAmmo::AnyPower;
		EVelvetAirPillars VelvetAirPillars = EVelvetAirPillars::AsMeant;
		ECurseLeftover CurseLeftover = ECurseLeftover::CuresOnly;
		EFruitTime FruitTime = EFruitTime::HardOnHardest;
		EOdetteSummons OdetteSummons = EOdetteSummons::CreaturesOnly;
		EBeholderBeam BeholderBeam = EBeholderBeam::Homing;
		ESorsalSwords SorsalSwords = ESorsalSwords::Circling;
		EDrunkDash DrunkDash = EDrunkDash::Limited;
		EOswaldFireWave OswaldFireWave = EOswaldFireWave::Waits;
		EDropBonuses DropBonuses = EDropBonuses::EveryRow;
		/** How many of an item spent as it is used share a place in her bag and the boxes. */
		int32 ItemsTogether = 1;
	};

	/**
	 * A force zone: while registered, the bodies in its area are drawn toward its point (or driven along its way) by its
	 * power, in the object manager's third pass, which then lets every zone go. One owner keeps one zone: registering
	 * again replaces it.
	 */
	struct FForceZone
	{
		enum class EKind : int32 { TowardPoint = 0, AlongWay = 1 };
		EKind Kind = EKind::TowardPoint;
		/** The point it draws toward, or the way it drives along. */
		std::array<float, 2> Point{};
		float Power = 0.0f;
		/** The area it reaches; an empty one reaches the whole stage. */
		FStrikeBox Area;
		/** Only the bodies hostile to its side are moved (none: -1, every body). */
		int32 Group = -1;
		bool bHostileOnly = true;
		/** Its owner (a player's zone leaves the bodies touching her alone); none once the owner has gone. */
		FRefinedObject* Owner = nullptr;
		/** How near its point a body drawn toward it must come for its owner to be told. */
		float Reach = 32.0f;
	};

	/** The settings combat reads from the save, the options and the stage. */
	struct FCombatSettings
	{
		/** The game's mode byte: 0 the ordinary game, whose damage takes the full weights. */
		int32 GameMode = 0;
		EDifficulty Difficulty = EDifficulty::Normal;
		/** The game is one begun again from one played to its end: foes of higher levels whose stagger and down thresholds
		 * are doubled and whose status gauges tripled, other things dropped, meals of other measures, no lessons. */
		bool bSecondGame = false;
		/** The stage's own level (0 to 7), which some enemies' parts read. */
		int32 StageLevel = 0;
		/** The stage manager's mode: in a story, its character (0 Gwendolyn, 1 Cornelius, 2 Mercedes, 3 Oswald,
		 * 4 Velvet), set as she enters its book; -1 as the manager is made. A round boss's gauge is read by it, and a
		 * few classes read it (the berserker's drum below the stage's level 5 in Gwendolyn's, Wagner's tornadoes). */
		int32 StageMode = -1;
		/** The map stage is a dark one: its stage keeps a light task, so a body that lights itself is lit. */
		bool bDarkStage = false;
		/** The map stage's ground raises no dust, a castle's halls. */
		bool bDustless = false;
		/** The round's tier (0 to 7), which picks an enemy's drop table. */
		uint16 DropTier = 0;
		/** Whether a drop table's sure drop always pays (the port's fix) or keeps the original's rare miss. */
		EGuaranteedDrops GuaranteedDrops = EGuaranteedDrops::AlwaysPay;
		ECasterHealing CasterHealing = ECasterHealing::MostHurtFirstOnHard;
		EChargeTarget ChargeTarget = EChargeTarget::NearestOfBestStanding;
		EBerserkVoid BerserkVoid = EBerserkVoid::Stronger;
		EFlameRoad FlameRoad = EFlameRoad::Larger;
		EHomingChains HomingChains = EHomingChains::AsAimed;
		EAccessoryRise AccessoryRise = EAccessoryRise::Recount;
		EShotLuck ShotLuck = EShotLuck::Full;
		EWarriorBarehand WarriorBarehand = EWarriorBarehand::Afresh;
		ESalamanderLimit SalamanderLimit = ESalamanderLimit::Limit;
		EMealBlessing MealBlessing = EMealBlessing::Waits;
		EMarchTime MarchTime = EMarchTime::ByLevel;
		ELeftThings LeftThings = ELeftThings::All;
		ERetrySparks RetrySparks = ERetrySparks::AsTheyWere;
		EBalorBallLayer BalorBallLayer = EBalorBallLayer::SeeThrough;
		/** The Balance page's rows. */
		FBalanceSettings Balance;
		/** The round the stage belongs to (its stage manager's), numbered by its area of the world: 1 Valentine, 2 Elrit,
		 * 3 Winterhorn, 4 Nebulapolis, 5 Volkenon, 6 Ringford, 7 Endelphia, 8 Titania, 10 the boss rush. Some objects read
		 * it; in the tenth a round's boss gives its drops at its death, in the others at its felling blow. */
		int32 Round = 0;
		/** The number its stage's file is named with (Area<n>), which Belial reads in the boss rush (-1 none). */
		int32 StageNumber = -1;
		/** The number of the map stage's battle in its round (-1 none), by which the last battles' gauges are read. */
		int32 StageBattle = -1;
		/** The level the round's foes are reckoned from, which each of its stages adds to. */
		int32 RoundLevel = 0;
		/** The round whose boss the story has come to: the way to another's leads to that round's base. */
		int32 BossRound = 0;
		/** The story's boss is in this round (its round's level for the chapter says so): only then is the chapter's aim
		 * told as the round begins. */
		bool bStoryBossHere = false;
		/** The chapter Gwendolyn's story has come to, which some tips wait for: another's book opens only once hers has
		 * been read through. */
		int32 GwendolynChapter = 0;
		/** The round's first flag (its stage manager's), raised as a map stage that loops or is a battle's is entered:
		 * the enemies made take their rows' ordinary growth rather than the alternate, an arrangement's wait for the
		 * player only where their rows ask, and its waves keep the battle's pace. */
		bool bRoundFlag0 = false;
		/** The round's second flag, which keeps its battles from starting in rounds one to eight and its defeats scored
		 * by the plain shares. */
		bool bRoundFlag1 = false;
		/** The player's options, which the options' screens change as they are up; and the fixes and the Balance page's rows
		 * taken as they have them. */
		FGameOptions Options;
		PSYPHERCORE_API void TakePortOptions();
		/** The player's release's ways, where none is chosen. */
		FReleaseWays OwnWays;
		FTextLanguages Languages;
		/** The player's copy has English voices to choose beside the Japanese ones. */
		bool bHasEnglishVoices = true;
		/** What a second game's items are replaced by. */
		std::span<const std::pair<uint32, uint32>> SecondGameItems;
		/** The round's own keys: the items its doors ask for. */
		std::span<const int32> RoundKeys;
	};

	/**
	 * The object manager of a Refined stage as far as combat runs it: its objects in the task tree's order, the frame's
	 * passes over them, the battle director that sets the enemies on their targets, the pause that hit stop holds them
	 * with, the grid of cells its hit pass finds targets in, the hit pass and the push that keeps bodies apart; and the
	 * stage's tasks that run beside it: its two effect managers, its phozon pool and the sparkles of the phozons taken.
	 */
	class FRefinedObjects
	{
	public:
		/** The stage the objects stand on (its camera limits size the grid) and its parameters, the framework's
		 * generator they draw from and the C library's. */
		PSYPHERCORE_API FRefinedObjects(FStageCameraLayout& Stage, const FRefinedParameters& StageParameters,
			Simulation::FMersenneTwister& Random, Simulation::FLibraryRand& LibraryRandom);

		/**
		 * Adds an object after those already there (the player first, then the enemies as they are made); one made
		 * during a pass takes that pass after the objects before it, as a task the tree reaches last.
		 */
		PSYPHERCORE_API void Add(FRefinedObject& Object);
		/** Adds an object the stage makes during play (a shot) and keeps it until its task ends. */
		PSYPHERCORE_API FRefinedObject& Adopt(std::unique_ptr<FRefinedObject> Object);

		/**
		 * The bodies a query takes, in the order they were made (and listed in the query's order when a list is given),
		 * and the one it names, or none.
		 */
		/** A body set against the stage as it appears, moved there from a place: stopped by the walls between, and set
		 * on the floor it would stand under; a shot is not stepped down onto a floor below it. */
		PSYPHERCORE_API void SettleAppearing(FRefinedObject& Object, std::array<float, 2> From);
		PSYPHERCORE_API FRefinedObject* Query(const FActorQuery& Query, std::vector<FRefinedObject*>* Found = nullptr) const;
		/** The thing the player may turn to where she stands, the nearest (the last of those as near): a chest not yet
		 * opened, a restaurant's bell not yet rung, or a piece of the stage of which something is told; none in reach. */
		PSYPHERCORE_API FRefinedObject* NearestToTurnTo(const FRefinedPlayer& StagePlayer) const;
		/** Every object about, in the order they were made. */
		template <typename FVisit>
		void ForEach(FVisit&& Visit)
		{
			for (FRefinedObject* Object : List)
			{
				Visit(*Object);
			}
		}
		/** How many bodies of a character type and variant (-1: any) are about: alive, in sight, not shots. */
		PSYPHERCORE_API int32 Count(int32 Type, int32 Variant) const;

		/** The animations a character type's bodies are made with, which a summon of the type takes. */
		PSYPHERCORE_API void SetBodyAnimations(int32 Type, const FSpriteAnimationSet& Animations);
		/** The animations a variant of a type is made with where they are not its type's (the ghouls of a boltergeist's
		 * ring). */
		PSYPHERCORE_API void SetBodyAnimations(int32 Type, int32 Variant, const FSpriteAnimationSet& Animations);
		/** The animations a character type's bodies are made with, or none while the stage holds none of its kind. */
		PSYPHERCORE_API const FSpriteAnimationSet* BodyAnimations(int32 Type) const;
		/** A variant's own, else its type's. */
		PSYPHERCORE_API const FSpriteAnimationSet* BodyAnimations(int32 Type, int32 Variant) const;
		/** A set that goes with its stage: no type's body any more. */
		PSYPHERCORE_API void ForgetBodyAnimations(const FSpriteAnimationSet& Animations);
		/**
		 * An enemy of a type and variant summoned by a body: made at a point the stage's way round, facing as given, at
		 * the summoner's level and on its side, unless its row's cost would bring the stage's load of summons past
		 * the limit (the cost is charged before it is made, and given back once it is gone). None when it does not
		 * fit, or the stage holds no body of its type.
		 */
		PSYPHERCORE_API FRefinedEnemy* Summon(int32 Type, int32 Variant, FRefinedObject& Summoner,
			std::array<float, 2> Place, float Facing);
		/** The same made by a body during play without a summon's cost (a hive's bees): linked to its maker, of a boss's
		 * rank when given (before its hit points are filled). */
		PSYPHERCORE_API FRefinedEnemy* MakeActor(int32 Type, int32 Variant, FRefinedObject& Maker,
			std::array<float, 2> Place, float Facing, EBossRank Rank = EBossRank::None);
		/** A character of a type and variant made in a body's place as the factory makes it (a cursed body's frog): on
		 * the body's side, at its level and place, owned by none. None when the stage holds no body of its type. */
		PSYPHERCORE_API FRefinedEnemy* MakeInPlaceOf(int32 Type, int32 Variant, FRefinedObject& Body);
		/** The enemies on the stage a body has brought in (summoned or made), itself aside. */
		PSYPHERCORE_API int32 CountBroughtIn(const FRefinedObject& Maker) const;
		/** The load the stage's summons have charged. */
		float SummonLoad() const { return Load; }

		/**
		 * An item the factory makes during play (an enemy's or a chest's drop): at a place, sent off at a speed, of the
		 * stage's on-memory sprite. None without that sprite, or for a mandragora (a live character of its own).
		 */
		PSYPHERCORE_API FWorldItem* MakeWorldItem(int32 Item, int8 Grade, std::array<float, 2> Place,
			std::array<float, 2> Speed);
		/** An item an enemy takes up into its hand (never to be taken), of the stage's on-memory sprite; none without it. */
		PSYPHERCORE_API FWorldItem* MakeHeldItem(int32 Item);
		/** An item an enemy let fall left behind for the taking: a lying item in its place, facing its way, as used. */
		PSYPHERCORE_API FWorldItem* LeaveItem(const FWorldItem& Fallen);
		/** A chest of a variant the factory makes during play, at a place, sent off at a speed; none without the stage's
		 * on-memory sprite. */
		PSYPHERCORE_API FRewardChest* MakeChest(int32 Variant, std::array<float, 2> Place, std::array<float, 2> Speed);
		/** The stage's player (the manager's own reference: the first of the player's class), or none. */
		PSYPHERCORE_API FRefinedObject* Player() const;
		/** The stage manager is in its play step: drops are rolled and released only then. */
		bool Playing = true;
		/** The stage manager is in its menu step, or has a screen asked of it. */
		PSYPHERCORE_API bool MenuAsked() const;
		/** The pause menu asked by the game itself, to open on one of its items (`FPauseMenu::OpenOn`): only in play with no
		 * screen asked, and not while a battle won closes. */
		PSYPHERCORE_API bool AskPause(int32 Start);
		/** The stage's enemy arrangement, whose task runs its logic pass before the objects' (none: no arrangement). */
		FStageEncounter* Encounter = nullptr;
		/** The score of the arrangement's battle, which counts what she does (none without an arrangement). */
		PSYPHERCORE_API FEncounterScore* Score() const;
		/** The stage's own items: its scenery, its rules, its doors, its wind (none: the objects stand on its geometry
		 * alone). */
		FStageFixtures* Fixtures = nullptr;
		/** The stage's exits (none: nothing leads from it). */
		FStageExits* Exits = nullptr;
		/** The stage is Alice's attic (none: it is not). */
		FAttic* Attic = nullptr;
		/** The archive of the story, whose screen is opened from the attic and from the pause menu (none: it is not). */
		FStoryArchive* Archive = nullptr;
		/** The stage's conversations, which its speakers open and play (none: no one is spoken to). */
		Presentation::FStageConversations* Conversations = nullptr;

		/** What the stage is heard through, and the music it plays (none: it runs unheard). */
		PSYPHERCORE_API void SetSounds(const FStageSounds* InSounds, FStageMusic* InMusic);
		const FStageSounds* Sounds() const { return Heard; }
		FStageMusic* Music() const { return Played; }
		/** The stage's battle as its music is chosen by. */
		FStageMusicBattle MusicBattle() const;
		/** A sound of the game's own, by its number, which stands nowhere on the stage. */
		PSYPHERCORE_API void PlaySound(int32 Number) const;
		/** All stands still while the player uses an item: what stands sounds no more until it goes on. */
		bool HeldForItem() const;
		/** Her finishing art holds it: what is against her sounds no more until it is over (but what the art looses). */
		bool HeldForArt() const;
		/** A body that stands held sounds no more, for either. */
		bool Mutes(const FRefinedObject& Body) const;

		// The stage's menus (StageMenu.cpp).
		/** The in-stage interface's screens: the item menu with its views and what it brings up. */
		FStageScreens Screens;
		/** The tips, each told once as what it tells of is first met; they run after the screens, and stand while the
		 * stage is changed in the dark. */
		FTips Tips;
		/** The hints over her and over the stage's things, which run after them. */
		FHints Hints;
		/** The lesson running, if any: it runs just before the tips, and holds back some of what she may do. */
		FLessons Lessons;
		/** The trophies asked for as she plays, until whoever runs the stage takes them. */
		FTrophyAsks Trophies;
		FItemMenu& ItemMenu() { return Screens.Menu; }
		const FItemMenu& ItemMenu() const { return Screens.Menu; }
		/** The item menu her ring action asked for: the whole bag's, or the keys' (none until it is made). */
		FItemMenu* AskedMenu(int32 Screen);
		/** The frame's inputs as the stage's menus read them (the scene gives them with the player's): none, and no menu
		 * is opened or read. While the screens hold them (`Screens.bInputsHeld`) the scene leaves them as they are. */
		FLogicalInputs* MenuInputs = nullptr;
		/** What is pressed since the screen over the play came up does nothing more until let go. */
		void DropScreenPresses();
		/** The screen the stage manager has open (the item menu's number, or a question's), or -1. */
		int32 OpenScreen() const { return StageMenu.Screen; }
		/** A question of the game's sheet asked over the stage, which all stands meanwhile, the player too
		 * (`Screens.Question` has the answer once it has closed); false when none can be asked now. */
		PSYPHERCORE_API bool AskQuestion(int32 Message);
		/** A table's menu brought up (`Screens.Cook` has what was ordered), the stage going on meanwhile but out of its
		 * play; false when none can be asked now. */
		PSYPHERCORE_API bool AskCookMenu(Restaurant::ETable At);
		/** A merchant's shop made and brought up (`Screens.Shop`, his to end), the stage going on as under the cook's menu;
		 * false when none can be asked now. */
		PSYPHERCORE_API bool AskShop();
		/** Her bag beside her item box made and brought up (`Screens.Exchange`, its asker's to end), the whole stage held;
		 * false when none can be asked now. */
		bool AskExchange();
		/** The map of the round's check points brought up, the whole stage held; false when none can be asked now. */
		bool AskCheckPoints();
		/** The settings the attic offers brought up, the whole of it held; false when none can be asked now. */
		bool AskAtticMenu();
		/** Her shelf of books; and the page of a text, by its script on the shelf. */
		bool AskShelf();
		/** The archive of the story; again after a scene that was played out of it. */
		PSYPHERCORE_API bool AskArchive(bool bBack = false);
		PSYPHERCORE_API bool AskTextPage(int32 Entry);
		/** An item box stands on the stage. */
		bool HasItemBox() const;
		/** The player has taken something she is to hold up, and has not yet. */
		bool HoldsUpReward() const;
		/** The stage is held for a menu: but for the player, the camera and the interface every task of it stands, still
		 * drawn; under a question, they stand too. */
		bool HeldForMenu() const { return StageMenu.bHeld; }
		bool HeldWhole() const { return StageMenu.bHeld && StageMenu.bWhole; }
		// The change of stages (StageChange.cpp).
		/** The stage is left and the screen has closed over it: where she goes, for whoever keeps the stages to change them
		 * (none: the stage is played). */
		PSYPHERCORE_API std::optional<FStageLeaving> Left() const;
		/** Everything of the stage gone but the player and what goes with her, so that its layout may become another's. */
		PSYPHERCORE_API void EmptyStage();
		/** The player gone from it, for another form of hers to come in her place. */
		void DropPlayer();
		/** Her death has played out: the stage is left for the one before while a battle holds its doors, else to be tried
		 * again; shot down in flight, she leaves by the way its end lies. */
		void PlayerDied();
		/** Its layout another stage's, play begins on it, the screen opening again by the way she comes in: the kind of the
		 * door, or as a round begins. */
		PSYPHERCORE_API void BeginStage(std::optional<int32> PortalType, bool bNewRound);
		/** The round's map among the stage's screens, and the map of its check points. */
		static constexpr int32 MapScreen = 21, CheckPointScreen = 42;
		// A stage flown through (FlownStage.cpp).
		/** The stage is flown through: its camera scrolls across it of itself, carrying along what is on it. */
		bool Flown() const;
		/** Its battle has been won on this visit: she lands where the stage runs out. */
		bool bWonHere = false;
		/** It is won: in the story's own battles the blow that would take her last hit point as she wins it does not. */
		void WinHere();
		/** The stage runs out beneath the battle's results: its end brought into the view, the scroll slowed to a stop
		 * over its ground. */
		void BeginRunOut();
		/** It has run out and the scroll stopped: the results may close. */
		bool RunOutDone() const { return RunOut.bDone; }
		/** The ground of its end has come into the view: she may land. */
		bool Landed() const { return RunOut.bLanded; }
		/** She has flown off its end: she leaves by the way its end lies (once). */
		void FlyOut();
		/** The scenery's lanes kept with the player's laps of a looping stage, by her shift across (the scene's). */
		std::function<void(float)> WrapLanes;

		// A battle won (StageClear.cpp).
		/** The map stage's kind (0 without one). */
		int32 StageType() const;
		/** The map stage is one of a town's tables: its kitchen or its café (none for any other stage). */
		PSYPHERCORE_API std::optional<Restaurant::ETable> TownTable() const;
		/** The stage left by one of its portals, by its label (nothing where it has none that leads anywhere). */
		void LeaveBy(std::string_view Label);
		/** Nothing is under way that the pause menu, or a save, would break into. */
		PSYPHERCORE_API bool MayPause(const FRefinedPlayer& StagePlayer) const;
		/** A battle won is being closed: no way out is taken, no one spoken to, no screen opened until its results are gone. */
		bool ClosesBattle() const;
		/** Her skills and triangle do nothing while the results stand, or once a round's boss is felled. */
		bool LetsNoSkills() const;
		/** The camera brought beside her while they stand, and let go. */
		void FrameStageClear();
		void ReleaseStageClear() { CameraTask.Sequence.ReleaseFocus(); }
		/** The boss that ended it falls: a flash over the picture, and the stage slowed. */
		void ShowBossFall();
		/** What the battle was scored for given: a chest of its grade beside her, or, of a round's boss, only what goes
		 * straight to her. */
		void DeliverClearRewards(const FEncounterScore& Battle, bool bRoundBoss, bool bBossDropAllowed);
		/** The round left for the world, its boss felled. */
		void LeaveRound();
		/** An exit's question is up, or about to be: she is at no exit meanwhile. */
		bool AsksAtExit() const { return StageMenu.Asking && StageMenu.Screen == -1; }

		/** The stage manager's steps, and its menu step's. */
		const FTaskSequence& StageSteps() const { return StageMenu.Sequence; }
		/** The camera brought to the player, offset from her, until it is asked elsewhere. */
		PSYPHERCORE_API void FramePlayer(std::array<float, 2> Offset);
		/** The same between her and a point of the stage (who she talks to), held until it is let go. */
		PSYPHERCORE_API void FrameWithPlayer(std::array<float, 2> Point);
		/** The same at a counter or a cook's table she is at, as a view of it asks, held until it is let go. */
		PSYPHERCORE_API void FrameCounter(ECounterView View);
		/** How far a body stands from the middle of the view, across it. */
		PSYPHERCORE_API float AcrossView(const FRefinedObject& Object) const;
		/** The items lying about the stage, and the most there may be. */
		PSYPHERCORE_API int32 LyingItems() const;
		static constexpr int32 MostLyingItems = 32;
		/** A lesson runs: a defeat then scores the player nothing, and what she would learn at once flies out instead. */
		bool InLesson() const { return Lessons.Running() != nullptr; }
		/** An enemy that takes part is alive on the stage. */
		bool FoesAbout() const;
		/** The stage's encounter has started its battle in its delayed mode (the round's first flag): a defeat then
		 * scores the player by its class's shares, unless the round's second flag is set. */
		bool BattleDelayed = false;
		/** The stage was come to from another of the round's, which a retry may go back to (the scene's to say). */
		bool bStageBefore = false;

		/**
		 * The stage's camera, which the manager's third pass ticks: its pose as it stands (last frame's until then), its
		 * zoom, which a struck body's shake is measured by, its place, which the phozons are seen and given again by,
		 * and its shake, which strikes and falls set off. The stage's start enters it with the player.
		 */
		FStageCameraTask& Camera() { return CameraTask; }
		const FStageCameraTask& Camera() const { return CameraTask; }
		/** The camera's tick run once more within the frame (an action that ticks it itself), on the sample the player
		 * last gave it. */
		PSYPHERCORE_API void TickCameraAgain();
		/**
		 * The camera brought to a point at a zoom (a negative one: as it stands) over a move's frames, held there a
		 * while and let go (the objects held meanwhile when locked): the camera's focus task, which its draw pass
		 * steps. None without a player.
		 */
		PSYPHERCORE_API void RequestPointFocus(std::array<float, 2> Point, float Zoom, int32 MoveFrames, int32 HoldFrames,
			bool bLocked);
		/** The same of a body, so far from its place, until it is gone; the task, whose hold may be changed, or none. */
		PSYPHERCORE_API std::optional<uint64> RequestObjectFocus(const FRefinedObject& Object, std::array<float, 2> Offset, float Zoom,
			int32 MoveFrames, int32 HoldFrames, bool bLocked);
		/** The same of a body for as long as it keeps to an action (the focus held, not timed); the task, which may be
		 * ended early, or none. */
		PSYPHERCORE_API std::optional<uint64> RequestActionFocus(const FRefinedObject& Object, std::array<float, 2> Offset,
			float Zoom, uint16 Action, int32 MoveFrames, bool bLocked);
		/** A focus task asked for ended (nothing once it has ended). */
		void EndFocusTask(uint64 Task) { CameraTask.Sequence.EndFocusTask(Task); }
		float CameraZoom() const { return CameraTask.Pose().Zoom; }
		/** The camera has entered the stage or moved: the phozons see it where it now stands. */
		void CameraMoved()
		{
			PhozonPool.SetCamera(CameraTask.Pose());
			PhozonSparkles.SetZoom(CameraZoom());
		}

		/** A place across brought within the camera's lap of a looping stage. */
		PSYPHERCORE_API float NearerTheView(float X) const;
		/**
		 * The stage's draw pass, which comes before the objects': its character lane's visible edges (left, top, right,
		 * bottom on the stage) measured from the camera's views as its tick and its draw pass left them, none on a stage
		 * without a lane. The objects' draw passes then measure their bodies against them. Without it, no lane.
		 */
		std::function<std::optional<FStageCameraBounds>(const FStageCameraViews&)> MeasureLane;
		const std::optional<FStageCameraBounds>& CharacterLane() const { return Lane; }

		/** The stage's phozons, and the sparkles where they are taken. */
		FPhozonPool& Phozons() { return PhozonPool; }
		const FPhozonPool& Phozons() const { return PhozonPool; }
		FPhozonSparkles& Sparkles() { return PhozonSparkles; }
		const FPhozonSparkles& Sparkles() const { return PhozonSparkles; }
		/** The trails of light about, and one of them led to a place. */
		FLightTrails& Trails() { return LightTrails; }
		const FLightTrails& Trails() const { return LightTrails; }
		void LeadTrail(FLightTrail& Trail, std::array<float, 2> Place, bool bNewPoint)
		{
			Trail.Lead(Place, bNewPoint, Layout, CameraTask.Pose().X);
		}
		/** The C library's generator, which the phozons draw from. */
		Simulation::FLibraryRand& LibraryRandom() const { return Library; }

		/** The in-stage interface's boss gauges, as gameplay reads them. */
		FBossGauges& Gauges() { return BossGauges; }
		const FBossGauges& Gauges() const { return BossGauges; }

		/** The battle director, whose count of enemies casting a spell its casters read. */
		FBattleDirector& Battle() { return Director; }

		/** A shot kind's serial for one newly made; the stage counts each kind's shots as they are made. */
		PSYPHERCORE_API uint16 TakeShotSerial(int32 Kind);
		/** How many of a kind have been made since the one of a serial. */
		PSYPHERCORE_API int32 ShotsSince(int32 Kind, uint16 Serial) const;
		const std::vector<FRefinedObject*>& Objects() const { return List; }

		/**
		 * One frame of the stage's branch: the pause's routing, then the first, logic, third, draw and final passes
		 * over the manager and its objects in the tree's order, the pause's timers counted in between.
		 */
		void Frame()
		{
			Advance();
			Finish();
		}
		/** The frame up to its draw pass, after which the objects' sprites stand posed for drawing. */
		PSYPHERCORE_API void Advance();
		/** The frame's end: the stage's count advanced, the final passes, the objects whose task ended let go. */
		PSYPHERCORE_API void Finish();
		/** The same while she is on no stage: only the screens that are up then, and a lesson on one of them. */
		PSYPHERCORE_API void AdvanceAway();
		void FinishAway() { Screens.FinishAway(); }

		/**
		 * The object's place in the grid: taken out of the cells its bounds have left and added after the bodies
		 * already in those it has entered (out of all and into all again when either range is one cell across or
		 * high, or they do not meet), as its final pass leaves it.
		 */
		PSYPHERCORE_API void Register(FRefinedObject& Object);

		/** The stage's common effects' animations (the on-memory effect sprite), which shots are dressed in by default. */
		const FSpriteAnimationSet* EffectAnimations() const { return StageEffects.CommonEffects(); }
		void SetEffectAnimations(const FSpriteAnimationSet* Animations)
		{
			StageEffects.SetCommonEffects(Animations);
			HitSparks.SetCommonEffects(Animations);
		}
		/** The look of the alternating sparks (0 or 1), turned for the next. */
		int32 TakeSparkAlternate()
		{
			const int32 Look = SparkAlternate;
			SparkAlternate ^= 1;
			return Look;
		}
		/** The look of the glide dive's trail (0 or 1), turned for the next. */
		int32 TakeTrailAlternate()
		{
			const int32 Look = TrailAlternate;
			TrailAlternate ^= 1;
			return Look;
		}
		/** The oozes potions have poured out on the stage: one more, which is told its number; and how many. */
		uint32 CountPouredOoze() { return ++OozesPoured; }
		uint32 PouredOozes() const { return OozesPoured; }
		/** Every other fire of a flame road is silent, the first of them. */
		bool TakeRoadFireSilence() { return bRoadFireSilent = !bRoadFireSilent; }
		/** The stage's effect manager, which the objects' pause holds; and its second, the hits' sparks, which nothing
		 * holds. */
		FStageEffects& Effects() { return StageEffects; }
		FStageEffects& HitEffects() { return HitSparks; }
		const FStageEffects& Effects() const { return StageEffects; }
		const FStageEffects& HitEffects() const { return HitSparks; }
		/** The stage's on-memory sprite's animations (its items, the fruit a whirlwind shakes loose). */
		const FSpriteAnimationSet* ItemAnimations() const { return Items; }
		void SetItemAnimations(const FSpriteAnimationSet* Animations) { Items = Animations; }
		/** The tables' dishes as they are served: the travelling cook's and a town kitchen's; a town café's. */
		void SetDishAnimations(const FSpriteAnimationSet* InDishes, const FSpriteAnimationSet* InCafeDishes)
		{
			Dishes = InDishes;
			CafeDishes = InCafeDishes;
		}

		// The planted seeds (PlantedItems.cpp).
		/** The items planted on the stage, in the order planted: each taken off as it leaves its planted action or is
		 * gone. */
		const std::vector<FWorldItem*>& PlantedItems() const { return Planted; }
		PSYPHERCORE_API void AddPlanted(FWorldItem& Item);
		PSYPHERCORE_API void RemovePlanted(const FWorldItem& Item);
		/** A fruit hung on a planted seed's plant, made as the factory makes one during play: of the stage's on-memory
		 * sprite, at the plant's place and level, on the enemies' side; none without that sprite. */
		PSYPHERCORE_API FHangingFruit* HangFruit(FRefinedObject& Plant, std::array<float, 2> Offset);
		/** A sheep or a chicken (a chick, when young) a planted seed or egg brings forth: of the stage's on-memory
		 * sprite, at a place facing a way, at its maker's level; none without that sprite. */
		PSYPHERCORE_API FLivestock* MakeLivestock(int32 Type, const FRefinedObject* Maker, std::array<float, 2> Place,
			float Facing, bool bYoung = false);
		/** The stage's own pieces set down as its file has them, and what its poisoned floors and air ail her with;
		 * the piece of one of its items (none: it has none, or it is gone). */
		PSYPHERCORE_API void SetDownPieces();
		PSYPHERCORE_API FStagePiece* PieceOf(int32 ItemIndex) const;
		/** A thing left on the stage made again where it lay, a body's level as given. */
		PSYPHERCORE_API void MakeAgain(const FLeftThing& Thing, int32 Level);

		/**
		 * A force zone of an owner (or none) registered for this frame's third pass, on its owner's side: its owner's
		 * zone of this frame replaced, else added after the others. The zone as it now stands.
		 */
		PSYPHERCORE_API FForceZone& AddForceZone(const FForceZone& Zone);
		const std::vector<FForceZone>& ForceZones() const { return Zones; }
		/** A light that breaks shields, shown by a pose as its body's boxes are measured: it holds for the next third pass. */
		PSYPHERCORE_API void Shine(const FStrikeBox& Light);

		/** The objects' logic holds this frame (hit stop, or a pause of the objects). */
		bool Paused() const { return bPaused; }
		/** Holds the objects for a hit's frames. */
		PSYPHERCORE_API void RequestHitStop(int32 Count);
		/** The stage's own items run this frame: no menu holds them, nor (but for their logic) a hit's stop. */
		bool FixturesRun() const { return !StageMenu.bHeld && StagePause.HitStopTicks() == 0; }
		FRefinedStagePause& Pause() { return StagePause; }
		/** The stage's frame count, which the final pass advances. */
		uint32 FrameCount() const { return Frames; }
		/** The stage's age: its logic passes since it began, this one's counted before the objects'. */
		uint32 StageTicks() const;

		/** The battle is the Last Dragon's, which some of the objects' rules know. */
		bool AgainstLastDragon() const;
		FStageCameraLayout& Stage() const { return Layout; }
		const FRefinedParameters& Parameters() const { return Registry; }
		Simulation::FMersenneTwister& Random() const { return Generator; }
		FCombatSettings Settings;
		/** A lesson's own round left, its lesson through, back to the stage it turned her aside from: once play
		 * allows. */
		PSYPHERCORE_API bool LeaveLesson();

	private:
		/** The stage clear's chest beside a place, risen from the floor; none where the stage cannot make one. */
		FRewardChest* MakeClearChest(std::array<float, 2> From, int32 Grade);

		/** The cells a box covers, as the grid's columns and rows. */
		struct FCellRange
		{
			int32 Left = 0, Top = 0, Right = -1, Bottom = -1;
		};

		FCellRange CellsOf(const FStrikeBox& Box) const;
		/** A cell's place in the grid (its column wrapped and its row held within a looping stage's), or none
		 * outside a grid that does not loop. */
		std::optional<std::size_t> CellIndex(int32 Column, int32 Row) const;
		/** The bodies a cell lists, in the order they entered it. */
		const std::vector<FRefinedObject*>& BodiesIn(int32 Column, int32 Row) const;
		void PushBodies();
		/**
		 * The force zones applied, unless the objects are paused: each body that has a weight and is not held is moved by
		 * the sum of the zones that reach it (its push box widened by 30 each way, in their area, of a hostile side; a
		 * player's zone not on bodies touching her, nor the dead), that sum set as its push for its next position step;
		 * then every zone let go.
		 */
		void ApplyForceZones();
		/** Every enemy that carries a shield told of each light its body meets; then the lights let go. */
		void ShineOnShields();
		/** What a zone moves a body by: along its way, or toward its point (across alone for a body on the ground). */
		std::array<float, 2> ZoneForce(const FForceZone& Zone, const FRefinedObject& Body) const;
		void HitPass();
		/** The manager's own third pass, before the objects': they pushed apart, walked over the ground and struck. */
		void ManagerThirdPass();
		/** The grid laid over the stage as its layout has it. */
		void SetUpGrid();
		/** The ended objects let go by everything that kept them. */
		void DropEnded();
		/** The manager's third pass's camera: with a player, the camera's branch free (or the player tracking it through
		 * a stop) and its logic not turned off, her camera sample, then the camera's tick. */
		void TickCamera();
		/** The camera task's draw pass, ahead of the manager's: while hit stop holds its branch, its shake alone. */
		void DrawCamera();
		/** Whether a body passes a query, and its distance (squared) as the query measures it. */
		bool Matches(const FRefinedObject& Body, const FActorQuery& Query, float& Squared) const;
		/** An item about to be added to as many as may lie about has another go. */
		void ThinLyingItems(const FRefinedObject& Added);
		/** The load of the summons that have ended given back. */
		void RefundSummons();
		/** The run-out's steps: under way, the first step entered, its end's layers moved, the ground reached, done, she
		 * has flown off; the place across its end is moved to (0: where it stands). */
		struct FRunOut
		{
			bool bRunning = false, bEntered = false, bMoved = false, bLanded = false, bDone = false, bFlownOut = false;
			uint16 Step = 0;
			float Target = 100000.0f;
		};
		FRunOut RunOut;
		/** The run-out's step, in the logic pass after the arrangement's. */
		void StepRunOut();
		/** The stage's end moved to the run-out's place and shown. */
		void MoveEndLayers();
		/** The scroll is over: the camera follows her again. */
		bool bScrollEnded = false;
		/** A player in a battle on a stage flown through is held within the camera's view. */
		void HoldInView(FRefinedObject& Object) const;
		/** The player has gone round a looping stage by a shift across: the camera, the scenery's lanes and, on a stage
		 * flown through past its opening, its first lap's layers follow. */
		void PlayerLapped(float Shift);

		FStageCameraLayout& Layout;
		const FRefinedParameters& Registry;
		Simulation::FMersenneTwister& Generator;
		Simulation::FLibraryRand& Library;
		std::vector<FRefinedObject*> List;
		/** The objects made during play, which the manager keeps. */
		std::vector<std::unique_ptr<FRefinedObject>> Made;
		/** Each shot kind's count of shots made, which runs round at 32768. */
		std::vector<uint16> ShotSerials;
		/** The numbers its bodies' stage collision is known by, each taken as a body comes and given back as it goes:
		 * the first free one from a cursor that runs round at 512, left one past it (-1 when none is free). */
		std::bitset<512> OwnerNumbers;
		int32 NextOwnerNumber = 0;
		/** How many have come. */
		uint32 Arrivals = 0;
		/** The body the camera's focus task is on (its owner number), or none. */
		std::optional<uint32> FocusedBody;
		/** That body as the camera sees it. */
		std::optional<FStageCameraSubject> FocusSubject() const;
		/** What the stage's walls and floors ask of a body: its side, its width, whether it is a player or a shot. */
		static void SetStageRules(FRefinedObject& Object);
		/** It is set against the stage where it stands, the ripple at its feet with it. */
		void SettleOnStage(FRefinedObject& Object, const Presentation::FActorLapChange& OnLapChange = {});
		/** The stage's moving collision gathered anew: each appeared body that supplies some, in the manager's order. */
		void GatherMovingCollision();
		/** The bodies of the stage's character types; the summons about and their costs, and the load they charge. */
		std::map<int32, const FSpriteAnimationSet*> TypeBodies;
		std::map<std::pair<int32, int32>, const FSpriteAnimationSet*> VariantBodies;
		std::vector<std::pair<const FRefinedObject*, float>> Summoned;
		float Load = 0.0f;
		FStageCameraTask CameraTask;
		std::optional<FStageCameraBounds> Lane;
		const FSpriteAnimationSet* Items = nullptr;
		const FSpriteAnimationSet* Dishes = nullptr;
		const FSpriteAnimationSet* CafeDishes = nullptr;
		const FStageSounds* Heard = nullptr;
		FStageMusic* Played = nullptr;
		std::vector<FWorldItem*> Planted;
		FStageEffectSerials EffectSerials;
		FStageEffects StageEffects, HitSparks;
		int32 SparkAlternate = 0, TrailAlternate = 0;
		bool bRoadFireSilent = false;
		uint32 OozesPoured = 0;
		FLightTrails LightTrails;
		FPhozonPool PhozonPool;
		FPhozonSparkles PhozonSparkles;
		FBossGauges BossGauges;
		/** The stage's effects branch is held this frame. */
		bool EffectsHeld() const;
		/** Runs a pass over the objects in the tree's order, reaching those made during it, passing over ended ones. */
		template <typename FPass>
		void ForEachRunning(FPass&& Pass)
		{
			for (std::size_t Index = 0; Index < List.size(); ++Index)
			{
				FRefinedObject* Object = List[Index];
				if (!Object->Ended())
				{
					Pass(*Object);
				}
			}
		}
		/** This frame's force zones, in the order registered. */
		std::vector<FForceZone> Zones;
		/** The lights shown since the last third pass. */
		std::vector<FStrikeBox> Lights;
		FBattleDirector Director;
		/** The stage manager's play and menu steps: the screen it has open and the hold it keeps meanwhile. */
		struct FStageMenuState
		{
			FTaskSequence Sequence;
			int32 Screen = -1;
			/** The question's message, and whether its no is chosen first; the table a menu is asked at. */
			int32 Message = -1;
			Restaurant::ETable Table{};
			bool bNoFirst = false;
			bool bHeld = false, bWhole = false;
			/** The frames a screen, a question or a message has been up over the play. */
			int32 UpFor = 0;
			/** The item the pause menu asked opens on, and the page of the text asked for. */
			int32 PauseStart = 0, TextEntry = 0;
			/** What the attic's menu was answered. */
			int32 AtticAnswer = 0;
			/** The archive asked comes back after a scene. */
			bool bArchiveBack = false;
			/** The exit a question or the round's map is up for. */
			std::optional<FStageExit> Asking;
		};
		FStageMenuState StageMenu;
		FStageLeaving Leaving;
		/** The stage's opening: the first of the play once the screen has opened on it, and its banner. */
		void OpenStage();
		bool bStageOpened = false;
		/** What the exit she is at does this frame: whether it has taken the play over. */
		bool TakeExit(FRefinedPlayer& StagePlayer);
		void Leave(const FStageExit& Exit);
		/** To a check point of the round's, by its index. */
		void Travel(uint16 Index);
		void Retry(FStageLeaving::EWay Way, bool bFelled);
		/** The round left another way than by an exit: the play over, unless play does not go on. */
		bool LeaveRound(FStageLeaving::EWay Way);
		/** The way the pause menu was answered taken, as it shuts. */
		void LeaveAsAnswered(int32 Answer);
		/** Whether the way to a round's boss leads to the story's base instead: its boss is not the one the story has come to. */
		bool LeadsToBase(const FRoundStages::FStage& Behind) const;
		/** The stage manager's steps of an exit's question, and of the stage or the round changed. */
		void ExitQuestionStep();
		void ChangeStep();
		/** The round's map called up or sent away over the play. */
		void ToggleMap();
		/** The stage manager's logic: in play, the screen the player asks for opened; in its menu step, the stage held,
		 * the screen opened and, once it is shut, play again. */
		void StageMenuLogic();
		/** A battle won here, what is left of the arrangement's ordinary foes (one it waits for nothing more of, one
		 * called in by a boss that fell) falls too. */
		void FellLeftBehind();
		void HoldForMenu(bool bHold, bool bWhole);
		/** A screen, a question or a message is up over the play. */
		bool ScreenOver() const;
		bool AskScreen(int32 Screen);
		/** The stage manager's screen opened, as its menu step comes to it; whether it is shut. */
		void OpenAskedScreen();
		bool AskedScreenShut() const;
		/** Her presses at a speaker and a switch are read in the stage's play: not while she is in a scene, uses an item or
		 * has fallen. */
		bool MayTurnTo(const FRefinedPlayer& StagePlayer) const;
		bool StageMenuStep(FRefinedPlayer& StagePlayer);
		FRefinedStagePause StagePause;
		FTaskTree Tree;
		FStagePauseBranches Branches;
		bool bPaused = false;
		uint32 Frames = 0;

		// The grid: its origin, cell size and size in cells, and each cell's bodies.
		float GridX = 0.0f, GridY = 0.0f;
		int32 Columns = 1, Rows = 1;
		std::vector<std::vector<FRefinedObject*>> Cells;
		static constexpr int32 CellSize = 128;
	};
}
