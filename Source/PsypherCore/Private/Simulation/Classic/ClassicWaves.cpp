#include "Simulation/Classic/ClassicWaves.h"

#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Simulation
{
	namespace
	{
		constexpr FClassicActor::FColour Unseen{1.0f, 1.0f, 1.0f, 0.0f}, Whole{1.0f, 1.0f, 1.0f, 1.0f};
		constexpr int32 AppearsIn = 0x14;

		const FClassicFoe* AsFoe(FClassicActor& Actor)
		{
			const FClassicCharacter* Fights = Actor.AsCharacter();
			return Fights != nullptr ? Fights->AsFoe() : nullptr;
		}

		std::unique_ptr<FClassicFoe> MakeOne(FClassicWorld& World, const FClassicFlags& Flags, uint16 Kind, int32 Variant)
		{
			std::unique_ptr<FClassicFoe> Made = MakeClassicFoe(World, Flags, Kind, Variant);
			if (Made != nullptr) { Made->ChooseFirst(); }
			return Made;
		}

		FClassicActor::FPoint PlaceToCome(FClassicWorld& World, FClassicFoe::EComes How, bool bLeft)
		{
			using enum FClassicFoe::EComes;
			constexpr float Under = 300.0f, Over = -300.0f, HighOver = -450.0f;
			const float Hers = World.Played->Place[0];
			if (How == WhereSheIs) { return {Hers, 0.0f}; }
			const int32 Beside = ((World.Random.Next() & 0x7F) * 600 >> 7) + (How == FromAbove || How == FromHigher ? 400 : 500);
			const float X = static_cast<float>(bLeft ? -Beside : Beside) + Hers;
			if (How == FromTheSky) { return {X, Over}; }
			return {X, World.Floors.At(World.Within(X)).value_or(0.0f) + (How == FromBelow ? Under : How == FromAbove ? Over : HighOver)};
		}

		/** Those whose parts have the life there is to lose tell of that by them. */
		bool HasLifeOfItsOwn(const FClassicFoe& Foe) { return Foe.Kind() != ClassicFoeKinds::Galon && Foe.Kind() != ClassicFoeKinds::Darkover; }

		void SendKind(FClassicWorld& World, const FClassicFlags& Flags, const FClassicComing& Coming, bool bLeft)
		{
			for (int32 Left = Coming.Count; 0 < Left; --Left)
			{
				std::unique_ptr<FClassicFoe> Made = MakeOne(World, Flags, Coming.Kind, Coming.Variant);
				if (Made == nullptr) { return; }
				FClassicFoe& Foe = *Made;
				World.Add(std::move(Made));
				Foe.SetTint(Unseen, 0);
				Foe.SetTint(Whole, AppearsIn);
				Foe.bBoss = Coming.Rank == FClassicComing::ERank::Boss;
				if (Coming.Rank != FClassicComing::ERank::Common && HasLifeOfItsOwn(Foe) && World.Fight != nullptr) { World.Fight->ShowLifeOf(Foe, std::nullopt); }
				Foe.Place = PlaceToCome(World, Coming.How == FClassicFoe::EComes::ByItsKind ? Foe.ComesBy() : Coming.How, bLeft);
			}
		}
	}

	std::size_t ChooseClassicWave(FClassicWorld& World, int32 Asked, std::size_t Waves)
	{
		if (0 <= Asked || Waves == 0) { return static_cast<std::size_t>(Asked); }
		return (static_cast<uint32>(World.Random.Next()) + World.Frame) % static_cast<uint32>(Waves);
	}

	void SendClassicWave(FClassicWorld& World, const FClassicFlags& Flags, std::span<const FClassicComing> Wave)
	{
		if (World.Played == nullptr) { return; }
		bool bLeft = false;
		for (std::size_t Index = 0; Index < Wave.size(); ++Index)
		{
			// The second kind comes from the other side.
			bLeft = Index == 1 ? !bLeft : (World.Random.Next() & 1) != 0;
			SendKind(World, Flags, Wave[Index], bLeft);
		}
	}

	std::vector<FClassicComing> ClassicPartyBack(FClassicWorld& World, int32 Book)
	{
		std::vector<FClassicComing> Party;
		const auto MayCome = [&World, Book](const ClassicFoeData::FPartyBack& Of) { return Of.Area == World.Area && (Of.Books >> Book & 1) != 0; };
		const auto Parties = std::ranges::count_if(ClassicFoeData::PartiesBack, MayCome);
		if (Parties == 0) { return Party; }
		auto Which = static_cast<int32>(World.Luck.Next() % static_cast<uint32>(Parties));
		const auto* Of = std::ranges::find_if(ClassicFoeData::PartiesBack, [&](const auto& Each) { return MayCome(Each) && Which-- == 0; });
		for (const auto& [Kind, Count, Variant] : Of->Kinds)
		{
			if (Kind != 0) { Party.push_back({.Kind = Kind, .Count = Count, .Variant = Variant}); }
		}
		return Party;
	}

	void SendClassicParty(FClassicWorld& World, const FClassicFlags& Flags, std::span<const FClassicComing> Party)
	{
		if (World.Played == nullptr || Party.empty()) { return; }
		bool bLeft = (World.Random.Next() & 1) != 0;
		for (const FClassicComing& Coming : Party)
		{
			SendKind(World, Flags, Coming, bLeft);
			bLeft = !bLeft;
		}
	}

	int32 ClassicFoesLeft(const FClassicWorld& World)
	{
		// What some foes shoot, throw or leave counts whosever it is; others are no foes to beat.
		constexpr uint16 Always[] = {0x0D, 0x10, 0x12, 0x18, 0x19, 0x26, 0x2B, 0x31, 0x36, 0x3E, 0x40, 0x45, 0x48, 0x4E, 0x52, 0x5A};
		constexpr uint16 Never[] = {0x00, 0x09, 0x22, 0x5D, 0x6E, 0x71, 0x72};
		return static_cast<int32>(std::ranges::count_if(World.Listed(), [&](const auto& Actor)
		{
			const FClassicFoe* Foe = AsFoe(*Actor);
			if (Foe == nullptr || std::ranges::find(Never, Foe->Kind()) != std::end(Never)) { return false; }
			if (std::ranges::find(Always, Foe->Kind()) != std::end(Always)) { return true; }
			return Foe->WhoseSide() == EClassicTeam::Foe && (!Foe->bBoss || !Foe->IsDead());
		}));
	}

	int32 ClassicFoesOf(const FClassicWorld& World, uint16 Kind)
	{
		return static_cast<int32>(std::ranges::count_if(World.Listed(), [Kind](const auto& Actor)
		{
			const FClassicFoe* Foe = AsFoe(*Actor);
			return Foe != nullptr && Foe->Kind() == Kind && (Foe->bBoss ? !Foe->IsDead() : !Foe->bGone);
		}));
	}

	bool ClassicBossLives(const FClassicWorld& World)
	{
		return std::ranges::any_of(World.Listed(), [](const auto& Actor)
		{
			const FClassicFoe* Foe = AsFoe(*Actor);
			return Foe != nullptr && Foe->bBoss && !Foe->IsDead();
		});
	}

	FClassicGenerator::FClassicGenerator(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicSending& InSending)
		: FClassicActor(InWorld), Sending(InSending), Flags(InFlags)
	{
		bBody = false;
		bNoShadow = true;
	}

	void FClassicGenerator::Act()
	{
		std::erase_if(Sent, [](const auto& Each) { return Each.expired(); });
		if (Part() == WaitsBetween && !HasRoom()) { Enter(WaitsBetween); }
		if (!Sending.bOnlyWhenTold && IsDue()) { BeginLot(); }
		if (Part() == Sends && SendsLot()) { Enter(WaitsBetween); }
		if (Sending.All == 0 && (Sending.bGoesWhenDone || Sent.empty())) { bGone = true; }
	}

	bool FClassicGenerator::IsDue() const
	{
		if (Sending.bFirstWaits && !HasRoom()) { return false; }
		return Part() == WaitsAtFirst ? Sending.First <= Steps() : Part() == WaitsBetween && Sending.Between <= (HasRoom() ? Steps() : 0);
	}

	void FClassicGenerator::SendLot()
	{
		Enter(WaitsAtFirst);
		if (!Sending.bFirstWaits || HasRoom()) { BeginLot(); }
	}

	void FClassicGenerator::BeginLot()
	{
		LotNow = std::min(Room(), Sending.Lot);
		if (0 <= Sending.All) { LotNow = std::min(LotNow, Sending.All); }
		LotSent = 0;
		Enter(Sends);
	}

	bool FClassicGenerator::SendsLot()
	{
		if (Begins() && World.Played != nullptr) { About = World.Played->Place; }
		if (Sending.Each < 1)
		{
			while (SendOne()) {}
			return true;
		}
		return Steps() % Sending.Each == 0 && !SendOne();
	}

	FClassicFoe* FClassicGenerator::SendOneNow()
	{
		if (Sending.All == 0 || Room() < 1) { return nullptr; }
		const auto [At, Goes] = Shaped();
		int32 Variant = Sending.Variants[0];
		if (Sending.Variants[1] != 0 && Variant < Sending.Variants[1]) { Variant += World.Random.Next() % (Sending.Variants[1] - Variant + 1); }
		std::unique_ptr<FClassicFoe> Made = MakeOne(World, Flags, Sending.Kind, Variant);
		if (Made == nullptr) { return nullptr; }
		Made->Place = {At[0] * Side + Place[0], At[1] + Place[1]};
		for (std::size_t Axis = 0; Axis < Sending.Strewn.size(); ++Axis)
		{
			const int32 Most = Sending.Strewn[Axis];
			if (Most != 0) { Made->Place[Axis] += static_cast<float>(static_cast<int32>(World.Random.Next()) % (Most * 2 + 2) - Most); }
		}
		Made->Face(Side);
		Made->Speed = {Goes[0] * Side + Made->Speed[0], Goes[1] + Made->Speed[1]};
		Sent.push_back(Made->Presence());
		FClassicFoe& One = *Made;
		World.Add(std::move(Made));
		HasSent(One);
		if (0 < Sending.All) { --Sending.All; }
		return &One;
	}

	std::array<FClassicActor::FPoint, 2> FClassicGenerator::Shaped()
	{
		constexpr float Degree = 0.017453292f, WholeTurn = 360.0f, NoTurn = 1.0f;
		std::array<FPoint, 2> All{};
		const float Number = static_cast<float>(LotSent), Lot = static_cast<float>(LotNow);
		for (const FClassicShape& Shape : Sending.Shapes)
		{
			const auto& [First, Second, Third] = Shape.Numbers;
			FPoint Off{First, Second};
			switch (Shape.Form)
			{
				case FClassicShape::EForm::Player: Off = {(About[0] + First - Place[0]) * Side, About[1] + Second - Place[1]}; break;
				case FClassicShape::EForm::Same: break;
				case FClassicShape::EForm::About:
					for (float& Each : Off)
					{
						constexpr float Parts = 100.0f;
						const int32 Most = TruncateToInt32(Each * Parts);
						Each = Most == 0 ? 0.0f : static_cast<float>(static_cast<int32>(World.Random.Next()) % (Most * 2 + 1) - Most) / Parts;
					}
					break;
				case FClassicShape::EForm::Row:
					if (1 < LotNow) { Off = {First + Number * (First * -2.0f / (Lot - 1.0f)), Second + Number * (Second * -2.0f / (Lot - 1.0f))}; }
					break;
				case FClassicShape::EForm::Fan:
				{
					const float Angle = (Number * Third + Second) * Degree;
					Off = {Sinf(Angle) * First, -(Cosf(Angle) * First)};
					break;
				}
				case FClassicShape::EForm::Circle:
				{
					const float To = std::fabs(Third - Second) < NoTurn ? Third + WholeTurn : Third;
					const float Angle = (Second + (To - Second) / Lot * Number) * Degree;
					Off = {Sinf(Angle) * First, -(Cosf(Angle) * First)};
					break;
				}
			}
			FPoint& Of = All[Shape.bSpeed ? 1 : 0];
			Of = {Of[0] + Off[0], Of[1] + Off[1]};
		}
		return All;
	}
}
