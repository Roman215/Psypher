#include "Simulation/PlayerInventory.h"
#include "Simulation/StageWalls.h"
#include "Support/RefinedStageFiles.h"
#include "Formats/RefinedParameters.h"

using namespace Psypher;

TEST_CASE("Player pickups reproduce the original inventory and feedback across the item catalogue", "[Simulation][GameData]")
{
	const auto Release = GENERATE(EReleaseId::PlayStation3America,EReleaseId::PlayStation4Europe);
	PSYPHER_REQUIRE_RELEASE(Found,Release);
	auto Files = FGameFiles::Open(Found,ELanguage::English);
	REQUIRE(Files);
	REQUIRE_FALSE(Files->BindMode(EArchiveSet::Refined));
	const auto Bytes = Files->Read("DbReg/DbReg.drg");
	REQUIRE(Bytes);
	const auto Params = ReadRefinedParameters(*Bytes,ReleasePlatform(Release));
	REQUIRE(Params);

	FPlayerInventory Inventory;
	FInventoryProgress Progress;
	Tests::FOutcome Out;
	const auto Snapshot = [&] {
		Out.U32(static_cast<uint32>(Inventory.Items().size()));
		Out.U32(Inventory.Capacity(Progress));
		for (const auto& E : Inventory.Items())
		{
			Out.U32(E.Item); Out.U32(E.Count); Out.U16(E.SortDetail); Out.U8(E.Grade); Out.U16(E.Serial);
			Out.U32(E.WorkingCount); Out.U8(E.Flags);
		}
	};
	Snapshot();
	std::vector<int32> Sequence(11,1);
	Sequence.insert(Sequence.end(),11,617);
	Sequence.insert(Sequence.end(),{632,615,615,503,532,425,570,414,416,418,643,646,704,730,835});
	for (int I = 0; I < 9; ++I) { Sequence.insert(Sequence.end(),{250,244,250,244}); }
	Sequence.insert(Sequence.end(),{620,633,419,375,371,372,373,374,375,643,704});
	const auto Sweep = Sequence.size();
	for (int Item = 1; Item < 846; ++Item) { Sequence.push_back(Item); }

	std::vector<uint8> Events;
	FPickupFeedback Feedback;
	Feedback.ShowMessage = [&](int32 Message,int32) { Events.push_back(static_cast<uint8>(20+Message-743)); };
	Feedback.RefreshMap = [&] { Events.push_back(30); };
	Feedback.FoundText = [&](int32 Count) {
		Events.insert(Events.end(),{40,static_cast<uint8>(Count),static_cast<uint8>(Count > 115)});
	};
	bool bHoldsUp = false;
	Feedback.HoldsUp = [&] {
		bHoldsUp = true;
		// The statuses she is rid of.
		Events.insert(Events.end(),{11,13,14,15,16,17});
	};
	Feedback.NotifyPlayer = [&](const FInventoryItem&) { Events.push_back(1); };
	for (std::size_t N = 0; N < Sequence.size(); ++N)
	{
		const int32 Item = Sequence[N];
		const bool Expanded = N >= Sweep;
		if (Expanded && (Item-1)%16 == 0)
		{
			FPlayerInventory Fresh;
			Fresh.Gold = Inventory.Gold;
			Inventory = std::move(Fresh);
		}
		if (Expanded && Item == 414) { Inventory.Gold = 999998; }
		const auto Grade = static_cast<int8>(N%9);
		const FPickupContext Context{4,N%4 == 0,N%3 != 0,N%4 != 1,Expanded,
			FStagePoint{static_cast<float>(N)+2.5f,-45.25f-static_cast<float>(N)}};
		Feedback.ShowPickup = [&](bool Gold,const FInventoryItem& Pickup,std::optional<FStagePoint> Position) {
			CHECK(Pickup.Item == Item);
			CHECK(Pickup.Grade == Grade);
			CHECK(Position == Context.Position);
			Events.push_back(Gold ? 51 : 52);
		};
		Events.clear();
		FInventoryItem Incoming{Item,Grade,static_cast<int16>(static_cast<int32>(N%13)-6)};
		Incoming.Flags = 3;
		Out.U8(Inventory.Receive(Incoming,Progress,Context,*Params,Feedback));
		Out.U8(static_cast<uint8>(Events.size()));
		for (auto Event : Events) { Out.U8(Event); }
		Out.U32(Inventory.CountItem(Item));
		Out.U32(Inventory.Gold);
		Out.U32(Progress.Acquired.PlayerFlags | (static_cast<uint32>(Progress.AreaMaps.to_ulong())<<6));
		Out.U32(bHoldsUp ? 4 : 0);
		Snapshot();
	}
	Out.U8(Progress.Acquired.Indexed.back());
	for (std::size_t I = 0; I < 110; ++I) { Out.U8(Progress.Pending[I]); }
	for (auto V : Progress.Acquired.Counts) { Out.U8(V); }
	for (auto V : Progress.TextFound) { Out.U8(V); }
	for (auto V : Progress.TextCopies) { Out.U8(V); }
	for (auto V : Progress.SmallKeys) { Out.U8(V); }
	CHECK(Out.Digest() == "d7bb617cec5fefd9");
}

TEST_CASE("Skill awards select the first unlearned prism and clamp every purchased level", "[Simulation]")
{
	FInventoryProgress Progress;
	Tests::FOutcome Out;
	for (const uint8 Level : std::array<uint8,4>{0,1,8,255})
	{
		Progress.Acquired.Indexed.fill(Level);
		Progress.Pending.fill(1);
		for (int Slot = 0; Slot < 190; ++Slot)
		{
			Out.U32(Progress.NextPendingSkill(Slot/22%5));
			Progress.IncreaseSkillLevel(Slot);
			Out.U8(Progress.Acquired.Indexed[Slot]);
			Out.U8(Progress.Pending[Slot]);
		}
	}
	CHECK(Out.Digest() == "652eba01f8e325bf");
}
