#include "Simulation/StageTints.h"

#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/StageCamera.h"
#include "Simulation/StageItems.h"
#include "Simulation/StageLayers.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>

namespace Psypher
{
	namespace
	{
		constexpr float Endless = 100000.0f;

		/** The shares a triangle's corners have of a place; none outside it, or where it is flat. */
		std::optional<std::array<float, 3>> Shares(const std::array<float, 2>& P, const std::array<float, 2>& A,
			const std::array<float, 2>& B, const std::array<float, 2>& C)
		{
			constexpr float Slack = -0.0001f;
			const float Whole = (A[0] - C[0]) * (B[1] - C[1]) - (A[1] - C[1]) * (B[0] - C[0]);
			if (std::fabs(Whole) < std::numeric_limits<float>::epsilon())
			{
				return std::nullopt;
			}
			const float Of = 1.0f / Whole;
			const float First = Of * ((B[1] - C[1]) * (P[0] - C[0]) - (B[0] - C[0]) * (P[1] - C[1]));
			const float Second = Of * ((P[0] - A[0]) * (C[1] - A[1]) - (P[1] - A[1]) * (C[0] - A[0]));
			const float Third = 1.0f - First - Second;
			if (First < Slack || Second < Slack || Third < Slack)
			{
				return std::nullopt;
			}
			return std::array{First, Second, Third};
		}

		FTintUse UseOf(const FCameraEventFields& Event)
		{
			FTintUse Use;
			for (const FCameraEventCorner& Corner : Event.Corners)
			{
				Use.bRate |= std::numeric_limits<float>::epsilon() <= std::fabs(Corner.AnimeRate);
				Use.bColours |= Corner.Color != FItemColour{255, 255, 255, 255};
				Use.bFogs |= Corner.FogColor.Alpha != 0;
			}
			return Use;
		}
	}

	FTintArea::FTintArea(const FCameraEventFields& Event, float InLoop) : Corners(Event.Corners), Loop(InLoop)
	{
		const auto& P = Corners;
		Left = Top = Endless;
		Right = Bottom = -Endless;
		for (const FCameraEventCorner& Corner : Corners)
		{
			Left = std::min(Left, Corner.Point[0]);
			Top = std::min(Top, Corner.Point[1]);
			Right = std::max(Right, Corner.Point[0]);
			Bottom = std::max(Bottom, Corner.Point[1]);
		}
		Middle = {(Left + Right) * 0.5f, (Top + Bottom) * 0.5f};
		// Either is so only of a box that stands straight that way.
		bAlong = Event.IgnoreY && P[0].Point[0] == P[3].Point[0] && P[1].Point[0] == P[2].Point[0];
		bUp = Event.IgnoreX && P[0].Point[1] == P[1].Point[1] && P[2].Point[1] == P[3].Point[1];
		bOneOpacity = std::ranges::all_of(P, [&P](const auto& Corner) { return Corner.Color.Alpha == P[0].Color.Alpha; });
		bOneFog = std::ranges::all_of(P, [&P](const auto& Corner) { return Corner.FogColor.Alpha == P[0].FogColor.Alpha; });
	}

	std::array<float, 2> FTintArea::Near(std::array<float, 2> Place) const
	{
		if (Loop == Endless)
		{
			return Place;
		}
		float X = Simulation::Fmodf(Place[0], Loop);
		const float Across = X - Middle[0], Half = Loop * 0.5f;
		X = Half < Across ? X - Loop : Across < -Half ? Loop + X : X;
		return {X, Place[1]};
	}

	FStageTint FTintArea::Mixed(std::span<const std::size_t> Of, std::span<const float> Shared) const
	{
		const auto Channel = [&](const auto& Read)
		{
			int32 Sum = 0;
			for (std::size_t I = 0; I < Of.size(); ++I)
			{
				const float Part = Shared[I] * (static_cast<float>(Read(Corners[Of[I]])) * 0.003921569f) * 255.0f;
				Sum = std::min(Sum + std::clamp(Simulation::TruncateToInt32(Part), 0, 255), 255);
			}
			return static_cast<uint8>(Sum);
		};
		const auto Colour = [&Channel](FItemColour FCameraEventCorner::* From)
		{
			return FItemColour{Channel([From](const auto& C) { return (C.*From).Red; }),
				Channel([From](const auto& C) { return (C.*From).Green; }),
				Channel([From](const auto& C) { return (C.*From).Blue; }),
				Channel([From](const auto& C) { return (C.*From).Alpha; })};
		};
		FStageTint Tint{0.0f, Colour(&FCameraEventCorner::Color), Colour(&FCameraEventCorner::FogColor), true};
		if (bOneOpacity)
		{
			Tint.Colour.Alpha = Corners[0].Color.Alpha;
		}
		if (bOneFog)
		{
			Tint.Fog.Alpha = Corners[0].FogColor.Alpha;
		}
		return Tint;
	}

	std::optional<FStageTint> FTintArea::Within(std::array<float, 2> Place) const
	{
		if (Place[0] < Left || Right < Place[0] || Place[1] < Top || Bottom < Place[1])
		{
			return std::nullopt;
		}
		if (bAlong || bUp)
		{
			const std::size_t Far = bAlong ? 1 : 3, Axis = bAlong ? 0 : 1;
			const float From = Corners[0].Point[Axis];
			const float Share = (Place[Axis] - From) / (Corners[Far].Point[Axis] - From);
			if (1.0f < Share || Share < 0.0f)
			{
				return std::nullopt;
			}
			FStageTint Tint = Mixed(std::array<std::size_t, 2>{0, Far}, std::array{1.0f - Share, Share});
			Tint.Rate = Corners[0].AnimeRate + Share * (Corners[Far].AnimeRate - Corners[0].AnimeRate);
			return Tint;
		}
		const auto In = [this, &Place](const std::array<std::size_t, 3>& Of) -> std::optional<FStageTint>
		{
			const auto Shared = Shares(Place, Corners[Of[0]].Point, Corners[Of[1]].Point, Corners[Of[2]].Point);
			if (!Shared)
			{
				return std::nullopt;
			}
			FStageTint Tint = Mixed(Of, *Shared);
			for (std::size_t I = 0; I < Of.size(); ++I)
			{
				Tint.Rate += (*Shared)[I] * Corners[Of[I]].AnimeRate;
			}
			return Tint;
		};
		const std::optional<FStageTint> Tint = In({0, 1, 3});
		return Tint ? Tint : In({1, 2, 3});
	}

	std::optional<FStageTint> FTintArea::At(std::span<const FTintArea> Areas, std::array<float, 2> Place)
	{
		const FTintArea* Nearest = nullptr;
		std::array<float, 2> NearIt{};
		float Least = 1e10f;
		for (const FTintArea& Area : Areas)
		{
			const std::array<float, 2> Near = Area.Near(Place);
			if (const std::optional<FStageTint> Tint = Area.Within(Near))
			{
				return Tint;
			}
			const float Across = Area.Middle[0] - Near[0], Down = Area.Middle[1] - Near[1];
			const float Away = Across * Across + Down * Down;
			if (Away < Least)
			{
				Least = Away;
				Nearest = &Area;
				NearIt = Near;
			}
		}
		if (Nearest == nullptr)
		{
			return std::nullopt;
		}
		const bool bBeside = NearIt[0] < Nearest->Left || Nearest->Right < NearIt[0];
		const std::size_t Past = bBeside ? (Nearest->Middle[0] < NearIt[0] ? 1 : 0) : Nearest->Middle[1] <= NearIt[1] ? 2 : 0;
		const FCameraEventCorner& Corner = Nearest->Corners[Past];
		return FStageTint{Corner.AnimeRate, Corner.Color, Corner.FogColor, false};
	}

	void FStageTints::Rebuild(const FStageLayers& Stage, const FStageCameraLayout& Layout)
	{
		Bodies.clear();
		Layers.clear();
		Driven.clear();
		const auto LoopOf = [&Layout](std::size_t View)
		{
			const bool bLoops = 0 < View && View <= Layout.Lanes.size() && Layout.Lanes[View - 1].LoopLane;
			return bLoops ? Layout.Lanes[View - 1].LoopX : Endless;
		};
		const float StageLoop = LoopOf(Layout.CharacterView.value_or(0));
		// The scenery a layer's areas colour: its own, and that of the layers that name it.
		std::map<int32, std::vector<int32>> Scenery, Naming;
		VisitStageItems(Stage.Tree(), [&](const FItem& Item, const FStageItemAssignment& At)
		{
			if (Item.Kind == EItemKind::Sprite)
			{
				Scenery[At.Parent].push_back(At.Index);
			}
			else if (const auto* Layer = std::get_if<FLayerFields>(&Item.Fields))
			{
				if (const int32 Named = Stage.Find(Layer->CeLayerLabel))
				{
					Naming[Named].push_back(At.Index);
				}
			}
		});
		const auto Coloured = [&](int32 Layer)
		{
			std::vector<int32> Items = Scenery[Layer];
			for (const int32 Other : Naming[Layer])
			{
				Items.insert(Items.end(), Scenery[Other].begin(), Scenery[Other].end());
			}
			return Items;
		};
		constexpr std::size_t MostAreas = 64;
		std::map<int32, std::size_t> Seen;
		VisitStageItems(Stage.Tree(), [&](const FItem& Item, const FStageItemAssignment& At)
		{
			const auto* Event = std::get_if<FCameraEventFields>(&Item.Fields);
			if (Event == nullptr)
			{
				return;
			}
			const FStageItemState& State = *Stage.Item(At.Index);
			const FTintArea Area(*Event, Event->LaneCoord ? LoopOf(static_cast<std::size_t>(At.View)) : StageLoop);
			const FItem* Holder = Stage.Definition(At.Parent);
			const bool bInLayer = Holder != nullptr && Holder->Kind == EItemKind::Layer;
			const FTintUse Use = UseOf(*Event);
			if (bInLayer && !State.GroupHidden)
			{
				for (const int32 Sprite : Coloured(At.Parent))
				{
					Use.bRate ? (void)Driven.insert(Sprite) : (void)Driven.erase(Sprite);
				}
			}
			if (Event->ApplyToChara)
			{
				if (State.Active())
				{
					Bodies.push_back(Area);
				}
				return;
			}
			if (!bInLayer)
			{
				return;
			}
			const auto [Found, bNew] = Seen.emplace(At.Parent, Layers.size());
			if (bNew)
			{
				FLayer& Made = Layers.emplace_back();
				Made.FirstArea = At.Index;
				Made.Use = Use;
				if (!State.GroupHidden)
				{
					Made.Scenery = Coloured(At.Parent);
				}
			}
			FLayer& Layer = Layers[Found->second];
			if (Layer.Areas.size() < MostAreas)
			{
				Layer.Areas.push_back(Area);
				Layer.View = Event->LaneCoord ? At.View : StageView;
			}
		});
	}

	void FStageTints::Step(const FMiddle& Middle, const FGive& Give)
	{
		for (FLayer& Layer : Layers)
		{
			const std::optional<FStageTint> Tint = FTintArea::At(Layer.Areas, Middle(Layer.View));
			if (!Tint)
			{
				continue;
			}
			Layer.bHolds = Tint->bInside;
			if (Tint->Rate == Layer.Given.Rate && Tint->Colour == Layer.Given.Colour && Tint->Fog == Layer.Given.Fog)
			{
				continue;
			}
			Layer.Given = *Tint;
			for (const int32 Item : Layer.Scenery)
			{
				Layer.Use.bRate ? (void)Driven.insert(Item) : (void)Driven.erase(Item);
				Give(Item, *Tint, Layer.Use);
			}
		}
	}

	bool FStageTints::Holds(int32 ItemIndex) const
	{
		return std::ranges::any_of(Layers, [ItemIndex](const FLayer& Layer)
		{
			return Layer.FirstArea == ItemIndex && Layer.bHolds;
		});
	}
}
