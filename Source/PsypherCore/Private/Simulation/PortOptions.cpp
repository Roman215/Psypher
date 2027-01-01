#include "Simulation/PortOptions.h"

#include "Simulation/Objects/RefinedObjects.h"

#include <array>

namespace Psypher
{
	int32 MostTogether(EItemStacks Stacks)
	{
		constexpr std::array<int32, static_cast<std::size_t>(EItemStacks::Count)> Together{1, 9, 99};
		return Together[static_cast<std::size_t>(Stacks)];
	}

	void FCombatSettings::TakePortOptions()
	{
		const FPortOptions& Port = Options.Port;
		const auto Choose = [&Port](auto& Setting, auto Which, auto Mended, auto AsItWas)
		{
			Setting = Port.Mends(Which) ? Mended : AsItWas;
		};
		Choose(GuaranteedDrops, EPortFix::SureDrops, EGuaranteedDrops::AlwaysPay, EGuaranteedDrops::OriginalOdds);
		Choose(CasterHealing, EPortFix::ElfHealing, ECasterHealing::MostHurtFirstOnHard, ECasterHealing::Original);
		Choose(ChargeTarget, EPortFix::RunningCharge, EChargeTarget::NearestOfBestStanding, EChargeTarget::Original);
		Choose(BerserkVoid, EPortFix::BerserkVoid, EBerserkVoid::Stronger, EBerserkVoid::Original);
		Choose(FlameRoad, EPortFix::FlameRoad, EFlameRoad::Larger, EFlameRoad::Original);
		Choose(HomingChains, EPortFix::HomingChains, EHomingChains::AsAimed, EHomingChains::Original);
		Choose(AccessoryRise, EPortFix::AccessoryRise, EAccessoryRise::Recount, EAccessoryRise::Original);
		Choose(ShotLuck, EPortFix::ShotLuck, EShotLuck::Full, EShotLuck::Original);
		Choose(WarriorBarehand, EPortFix::WarriorBarehand, EWarriorBarehand::Afresh, EWarriorBarehand::Original);
		Choose(SalamanderLimit, EPortFix::SalamanderLimit, ESalamanderLimit::Limit, ESalamanderLimit::Original);
		Choose(MealBlessing, EPortFix::MealBlessing, EMealBlessing::Waits, EMealBlessing::Original);
		Choose(MarchTime, EPortFix::MarchTime, EMarchTime::ByLevel, EMarchTime::Original);
		Choose(LeftThings, EPortFix::LeftThings, ELeftThings::All, ELeftThings::Original);
		Choose(RetrySparks, EPortFix::RetrySparks, ERetrySparks::AsTheyWere, ERetrySparks::Original);
		Choose(BalorBallLayer, EPortFix::BalorBall, EBalorBallLayer::SeeThrough, EBalorBallLayer::Original);

		Choose(Balance.UnlimitedAmmo, EPortBalance::UnlimitedAmmo, EUnlimitedAmmo::AnyPower, EUnlimitedAmmo::Original);
		Choose(Balance.VelvetAirPillars, EPortBalance::VelvetAirPillars, EVelvetAirPillars::AsMeant, EVelvetAirPillars::Original);
		Choose(Balance.CurseLeftover, EPortBalance::CurseLeftover, ECurseLeftover::CuresOnly, ECurseLeftover::Original);
		Choose(Balance.FruitTime, EPortBalance::FruitTime, EFruitTime::HardOnHardest, EFruitTime::Original);
		Choose(Balance.OdetteSummons, EPortBalance::OdetteSummons, EOdetteSummons::CreaturesOnly, EOdetteSummons::Original);
		Choose(Balance.BeholderBeam, EPortBalance::BeholderBeam, EBeholderBeam::Homing, EBeholderBeam::Straight);
		Choose(Balance.SorsalSwords, EPortBalance::SorsalSwords, ESorsalSwords::Seeking, ESorsalSwords::Circling);
		Choose(Balance.DrunkDash, EPortBalance::DrunkDash, EDrunkDash::Limited, EDrunkDash::Original);
		Choose(Balance.OswaldFireWave, EPortBalance::OswaldFireWave, EOswaldFireWave::Waits, EOswaldFireWave::Original);
		Choose(Balance.DropBonuses, EPortBalance::DropBonuses, EDropBonuses::EveryRow, EDropBonuses::Original);
		Balance.ItemsTogether = MostTogether(Port.ItemStacks);
	}
}
