#include "Simulation/Shots/ShotFactory.h"

#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Enemies/Berserker.h"
#include "Simulation/Enemies/Boltergeist.h"
#include "Simulation/Enemies/Brigand.h"
#include "Simulation/Enemies/Bugbear.h"
#include "Simulation/Enemies/Dwarf.h"
#include "Simulation/Enemies/ElfCaster.h"
#include "Simulation/Enemies/ElfHunter.h"
#include "Simulation/Enemies/GeistLady.h"
#include "Simulation/Enemies/Goblin.h"
#include "Simulation/Enemies/Cauldron.h"
#include "Simulation/Enemies/CauldronDrone.h"
#include "Simulation/Enemies/Galon.h"
#include "Simulation/Enemies/LastDragon.h"
#include "Simulation/Enemies/Leventhan.h"
#include "Simulation/Enemies/Mage.h"
#include "Simulation/Enemies/MercedesEnemy.h"
#include "Simulation/Enemies/Myconid.h"
#include "Simulation/Enemies/Odette.h"
#include "Simulation/Enemies/Odin.h"
#include "Simulation/Enemies/Onyx.h"
#include "Simulation/Enemies/OswaldEnemy.h"
#include "Simulation/Enemies/Salamander.h"
#include "Simulation/Enemies/SixEyedBeast.h"
#include "Simulation/Enemies/Skulldy.h"
#include "Simulation/Enemies/Troll.h"
#include "Simulation/Enemies/Warrior.h"
#include "Simulation/Enemies/WizardEye.h"
#include "Simulation/Enemies/Alraune.h"
#include "Simulation/Enemies/Battleship.h"
#include "Simulation/Enemies/Belial.h"
#include "Simulation/Enemies/PhoenixRider.h"
#include "Simulation/Enemies/StageDevice.h"
#include "Simulation/Enemies/Vulcan.h"
#include "Simulation/Enemies/Wagner.h"
#include "Simulation/Enemies/Wraith.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/Oswald.h"
#include "Simulation/Shots/AfterImageShot.h"
#include "Simulation/Shots/BattleshipShots.h"
#include "Simulation/Shots/BelialShots.h"
#include "Simulation/Shots/BerserkerShots.h"
#include "Simulation/Shots/BoltergeistShots.h"
#include "Simulation/Shots/BugbearShots.h"
#include "Simulation/Shots/BouncingShot.h"
#include "Simulation/Shots/CasterShots.h"
#include "Simulation/Shots/CorneliusShots.h"
#include "Simulation/Shots/MercedesEnemyShots.h"
#include "Simulation/Shots/OswaldEnemyShots.h"
#include "Simulation/Shots/DwarfShots.h"
#include "Simulation/Shots/CauldronShots.h"
#include "Simulation/Shots/GalonShots.h"
#include "Simulation/Shots/LastDragonShots.h"
#include "Simulation/Shots/LeventhanShots.h"
#include "Simulation/Shots/OnyxShots.h"
#include "Simulation/Shots/GoblinShots.h"
#include "Simulation/Shots/GwendolynShots.h"
#include "Simulation/Shots/AlrauneShots.h"
#include "Simulation/Shots/PhoenixRiderShots.h"
#include "Simulation/Shots/VulcanShots.h"
#include "Simulation/Shots/WagnerShots.h"
#include "Simulation/Shots/HomingShot.h"
#include "Simulation/Shots/ItemShots.h"
#include "Simulation/Shots/MageShots.h"
#include "Simulation/Shots/MercedesShots.h"
#include "Simulation/Shots/MyconidShots.h"
#include "Simulation/Shots/OdetteShots.h"
#include "Simulation/Shots/OdinShots.h"
#include "Simulation/Shots/OswaldShots.h"
#include "Simulation/Shots/OswaldSpellShots.h"
#include "Simulation/Shots/SalamanderShots.h"
#include "Simulation/Shots/SixEyedBeastShots.h"
#include "Simulation/Shots/SkulldyShots.h"
#include "Simulation/Shots/TrollShots.h"
#include "Simulation/Shots/VelvetChainShots.h"
#include "Simulation/Shots/VelvetShots.h"
#include "Simulation/Shots/WarriorShots.h"
#include "Simulation/Shots/WraithShots.h"

namespace Psypher
{
	namespace
	{
		/** The wave's scale, a parameter of the hunter's. */
		constexpr std::size_t WaveScale = 0xC89;

		/** The elf hunter's power arrow: a flame left behind it every fourth frame of its flight. */
		class FPowerArrow final : public FRefinedShot
		{
		public:
			using FRefinedShot::FRefinedShot;

		protected:
			bool FlightEnds(uint32 Level) override
			{
				constexpr int32 Trail = 0x8E;
				if (FStageEffect* Flame = Sequence.Ages()[Level] % 4 == 0 ? RaiseCommonEffect(Trail) : nullptr)
				{
					Flame->Place = Body.Motion.Position;
					Flame->Direction = LaunchHeading();
				}
				return false;
			}
		};

		/**
		 * The elf hunter's wave arrow: where it lands it raises a wave that runs along the ground the way it flew,
		 * dressed in one of the common effects' two waves (a draw) at the hunter's scale for it.
		 */
		class FWaveArrow final : public FRefinedShot
		{
		public:
			using FRefinedShot::FRefinedShot;

		protected:
			void OnLanding() override
			{
				LaunchShot(ElfHunterShot::LandWave, Body.Motion.Position, {LaunchHeading()[0], 0.0f});
			}

			void DressShot(int32 Kind, FShotLook& Look) override
			{
				if (Kind != ElfHunterShot::LandWave)
				{
					return;
				}
				Look.Poses[3] = static_cast<int32>(Random.Next() & 1u) + 45;
				const float Scale = Parameters.Float(WaveScale);
				Look.Scale = {Scale, Scale};
			}
		};
	}

	std::unique_ptr<FRefinedShot> MakeShot(int32 Kind, FRefinedObject& Owner, const FShotLook& Look,
		std::array<float, 2> Place, std::array<float, 2> Direction, int32 Delay)
	{
		switch (Kind)
		{
		case ItemShot::Drain:
			return std::make_unique<FDrainShot>(Kind, Owner, Look, Place, Direction, Delay);
		case WarriorShot::Weapon:
			return std::make_unique<FWarriorWeapon>(Kind, Owner, Look, Place, Direction, Delay);
		case SalamanderShot::Spit:
		case SalamanderShot::LargeSpit:
			return std::make_unique<FSalamanderSpit>(Kind, Owner, Look, Place, Direction, Delay);
		case GoblinShot::DroppedDagger:
			return std::make_unique<FDroppedDagger>(Kind, Owner, Look, Place, Direction, Delay);
		case ItemShot::CircleSpark:
		case ItemShot::StoreSpark:
			return std::make_unique<FCircleSpark>(Kind, Owner, Look, Place, Direction, Delay);
		case ItemShot::BurstGlow:
			return std::make_unique<FBurstGlow>(Kind, Owner, Look, Place, Direction, Delay);
		case ItemShot::CurseCloud:
		case ItemShot::CurseCloud + 1:
		case ItemShot::CurseLeft:
		case ItemShot::CurseLeft + 1:
			return std::make_unique<FCurseShot>(Kind, Owner, Look, Place, Direction, Delay);
		case ItemShot::Whirlwind:
			return std::make_unique<FWhirlwindShot>(Kind, Owner, Look, Place, Direction, Delay);
		case ItemShot::Seed:
		case ItemShot::LastSeed:
			return std::make_unique<FSeedShot>(Kind, Owner, Look, Place, Direction, Delay);
		case 0x1EE:
			return std::make_unique<FVelvetChain>(Kind, Owner, Look, Place, Direction, Delay);
		case 0x202:
			return std::make_unique<FDecoyTrap>(Kind, Owner, Look, Place, Direction, Delay);
		case 0x1F4:
		case 0x1F5:
		case 0x1F6:
		case 0x1F7:
		case 0x20F:
		case 0x210:
		case 0x211:
		case 0x212:
			return std::make_unique<FTornado>(Kind, Owner, Look, Place, Direction, Delay);
		case 0x1F8:
		case 0x1F9:
		case 0x1FB:
		case 0x1FC:
			return std::make_unique<FWhipSlam>(Kind, Owner, Look, Place, Direction, Delay);
		case 0x1F1:
			return std::make_unique<FLassoChain>(Kind, Owner, Look, Place, Direction, Delay);
		case 0x1F3:
			return std::make_unique<FHomingChain>(Kind, Owner, Look, Place, Direction, Delay);
		case 0x1FE:
			return std::make_unique<FVelvetFire>(Kind, Owner, Look, Place, Direction, Delay);
		case 0x201:
			return std::make_unique<FChainShot>(Kind, Owner, Look, Place, Direction, Delay);
		case 0x1A0:
		case OswaldEnemyShot::Knife:
			return std::make_unique<FOswaldKnife>(Kind, Owner, Look, Place, Direction, Delay);
		case OswaldEnemyShot::FireWave:
			return std::make_unique<FOswaldFireWave>(Kind, Owner, Look, Place, Direction, Delay);
		case OswaldEnemyShot::DrainFire:
			return std::make_unique<FOswaldDrainFire>(Kind, Owner, Look, Place, Direction, Delay);
		case OswaldEnemyShot::DrawRise:
		case OswaldEnemyShot::FireBurst:
			return std::make_unique<FOswaldLayeredShot>(Kind, Owner, Look, Place, Direction, Delay);
		case 0x195:
		case 0x196:
		case 0x197:
		case 0x198:
			return std::make_unique<FVoidPillar>(Kind, Owner, Look, Place, Direction, Delay);
		case OswaldShot::Dainsleif:
		case OswaldShot::DainsleifLast:
			return std::make_unique<FDainsleifBlow>(Kind, Owner, Look, Place, Direction, Delay);
		case 0x199:
			return std::make_unique<FGrief>(Kind, Owner, Look, Place, Direction, Delay);
		case 0x19A:
		case 0x19B:
			return std::make_unique<FPulserShade>(Kind, Owner, Look, Place, Direction, Delay);
		case 0x19C:
		case 0x19D:
			return std::make_unique<FShade>(Kind, Owner, Look, Place, Direction, Delay);
		case 0x19E:
			return std::make_unique<FGouacheFire>(Kind, Owner, Look, Place, Direction, Delay);
		case 0x1A6:
			return std::make_unique<FEclipseBurst>(Kind, Owner, Look, Place, Direction, Delay);
		case 0x1A7:
			return std::make_unique<FGroundWave>(Kind, Owner, Look, Place, Direction, Delay);
		case 0x1A8:
			return std::make_unique<FEruption>(Kind, Owner, Look, Place, Direction, Delay);
		case FAfterImageShot::Kind:
			return std::make_unique<FAfterImageShot>(Owner, Look, Place, Direction, Delay);
		case GwendolynShot::IceBlitz:
		case MercedesShot::HunterShot:
			return std::make_unique<FIceBlitzShot>(Kind, Owner, Look, Place, Direction, Delay);
		case GwendolynShot::ViewFrost:
			return std::make_unique<FViewFrost>(Kind, Owner, Look, Place, Direction, Delay);
		case GwendolynShot::CometSpear:
			return std::make_unique<FCometSpear>(Kind, Owner, Look, Place, Direction, Delay);
		case GwendolynShot::Feather:
			return std::make_unique<FFeather>(Kind, Owner, Look, Place, Direction, Delay);
		case CorneliusShot::Whirlwind:
			return std::make_unique<FCorneliusWhirlwind>(Kind, Owner, Look, Place, Direction, Delay);
		case CorneliusShot::StrikeRay:
			return std::make_unique<FStrikeRayShot>(Kind, Owner, Look, Place, Direction, Delay);
		case CorneliusShot::Thundercloud:
			return std::make_unique<FThundercloud>(Kind, Owner, Look, Place, Direction, Delay);
		case CorneliusShot::PlasmaSpark:
			return std::make_unique<FPlasmaSpark>(Kind, Owner, Look, Place, Direction, Delay);
		case MercedesShot::PowerBolt:
		case MercedesShot::RoundShot:
		case MercedesShot::RoundShotSmaller:
		case MercedesShot::RoundShotSmallest:
			return std::make_unique<FMercedesPowerBolt>(Kind, Owner, Look, Place, Direction, Delay);
		case MercedesShot::ChargedBolt:
			return std::make_unique<FMercedesChargedBolt>(Kind, Owner, Look, Place, Direction, Delay);
		case MercedesShot::FlashShot:
			return std::make_unique<FFlashShot>(Kind, Owner, Look, Place, Direction, Delay);
		case MercedesShot::Sprinkler:
			return std::make_unique<FSprinkler>(Kind, Owner, Look, Place, Direction, Delay);
		case MercedesShot::Spirit:
			return std::make_unique<FSpirit>(Kind, Owner, Look, Place, Direction, Delay);
		case MercedesShot::BansheePod:
		case MercedesShot::PixiePod:
			return std::make_unique<FPod>(Kind, Owner, Look, Place, Direction, Delay);
		case MercedesShot::BounceShot:
			return std::make_unique<FBouncingShot>(Kind, Owner, Look, Place, Direction, Delay);
		case MercedesShot::MarchShot:
			return std::make_unique<FMarchShot>(Kind, Owner, Look, Place, Direction, Delay);
		case ElfHunterShot::PowerArrow:
			return std::make_unique<FPowerArrow>(Kind, Owner, Look, Place, Direction, Delay);
		case ElfHunterShot::WaveArrow:
			return std::make_unique<FWaveArrow>(Kind, Owner, Look, Place, Direction, Delay);
		case ElfCasterShot::Spark:
		case ElfCasterShot::SplitSpark:
			return std::make_unique<FSpark>(Kind, Owner, Look, Place, Direction, Delay);
		case ElfCasterShot::Whirlwind:
			return std::make_unique<FWhirlwind>(Kind, Owner, Look, Place, Direction, Delay);
		case ElfCasterShot::Fruit:
		case BerserkerShot::Axe:
		case BerserkerShot::AirAxe:
			return std::make_unique<FBouncingShot>(Kind, Owner, Look, Place, Direction, Delay);
		case BerserkerShot::StraightAxe:
			return std::make_unique<FStraightAxe>(Kind, Owner, Look, Place, Direction, Delay);
		case BerserkerShot::ArchedAxe:
			return std::make_unique<FArchedAxe>(Kind, Owner, Look, Place, Direction, Delay);
		case BugbearShot::DrainCircle:
			return std::make_unique<FDrainCircle>(Kind, Owner, Look, Place, Direction, Delay);
		case BugbearShot::DrainBullet:
		case WraithShot::SoulBullet:
			return std::make_unique<FHomingShot>(Kind, Owner, Look, Place, Direction, Delay);
		case WraithShot::FanaticLow:
		case WraithShot::FanaticHigh:
		case WraithShot::FanaticLevel:
		case WraithShot::FanaticFar:
		case WraithShot::FanaticNear:
			return std::make_unique<FFanatic>(Kind, Owner, Look, Place, Direction, Delay);
		case WraithShot::Insect:
			return std::make_unique<FWraithInsect>(Kind, Owner, Look, Place, Direction, Delay);
		case WraithShot::InsectWall:
			return std::make_unique<FInsectWall>(Kind, Owner, Look, Place, Direction, Delay);
		case LeventhanShot::Fireball:
			return std::make_unique<FLeventhanFireball>(Kind, Owner, Look, Place, Direction, Delay);
		case LeventhanShot::Laser:
		case LeventhanShot::LongLaser:
			return std::make_unique<FLeventhanLaser>(Kind, Owner, Look, Place, Direction, Delay);
		case LeventhanShot::LaserPiece:
		case LeventhanShot::LaserHead:
		case LeventhanShot::LongLaserPiece:
		case LeventhanShot::LongLaserHead:
			return std::make_unique<FLeventhanLaserPiece>(Kind, Owner, Look, Place, Direction, Delay);
		case LeventhanShot::Egg:
			return std::make_unique<FLeventhanEgg>(Kind, Owner, Look, Place, Direction, Delay);
		case CauldronShot::Beam:
			return std::make_unique<FCauldronBeam>(Kind, Owner, Look, Place, Direction, Delay);
		case CauldronDroneShot::Missile:
			return std::make_unique<FCauldronMissile>(Kind, Owner, Look, Place, Direction, Delay);
		case GalonShot::Wraith:
			return std::make_unique<FGalonWraith>(Kind, Owner, Look, Place, Direction, Delay);
		case GalonShot::SacrificeFirst:
		case GalonShot::SacrificeSecond:
			return std::make_unique<FGalonSacrifice>(Kind, Owner, Look, Place, Direction, Delay);
		case BeastShot::Fireball:
			return std::make_unique<FBeastFireball>(Kind, Owner, Look, Place, Direction, Delay);
		case BeastShot::RingOfFire:
			return std::make_unique<FBeastFireRing>(Kind, Owner, Look, Place, Direction, Delay);
		case BeastShot::IceBlock:
			return std::make_unique<FBeastIceBlock>(Kind, Owner, Look, Place, Direction, Delay);
		case BeastShot::IceShardBack:
		case BeastShot::IceShardOn:
			return std::make_unique<FBeastIceShard>(Kind, Owner, Look, Place, Direction, Delay);
		case BeastShot::BlowIce:
			return std::make_unique<FBeastIceFloor>(Kind, Owner, Look, Place, Direction, Delay);
		case BeastShot::BlowMist:
			return std::make_unique<FBeastMist>(Kind, Owner, Look, Place, Direction, Delay);
		case LastDragonShot::GroundBolt:
			return std::make_unique<FLastDragonBolt>(Kind, Owner, Look, Place, Direction, Delay);
		case LastDragonShot::Bullet:
			return std::make_unique<FLastDragonBullet>(Kind, Owner, Look, Place, Direction, Delay);
		case OnyxShot::Bullet:
			return std::make_unique<FOnyxBullet>(Kind, Owner, Look, Place, Direction, Delay);
		case OnyxShot::Seed:
			return std::make_unique<FOnyxSeed>(Kind, Owner, Look, Place, Direction, Delay);
		case OnyxShot::Wall:
			return std::make_unique<FOnyxWall>(Kind, Owner, Look, Place, Direction, Delay);
		case OnyxShot::FirstFist:
		case OnyxShot::SecondFist:
			return std::make_unique<FOnyxFist>(Kind, Owner, Look, Place, Direction, Delay);
		case ElfCasterShot::HealingLight:
			return std::make_unique<FHealingLight>(Kind, Owner, Look, Place, Direction, Delay);
		case TrollShot::RollingSnowball:
			return std::make_unique<FRollingSnowball>(Kind, Owner, Look, Place, Direction, Delay);
		case DwarfShot::Bomb:
		case DwarfShot::StruckBomb:
			return std::make_unique<FDwarfBomb>(Kind, Owner, Look, Place, Direction, Delay);
		case DwarfShot::Mine:
			return std::make_unique<FDwarfMine>(Kind, Owner, Look, Place, Direction, Delay);
		case GeistLadyShot::SoulBullet:
		case GeistLadyShot::Heart:
		case WizardEyeShot::Beam:
			return std::make_unique<FHomingShot>(Kind, Owner, Look, Place, Direction, Delay);
		case WizardEyeShot::BeholderBeam:
			// A plain shot (its dressing's homing unread), unless the option makes it the wizard eye's homing one.
			if (Owner.CombatSettings().Balance.BeholderBeam == EBeholderBeam::Homing)
			{
				return std::make_unique<FHomingShot>(Kind, Owner, Look, Place, Direction, Delay);
			}
			return std::make_unique<FRefinedShot>(Kind, Owner, Look, Place, Direction, Delay);
		case MageShot::Sword:
			return std::make_unique<FMageSword>(Kind, Owner, Look, Place, Direction, Delay);
		case SkulldyShot::Spark:
			return std::make_unique<FSkulldySpark>(Kind, Owner, Look, Place, Direction, Delay);
		case SkulldyShot::Wall:
			return std::make_unique<FSkulldyWall>(Kind, Owner, Look, Place, Direction, Delay);
		case AlrauneShot::MandragoraSeed:
			return std::make_unique<FMandragoraSeed>(Kind, Owner, Look, Place, Direction, Delay);
		case AlrauneShot::Heart:
		case AlrauneShot::CharmingHeart:
			return std::make_unique<FHomingShot>(Kind, Owner, Look, Place, Direction, Delay);
		case MercedesEnemyShot::Burst:
			return std::make_unique<FMercedesBurst>(Kind, Owner, Look, Place, Direction, Delay);
		case BelialShot::DustBall:
		case BelialShot::StruckBall:
			return std::make_unique<FBelialDustBall>(Kind, Owner, Look, Place, Direction, Delay);
		case BelialShot::Dust:
		case BelialShot::StruckDust:
			return std::make_unique<FBelialDust>(Kind, Owner, Look, Place, Direction, Delay);
		case WagnerShot::FireRain:
			return std::make_unique<FWagnerFireRain>(Kind, Owner, Look, Place, Direction, Delay);
		case WagnerShot::Tornado:
			return std::make_unique<FWagnerTornado>(Kind, Owner, Look, Place, Direction, Delay);
		case WagnerShot::Fireball:
			return std::make_unique<FWagnerFireball>(Kind, Owner, Look, Place, Direction, Delay);
		case OdetteShot::Scythe:
			return std::make_unique<FOdetteScythe>(Kind, Owner, Look, Place, Direction, Delay);
		case OdetteShot::ShadowMoon:
			return std::make_unique<FOdetteShadowMoon>(Kind, Owner, Look, Place, Direction, Delay);
		case OdetteShot::SummonBullet:
			return std::make_unique<FOdetteSummonBullet>(Kind, Owner, Look, Place, Direction, Delay);
		case OdetteShot::SummonCircle:
			return std::make_unique<FOdetteSummonCircle>(Kind, Owner, Look, Place, Direction, Delay);
		case OdetteShot::SoulBullet:
		case OdinShot::SoulBullet:
			return std::make_unique<FHomingShot>(Kind, Owner, Look, Place, Direction, Delay);
		case OdinShot::Beam:
			return std::make_unique<FOdinBeam>(Kind, Owner, Look, Place, Direction, Delay);
		case OdinShot::Ball:
		case OdinShot::StruckBall:
			return std::make_unique<FOdinBall>(Kind, Owner, Look, Place, Direction, Delay);
		case OdetteShot::SoulHand:
		case OdetteShot::PoisonHand:
		case OdetteShot::BurstHand:
			return std::make_unique<FOdetteBoneHand>(Kind, Owner, Look, Place, Direction, Delay);
		case MercedesEnemyShot::Hunter:
		case MercedesEnemyShot::BigHunter:
			return std::make_unique<FHomingShot>(Kind, Owner, Look, Place, Direction, Delay);
		case MercedesEnemyShot::StreamFlame:
			return std::make_unique<FMercedesFlame>(Kind, Owner, Look, Place, Direction, Delay);
		case MercedesEnemyShot::Grenade:
		case MercedesEnemyShot::BigGrenade:
			return std::make_unique<FMercedesGrenade>(Kind, Owner, Look, Place, Direction, Delay);
		case VulcanShot::Bolt:
		case VulcanShot::ArchedBolt:
			return std::make_unique<FVulcanBolt>(Kind, Owner, Look, Place, Direction, Delay);
		case BattleshipShot::Flame:
			return std::make_unique<FBattleshipFlame>(Kind, Owner, Look, Place, Direction, Delay);
		case BattleshipShot::Bomb:
		case BattleshipShot::StruckBomb:
			return std::make_unique<FBattleshipBomb>(Kind, Owner, Look, Place, Direction, Delay);
		case BattleshipShot::Missile:
			return std::make_unique<FBattleshipMissile>(Kind, Owner, Look, Place, Direction, Delay);
		case PhoenixRiderShot::Volcano:
			return std::make_unique<FPhoenixVolcano>(Kind, Owner, Look, Place, Direction, Delay);
		case PhoenixRiderShot::BounceOut:
			return std::make_unique<FPhoenixBounceOut>(Kind, Owner, Look, Place, Direction, Delay);
		case StageDeviceShot::FirstLava:
		case StageDeviceShot::Lava:
		case StageDeviceShot::LateLava:
			return std::make_unique<FStageLava>(Kind, Owner, Look, Place, Direction, Delay);
		case PhoenixRiderShot::Lava:
			return std::make_unique<FPhoenixLava>(Kind, Owner, Look, Place, Direction, Delay);
		case PhoenixRiderShot::Bolt:
			return std::make_unique<FHomingShot>(Kind, Owner, Look, Place, Direction, Delay);
		case BoltergeistShot::CreepsSeed:
			return std::make_unique<FCreepsSeed>(Kind, Owner, Look, Place, Direction, Delay);
		case BoltergeistShot::Sickle:
		case BrigandShot::Hammer:
		case BrigandShot::Shield:
			return std::make_unique<FBouncingShot>(Kind, Owner, Look, Place, Direction, Delay);
		case BoltergeistShot::Fireball:
			return std::make_unique<FDragonFire>(Kind, Owner, Look, Place, Direction, Delay);
		case BoltergeistShot::Spear:
			return std::make_unique<FFallingSpear>(Kind, Owner, Look, Place, Direction, Delay);
		case MyconidShot::Spit:
			return std::make_unique<FMyconidSpit>(Kind, Owner, Look, Place, Direction, Delay);
		case MyconidShot::Mushroom:
			return std::make_unique<FMyconidMushroom>(Kind, Owner, Look, Place, Direction, Delay);
		case MyconidShot::Heart:
		case MyconidShot::ManHeart:
			return std::make_unique<FHomingShot>(Kind, Owner, Look, Place, Direction, Delay);
		default:
			return std::make_unique<FRefinedShot>(Kind, Owner, Look, Place, Direction, Delay);
		}
	}
}
