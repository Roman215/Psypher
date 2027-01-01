#pragma once

#include "Presentation/Classic/ClassicFigures.h"
#include "Presentation/Classic/ClassicPanels.h"
#include "Simulation/Classic/ClassicActor.h"
#include "Simulation/Classic/ClassicItems.h"
#include "Simulation/Classic/ClassicShop.h"

#include <array>
#include <functional>
#include <optional>
#include <vector>

namespace Psypher::Simulation
{
	class FClassicPlayer;
	class FClassicWorld;
}

namespace Psypher::Presentation
{
	/**
	 * The windows of a seller's shop as they are drawn: each on its own animations of the interface's, the pointers of the menu
	 * and of the goods, the goods' lines, her coins and those that fly between them and her, and the figures of what she has,
	 * the price, what she pays and what comes back. It tells the shop what only its drawing knows.
	 */
	class FClassicShopView final : public Simulation::IClassicShopLooks
	{
	public:
		/** `InThings`: the art the coins are drawn from; `InPlays` hears the number of each sound. */
		PSYPHERCORE_API FClassicShopView(const FClassicPen& InPen, const Simulation::FClassicArt& InThings, std::function<void(int32)> InPlays);

		/** A step of it, after the shop's, in the area she shops in. */
		PSYPHERCORE_API void Step(const Simulation::FClassicShop& Shop, Simulation::FClassicWorld& World, const Simulation::FClassicPlayer& Her);
		PSYPHERCORE_API void Draw(FDisplayList& List, const Simulation::FClassicShop& Shop, const Simulation::FClassicWorld& World,
			const Simulation::FClassicPlayer& Her);

		bool IsOver(Simulation::EClassicShopWindow Window, int32 Animation) const override;
		bool IsWritten(Simulation::EClassicShopWindow Window) const override;
		bool AreCoinsStill() const override;

	private:
		using FPoint = std::array<float, 2>;
		static constexpr std::size_t Kinds = Simulation::FClassicPurse::Kinds;
		static constexpr std::size_t Lines = static_cast<std::size_t>(Simulation::FClassicShop::LinesShown);

		/** A coin on its way from her to her coins as she pays it, or back. */
		struct FFlying
		{
			std::size_t Kind = 0;
			bool bBack = false;
			FPoint At{}, Goal{};
			int32 Steps = 0;
			Simulation::FClassicPicture Picture;
		};

		void StepCoins(const Simulation::FClassicShop& Shop, const Simulation::FClassicPurse& Purse);
		void StepGoods(const Simulation::FClassicShop& Shop);
		/** Its coins' figures, what is paid of each, and what she has and pays. */
		void TellCoins(const Simulation::FClassicPurse& Purse, bool bComes);
		void TellWorth(const Simulation::FClassicShop& Shop, const Simulation::FClassicPurse& Purse, bool bComes);
		void TellPaid(const Simulation::FClassicShop& Shop, const Simulation::FClassicPurse& Purse, bool bComes);
		static FPoint CoinAt(std::size_t Kind);
		void DrawCoin(FDisplayList& List, Simulation::FClassicPicture& Picture, int32 Drawing, const FPoint& At, uint8 Alpha, uint32 View);

		FClassicPen Pen;
		Simulation::FClassicArt Things;
		std::function<void(int32)> Plays;
		/** Each window as it opens and stands open, and as it shuts; the animations of both. */
		std::array<Simulation::FSprite, Simulation::FClassicShop::Windows> Frames;
		std::array<int32, Simulation::FClassicShop::Windows> Opening{}, Shutting{};
		Simulation::FSprite MenuPointer, GoodsPointer, MoreAbove, MoreBelow;

		/** The goods' lines: the names shown, and each one's price, count and what they cost. */
		std::array<int32, Lines> Named{};
		std::array<std::optional<FClassicPen::FWords>, Lines> Names;
		std::vector<FClassicFigures> Costs;

		/** Her coins: each kind's, how bright they are and to what they fade, and what was paid of each when last seen. */
		std::array<Simulation::FClassicPicture, Kinds> Coins;
		int32 Brightness = 0, Bright = 0;
		std::array<int32, Kinds> Counted{};
		/** The way a coin of each kind last flew. */
		std::array<bool, Kinds> WentBack{};
		std::vector<FFlying> Flying;
		/** What each coin is worth and how many are paid of it; what she has and the price; what she pays and what comes back. */
		std::vector<FClassicFigures> CoinLines, WorthLines, PaidLines;
		/** Where her hand is on the screen, as last drawn; she herself, when her art marks none. */
		FPoint HerAt{};
		/** Each window's state as last seen, and whether it came into the one it is in at this step. */
		std::array<Simulation::FClassicShop::EState, Simulation::FClassicShop::Windows> Seen{};
		std::array<bool, Simulation::FClassicShop::Windows> Entered{};
	};
}
