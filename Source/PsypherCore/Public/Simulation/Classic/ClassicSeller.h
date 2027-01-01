#pragma once

#include "Simulation/Classic/ClassicShop.h"
#include "Simulation/Classic/ClassicTalker.h"

#include <array>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace Psypher::Simulation
{
	/** Who a seller's looks change for, by the body of who shops with it: the Pooka, any but the Pooka, the tall, or anyone. */
	enum class EClassicShopper : uint8 { Pooka, NotPooka, Tall, Anyone };

	/** How a kind of seller looks to who shops with it once spoken to: the animations asked for, and those shown instead. */
	struct FClassicSellerLooks
	{
		static constexpr std::size_t MostPairs = 20;

		uint16 Number = 0;
		EClassicShopper For = EClassicShopper::Anyone;
		/** Its talking is its own in every state, not only once spoken to. */
		bool bAlways = false;
		uint8 Count = 0;
		std::array<std::array<int16, 2>, MostPairs> Pairs{};
	};

	struct FClassicSellerPlan;

	/** One of the sellers by the name a stage's script makes it under (none: null). */
	PSYPHERCORE_API const FClassicTalkerKind* FindClassicSeller(std::string_view Name);
	/** A shop's goods by their list's number (none such: none). */
	PSYPHERCORE_API std::span<const FClassicWare> ClassicGoods(int32 List);

	/**
	 * One of the sellers of the Classic game's home and rest stages. Spoken to, it turns to her and greets her with its talk;
	 * then its menu: its goods, which it brings out and she chooses from and pays for, or her bags, out of which she sells it
	 * what she will, or farewell, as it gives her what she bought. Its shop's windows are the game's to show.
	 */
	class FClassicSeller final : public FClassicTalker
	{
	public:
		/** It stands; buys from her bags; shows its goods; bids her farewell; is spoken to; asks her what she wants. */
		static constexpr uint8 Buys = 1, ShowsGoods = 2, Farewell = 3, SpokenTo = 0xF6, Asks = 0xF7;
		/** The bodies who shop with it that its looks may change for. */
		static constexpr int32 Pooka = 0x16;

		FClassicSeller(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicTalkerKind& InKind, std::span<const FClassicWare> InGoods);

		FClassicSeller* AsSeller() override { return this; }
		void SceneEnds() override { SetState(IsByScript() ? Asks : Idle); }
		std::span<const FClassicWare> Goods() const { return Wares; }
		/** What it holds up of its goods, in their order; the one marked (none: -1). */
		std::span<FClassicActor* const> Shown() const { return GoodsShown; }
		int32 Marked() const { return MarkedGoods; }

	protected:
		void Do() override;
		int32 AnimationOf(int32 Number) const override;

	private:
		/** Whether who shops with it is one its looks change for. */
		bool ShopsWithIt() const;
		/** Its animation, to its end (false while it plays). */
		bool Plays(int32 Number);
		/** Spoken to: it turns to her, greets her and has its talk played. */
		void IsSpokenTo();
		/** Its talk made ready: the cockpit and her panes put away. */
		void ReadiesTalk();
		/** It waits for her to stand for the talk, and has it played (none: it asks her at once). */
		void BeginsTalk();
		void AsksHer();
		void BuysHers();
		void Sells();
		/** What she bought given her, tossed out before it, and what she paid beyond its price back. */
		void Gives(FClassicShop& Shop);
		void BidsFarewell();
		/** Its goods held up, those before let go; one of them marked; all let go. */
		void HoldsUpGoods();
		void Mark(int32 Which);
		void LetsGoodsGo();
		FClassicShop* Shop() const;

		const FClassicSellerPlan& Plan;
		const FClassicSellerLooks& Looks;
		std::span<const FClassicWare> Wares;
		std::vector<FClassicActor*> GoodsShown;
		int32 MarkedGoods = -1;
		/** The one of its goods it marks as she chooses. */
		int32 Kept = 0;
		/** Its talk put her panes away, which it puts back as it stands. */
		bool bPanesAway = false;
		/** It has a talk to play. */
		bool bTalks = false;
	};

	PSYPHERCORE_API std::unique_ptr<FClassicSeller> MakeClassicSeller(FClassicWorld& World, const FClassicFlags& Flags,
		const FClassicTalkerKind& Kind, int32 Goods);
}
