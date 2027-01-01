#include "Simulation/Enemies/EnemyFactory.h"

#include "Simulation/Enemies/Alraune.h"
#include "Simulation/Enemies/AxeKnight.h"
#include "Simulation/Enemies/Battleship.h"
#include "Simulation/Enemies/Beehive.h"
#include "Simulation/Enemies/Boltergeist.h"
#include "Simulation/Enemies/Brigand.h"
#include "Simulation/Enemies/Berserker.h"
#include "Simulation/Enemies/Bugbear.h"
#include "Simulation/Enemies/Creeps.h"
#include "Simulation/Enemies/Elemental.h"
#include "Simulation/Enemies/ElfCaster.h"
#include "Simulation/Enemies/ElfHunter.h"
#include "Simulation/Enemies/ElfKnight.h"
#include "Simulation/Enemies/Frog.h"
#include "Simulation/Enemies/Galon.h"
#include "Simulation/Enemies/FrostGiant.h"
#include "Simulation/Enemies/Gargoyle.h"
#include "Simulation/Enemies/Geist.h"
#include "Simulation/Enemies/Ghoul.h"
#include "Simulation/Enemies/GeistLady.h"
#include "Simulation/Enemies/Goblin.h"
#include "Simulation/Enemies/Grizzly.h"
#include "Simulation/Enemies/GyroDwarf.h"
#include "Simulation/Enemies/Haunt.h"
#include "Simulation/Enemies/Mage.h"
#include "Simulation/Enemies/Myconid.h"
#include "Simulation/Enemies/Odette.h"
#include "Simulation/Enemies/Odin.h"
#include "Simulation/Enemies/Onyx.h"
#include "Simulation/Enemies/KingOoze.h"
#include "Simulation/Enemies/LastDragon.h"
#include "Simulation/Enemies/Leventhan.h"
#include "Simulation/Enemies/Manticore.h"
#include "Simulation/Enemies/Ooze.h"
#include "Simulation/Enemies/Salamander.h"
#include "Simulation/Enemies/SixEyedBeast.h"
#include "Simulation/Enemies/Skulldy.h"
#include "Simulation/Enemies/StageDevice.h"
#include "Simulation/Enemies/SteelArmor.h"
#include "Simulation/Enemies/UnicornKnight.h"
#include "Simulation/Enemies/Dwarf.h"
#include "Simulation/Enemies/Troll.h"
#include "Simulation/Enemies/TrollKid.h"
#include "Simulation/Enemies/Valkyrie.h"
#include "Simulation/Enemies/ValkyrieCarrier.h"
#include "Simulation/Enemies/VelvetEnemy.h"
#include "Simulation/Enemies/MercedesEnemy.h"
#include "Simulation/Enemies/OswaldEnemy.h"
#include "Simulation/Enemies/Belial.h"
#include "Simulation/Enemies/Wagner.h"
#include "Simulation/Enemies/PhoenixRider.h"
#include "Simulation/Enemies/Vulcan.h"
#include "Simulation/Enemies/Volcano.h"
#include "Simulation/Enemies/Warrior.h"
#include "Simulation/Enemies/Cauldron.h"
#include "Simulation/Enemies/CauldronDrone.h"
#include "Simulation/Enemies/WizardEye.h"
#include "Simulation/Enemies/Wraith.h"
#include "Simulation/Enemies/Penitent.h"
#include "Simulation/Enemies/Griffon.h"

namespace Psypher
{
	std::unique_ptr<FRefinedEnemy> MakeRefinedEnemy(int32 Type, int32 Variant, const FSpriteAnimationSet& Body,
		const FRefinedParameters& Parameters, Simulation::FMersenneTwister& Random)
	{
		switch (Type)
		{
		case FElfKnight::Type:
			return std::make_unique<FElfKnight>(Body, Parameters, Random, Variant);
		case FElfHunter::Type:
			return std::make_unique<FElfHunter>(Body, Parameters, Random, Variant);
		case FElfCaster::Type:
			return std::make_unique<FElfCaster>(Body, Parameters, Random, Variant);
		case FElemental::Type:
			return std::make_unique<FElemental>(Body, Parameters, Random, Variant);
		case FFlownElemental::Type:
			return Variant == 0 || Variant == 1 ? std::make_unique<FFlownElemental>(Body, Parameters, Random, Variant) : nullptr;
		case FGoblin::Type:
			return Variant == 0 || Variant == FGoblin::Red ? std::make_unique<FGoblin>(Body, Parameters, Random, Variant) : nullptr;
		case FWarrior::Type:
			return Variant == 0 ? std::make_unique<FWarrior>(Body, Parameters, Random, Variant) : nullptr;
		case FFlownWarrior::Type:
			return Variant == 0 ? std::make_unique<FFlownWarrior>(Body, Parameters, Random) : nullptr;
		case FArrangedSalamander::Type:
			return Variant == 0 || Variant == FSalamander::Larger
				? std::make_unique<FArrangedSalamander>(Body, Parameters, Random, Variant) : nullptr;
		case FSalamander::Type:
			return Variant == 0 || Variant == FSalamander::Larger
				? std::make_unique<FSalamander>(Body, Parameters, Random, Variant) : nullptr;
		case FBeehive::Type:
			return Variant == 0 ? std::make_unique<FBeehive>(Body, Parameters, Random, Variant) : nullptr;
		case FBee::Type:
			return Variant == 0 ? std::make_unique<FBee>(Body, Parameters, Random, Variant) : nullptr;
		case FGeist::Type:
			return Variant == 0 ? std::make_unique<FGeist>(Body, Parameters, Random, Variant) : nullptr;
		case FGeistLady::Type:
			return Variant == 0 ? std::make_unique<FGeistLady>(Body, Parameters, Random, Variant) : nullptr;
		case FHaunt::Type:
			return Variant == 0 ? std::make_unique<FHaunt>(Body, Parameters, Random, Variant) : nullptr;
		case FGrizzly::Type:
			return Variant == 0 || Variant == FGrizzly::WaveRaising
				? std::make_unique<FGrizzly>(Body, Parameters, Random, Variant) : nullptr;
		case FTroll::Type:
			return Variant == 0 ? std::make_unique<FTroll>(Body, Parameters, Random, Variant) : nullptr;
		case FDwarf::Type:
			return 0 <= Variant && Variant <= 2 ? std::make_unique<FDwarf>(Body, Parameters, Random, Variant) : nullptr;
		case FBattleship::Type:
			switch (Variant)
			{
			case 0:
				return std::make_unique<FBattleship>(Body, Parameters, Random, Variant);
			case FBattleshipCaptain::ShipVariant:
				return std::make_unique<FBattleshipCaptain>(Body, Parameters, Random, Variant);
			case FBattleshipFlamethrower::ShipVariant:
				return std::make_unique<FBattleshipFlamethrower>(Body, Parameters, Random, Variant, Type);
			default:
				return nullptr;
			}
		case FBattleship::FlownType:
			switch (Variant)
			{
			case 0:
				return std::make_unique<FBattleship>(Body, Parameters, Random, Variant, Type);
			case FBattleshipFlamethrower::FlownVariant:
				return std::make_unique<FBattleshipFlamethrower>(Body, Parameters, Random, Variant, Type);
			default:
				return nullptr;
			}
		case FKingOoze::Type:
			return 0 <= Variant && Variant <= 2 ? std::make_unique<FKingOoze>(Body, Parameters, Random, Variant) : nullptr;
		case FBoltergeist::Type:
			return Variant == 0 ? std::make_unique<FBoltergeist>(Body, Parameters, Random, Variant) : nullptr;
		case FBoltergeistRing::Type:
			// Its variant 7, a geist's body, is made by nothing.
			return 0 <= Variant && Variant <= FBoltergeistRing::Spear
				? std::make_unique<FBoltergeistRing>(Body, Parameters, Random, Variant) : nullptr;
		case FMyconid::Type:
			return 0 <= Variant && Variant <= FMyconid::Giant
				? std::make_unique<FMyconid>(Body, Parameters, Random, Variant) : nullptr;
		case FMercedesEnemy::Type:
			return Variant == 0 ? std::make_unique<FMercedesEnemy>(Body, Parameters, Random) : nullptr;
		case FOswaldEnemy::Type:
			return Variant == 0 ? std::make_unique<FOswaldEnemy>(Body, Parameters, Random) : nullptr;
		case FBelial::Type:
			return std::make_unique<FBelial>(Body, Parameters, Random, Variant);
		case FWagner::Type:
			return std::make_unique<FWagner>(Body, Parameters, Random, Variant);
		case FSkulldy::Type:
		case FSkulldy::ValdoType:
			return Variant == 0 ? std::make_unique<FSkulldy>(Body, Parameters, Random, Type) : nullptr;
		case FStageDevice::Type:
			return Variant == 0 ? std::make_unique<FStageDevice>(Body, Parameters, Random) : nullptr;
		case FVelvetEnemy::Type:
			return Variant == 0 ? std::make_unique<FVelvetEnemy>(Body, Parameters, Random) : nullptr;
		case FGyroDwarf::Type:
			return Variant == 0 ? std::make_unique<FGyroDwarf>(Body, Parameters, Random, Variant) : nullptr;
		case FFlownGyroDwarf::Type:
			return 0 <= Variant && Variant <= FFlownGyroDwarf::BomberVariant
				? std::make_unique<FFlownGyroDwarf>(Body, Parameters, Random, Variant) : nullptr;
		case FFrog::Type:
			return 0 <= Variant && Variant <= 2 ? std::make_unique<FFrog>(Body, Parameters, Random, Variant) : nullptr;
		case FCreeps::Type:
			return Variant == 0 || Variant == 1 ? std::make_unique<FCreeps>(Body, Parameters, Random, Variant) : nullptr;
		case FGriffon::Type:
			return Variant == 0 ? std::make_unique<FGriffon>(Body, Parameters, Random, Variant) : nullptr;
		case FLeventhan::Type:
			return Variant == 0 ? std::make_unique<FLeventhan>(Body, Parameters, Random, Variant) : nullptr;
		case FLastDragon::Type:
			return Variant == 0 ? std::make_unique<FLastDragon>(Body, Parameters, Random, Variant) : nullptr;
		case FCauldronPart::Type:
			switch (Variant)
			{
			case FCauldronPart::BodyVariant: return std::make_unique<FCauldron>(Body, Parameters, Random, Variant);
			case FCauldronPart::TentacleVariant: return std::make_unique<FCauldronTentacle>(Body, Parameters, Random, Variant);
			case FCauldronPart::EngineVariant: return std::make_unique<FCauldronEngine>(Body, Parameters, Random, Variant);
			case FCauldronPart::ArmVariant: return std::make_unique<FCauldronArm>(Body, Parameters, Random, Variant);
			case FCauldronPart::EyeVariant: return std::make_unique<FCauldronEye>(Body, Parameters, Random, Variant);
			case FCauldronPart::SunkenVariant: return std::make_unique<FSunkenTentacle>(Body, Parameters, Random, Variant);
			case FCauldronPart::DeadEyeVariant: return std::make_unique<FCauldronDeadEye>(Body, Parameters, Random, Variant);
			default: return nullptr;
			}
		case FCauldronDrone::Type:
			return std::make_unique<FCauldronDrone>(Body, Parameters, Random, Variant);
		case FBeastPart::Type:
			switch (Variant)
			{
			case FBeastPart::StoryVariant:
			case FBeastPart::LastVariant:
				return std::make_unique<FSixEyedBeast>(Body, Parameters, Random, Variant);
			case FBeastPart::StoryHeadVariant:
			case FBeastPart::FireHeadVariant:
			case FBeastPart::IceHeadVariant:
			case FBeastPart::PoisonHeadVariant:
				return std::make_unique<FBeastHead>(Body, Parameters, Random, Variant);
			case FBeastPart::SpikeVariant:
				return std::make_unique<FBeastSpike>(Body, Parameters, Random, Variant);
			default:
				return FBeastPart::PillarFootVariant <= Variant && Variant <= FBeastPart::PillarTopVariant
					? std::make_unique<FBeastIcePillar>(Body, Parameters, Random, Variant) : nullptr;
			}
		case FGalonPart::Type:
			switch (Variant)
			{
			case FGalonPart::BodyVariant:
				return std::make_unique<FGalon>(Body, Parameters, Random, Variant);
			case FGalonPart::HeadVariant:
				return std::make_unique<FGalonHead>(Body, Parameters, Random, Variant);
			case FGalonPart::ChainVariant:
			case FGalonPart::FirstScrewVariant:
			case FGalonPart::SecondScrewVariant:
				return std::make_unique<FGalonChain>(Body, Parameters, Random, Variant);
			case FGalonPart::WallVariant:
				return std::make_unique<FGalonWall>(Body, Parameters, Random, Variant);
			default:
				return FGalonPart::SmallDrillVariant <= Variant && Variant <= FGalonPart::LargeDrillVariant
					? std::make_unique<FGalonDrill>(Body, Parameters, Random, Variant) : nullptr;
			}
		case FOnyx::Type:
			return Variant == 0 ? std::make_unique<FOnyx>(Body, Parameters, Random, Variant) : nullptr;
		case FGargoyle::Type:
			return Variant == 0 ? std::make_unique<FGargoyle>(Body, Parameters, Random, Variant) : nullptr;
		case FAxeKnight::Type:
			return Variant == 0 ? std::make_unique<FAxeKnight>(Body, Parameters, Random, Variant) : nullptr;
		case FBugbear::Type:
			return Variant == 0 ? std::make_unique<FBugbear>(Body, Parameters, Random, Variant) : nullptr;
		case FBerserker::Type:
			return Variant == 0 ? std::make_unique<FBerserker>(Body, Parameters, Random, Variant) : nullptr;
		case FBrigand::Type:
			return Variant == 0 ? std::make_unique<FBrigand>(Body, Parameters, Random, Variant) : nullptr;
		case FOdette::Type:
			return Variant == 0 ? std::make_unique<FOdette>(Body, Parameters, Random, Variant) : nullptr;
		case FOdin::Type:
			return Variant == 0 || Variant == 1 ? std::make_unique<FOdin>(Body, Parameters, Random, Variant) : nullptr;
		case FWraith::Type:
			return static_cast<uint32>(Variant) < 3u ? std::make_unique<FWraith>(Body, Parameters, Random, Variant) : nullptr;
		case FAlraune::Type:
			return Variant == 0 ? std::make_unique<FAlraune>(Body, Parameters, Random, Variant) : nullptr;
		case FAlrauneChild::Type:
			return Variant == 0 ? std::make_unique<FAlrauneChild>(Body, Parameters, Random, Variant) : nullptr;
		case FAlrauneBulb::Type:
			return Variant == 0 ? std::make_unique<FAlrauneBulb>(Body, Parameters, Random, Variant) : nullptr;
		case FAlrauneMandragora::Type:
			return Variant == 0 ? std::make_unique<FAlrauneMandragora>(Body, Parameters, Random, Variant) : nullptr;
		case FManticore::Type:
			return Variant == 0 ? std::make_unique<FManticore>(Body, Parameters, Random, Variant) : nullptr;
		case FVulcan::Type:
			return Variant == 0 ? std::make_unique<FVulcan>(Body, Parameters, Random, Variant) : nullptr;
		case FFlownVulcan::Type:
			return Variant == 0 || Variant == 1 ? std::make_unique<FFlownVulcan>(Body, Parameters, Random, Variant) : nullptr;
		case FPhoenixRider::Type:
			return Variant == 0 ? std::make_unique<FPhoenixRider>(Body, Parameters, Random, Variant) : nullptr;
		case FFrostGiant::Type:
			// Its variant 1, a part of the stage it would carry, is made by nothing.
			if (Variant == FFrostGiant::CageVariant)
			{
				return std::make_unique<FFrostGiantCage>(Body, Parameters, Random, Variant);
			}
			return Variant == 0 ? std::make_unique<FFrostGiant>(Body, Parameters, Random, Variant) : nullptr;
		case FUnicornKnight::Type:
			return Variant == 0 || Variant == FUnicornKnight::Tutorial
				? std::make_unique<FUnicornKnight>(Body, Parameters, Random, Variant) : nullptr;
		case FOoze::Type:
			return 0 <= Variant && Variant <= 2 ? std::make_unique<FOoze>(Body, Parameters, Random, Variant) : nullptr;
		case FPenitent::Type:
			return 0 <= Variant && Variant <= 1
				? std::make_unique<FPenitent>(Body, Parameters, Random, Type, Variant) : nullptr;
		case FPenitent::OtherType:
			return Variant == 0 ? std::make_unique<FPenitent>(Body, Parameters, Random, Type, Variant) : nullptr;
		case FVolcano::Type:
			return Variant == 0 ? std::make_unique<FVolcano>(Body, Parameters, Random, Variant) : nullptr;
		case FMage::Type:
			return 0 <= Variant && Variant <= 1 ? std::make_unique<FMage>(Body, Parameters, Random, Variant) : nullptr;
		case FWizardEye::Type:
			return 0 <= Variant && Variant <= 1 ? std::make_unique<FWizardEye>(Body, Parameters, Random, Variant) : nullptr;
		case FGhoul::DogType:
			return Variant == 0 || Variant == 1
				? std::make_unique<FGhoulDog>(Body, Parameters, Random, Variant) : nullptr;
		case FGhoul::FishType:
			return Variant == 0 || Variant == 1
				? std::make_unique<FGhoulFish>(Body, Parameters, Random, Variant) : nullptr;
		case FGhoul::BirdType:
			return Variant == 0 || Variant == 1
				? std::make_unique<FGhoulBird>(Body, Parameters, Random, Variant) : nullptr;
		case FSteelArmor::Type:
			return 0 <= Variant && Variant <= 2
				? std::make_unique<FSteelArmor>(Body, Parameters, Random, Variant) : nullptr;
		case FTrollKid::Type:
			return Variant == 0 ? std::make_unique<FTrollKid>(Body, Parameters, Random, Variant) : nullptr;
		case FValkyrie::Type:
			// Variants 2 and 3, larger classes of their own, carry the brigand's pot and shields.
			if (Variant == FValkyrieCarrier::PotVariant || Variant == FValkyrieCarrier::ShieldVariant)
			{
				return std::make_unique<FValkyrieCarrier>(Body, Parameters, Random, Variant);
			}
			return Variant == 0 || Variant == FValkyrie::Leader
				? std::make_unique<FValkyrie>(Body, Parameters, Random, Variant) : nullptr;
		case FFlownValkyrie::Type:
			return Variant == 0 || Variant == FValkyrie::Leader
				? std::make_unique<FFlownValkyrie>(Body, Parameters, Random, Variant) : nullptr;
		default:
			return nullptr;
		}
	}

	std::vector<std::pair<int32, int32>> SummonedCharacters(int32 Type)
	{
		if (Type == FElfCaster::Type)
		{
			return {{FElfCaster::ElementalType, FElfCaster::ElementalVariant}};
		}
		if (Type == FBugbear::Type)
		{
			// The elementals it calls up.
			return {{FElemental::Type, 2}};
		}
		if (Type == FAlraune::Type)
		{
			// The grizzlies it calls in, the mandragoras it sows, the bulbs they turn into and the children those grow into.
			return {{FGrizzly::Type, 0}, {FAlrauneMandragora::Type, 0}, {FAlrauneBulb::Type, 0}, {FAlrauneChild::Type, 0}};
		}
		if (Type == FBattleship::Type)
		{
			// Its crew, the dwarves and gyro dwarves it sends out, its berserker and warriors, and what they call in.
			std::vector<std::pair<int32, int32>> Summoned = {{FBattleship::Type, FBattleshipCaptain::ShipVariant},
				{FBattleship::Type, FBattleshipFlamethrower::ShipVariant}, {FDwarf::Type, FBattleship::DwarfVariant},
				{FGyroDwarf::Type, 0}, {FBerserker::Type, 0}, {FWarrior::Type, 0}};
			for (const std::pair<int32, int32>& Further : SummonedCharacters(FBerserker::Type))
			{
				Summoned.push_back(Further);
			}
			return Summoned;
		}
		if (Type == FBattleship::FlownType)
		{
			// Its captain, its flamethrower and the gunner who falls out of it.
			return {{FBattleship::Type, FBattleshipCaptain::ShipVariant},
				{FBattleship::FlownType, FBattleshipFlamethrower::FlownVariant}, {FDwarf::Type, FBattleship::DwarfVariant}};
		}
		if (Type == FKingOoze::Type)
		{
			// The oozes it splashes out, and the others it divides into.
			return {{FOoze::Type, FKingOoze::SplashedOoze}, {FKingOoze::Type, 1}, {FKingOoze::Type, 2}};
		}
		if (Type == FCauldronPart::Type)
		{
			// What it is made of, its drones and the wizard eyes it calls.
			std::vector<std::pair<int32, int32>> Summoned;
			for (int32 Part = FCauldronPart::TentacleVariant; Part <= FCauldronPart::DeadEyeVariant; ++Part)
			{
				Summoned.emplace_back(FCauldronPart::Type, Part);
			}
			Summoned.insert(Summoned.end(), {{FCauldronDrone::Type, 0}, {FWizardEye::Type, 0}});
			return Summoned;
		}
		if (Type == FBeastPart::Type)
		{
			// Its heads, their pillars and its spikes.
			std::vector<std::pair<int32, int32>> Summoned;
			for (int32 Part = FBeastPart::StoryHeadVariant; Part <= FBeastPart::SpikeVariant; ++Part)
			{
				Summoned.emplace_back(FBeastPart::Type, Part);
			}
			return Summoned;
		}
		if (Type == FGalonPart::Type)
		{
			// Its heads, its necks' ends, its walls, and the dead it calls.
			std::vector<std::pair<int32, int32>> Summoned;
			for (int32 Part = FGalonPart::HeadVariant; Part <= FGalonPart::WallVariant; ++Part)
			{
				Summoned.emplace_back(FGalonPart::Type, Part);
			}
			Summoned.insert(Summoned.end(), {{FGhoul::DogType, 0}, {FGhoul::FishType, 0}, {FGhoul::BirdType, 0},
				{FHaunt::Type, 0}});
			return Summoned;
		}
		if (Type == FBoltergeist::Type)
		{
			// Its ring's things, the creeps its seeds grow into, and the ghouls its ring of ghouls flings (their bodies).
			return {{FBoltergeistRing::Type, 0}, {FBoltergeistRing::Type, 1}, {FBoltergeistRing::Type, 2},
				{FBoltergeistRing::Type, FBoltergeistRing::Sickle}, {FBoltergeistRing::Type, FBoltergeistRing::Dragon},
				{FBoltergeistRing::Type, FBoltergeistRing::Candle}, {FBoltergeistRing::Type, FBoltergeistRing::Spear},
				{FCreeps::Type, FBoltergeist::CreepsVariant}, {FGhoul::DogType, 0}, {FGhoul::FishType, 0},
				{FGhoul::BirdType, 0}};
		}
		if (Type == FGyroDwarf::Type || Type == FFlownGyroDwarf::Type)
		{
			// Its pilot (whose body the flown one's bombs share).
			return {{FDwarf::Type, FGyroDwarf::PilotVariant}};
		}
		if (Type == FVulcan::Type)
		{
			// The salamanders it calls in.
			return {{FSalamander::Type, 0}};
		}
		if (Type == FFlownVulcan::Type)
		{
			// The fire elementals it calls in.
			return {{FFlownElemental::Type, 0}};
		}
		if (Type == FPhoenixRider::Type)
		{
			// The fire elementals it summons.
			return {{FElemental::Type, 0}};
		}
		if (Type == FFrostGiant::Type)
		{
			// Its cages, the trolls they hold, and the elementals its breath calls up.
			return {{FFrostGiant::Type, FFrostGiant::CageVariant}, {FTroll::Type, 0},
				{FElemental::Type, FFrostGiant::ElementalVariant}};
		}
		if (Type == FWagner::Type)
		{
			// The fire elementals its breath and its rain call up, its tornadoes' and the larger ones its row makes.
			return {{FElemental::Type, 0}, {FElemental::Type, 2}, {FElemental::Type, 5}};
		}
		if (Type == FWraith::Type)
		{
			// The geists it calls up as a round's boss.
			return {{FGeist::Type, 0}};
		}
		if (Type == FLeventhan::Type)
		{
			// The salamanders its cry calls in.
			return {{FSalamander::Type, FSalamander::Larger}};
		}
		if (Type == FBrigand::Type)
		{
			// Its carriers, and the valkyries they become.
			return {{FValkyrie::Type, FValkyrieCarrier::PotVariant}, {FValkyrie::Type, FValkyrieCarrier::ShieldVariant},
				{FValkyrie::Type, 0}, {FValkyrie::Type, FValkyrie::Leader}};
		}
		if (Type == FOdette::Type)
		{
			// The creeps, geists, haunts, dogs, fish, birds and geist ladies her circles bring in.
			return {{FCreeps::Type, 0}, {FGeist::Type, 0}, {FHaunt::Type, 0}, {FGhoul::DogType, 0}, {FGhoul::FishType, 0},
				{FGhoul::BirdType, 0}, {FGeistLady::Type, 0}};
		}
		if (Type == FOdin::Type)
		{
			// The warriors, dogs, fish, birds and frogs he brings in; the creeps, geists and haunts his magic calls.
			return {{FWarrior::Type, 0}, {FGhoul::DogType, 0}, {FGhoul::FishType, 0}, {FGhoul::BirdType, 0},
				{FFrog::Type, 0}, {FCreeps::Type, 0}, {FCreeps::Type, 1}, {FGeist::Type, 0}, {FHaunt::Type, 0}};
		}
		if (Type == FBerserker::Type)
		{
			// The valkyries and dwarves its drumming calls in.
			return {{FValkyrie::Type, 0}, {FDwarf::Type, 0}};
		}
		if (Type == FUnicornKnight::Type || Type == FOswaldEnemy::Type)
		{
			// The elf soldiers the knight brings as its fellows and Oswald calls to his side, and what their casters
			// summon in turn.
			std::vector<std::pair<int32, int32>> Summoned = {{FElfCaster::Type, 0}, {FElfHunter::Type, 0},
				{FElfKnight::Type, 0}};
			for (const std::pair<int32, int32>& Further : SummonedCharacters(FElfCaster::Type))
			{
				Summoned.push_back(Further);
			}
			return Summoned;
		}
		return {};
	}
}
