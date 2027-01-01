#include "Presentation/FrameMotion.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <utility>

namespace Psypher::Presentation
{
	namespace
	{
		using Simulation::FMatrix44;
		using FPoint = std::array<double, 2>;

		/** The farthest over the screen, in its pixels, that one sprite goes in a step; and that a thing known by its look alone does.
		 * Farther, it has been put elsewhere. */
		constexpr double FarthestMove = 260.0, FarthestAlike = 96.0;

		double Dot(const FPoint& A, const FPoint& B) { return A[0] * B[0] + A[1] * B[1]; }
		double Cross(const FPoint& A, const FPoint& B) { return A[0] * B[1] - A[1] * B[0]; }
		double Between(double A, double B, double Part) { return A + (B - A) * Part; }
		FPoint Between(const FPoint& A, const FPoint& B, double Part) { return {Between(A[0], B[0], Part), Between(A[1], B[1], Part)}; }
		double Distance(const FPoint& A, const FPoint& B) { return std::hypot(B[0] - A[0], B[1] - A[1]); }

		/** How a drawing's plane lies on another: its two axes and its origin there. */
		struct FPlane
		{
			FPoint X{1.0, 0.0}, Y{0.0, 1.0}, Origin{};

			double Area() const { return Cross(X, Y); }
			FPoint Along(const FPoint& At) const { return {At[0] * X[0] + At[1] * Y[0], At[0] * X[1] + At[1] * Y[1]}; }
			FPoint Place(const FPoint& At) const
			{
				const FPoint Off = Along(At);
				return {Off[0] + Origin[0], Off[1] + Origin[1]};
			}
			bool operator==(const FPlane&) const = default;
		};

		FPlane PlaneOf(const FMatrix44& Matrix)
		{
			const auto Row = [&Matrix](std::size_t Index) { return FPoint{Matrix.Rows[Index][0], Matrix.Rows[Index][1]}; };
			return {Row(0), Row(1), Row(3)};
		}

		void SetPlane(FMatrix44& Matrix, const FPlane& Plane)
		{
			const auto SetRow = [&Matrix](std::size_t Index, const FPoint& Row)
			{
				Matrix.Rows[Index][0] = static_cast<float>(Row[0]);
				Matrix.Rows[Index][1] = static_cast<float>(Row[1]);
			};
			SetRow(0, Plane.X);
			SetRow(1, Plane.Y);
			SetRow(3, Plane.Origin);
		}

		FPlane Through(const FPlane& First, const FPlane& Then) { return {Then.Along(First.X), Then.Along(First.Y), Then.Place(First.Origin)}; }

		/** Back through a plane that has an area. */
		FPlane Inverse(const FPlane& Plane)
		{
			const double Area = Plane.Area();
			FPlane Back{{Plane.Y[1] / Area, -Plane.X[1] / Area}, {-Plane.Y[0] / Area, Plane.X[0] / Area}, {}};
			const FPoint Off = Back.Along(Plane.Origin);
			Back.Origin = {-Off[0], -Off[1]};
			return Back;
		}

		/** Part of the way from one to the other: moved straight, turned the shorter way round and scaled. */
		FPlane Toward(const FPlane& From, const FPlane& To, double Part)
		{
			FPlane Out{From.X, From.Y, Between(From.Origin, To.Origin, Part)};
			if (From.Area() * To.Area() <= 0.0)
			{
				// Turned over, or no size at all: it is as it was until the step that makes it so.
				return Out;
			}
			constexpr double Turn = 6.283185307179586;
			const double TurnX = std::atan2(Cross(From.X, To.X), Dot(From.X, To.X));
			double TurnY = std::atan2(Cross(From.Y, To.Y), Dot(From.Y, To.Y));
			TurnY -= std::round((TurnY - TurnX) / Turn) * Turn;
			const auto Swing = [Part](const FPoint& Axis, const FPoint& Goal, double Angle)
			{
				const double Scale = Between(1.0, std::sqrt(Dot(Goal, Goal) / Dot(Axis, Axis)), Part);
				const double C = std::cos(Angle * Part) * Scale, S = std::sin(Angle * Part) * Scale;
				return FPoint{Axis[0] * C - Axis[1] * S, Axis[0] * S + Axis[1] * C};
			};
			Out.X = Swing(From.X, To.X, TurnX);
			Out.Y = Swing(From.Y, To.Y, TurnY);
			return Out;
		}

		/** A view in two frames: how what stands in it lies on the screen in each. */
		struct FViewMotion
		{
			FPlane From, To, Back;
			/** It shows its things at all; it is another place it shows now. */
			bool bShows = false, bCut = false;

			FViewMotion(const FViewSettings& First, const FViewSettings& Second) : From(PlaneOf(First.Pixels)), To(PlaneOf(Second.Pixels))
			{
				bShows = From.Area() != 0.0 && To.Area() != 0.0;
				if (bShows)
				{
					Back = Inverse(From);
				}
				bCut = Second.bCut || From.Area() * To.Area() <= 0.0 || FarthestMove < Distance(From.Origin, To.Origin);
			}
		};

		/** An item's matrix; none for those that have no place. */
		template <typename TItem>
		auto WorldOf(TItem& Item) -> decltype(&std::get<FSpriteDrawItem>(Item).World)
		{
			return std::visit([](auto& Each) -> decltype(&std::get<FSpriteDrawItem>(Item).World)
			{
				if constexpr (requires { Each.World; }) { return &Each.World; }
				else { return nullptr; }
			}, Item);
		}

		/** Where an item is, for its nearness to another: a sprite's origin, the middle of what others hold. */
		FPoint MiddleOf(const FDisplayItem& Item)
		{
			FPoint Sum{};
			double Count = 0.0;
			const auto Add = [&](double X, double Y) { Sum[0] += X; Sum[1] += Y; Count += 1.0; };
			if (const auto* Shape = std::get_if<FShapeDrawItem>(&Item))
			{
				std::ranges::for_each(Shape->Vertices, [&Add](const FShapeVertex& Vertex) { Add(Vertex.Position[0], Vertex.Position[1]); });
			}
			else if (const auto* Text = std::get_if<FTextDrawItem>(&Item))
			{
				std::ranges::for_each(Text->Glyphs, [&Add](const FTextGlyph& Glyph) { Add(Glyph.Corners[0][0], Glyph.Corners[0][1]); });
			}
			return Count == 0.0 ? Sum : FPoint{Sum[0] / Count, Sum[1] / Count};
		}

		FPoint OnScreen(const FDisplayItem& Item, const FPlane& View)
		{
			return View.Place(PlaneOf(*WorldOf(Item)).Place(MiddleOf(Item)));
		}

		/** The same text, though one may have more of it written. */
		bool SameLetters(const FTextDrawItem& A, const FTextDrawItem& B)
		{
			const std::size_t Both = std::min(A.Glyphs.size(), B.Glyphs.size());
			return A.Picture == B.Picture && Both != 0 && std::ranges::equal(A.Glyphs.first(Both), B.Glyphs.first(Both),
				[](const FTextGlyph& One, const FTextGlyph& Other) { return One.Page == Other.Page && One.Texels == Other.Texels; });
		}

		/** Two shapes show the same of their picture, though one may show less of it, or have it go by. Things that lie upon each other
		 * have each a part of its own in a picture of many. */
		bool ShowTheSame(const FShapeDrawItem& A, const FShapeDrawItem& B)
		{
			if (!A.Texture || (A.Flags & ShapeDrawFlags::Normalized) != 0)
			{
				return true;
			}
			const auto Reach = [](const FShapeDrawItem& Of, std::size_t Axis)
			{
				const auto [Least, Most] = std::ranges::minmax(Of.Vertices, {}, [Axis](const FShapeVertex& Each) { return Each.Texel[Axis]; });
				return std::pair{Least.Texel[Axis], Most.Texel[Axis]};
			};
			for (std::size_t Axis = 0; Axis < 2; ++Axis)
			{
				const auto Own = Reach(A, Axis), Other = Reach(B, Axis);
				if (Own != Other && (Own.second <= Other.first || Other.second <= Own.first)) { return false; }
			}
			return true;
		}

		/** Two items that may be the same thing a step apart. */
		bool Alike(const FDisplayItem& A, const FDisplayItem& B)
		{
			if (A.index() != B.index())
			{
				return false;
			}
			if (const auto* Sprite = std::get_if<FSpriteDrawItem>(&A))
			{
				const auto& Other = std::get<FSpriteDrawItem>(B);
				return Sprite->Animation == Other.Animation && Sprite->Source.Sequence == Other.Source.Sequence
					&& Sprite->Picture == Other.Picture && Sprite->Blend == Other.Blend;
			}
			if (const auto* Shape = std::get_if<FShapeDrawItem>(&A))
			{
				const auto& Other = std::get<FShapeDrawItem>(B);
				return Shape->Kind == Other.Kind && Shape->Blend == Other.Blend && Shape->Flags == Other.Flags
					&& Shape->Texture == Other.Texture && Shape->Vertices.size() == Other.Vertices.size()
					&& (Shape->Vertices.empty() || ShowTheSame(*Shape, Other));
			}
			if (const auto* Text = std::get_if<FTextDrawItem>(&A))
			{
				return SameLetters(*Text, std::get<FTextDrawItem>(B));
			}
			return false;
		}

		/** The same for all that are alike, and seldom for others. */
		uint64 KinOf(const FDisplayItem& Item)
		{
			uint64 Kin = Item.index();
			const auto Add = [&Kin](uint64 Part)
			{
				Kin = (Kin ^ Part) * 0x9E3779B97F4A7C15u;
				Kin ^= Kin >> 32;
			};
			if (const auto* Sprite = std::get_if<FSpriteDrawItem>(&Item))
			{
				Add(reinterpret_cast<std::uintptr_t>(Sprite->Animation));
				Add(static_cast<uint64>(Sprite->Picture) << 32 | Sprite->Source.Sequence);
				Add(static_cast<uint32>(Sprite->Blend));
			}
			else if (const auto* Shape = std::get_if<FShapeDrawItem>(&Item))
			{
				Add(static_cast<uint64>(Shape->Kind) << 32 | static_cast<uint32>(Shape->Blend));
				Add(static_cast<uint64>(Shape->Flags) << 32 | static_cast<uint32>(Shape->Vertices.size()));
				if (Shape->Texture) { Add(static_cast<uint64>(Shape->Texture->Set) << 32 | static_cast<uint32>(Shape->Texture->Index)); }
			}
			else if (const auto* Text = std::get_if<FTextDrawItem>(&Item))
			{
				Add(Text->Picture.value_or(0));
			}
			return Kin;
		}

		/** Where the items of a list are on the screen, those of a kin from left to right: the nearest to a place is found without a look
		 * at each, for a swarm's lights leave trails of a thousand pieces. */
		class FPlaces
		{
		public:
			struct FNearest
			{
				double Off = FarthestAlike;
				int32 Index = -1;
			};

			void Add(uint64 Kin, const FPoint& Place, int32 Index)
			{
				if (std::isfinite(Place[0])) { ByKin[Kin].push_back({Place, Index}); }
			}

			void Sort()
			{
				for (auto& [Kin, All] : ByKin) { std::ranges::sort(All, {}, &FPlaced::Across); }
			}

			/** One that may be it and is nearer than the nearest until now, or as near and earlier in its list, takes its place. All are so
			 * much farther than they lie. */
			template <typename TMay>
			void Look(uint64 Kin, const FPoint& From, double Farther, const TMay& May, FNearest& Nearest) const
			{
				const auto Found = ByKin.find(Kin);
				if (Found == ByKin.end())
				{
					return;
				}
				const std::vector<FPlaced>& All = Found->second;
				const auto GoesOn = [&](const FPlaced& Each)
				{
					if (Nearest.Off < std::fabs(Each.Across() - From[0]) + Farther) { return false; }
					const double Off = Distance(Each.Place, From) + Farther;
					if ((Off < Nearest.Off || (Off == Nearest.Off && Each.Index < Nearest.Index)) && May(static_cast<std::size_t>(Each.Index)))
					{
						Nearest = {Off, Each.Index};
					}
					return true;
				};
				const auto Middle = std::ranges::lower_bound(All, From[0], {}, &FPlaced::Across);
				for (auto Right = Middle; Right != All.end() && GoesOn(*Right); ++Right) {}
				for (auto Left = Middle; Left != All.begin() && GoesOn(*--Left);) {}
			}

		private:
			struct FPlaced
			{
				FPoint Place;
				int32 Index;

				double Across() const { return Place[0]; }
			};
			std::unordered_map<uint64, std::vector<FPlaced>> ByKin;
		};

		/** The items of a view's two lists paired: each sprite's tracks with themselves, the nearest of their copies; then what is alike and
		 * nearest to each other. */
		std::vector<int32> Pair(const std::vector<FDisplayItem>& First, const std::vector<FDisplayItem>& Second, const FViewMotion& View)
		{
			std::vector<int32> Partners(First.size(), -1);
			std::vector<int32> Scissors;
			std::unordered_map<uint64, std::vector<int32>> ByTrack;
			std::vector<bool> Taken(Second.size());
			std::vector<FPoint> Places(Second.size());
			const auto TrackOf = [](const FDisplayItem& Item)
			{
				const auto* Sprite = std::get_if<FSpriteDrawItem>(&Item);
				return Sprite == nullptr ? uint64{0} : static_cast<uint64>(Sprite->Source.Sprite) << 16 | Sprite->Source.Track;
			};
			for (std::size_t Index = 0; Index < Second.size(); ++Index)
			{
				if (std::holds_alternative<FScissorItem>(Second[Index])) { Scissors.push_back(static_cast<int32>(Index)); }
				if (WorldOf(Second[Index]) == nullptr) { Taken[Index] = true; continue; }
				Places[Index] = OnScreen(Second[Index], View.To);
				if (const uint64 Track = TrackOf(Second[Index]); Track >> 16 != 0) { ByTrack[Track].push_back(static_cast<int32>(Index)); }
			}

			std::size_t Cut = 0;
			std::vector<int32> Left;
			// Where each was on the screen, and where it would be had it stood still in its view: what goes along with neither is near one.
			std::vector<FPoint> At(First.size()), Stood(First.size());
			constexpr double StandsFirst = 1.0;
			const auto Away = [&](std::size_t Own, std::size_t Other)
			{
				return std::min(Distance(Stood[Own], Places[Other]), Distance(At[Own], Places[Other]) + StandsFirst);
			};
			for (std::size_t Index = 0; Index < First.size(); ++Index)
			{
				if (std::holds_alternative<FScissorItem>(First[Index]))
				{
					Partners[Index] = Cut < Scissors.size() ? Scissors[Cut] : -1;
					++Cut;
				}
				if (WorldOf(First[Index]) == nullptr) { continue; }
				At[Index] = OnScreen(First[Index], View.From);
				Stood[Index] = View.bCut ? At[Index] : OnScreen(First[Index], View.To);
				int32 Nearest = -1;
				double Least = FarthestMove;
				if (const auto Copies = ByTrack.find(TrackOf(First[Index])); Copies != ByTrack.end())
				{
					for (const int32 Copy : Copies->second)
					{
						const double Off = Away(Index, static_cast<std::size_t>(Copy));
						if (!Taken[static_cast<std::size_t>(Copy)] && Off <= Least) { Nearest = Copy; Least = Off; }
					}
				}
				if (Nearest >= 0) { Partners[Index] = Nearest; Taken[static_cast<std::size_t>(Nearest)] = true; }
				else { Left.push_back(static_cast<int32>(Index)); }
			}
			if (Cut != Scissors.size())
			{
				for (std::size_t Index = 0; Index < First.size(); ++Index)
				{
					if (std::holds_alternative<FScissorItem>(First[Index])) { Partners[Index] = -1; }
				}
			}

			// Each is paired with the one nearest to it that it is itself the nearest to, so that of a swarm the one that went leaves its
			// neighbours theirs; those that lie upon each other come in their order, pass after pass.
			FPlaces Others, OwnStood, OwnAt;
			for (const int32 Own : Left)
			{
				const std::size_t Index = static_cast<std::size_t>(Own);
				const uint64 Kin = KinOf(First[Index]);
				OwnStood.Add(Kin, Stood[Index], Own);
				if (At[Index] != Stood[Index]) { OwnAt.Add(Kin, At[Index], Own); }
			}
			for (std::size_t Index = 0; !Left.empty() && Index < Second.size(); ++Index)
			{
				if (!Taken[Index]) { Others.Add(KinOf(Second[Index]), Places[Index], static_cast<int32>(Index)); }
			}
			for (FPlaces* const Each : {&Others, &OwnStood, &OwnAt}) { Each->Sort(); }
			constexpr int32 Passes = 4;
			for (int32 Pass = 0; Pass < Passes && !Left.empty(); ++Pass)
			{
				const std::size_t Were = Left.size();
				std::erase_if(Left, [&](int32 Own)
				{
					const std::size_t Index = static_cast<std::size_t>(Own);
					const uint64 Kin = KinOf(First[Index]);
					FPlaces::FNearest Other;
					const auto MayBeIt = [&](std::size_t Each) { return !Taken[Each] && Alike(First[Index], Second[Each]); };
					Others.Look(Kin, Stood[Index], 0.0, MayBeIt, Other);
					if (At[Index] != Stood[Index]) { Others.Look(Kin, At[Index], StandsFirst, MayBeIt, Other); }
					if (Other.Index < 0) { return false; }
					const std::size_t Found = static_cast<std::size_t>(Other.Index);
					FPlaces::FNearest Back{Other.Off, Own};
					const auto MayBeIts = [&](std::size_t Each) { return Partners[Each] < 0 && Alike(First[Each], Second[Found]); };
					OwnStood.Look(Kin, Places[Found], 0.0, MayBeIts, Back);
					OwnAt.Look(Kin, Places[Found], StandsFirst, MayBeIts, Back);
					if (Back.Index != Own) { return false; }
					Partners[Index] = Other.Index;
					Taken[Found] = true;
					return true;
				});
				if (Left.size() == Were) { break; }
			}
			return Partners;
		}

		/** Its place so much of the way to the next one's, as they lie on the screen; what stands still is left as it is to the bit. */
		void MoveOn(FMatrix44& World, const FMatrix44& Next, const FViewMotion& View, double Part)
		{
			if (View.From != View.To || PlaneOf(World) != PlaneOf(Next))
			{
				SetPlane(World, Through(Toward(Through(PlaneOf(World), View.From), Through(PlaneOf(Next), View.To), Part), View.Back));
			}
		}

		/** The frames blended, on from where the one step has them to where the next does, over into the next keyframe where that is. */
		void PoseOn(FSpriteDrawItem& Item, const FSpriteDrawItem& Next, double Part)
		{
			if (Item.FrameMode == 0 || !Item.Source.bEveryStep)
			{
				return;
			}
			const auto SetTime = [&Item](double Time)
			{
				const float T = static_cast<float>(Time);
				Item.Progress = {T, T * T, T * T * T};
			};
			const double From = Item.Progress[0], To = Next.Progress[0];
			if (Item.Frames == Next.Frames)
			{
				SetTime(Between(From, To, Part));
				return;
			}
			if (Item.Frames[2] != Next.Frames[1])
			{
				return;
			}
			const double Left = 1.0 - From, Way = (Left + To) * Part;
			if (Way < Left)
			{
				SetTime(From + Way);
				return;
			}
			Item.Frames = Next.Frames;
			Item.FrameMode = Next.FrameMode;
			SetTime(Way - Left);
		}

		void MoveSprite(FSpriteDrawItem& Item, const FSpriteDrawItem& Next, const FViewMotion& View, double Part)
		{
			const FPlane Now = Through(PlaneOf(Item.World), View.From), Then = Through(PlaneOf(Next.World), View.To);
			const FSpriteSource& Source = Item.Source;
			const FSpriteSource& Follows = Next.Source;
			const bool bGoesOn = Item.Animation == Next.Animation && Source.Sequence == Follows.Sequence && 0.0 < Now.Area() * Then.Area()
				&& (Source.Key == Follows.Key ? Item.Progress[0] <= Next.Progress[0] : Source.bMovesOn && Follows.Key == Source.Key + 1);
			if (bGoesOn)
			{
				MoveOn(Item.World, Next.World, View, Part);
				for (std::size_t Edge = 0; Edge < 4; ++Edge)
				{
					Item.Extent[Edge] = Edge < 2 ? std::min(Item.Extent[Edge], Next.Extent[Edge]) : std::max(Item.Extent[Edge], Next.Extent[Edge]);
				}
				PoseOn(Item, Next, Part);
				return;
			}
			// Another drawing comes with the step: until then this one goes along with its sprite.
			const FPoint Was = Through(PlaneOf(Source.Placed), View.From).Origin, Is = Through(PlaneOf(Follows.Placed), View.To).Origin;
			if (Was != Is && Distance(Was, Is) <= FarthestMove)
			{
				FPlane Out = Now;
				Out.Origin = {Now.Origin[0] + (Is[0] - Was[0]) * Part, Now.Origin[1] + (Is[1] - Was[1]) * Part};
				SetPlane(Item.World, Through(Out, View.Back));
			}
		}

		float FloatBetween(float A, float B, double Part) { return static_cast<float>(Between(static_cast<double>(A), static_cast<double>(B), Part)); }

		std::vector<FShapeVertex> VerticesBetween(const FShapeDrawItem& Item, const FShapeDrawItem& Next, double Part)
		{
			// A texture that goes round begins anew with the step.
			constexpr float Farthest = 0.25f;
			std::vector<FShapeVertex> Out(Item.Vertices.begin(), Item.Vertices.end());
			for (std::size_t Index = 0; Index < Out.size(); ++Index)
			{
				const FShapeVertex& To = Next.Vertices[Index];
				for (std::size_t Axis = 0; Axis < 3; ++Axis)
				{
					Out[Index].Position[Axis] = FloatBetween(Out[Index].Position[Axis], To.Position[Axis], Part);
				}
				if (std::fabs(To.Texel[0] - Out[Index].Texel[0]) < Farthest && std::fabs(To.Texel[1] - Out[Index].Texel[1]) < Farthest)
				{
					Out[Index].Texel = {FloatBetween(Out[Index].Texel[0], To.Texel[0], Part), FloatBetween(Out[Index].Texel[1], To.Texel[1], Part)};
				}
			}
			return Out;
		}

		std::vector<FTextGlyph> GlyphsBetween(const FTextDrawItem& Item, const FTextDrawItem& Next, double Part)
		{
			std::vector<FTextGlyph> Out(Item.Glyphs.begin(), Item.Glyphs.end());
			for (std::size_t Index = 0; Index < std::min(Out.size(), Next.Glyphs.size()); ++Index)
			{
				for (std::size_t Corner = 0; Corner < 4; ++Corner)
				{
					for (std::size_t Axis = 0; Axis < 2; ++Axis)
					{
						Out[Index].Corners[Corner][Axis] = FloatBetween(Out[Index].Corners[Corner][Axis],
							Next.Glyphs[Index].Corners[Corner][Axis], Part);
					}
				}
			}
			return Out;
		}
	}

	void FFrameMotion::Take(FDisplayFrame&& Frame)
	{
		Before.reset();
		// A frame a picture is kept of is shown as it is, and drawn but once.
		const bool bKept = Frame.KeepsPicture() || After.KeepsPicture();
		if (std::exchange(bFollows, true) && !bKept)
		{
			Before = std::move(After);
		}
		After = std::move(Frame);
		bPaired = false;
	}

	void FFrameMotion::PairItems()
	{
		for (std::size_t View = 0; View < DisplayViewCount; ++View)
		{
			Partners[View].clear();
			if (!Before || Before->OrderedViews[View].Items.empty())
			{
				continue;
			}
			const FDisplayView& First = Before->OrderedViews[View];
			const FDisplayView& Second = After.OrderedViews[View];
			const FViewMotion Motion(First.Settings, Second.Settings);
			Partners[View] = Motion.bShows && !Second.Settings.bCut && Before->Span.Width == After.Span.Width ? Pair(First.Items, Second.Items, Motion)
				: std::vector<int32>(First.Items.size(), -1);
		}
	}

	FDisplayFrame FFrameMotion::At(float Part)
	{
		const FDisplayFrame& First = Before ? *Before : After;
		FDisplayFrame Out;
		Out.Span = First.Span;
		Out.bKeepsPicture = First.bKeepsPicture;
		Out.OrderedViews = First.OrderedViews;
		if (!Before || Part <= 0.0f || Before->Span.Width != After.Span.Width)
		{
			return Out;
		}
		if (!std::exchange(bPaired, true)) { PairItems(); }
		const double Way = std::min(static_cast<double>(Part), 1.0);
		bool bAnyCut = false;
		for (std::size_t View = 0; View < DisplayViewCount; ++View)
		{
			FDisplayView& Shown = Out.OrderedViews[View];
			const FDisplayView& Then = After.OrderedViews[View];
			const FViewMotion Motion(Shown.Settings, Then.Settings);
			if (Shown.Items.empty() || !Motion.bShows)
			{
				continue;
			}
			bAnyCut = bAnyCut || Motion.bCut;
			const bool bMoves = Motion.From != Motion.To;
			const FPlane Along = bMoves && !Motion.bCut ? Through(Toward(Motion.From, Motion.To, Way), Motion.Back) : FPlane();
			for (std::size_t Index = 0; Index < Shown.Items.size(); ++Index)
			{
				FDisplayItem& Item = Shown.Items[Index];
				const int32 Partner = Partners[View][Index];
				const FDisplayItem* Next = Partner < 0 ? nullptr : &Then.Items[static_cast<std::size_t>(Partner)];
				if (Next == nullptr)
				{
					if (FMatrix44* const World = WorldOf(Item); World != nullptr && bMoves && !Motion.bCut)
					{
						SetPlane(*World, Through(PlaneOf(*World), Along));
					}
					continue;
				}
				if (auto* Sprite = std::get_if<FSpriteDrawItem>(&Item))
				{
					MoveSprite(*Sprite, std::get<FSpriteDrawItem>(*Next), Motion, Way);
				}
				else if (auto* Scissor = std::get_if<FScissorItem>(&Item))
				{
					const FScissorItem& To = std::get<FScissorItem>(*Next);
					for (float FScissorItem::* Field : {&FScissorItem::X, &FScissorItem::Y, &FScissorItem::Width, &FScissorItem::Height})
					{
						Scissor->*Field = Scissor->Kind == To.Kind ? FloatBetween(Scissor->*Field, To.*Field, Way) : Scissor->*Field;
					}
					if (Scissor->Kind == static_cast<uint32>(EScissorKind::Pixels))
					{
						// In whole pixels, by its edges: two that share one leave nothing between them.
						const float Right = std::round(Scissor->X + Scissor->Width), Bottom = std::round(Scissor->Y + Scissor->Height);
						Scissor->X = std::round(Scissor->X);
						Scissor->Y = std::round(Scissor->Y);
						Scissor->Width = Right - Scissor->X;
						Scissor->Height = Bottom - Scissor->Y;
					}
				}
				else if (auto* Shape = std::get_if<FShapeDrawItem>(&Item))
				{
					const auto& To = std::get<FShapeDrawItem>(*Next);
					MoveOn(Shape->World, To.World, Motion, Way);
					if (!std::ranges::equal(Shape->Vertices, To.Vertices))
					{
						Shape->Vertices = Out.Vertices.emplace_back(VerticesBetween(*Shape, To, Way));
					}
				}
				else if (auto* Text = std::get_if<FTextDrawItem>(&Item))
				{
					const auto& To = std::get<FTextDrawItem>(*Next);
					MoveOn(Text->World, To.World, Motion, Way);
					Text->Glyphs = Out.Glyphs.emplace_back(GlyphsBetween(*Text, To, Way));
				}
			}
		}
		// Its sides open and close with what moves in it.
		if (!bAnyCut) { Out.Span.Shown = FloatBetween(First.Span.Shown, After.Span.Shown, Way); }
		return Out;
	}
}
