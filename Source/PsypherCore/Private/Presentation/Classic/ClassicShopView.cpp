#include "Presentation/Classic/ClassicShopView.h"

#include "Presentation/SpriteSubmission.h"
#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		using EWindow = EClassicShopWindow;
		using EState = FClassicShop::EState;

		constexpr uint32 FrameView = 0x2E, LinesView = 0x2F, PointerView = 0x30, FlyingView = 0x31;
		/** Each window's animations as it opens, and stands open, and as it shuts; in the order of the shop's windows. */
		constexpr std::array<std::array<std::string_view, 2>, FClassicShop::Windows> FrameAnimations{{{"C_WINDOW_E1", "C_WINDOW_E3"},
			{"C_WINDOW_D1", "C_WINDOW_D3"}, {"C_WINDOW_A1", "C_WINDOW_A3"}, {"C_WINDOW_B1", "C_WINDOW_B3"}, {"C_WINDOW_C1", "C_WINDOW_C3"}}};

		/** The goods' lines: each one's name, whole at once, and its price, count and what they cost together. */
		constexpr float NameX = 54.0f, NameY = -132.0f, NamesApart = 50.0f;
		constexpr float CostX = 60.0f, CostY = -90.0f, CostsApart = 50.0f, LineSize = 0.75f;

		/** Her coins in a row, what one is worth over each and how many are paid under it; they brighten and fade so long. */
		constexpr int32 FirstCoin = 0x263, FirstFlying = 0x265, OfEachCoin = 3;
		constexpr float CoinsApart = 60.0f, CoinX = -250.0f, CoinY = -165.0f;
		constexpr float CoinFiguresX = -260.0f, WorthY = -180.0f, WorthSize = 0.6f, PaidY = -130.0f;
		constexpr int32 FadesFor = 15;

		/** What she has and the price; what she pays and what comes back. */
		constexpr float FiguresX = 190.0f, HasY = -175.0f, PriceY = -150.0f, PaysY = -115.0f, BackY = -90.0f;
		constexpr FSpriteColour White{255, 255, 255, 255}, Unpaid{255, 0, 0, 255}, Changed{0, 255, 255, 255};

		/** A coin flies an eighth of what is left of its way each step, fades from its twelfth on, and is there once that is less than half. */
		constexpr float FliesShare = 0.125f, Least = 0.5f;
		constexpr int32 FadesFrom = 12;
		constexpr int32 SoundOfPaying = 0x123, SoundOfBack = 0x14F;

		bool HasEnded(const FSprite& Sprite) { return (Sprite.Flags & SpriteFlags::Marked) != 0 || Sprite.MainTrackTurnedBack(); }
		uint8 AlphaOf(int32 Steps) { return static_cast<uint8>(std::clamp(Steps, 0, FadesFor) * 255 / FadesFor); }

		std::string CostText(int32 Price, int32 Count)
		{
			char Text[48];
			std::snprintf(Text, sizeof(Text), "%4dG x %1d = %5dG", Price, Count, Price * Count);
			return Text;
		}

		/** Its figures as a window that comes says them, stands with them, or goes. */
		void Tell(FClassicFigures& Figures, const std::string& Text, bool bComes)
		{
			if (bComes) { Figures.Say(Text); }
			else { Figures.Set(Text); }
		}
	}

	FClassicShopView::FClassicShopView(const FClassicPen& InPen, const FClassicArt& InThings, std::function<void(int32)> InPlays)
		: Pen(InPen), Things(InThings), Plays(std::move(InPlays)), MenuPointer(InPen.Sprite("C_SELECT_B1", PointerView))
		, GoodsPointer(InPen.Sprite("C_SELECT_A1", PointerView)), MoreAbove(InPen.Sprite("C_UP", PointerView)), MoreBelow(InPen.Sprite("C_DOWN", PointerView))
	{
		for (std::size_t Window = 0; Window < Frames.size(); ++Window)
		{
			Frames[Window] = Pen.Sprite(FrameAnimations[Window][0], FrameView);
			Opening[Window] = Frames[Window].FindAnimation(FrameAnimations[Window][0]);
			Shutting[Window] = Frames[Window].FindAnimation(FrameAnimations[Window][1]);
		}
		Named.fill(-1);
		for (std::size_t Line = 0; Line < Lines; ++Line)
		{
			Costs.emplace_back(Pen, LinesView, FPoint{CostX, CostY + CostsApart * static_cast<float>(Line)}, LineSize);
		}
		for (std::size_t Kind = 0; Kind < Kinds; ++Kind)
		{
			const float X = CoinFiguresX + CoinsApart * static_cast<float>(Kind);
			CoinLines.emplace_back(Pen, LinesView, FPoint{X, WorthY}, WorthSize);
			CoinLines.emplace_back(Pen, LinesView, FPoint{X, PaidY}, LineSize);
		}
		WorthLines.emplace_back(Pen, LinesView, FPoint{FiguresX, HasY}, LineSize);
		WorthLines.emplace_back(Pen, LinesView, FPoint{FiguresX, PriceY}, LineSize);
		PaidLines.emplace_back(Pen, LinesView, FPoint{FiguresX, PaysY}, LineSize);
		PaidLines.emplace_back(Pen, LinesView, FPoint{FiguresX, BackY}, LineSize);
	}

	bool FClassicShopView::IsOver(EClassicShopWindow Window, int32 Animation) const
	{
		const auto Index = static_cast<std::size_t>(Window);
		const FSprite& Frame = Frames[Index];
		return Frame.Animation == (Animation == FClassicShop::Animations[Index][1] ? Shutting[Index] : Opening[Index]) && HasEnded(Frame);
	}

	bool FClassicShopView::IsWritten(EClassicShopWindow Window) const
	{
		// Nothing said yet is not written out.
		const auto Written = [](const std::vector<FClassicFigures>& Figures)
		{
			return std::ranges::all_of(Figures, [](const FClassicFigures& Each) { return !Each.IsGone() && Each.IsWritten(); });
		};
		switch (Window)
		{
		case EWindow::Coins: return Written(CoinLines);
		case EWindow::Worth: return Written(WorthLines);
		case EWindow::Paid: return Written(PaidLines);
		default: return true;
		}
	}

	bool FClassicShopView::AreCoinsStill() const { return Brightness == Bright; }

	FClassicShopView::FPoint FClassicShopView::CoinAt(std::size_t Kind) { return {CoinX + CoinsApart * static_cast<float>(Kind), CoinY}; }

	void FClassicShopView::Step(const FClassicShop& Shop, FClassicWorld& World, const FClassicPlayer& Her)
	{
		for (std::size_t Index = 0; Index < Frames.size(); ++Index)
		{
			const EState State = Shop.StateOf(static_cast<EWindow>(Index));
			Entered[Index] = State != Seen[Index];
			Seen[Index] = State;
			if (State == EState::Shut) { continue; }
			// Open, it goes on as it opened.
			const int32 Wanted = State == EState::Shuts ? Shutting[Index] : Opening[Index];
			if (Frames[Index].Animation != Wanted || (Entered[Index] && State != EState::Open)) { Frames[Index].SetAnimation(Wanted, 0.0f, nullptr); }
		}
		StepGoods(Shop);
		StepCoins(Shop, Her.Purse);
		const auto TellLines = [&](EWindow Window, auto&& Tells, std::vector<FClassicFigures>& Figures)
		{
			const EState State = Shop.StateOf(Window);
			const bool bBegun = Entered[static_cast<std::size_t>(Window)];
			if (State == EState::Opens && bBegun) { Tells(true); }
			else if (State == EState::Open) { Tells(false); }
			else if (State == EState::Shuts && bBegun)
			{
				for (FClassicFigures& Each : Figures) { Each.Clear(); }
			}
		};
		TellLines(EWindow::Worth, [&](bool bComes) { TellWorth(Shop, Her.Purse, bComes); }, WorthLines);
		TellLines(EWindow::Paid, [&](bool bComes) { TellPaid(Shop, Her.Purse, bComes); }, PaidLines);
		for (std::vector<FClassicFigures>* Figures : {&Costs, &CoinLines, &WorthLines, &PaidLines})
		{
			for (FClassicFigures& Each : *Figures) { Each.Step(World.Random); }
		}
	}

	void FClassicShopView::StepGoods(const FClassicShop& Shop)
	{
		const EState State = Shop.StateOf(EWindow::Goods);
		if (State == EState::Shuts && Entered[static_cast<std::size_t>(EWindow::Goods)])
		{
			for (FClassicFigures& Each : Costs) { Each.Clear(); }
			Named.fill(-1);
			for (std::optional<FClassicPen::FWords>& Each : Names) { Each.reset(); }
		}
		if (State != EState::Open) { return; }
		const std::span<const FClassicWare> Goods = Shop.Goods();
		for (std::size_t Line = 0; Line < Lines; ++Line)
		{
			const std::size_t Ware = static_cast<std::size_t>(Shop.FirstShown()) + Line;
			if (Goods.size() <= Ware) { continue; }
			const FClassicItemRecord* const Is = FindClassicItem(Goods[Ware].Item);
			const int32 Name = Is != nullptr ? Is->Name : -1;
			if (Name != Named[Line])
			{
				Named[Line] = Name;
				Names[Line] = Pen.Letter(0 <= Name ? Pen.Message(Name) : std::string(), LinesView, true);
			}
			Costs[Line].Set(CostText(Shop.PriceOf(Ware), Shop.Counts()[Ware]));
		}
	}

	void FClassicShopView::TellCoins(const FClassicPurse& Purse, bool bComes)
	{
		for (std::size_t Kind = 0; Kind < Kinds; ++Kind)
		{
			Tell(CoinLines[Kind * 2], ClassicNumberText("%3dG", FClassicPurse::WorthOf(Kind)), bComes);
			Tell(CoinLines[Kind * 2 + 1], ClassicNumberText("x%d", Purse.PaidOf(Kind)), bComes);
		}
	}

	void FClassicShopView::TellWorth(const FClassicShop& Shop, const FClassicPurse& Purse, bool bComes)
	{
		Tell(WorthLines[0], ClassicNumberText("%6dG", Purse.Worth()), bComes);
		Tell(WorthLines[1], ClassicNumberText("%6dG", Shop.Price), bComes);
	}

	void FClassicShopView::TellPaid(const FClassicShop& Shop, const FClassicPurse& Purse, bool bComes)
	{
		const int32 Paid = Purse.Paid(), Back = std::max(0, Paid - Shop.Price);
		Tell(PaidLines[0], ClassicNumberText("%6dG", Paid), bComes);
		Tell(PaidLines[1], ClassicNumberText("%6dG", Back), bComes);
		PaidLines[0].Tint(Paid < Shop.Price ? Unpaid : White);
		PaidLines[1].Tint(0 < Back ? Changed : White);
	}

	void FClassicShopView::StepCoins(const FClassicShop& Shop, const FClassicPurse& Purse)
	{
		const EState State = Shop.StateOf(EWindow::Coins);
		const bool bBegun = Entered[static_cast<std::size_t>(EWindow::Coins)];
		if (State == EState::Opens && bBegun)
		{
			TellCoins(Purse, true);
			Bright = FadesFor;
			for (std::size_t Kind = 0; Kind < Kinds; ++Kind) { Counted[Kind] = Purse.PaidOf(Kind); }
		}
		else if (State == EState::Open)
		{
			TellCoins(Purse, false);
			// Until she has paid, each coin paid out or taken back flies.
			for (std::size_t Kind = 0; Kind < Kinds; ++Kind)
			{
				const int32 Now = Purse.PaidOf(Kind);
				if (Now != Counted[Kind] && !Shop.bPaid)
				{
					const bool bBack = Now < Counted[Kind];
					WentBack[Kind] = bBack;
					FFlying& Coin = Flying.emplace_back();
					Coin.Kind = Kind;
					Coin.bBack = bBack;
					Coin.At = bBack ? CoinAt(Kind) : HerAt;
					Coin.Goal = bBack ? HerAt : CoinAt(Kind);
					Plays(bBack ? SoundOfBack : SoundOfPaying);
				}
				Counted[Kind] = Now;
			}
		}
		else if (State == EState::Shuts && bBegun)
		{
			for (FClassicFigures& Each : CoinLines) { Each.Clear(); }
			Bright = 0;
		}
		if (Brightness != Bright) { Brightness += Brightness < Bright ? 1 : -1; }
		// Each goes on to where her hand was, or to its kind's coin; until it is there, has faded, or another of its kind went the other way.
		std::erase_if(Flying, [this](FFlying& Coin)
		{
			const FPoint By{(Coin.Goal[0] - Coin.At[0]) * FliesShare, (Coin.Goal[1] - Coin.At[1]) * FliesShare};
			Coin.At = {Coin.At[0] + By[0], Coin.At[1] + By[1]};
			++Coin.Steps;
			return std::hypot(By[0], By[1]) < Least || WentBack[Coin.Kind] != Coin.bBack
				|| FadesFrom + FadesFor <= Coin.Steps;
		});
	}

	void FClassicShopView::DrawCoin(FDisplayList& List, FClassicPicture& Picture, int32 Drawing, const FPoint& At, uint8 Alpha, uint32 View)
	{
		if (Picture.Sprite.Set == nullptr) { Picture.Use(Things); }
		Picture.Change(Drawing);
		Picture.Sprite.Matrix = FMatrix44::Identity();
		Picture.Sprite.Matrix.Rows[3] = {At[0], At[1], 0.0f, 1.0f};
		Picture.Sprite.DisplayList = static_cast<uint8>(View);
		Picture.Sprite.Colours[0] = {255, 255, 255, Alpha};
		Picture.Pose(false);
		QueueSpriteDraws(List, Picture.Sprite, Picture.Look, Picture.Picture);
	}

	void FClassicShopView::Draw(FDisplayList& List, const FClassicShop& Shop, const FClassicWorld& World, const FClassicPlayer& Her)
	{
		const FPoint Hand = Her.MarkedPoint().value_or(Her.Place);
		HerAt = TransformPoint(List.Settings[Her.Layer].View, World.Around(Hand[0]), Hand[1]);
		for (std::size_t Index = 0; Index < Frames.size(); ++Index)
		{
			if (Shop.StateOf(static_cast<EWindow>(Index)) != EState::Shut) { Pen.Draw(List, Frames[Index]); }
		}
		const auto Pointer = [&](FSprite& Sprite, float Y)
		{
			Sprite.Matrix.Rows[3] = {0.0f, Y, 0.0f, 1.0f};
			Pen.Draw(List, Sprite);
		};
		if (Shop.StateOf(EWindow::Menu) == EState::Open) { Pointer(MenuPointer, Shop.PointerAt(EWindow::Menu)); }
		if (Shop.StateOf(EWindow::Goods) == EState::Open)
		{
			Pointer(GoodsPointer, Shop.PointerAt(EWindow::Goods));
			if (0 < Shop.FirstShown()) { Pen.Draw(List, MoreAbove); }
			if (static_cast<std::size_t>(Shop.FirstShown()) + Lines < Shop.Goods().size()) { Pen.Draw(List, MoreBelow); }
			for (std::size_t Line = 0; Line < Lines; ++Line)
			{
				if (Names[Line]) { Pen.Draw(List, *Names[Line], NameX, NameY + NamesApart * static_cast<float>(Line)); }
			}
		}
		for (FClassicFigures& Each : Costs) { Each.Draw(List); }
		if (Shop.StateOf(EWindow::Coins) != EState::Shut)
		{
			for (std::size_t Kind = 0; Kind < Kinds; ++Kind)
			{
				DrawCoin(List, Coins[Kind], FirstCoin + OfEachCoin * static_cast<int32>(Kind), CoinAt(Kind), AlphaOf(Brightness), LinesView);
			}
		}
		for (std::vector<FClassicFigures>* Figures : {&CoinLines, &WorthLines, &PaidLines})
		{
			for (FClassicFigures& Each : *Figures) { Each.Draw(List); }
		}
		for (FFlying& Coin : Flying)
		{
			const uint8 Alpha = Coin.Steps < FadesFrom ? uint8{255} : AlphaOf(FadesFor - (Coin.Steps - FadesFrom));
			DrawCoin(List, Coin.Picture, FirstFlying + OfEachCoin * static_cast<int32>(Coin.Kind), Coin.At, Alpha, FlyingView);
		}
	}
}
