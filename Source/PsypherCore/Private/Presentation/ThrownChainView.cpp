#include "Presentation/ThrownChainView.h"

#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Objects/StagePlaces.h"
#include "Simulation/Shots/ThrownChain.h"
#include "Text/GameTables.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Presentation
{
	namespace
	{
		using FPlace = std::array<float, 2>;

		constexpr int32 ChainLayer = 3;
		constexpr float LinkLength = 40.0f, HalfWidth = 3.75f;
		/** A link's texels, and the length of them after which the picture repeats. */
		constexpr float LinkLeft = 3.0f, LinkRight = 18.0f, LinkTop = 47.0f, LinkBottom = 111.0f, Repeats = 15.0f;

		/** A straight run of links: where it begins and the way it goes. */
		struct FStretch
		{
			FPlace From{}, Way{};
			float Length = 0.0f, Cosine = 1.0f, Sine = 0.0f;

			FStretch(FPlace InFrom, FPlace To) : From(InFrom)
			{
				const FPlace Gap{To[0] - From[0], To[1] - From[1]};
				Length = std::sqrt(Gap[0] * Gap[0] + Gap[1] * Gap[1]);
				constexpr float Epsilon = 1.1920929e-07f;
				if (Epsilon <= Length)
				{
					Way = {Gap[0] * (1.0f / Length), Gap[1] * (1.0f / Length)};
				}
				// A link stands upright in the picture.
				constexpr float Upright = -1.5707964f;
				const float Direction = static_cast<float>(Simulation::TableArctangent(Way[1], Way[0])) * 9.58738e-05f;
				const FPlace Turned = Simulation::TableWay(GameQuarterSine(), Direction - Upright);
				Cosine = Turned[0];
				Sine = Turned[1];
			}

			int32 WholeLinks() const { return static_cast<int32>(Length / LinkLength); }
		};

		struct FChainDraw
		{
			FDisplayList& List;
			uint32 View;
			const FRefinedObjects& Objects;
			uint32 Picture;
			int32 Blend;
			float Run;

			/** One link, so long, at a place along a stretch; its opacity at its far end and its near one. */
			void Link(const FStretch& Stretch, int32 Number, float Long, uint8 Far, uint8 Near) const
			{
				const float Along = static_cast<float>(Number);
				const float X = Objects.NearerTheView(Stretch.From[0] + Along * Stretch.Way[0] * LinkLength);
				const float Y = Stretch.From[1] + Along * Stretch.Way[1] * LinkLength;
				const float Top = LinkTop - Run, Bottom = LinkTop + (LinkBottom - LinkTop) * (Long / LinkLength) - Run;
				const auto Corner = [&](float Across, float Down, float U, float V, uint8 Alpha)
				{
					return FShapeVertex{{X + (Across * Stretch.Cosine - Down * Stretch.Sine),
						Y + (Across * Stretch.Sine + Down * Stretch.Cosine), 0.0f}, {255, 255, 255, Alpha}, {U, V}};
				};
				const std::array<FShapeVertex, 4> Vertices{Corner(-HalfWidth, -Long, LinkLeft, Top, Far),
					Corner(HalfWidth, -Long, LinkRight, Top, Far), Corner(HalfWidth, 0.0f, LinkRight, Bottom, Near),
					Corner(-HalfWidth, 0.0f, LinkLeft, Bottom, Near)};
				FShapeDrawItem Item;
				Item.Kind = static_cast<uint32>(EShapeKind::TriangleFan);
				Item.Blend = Blend;
				Item.Texture = FTextureReference{Picture, 0};
				Item.Vertices = Vertices;
				List.Queue(View, ChainLayer, 0, Item);
			}
		};
	}

	void QueueChain(FDisplayList& List, uint32 View, const FThrownChain& Chain, const FRefinedObjects& Objects, uint32 Picture)
	{
		const float Run = Chain.Run - static_cast<float>(static_cast<int32>(Chain.Run / Repeats)) * Repeats;
		const FChainDraw Draw{List, View, Objects, Picture, Chain.bAdded ? 1 : 0, Run};
		FPlace From = Chain.Head;
		for (std::size_t Left = Chain.Places.size(); 0 < Left; --Left)
		{
			const FPlace& Kept = Chain.Places[Chain.bFadesToEnds ? 0 : Left - 1];
			const FPlace To{StagePlaces::NearerX(&Objects.Stage(), From[0], Kept[0]), Kept[1]};
			const FStretch Stretch(From, To);
			const int32 Links = Stretch.WholeLinks();
			if (Chain.bFadesToEnds)
			{
				const int32 Half = Links / 2;
				const auto OpacityAt = [&](int32 End) -> uint8
				{
					const float Share = static_cast<float>(Half - std::abs(Half - End)) / static_cast<float>(Half);
					return static_cast<uint8>(static_cast<float>(Chain.Opacity) * std::max(0.0f, Share));
				};
				for (int32 Number = 0; Number < Links; ++Number)
				{
					Draw.Link(Stretch, Number, LinkLength, Half == 0 ? 255 : OpacityAt(Number), Half == 0 ? 255 : OpacityAt(Number - 1));
				}
				return;
			}
			for (int32 Number = 0; Number < Links; ++Number)
			{
				Draw.Link(Stretch, Number, LinkLength, Chain.Opacity, Chain.Opacity);
			}
			Draw.Link(Stretch, Links, Stretch.Length - static_cast<float>(Links) * LinkLength, Chain.Opacity, Chain.Opacity);
			From = To;
		}
	}
}
