#include "Simulation/Classic/ClassicSeller.h"

#include "Simulation/Classic/ClassicItemActors.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicSellerData.h"

#include <algorithm>

namespace Psypher::Simulation
{
	/** Each kind's own animations through a deal, as its code has them (-1: none). */
	struct FClassicSellerPlan
	{
		uint16 Kind;
		int16 Stands, Turns;
		/** As who shops with it sees it: its greeting begins with one, and its farewell with another. */
		int16 Greets, Parts;
		/** Its greeting after that. */
		std::array<int16, 2> Greeting;
		/** Its goods: as it brings them out; then; one marked; while she still chooses; as she chooses anew. */
		int16 Brings, Then, Marks, Still, Anew;
		/** While she still chooses the chosen one stays marked; the step her choosing goes back to when she did not pay. */
		bool bMarksStill;
		uint8 BackTo;
		/** As the goods are done, each to its end; and what it shows as it gives what was bought. */
		std::array<int16, 5> Done;
		int16 Gives;
	};

	namespace
	{
		constexpr FClassicSellerPlan Plans[] = {
			{0x131, 0x0D, 0x17, 0x11, 0x16, {0x18, 0x1B}, 0x20, 0x21, 0x22, -1, 0x28, false, 0, {0x28, 0x23, 0x2C, 0x32, 0x29}, -1},
			{0x132, 0x0D, 0x17, 0x11, 0x16, {0x18, 0x1B}, 0x20, 0x21, 0x22, -1, 0x28, false, 0, {0x28, 0x23, 0x2C, 0x32, 0x29}, -1},
			{0x133, 0x01, 0x0D, 0x06, 0x0C, {-1, -1}, 0x0F, 0x10, 0x13, 0x14, 0x16, false, 0, {0x16, 0x13, 0x1A, -1, -1}, 0x01},
			{0x134, 0x16, 0x18, -1, -1, {-1, -1}, 0x19, 0x1A, 0x1B, 0x1C, 0x1F, true, 3, {0x22, 0x22, -1, -1, -1}, -1},
			{0x135, 0x2D, 0x33, 0x2F, 0x32, {-1, -1}, 0x34, 0x35, 0x36, 0x37, 0x3C, false, 0, {0x3C, 0x3D, 0x3E, -1, -1}, -1},
			{0x136, 0x20, 0x2A, 0x24, 0x24, {-1, -1}, 0x2B, 0x2C, 0x2F, 0x30, 0x35, false, 0, {0x35, 0x2F, 0x39, 0x39, 0x3B}, -1},
			{0x137, 0x2D, 0x33, 0x2F, 0x32, {-1, -1}, 0x34, 0x35, 0x36, 0x37, 0x3C, false, 0, {0x3C, 0x3D, -1, -1, -1}, -1},
		};
		constexpr float Gravity = 0.7f, MostFall = 32.0f;
		/** While it deals the view is drawn so far beyond the nearer of the two, so much of the way a step. */
		constexpr float ViewBeyond = 30.0f, ViewDrawn = 0.0625f;
		/** The hint that she has not the coins for it. */
		constexpr int32 CannotPay = 0x72C;
		/** What is bought is tossed out before it: across by so much and up to so much more, up by so much and so much more. */
		constexpr float TossedAcross = -2.0f, TossedUp = -12.0f, TossedMore = 5.0f;
		/** What it gives out is made of the third degree, but the phial, which is an empty one. */
		constexpr int32 GivenDegree = 3;
		constexpr uint8 EmptyPhial = 0x1A;
		/** The tall who shop. */
		constexpr int32 TallBodies[] = {6, 0x1F, 0x37, 0x42};

		const FClassicSellerPlan& PlanOf(uint16 Kind)
		{
			return *std::ranges::find(Plans, Kind, &FClassicSellerPlan::Kind);
		}

		const FClassicSellerLooks& LooksOf(uint16 Kind)
		{
			return *std::ranges::find(ClassicSellerData::Looks, Kind, &FClassicSellerLooks::Number);
		}

		float RandomShare(FClassicWorld& World) { return static_cast<float>(World.Random.Next() & 0x7FFFu) / 32767.0f; }
	}

	const FClassicTalkerKind* FindClassicSeller(std::string_view Name)
	{
		const auto Found = std::ranges::find_if(ClassicSellerData::Kinds, [Name](const FClassicTalkerKind& Kind) { return HasClassicName(Kind.Name, Name); });
		return Found == std::ranges::end(ClassicSellerData::Kinds) ? nullptr : &*Found;
	}

	std::span<const FClassicWare> ClassicGoods(int32 List)
	{
		if (List < 0 || static_cast<int32>(ClassicSellerData::Goods.size()) <= List) { return {}; }
		const FClassicGoods& Of = ClassicSellerData::Goods[static_cast<std::size_t>(List)];
		return std::span(ClassicSellerData::Wares).subspan(Of.First, Of.Count);
	}

	std::unique_ptr<FClassicSeller> MakeClassicSeller(FClassicWorld& World, const FClassicFlags& Flags, const FClassicTalkerKind& Kind, int32 Goods)
	{
		return std::make_unique<FClassicSeller>(World, Flags, Kind, ClassicGoods(Goods));
	}

	FClassicSeller::FClassicSeller(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicTalkerKind& InKind, std::span<const FClassicWare> InGoods)
		: FClassicTalker(InWorld, InFlags, InKind), Plan(PlanOf(InKind.Number)), Looks(LooksOf(InKind.Number)), Wares(InGoods)
	{
	}

	bool FClassicSeller::ShopsWithIt() const
	{
		const int32 Body = World.Played != nullptr ? World.Played->Character() : 0;
		switch (Looks.For)
		{
		case EClassicShopper::Pooka: return Body == Pooka;
		case EClassicShopper::NotPooka: return Body != Pooka;
		case EClassicShopper::Tall: return std::ranges::find(TallBodies, Body) != std::end(TallBodies);
		default: return true;
		}
	}

	int32 FClassicSeller::AnimationOf(int32 Number) const
	{
		// Standing about it looks as it is, the ghost's talking aside; spoken to, its talking is its own, and the rest as who
		// shops with it sees it.
		if (State() == Idle && !Looks.bAlways) { return Number; }
		const int32 Talking = FClassicTalker::AnimationOf(Number);
		if (Talking != Number || !ShopsWithIt()) { return Talking; }
		for (std::size_t Index = 0; Index < Looks.Count; ++Index)
		{
			if (Looks.Pairs[Index][0] == Number) { return Looks.Pairs[Index][1]; }
		}
		return Number;
	}

	bool FClassicSeller::Plays(int32 Number)
	{
		Animate(Number);
		return AnimationOver();
	}

	FClassicShop* FClassicSeller::Shop() const { return World.Shops != nullptr ? World.Shops->Shop() : nullptr; }

	void FClassicSeller::Do()
	{
		(void)Fall(Gravity, MostFall);
		LeavesOnCancel();
		switch (State())
		{
		case Idle:
			if (std::exchange(bPanesAway, false) && World.Talks != nullptr) { World.Talks->ShowPanes(true); }
			Animate(Plan.Stands);
			return;
		case Buys: BuysHers(); break;
		case ShowsGoods: Sells(); break;
		case Farewell: BidsFarewell(); break;
		case TalkStart:
		case TalkEnd:
			HearsTalk(State() == TalkStart);
			return;
		case SpokenTo: IsSpokenTo(); return;
		case Asks: AsksHer(); break;
		default: return;
		}
		// While it deals the view is drawn toward it, beyond the nearer of the two.
		if (World.Fight != nullptr && World.Played != nullptr)
		{
			const float Toward = std::max(Place[0], World.Played->Place[0]) + ViewBeyond;
			World.Fight->LookTo({.At = {World.Camera[0] + (Toward - World.Camera[0]) * ViewDrawn, World.Camera[1]}});
		}
	}

	void FClassicSeller::ReadiesTalk()
	{
		if (World.Talks != nullptr && !std::exchange(bPanesAway, true)) { World.Talks->ShowPanes(false); }
		if (World.Shops != nullptr) { World.Shops->ShowCockpit(false); }
		FClassicPlayer* const Her = World.Played != nullptr ? World.Played->AsPlayer() : nullptr;
		bTalks = !Scene().empty() && World.Talks != nullptr && World.Talks->Ready(*this, Scene(), Words(), true);
		// Its mood in its talk is shown at once, as is hers.
		SetFeels(bTalks ? World.Talks->MoodOf(Name) : 0);
		if (Her != nullptr) { Her->TalkMood = bTalks ? World.Talks->MoodOf("player") : 0; }
	}

	void FClassicSeller::IsSpokenTo()
	{
		enum : uint8 { Turns, Greets, Greeting };
		if (Part() == Turns)
		{
			if (Begins()) { ReadiesTalk(); }
			// It faces her, turning first when it does not.
			const float To = World.Played != nullptr ? -World.Played->Side : 0.0f;
			if (To != 0.0f && Side != To)
			{
				Face(To);
				SetAnimation(AnimationOf(Plan.Turns));
				return;
			}
			if (Animation() == AnimationOf(Plan.Turns) && !AnimationOver()) { return; }
			if (World.Shops != nullptr) { World.Shops->OpenShop(*this); }
			Animate(Plan.Stands);
			Enter(Greets);
		}
		if (Part() == Greets)
		{
			if (0 <= Plan.Greets && ShopsWithIt() && !Plays(Plan.Greets)) { return; }
			Enter(Greeting);
		}
		while (Beat() < Plan.Greeting.size() && 0 <= Plan.Greeting[Beat()])
		{
			if (!Plays(Plan.Greeting[Beat()])) { return; }
			EnterBeat(static_cast<uint8>(Beat() + 1));
		}
		Animate(Plan.Stands);
		BeginsTalk();
	}

	void FClassicSeller::BeginsTalk()
	{
		if (World.Played == nullptr || World.Played->State() != InScene) { return; }
		if (!bTalks) { return SetState(Asks); }
		World.Talks->PlayTalk();
		SetState(InScene);
	}

	void FClassicSeller::AsksHer()
	{
		Animate(Plan.Stands);
		FClassicShop* const Shop = this->Shop();
		if (Shop == nullptr) { return; }
		if (Begins())
		{
			Shop->Show(EClassicShopWindow::Worth, World.Sounds);
			Shop->Show(EClassicShopWindow::Menu, World.Sounds);
			Shop->Paying = FClassicShop::EPaying::Not;
		}
		if (Shop->IsUp(EClassicShopWindow::Menu)) { return; }
		switch (Shop->Row())
		{
		case FClassicShop::EMenu::Buys: return SetState(ShowsGoods);
		case FClassicShop::EMenu::Sells: return SetState(Buys);
		default: return SetState(Farewell);
		}
	}

	void FClassicSeller::BuysHers()
	{
		FClassicCharacter* const Her = World.Played;
		if (Her == nullptr) { return SetState(Asks); }
		if (Begins()) { Her->SetState(ClassicDoes::Sells); }
		if (Her->State() == ClassicDoes::AtSeller) { SetState(Asks); }
	}

	void FClassicSeller::Sells()
	{
		using enum EClassicShopWindow;
		using EResult = FClassicShop::EResult;
		enum : uint8 { Chooses, Pays, Done };
		FClassicShop* const Shop = this->Shop();
		if (Shop == nullptr) { return SetState(Asks); }
		const EResult Result = Shop->Result();
		if (Part() == Chooses)
		{
			if (Begins())
			{
				Shop->Show(Goods, World.Sounds);
				Shop->Fill(Wares);
				HoldsUpGoods();
			}
			// Whether it heeds how the goods' window was left in this step.
			bool bHeeds = false;
			if (Beat() == 0 && Plays(Plan.Brings)) { EnterBeat(1); }
			if (Beat() == 1 && Plays(Plan.Then) && !Shop->ChoosesAnew()) { EnterBeat(2); }
			if (Beat() == 2)
			{
				if (BeatBegins()) { Kept = Shop->Chosen(); }
				Mark(Kept);
				if (Plays(Plan.Marks)) { EnterBeat(3); }
			}
			if (Beat() == 3)
			{
				if (Plan.bMarksStill) { Mark(Kept); }
				if (0 <= Plan.Still) { Animate(Plan.Still); }
				bHeeds = true;
				if (!Shop->IsUp(Goods)) { Enter(Result == EResult::Bought ? Pays : Done); }
				else if (Shop->ChoosesAnew()) { EnterBeat(4); }
			}
			if (Part() == Chooses && Beat() == 4)
			{
				Mark(Kept);
				if (Plays(Plan.Anew)) { EnterBeat(Shop->ChoosesAnew() ? 1 : 2); }
			}
			// Her choosing ended as it played: what she did is done.
			if (Part() == Chooses && !bHeeds && !Shop->IsUp(Goods) && Result != EResult::Bought) { Enter(Done); }
		}
		FClassicCharacter* const Her = World.Played;
		if (Part() == Pays)
		{
			if (Begins())
			{
				Shop->Show(Coins, World.Sounds);
				Shop->Show(Paid, World.Sounds);
				if (Her != nullptr) { Her->SetState(ClassicDoes::Pays); }
			}
			if (Her != nullptr && Her->State() != ClassicDoes::AtSeller) { return; }
			// She turned from paying: back to her choosing.
			if (Shop->Paying == FClassicShop::EPaying::Left)
			{
				Shop->Hide(Coins, World.Sounds);
				Shop->Hide(Paid, World.Sounds);
				Enter(Chooses);
				EnterBeat(Plan.BackTo);
				return;
			}
			Enter(Done);
		}
		if (Part() != Done) { return; }
		if (Result == EResult::CannotPay)
		{
			if (Begins()) { Shop->Price = 0; }
			if (World.Shops != nullptr) { World.Shops->Hint(CannotPay); }
		}
		for (;;)
		{
			const std::size_t Now = Beat();
			if (Now == 0) { Mark(Kept); }
			if (!Plays(Plan.Done[Now])) { return; }
			if (Now + 1 < Plan.Done.size() && 0 <= Plan.Done[Now + 1])
			{
				EnterBeat(static_cast<uint8>(Now + 1));
				continue;
			}
			break;
		}
		if (0 <= Plan.Gives) { Animate(Plan.Gives); }
		Gives(*Shop);
		SetState(Result == EResult::Bought ? Farewell : Asks);
	}

	void FClassicSeller::Gives(FClassicShop& Shop)
	{
		FClassicPlayer* const Her = World.Played != nullptr ? World.Played->AsPlayer() : nullptr;
		if (!Shop.bPaid || Her == nullptr) { return; }
		// What she paid beyond the price comes back in tens and ones; the rest is spent.
		Her->Purse.Receive(Her->Purse.Paid() - Shop.Price);
		Her->Purse.Settle();
		for (std::size_t Ware = 0; Ware < Shop.Goods().size(); ++Ware)
		{
			for (int32 Each = 0; Each < Shop.Counts()[Ware]; ++Each)
			{
				std::optional<FClassicCarried> What = FClassicCarried::Of(Shop.Goods()[Ware].Item, GivenDegree);
				if (!What) { continue; }
				if (What->Item == ClassicItem::Phial) { What->Number = EmptyPhial; }
				FClassicItem& Given = FClassicItem::Given(World, Flags, *What, Place);
				Given.Speed[0] += (RandomShare(World) * TossedMore + TossedAcross) * Side;
				Given.Speed[1] += TossedUp - RandomShare(World) * TossedMore;
			}
		}
	}

	void FClassicSeller::BidsFarewell()
	{
		FClassicShop* const Shop = this->Shop();
		if (Part() == 0)
		{
			if (Begins() && Shop != nullptr) { Shop->HideAll(World.Sounds); }
			if (0 <= Plan.Parts && ShopsWithIt() && !Plays(Plan.Parts)) { return; }
			Enter(1);
		}
		Animate(Plan.Stands);
		if (Shop != nullptr && Shop->AnyUp()) { return; }
		if (World.Shops != nullptr)
		{
			World.Shops->ShowCockpit(true);
			World.Shops->CloseShop();
		}
		LetsGoodsGo();
		if (World.Played != nullptr) { World.Played->SetState(ClassicDoes::TalkIsOver); }
		SetState(Idle);
	}

	void FClassicSeller::HoldsUpGoods()
	{
		LetsGoodsGo();
		for (const FClassicWare& Each : Wares)
		{
			if (const std::optional<FClassicCarried> What = FClassicCarried::Of(Each.Item))
			{
				GoodsShown.push_back(&FClassicItem::HeldUp(World, Flags, *this, *What));
			}
		}
	}

	void FClassicSeller::Mark(int32 Which)
	{
		if (Which < 0 || static_cast<int32>(GoodsShown.size()) <= Which) { return; }
		// Only the one marked is seen, in its hand, once it shows one.
		for (FClassicActor* Each : GoodsShown) { Each->bHidden = true; }
		MarkedGoods = -1;
		if (!MarkedPoint()) { return; }
		GoodsShown[static_cast<std::size_t>(Which)]->bHidden = false;
		MarkedGoods = Which;
	}

	void FClassicSeller::LetsGoodsGo()
	{
		for (FClassicActor* Each : GoodsShown) { Each->bGone = true; }
		GoodsShown.clear();
		MarkedGoods = -1;
	}
}
