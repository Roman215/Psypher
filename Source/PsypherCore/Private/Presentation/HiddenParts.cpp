#include "Presentation/HiddenParts.h"

#include <algorithm>
#include <cmath>
#include <ranges>

namespace Psypher::Presentation
{
	namespace
	{
		/** As far apart, in the screen's pixels, may be what is reckoned two ways. */
		constexpr float Slack = 0.01f;
		/** A small window's pixel may be as large as this on the game's screen. */
		constexpr float LargestPixel = 4.0f;

		struct FEdges
		{
			float Left = 0.0f, Top = 0.0f, Right = 0.0f, Bottom = 0.0f;
		};

		FEdges EdgesOf(const FPixelBox& Box)
		{
			return {static_cast<float>(Box.Left), static_cast<float>(Box.Top), static_cast<float>(Box.Right), static_cast<float>(Box.Bottom)};
		}

		FEdges Grown(const FEdges& Box, float By) { return {Box.Left - By, Box.Top - By, Box.Right + By, Box.Bottom + By}; }

		FEdges CutTo(const FEdges& Box, const FEdges& Other)
		{
			return {std::max(Box.Left, Other.Left), std::max(Box.Top, Other.Top), std::min(Box.Right, Other.Right), std::min(Box.Bottom, Other.Bottom)};
		}

		enum class EFilled : uint8 { Not, Partly, Whole };

		/** The screen in cells, each of four by four smaller ones: which of those what is drawn later fills. */
		class FHiddenCells
		{
		public:
			FHiddenCells(float Width, float Height) : Columns(Width), Rows(Height), Hidden(Columns.Count * Rows.Count) {}

			void Clear() { std::ranges::fill(Hidden, uint16{0}); }

			/** Whether all that is on the screen of a box is hidden. */
			bool Hide(const FEdges& Box) const
			{
				const FRun Across = Columns.Touched(Box.Left, Box.Right), Down = Rows.Touched(Box.Top, Box.Bottom);
				for (std::size_t Row = Down.From; Row < Down.End; ++Row)
				{
					for (std::size_t Column = Across.From; Column < Across.End; ++Column)
					{
						if (Hidden[Row * Columns.Count + Column] != Whole) { return false; }
					}
				}
				return true;
			}

			/** The cells a box touches are hidden as far as Fills says of their edges that it fills them. */
			template <typename TFills>
			void Fill(const FEdges& Box, const TFills& Fills)
			{
				const FRun Across = Columns.Touched(Box.Left, Box.Right), Down = Rows.Touched(Box.Top, Box.Bottom);
				for (std::size_t Row = Down.From; Row < Down.End; ++Row)
				{
					for (std::size_t Column = Across.From; Column < Across.End; ++Column)
					{
						uint16& Cell = Hidden[Row * Columns.Count + Column];
						const EFilled Filled = Cell == Whole ? EFilled::Not : Fills(PartOf(Column * Parts, Row * Parts, Parts));
						if (Filled == EFilled::Whole)
						{
							Cell = Whole;
							continue;
						}
						for (std::size_t Part = 0; Filled == EFilled::Partly && Part < Parts * Parts; ++Part)
						{
							const auto Bit = static_cast<uint16>(1u << Part);
							if ((Cell & Bit) == 0 && Fills(PartOf(Column * Parts + Part % Parts, Row * Parts + Part / Parts, 1)) == EFilled::Whole) { Cell |= Bit; }
						}
					}
				}
			}

		private:
			/** The smaller cells of one, across or down; all of its bits. */
			static constexpr std::size_t Parts = 4;
			static constexpr uint16 Whole = 0xFFFF;

			struct FRun
			{
				std::size_t From = 0, End = 0;
			};

			/** The cells one way over the screen. */
			struct FLine
			{
				static constexpr float Side = 24.0f, PartSide = Side / static_cast<float>(Parts);
				float Size = 0.0f;
				std::size_t Count = 0;

				explicit FLine(float InSize) : Size(InSize), Count(static_cast<std::size_t>(std::ceil(InSize / Side))) {}

				/** Before a part of a cell; at the screen's own edges as near them as no pixel's middle lies. */
				float Edge(std::size_t Part) const { return std::clamp(static_cast<float>(Part) * PartSide, 2.0f * Slack, Size - 2.0f * Slack); }
				std::size_t Held(float Cell) const { return static_cast<std::size_t>(std::clamp(Cell, 0.0f, static_cast<float>(Count))); }
				FRun Touched(float From, float To) const
				{
					return From < To ? FRun{Held(std::floor((From - Slack) / Side)), Held(std::floor((To + Slack) / Side) + 1.0f)} : FRun{};
				}
			};

			/** So many smaller cells across and down from one. */
			FEdges PartOf(std::size_t Column, std::size_t Row, std::size_t Size) const { return {Columns.Edge(Column), Rows.Edge(Row), Columns.Edge(Column + Size), Rows.Edge(Row + Size)}; }

			FLine Columns, Rows;
			std::vector<uint16> Hidden;
		};

		/** A corner as the GPU places it: on the screen, how deep of 1, by what it was divided; and its place in the picture. */
		struct FCorner
		{
			float X = 0.0f, Y = 0.0f, Depth = 0.0f, Divisor = 0.0f, U = 0.0f, V = 0.0f;

			bool IsBefore() const { return 0.0f < Divisor; }
		};

		FCorner Placed(const FFramePlan& Plan, const std::array<FNumbers4, 4>& Transform, float X, float Y, float Z)
		{
			const auto Along = [&](std::size_t Row) { return Transform[Row][0] * X + Transform[Row][1] * Y + Transform[Row][2] * Z + Transform[Row][3]; };
			FCorner Corner;
			Corner.Divisor = Along(3);
			Corner.X = (Along(0) / Corner.Divisor * 0.5f + 0.5f) * Plan.ScreenWidth;
			Corner.Y = (0.5f - Along(1) / Corner.Divisor * 0.5f) * Plan.ScreenHeight;
			Corner.Depth = Along(2) / Corner.Divisor;
			return Corner;
		}

		/** The box around corners; none where one lies behind the eye. */
		std::optional<FEdges> Around(std::span<const FCorner> Corners)
		{
			if (Corners.empty() || !std::ranges::all_of(Corners, &FCorner::IsBefore))
			{
				return std::nullopt;
			}
			const auto [Left, Right] = std::ranges::minmax(Corners | std::views::transform(&FCorner::X));
			const auto [Top, Bottom] = std::ranges::minmax(Corners | std::views::transform(&FCorner::Y));
			return FEdges{Left, Top, Right, Bottom};
		}

		/** A sprite's fan: its middle, its four corners in turn and the first again. */
		constexpr std::size_t FanVertices = 6;
		using FFan = std::array<FCorner, FanVertices>;

		const FNumbers4* VertexOf(const FFramePlan& Plan, const FPlannedSprite& Part, std::size_t Vertex)
		{
			return &Plan.SpriteVertices[(Part.FirstVertex + Vertex) * FPlannedSprite::VertexNumbers];
		}

		FFan FanOf(const FFramePlan& Plan, const FPlannedSprite& Part)
		{
			FFan Fan;
			for (std::size_t Vertex = 0; Vertex < FanVertices; ++Vertex)
			{
				const FNumbers4* const Numbers = VertexOf(Plan, Part, Vertex);
				const FNumbers4 &Early = Numbers[0], &Late = Numbers[1], &Texel = Numbers[6];
				const auto Blended = [&](std::size_t Way)
				{
					return Part.Poses == 1 ? Early[Way] : Part.Poses == 2 ? Early[Way] + (Early[Way + 2] - Early[Way]) * Part.Weights[0]
						: Part.Weights[0] * Early[Way] + Part.Weights[1] * Early[Way + 2] + Part.Weights[2] * Late[Way] + Part.Weights[3] * Late[Way + 2];
				};
				Fan[Vertex] = Placed(Plan, Part.Transform, Blended(0), Blended(1), 0.0f);
				Fan[Vertex].U = Texel[0] * Part.InverseTextureSize[0];
				Fan[Vertex].V = Texel[1] * Part.InverseTextureSize[1];
			}
			return Fan;
		}

		/** The least and the most alpha of a part's corners in any of its poses, 1 the whole. */
		std::ranges::minmax_result<float> AlphaOf(const FFramePlan& Plan, const FPlannedSprite& Part)
		{
			constexpr std::size_t FirstColour = 2;
			std::ranges::minmax_result<float> Alpha{255.0f, 0.0f};
			for (std::size_t Vertex = 0; Vertex < FanVertices; ++Vertex)
			{
				for (std::size_t Pose = 0; Pose < static_cast<std::size_t>(Part.Poses); ++Pose)
				{
					const float Here = VertexOf(Plan, Part, Vertex)[FirstColour + Pose][3];
					Alpha = {std::min(Alpha.min, Here), std::max(Alpha.max, Here)};
				}
			}
			return {Alpha.min / 255.0f * Part.MaterialColour[3], Alpha.max / 255.0f * Part.MaterialColour[3]};
		}

		/** Its blend goes by its own alpha: with none it leaves all as it was. */
		constexpr bool BlendsByItsAlpha(int32 Blend) { return (0 <= Blend && Blend <= 2) || Blend == 6; }
		constexpr bool LaysOver(int32 Blend) { return Blend == 0 || Blend == 6; }

		/** A part laid evenly on a parallelogram of the screen, turned or straight. */
		struct FLaid
		{
			/** Its first corner, and how far along its two ways from there a pixel goes, 1 their ends. */
			float X = 0.0f, Y = 0.0f;
			std::array<float, 2> Across{}, Down{};
			/** As near its ends, along its ways, it is not counted on. */
			float AcrossEdge = 0.0f, DownEdge = 0.0f;
			/** Its picture at the first corner, and by the whole of each way. */
			std::array<float, 2> Texel{}, TexelAcross{}, TexelDown{};

			/** From where to where along its ways a box lies. */
			FEdges Ways(const FEdges& Box) const
			{
				const auto Along = [&Box, this](const std::array<float, 2>& Way) -> std::array<float, 2>
				{
					const float Middle = ((Box.Left + Box.Right) * 0.5f - X) * Way[0] + ((Box.Top + Box.Bottom) * 0.5f - Y) * Way[1];
					const float Half = (std::fabs(Way[0]) * (Box.Right - Box.Left) + std::fabs(Way[1]) * (Box.Bottom - Box.Top)) * 0.5f;
					return {Middle - Half, Middle + Half};
				};
				const std::array<float, 2> First = Along(Across), Second = Along(Down);
				return {First[0], Second[0], First[1], Second[1]};
			}
			/** How much of a place along its ways it fills. */
			EFilled Holds(const FEdges& Ways) const
			{
				if (AcrossEdge <= Ways.Left && Ways.Right <= 1.0f - AcrossEdge && DownEdge <= Ways.Top && Ways.Bottom <= 1.0f - DownEdge)
				{
					return EFilled::Whole;
				}
				return Ways.Right <= 0.0f || 1.0f <= Ways.Left || Ways.Bottom <= 0.0f || 1.0f <= Ways.Top ? EFilled::Not : EFilled::Partly;
			}
			/** The picture between places along its ways: its edges, the lesser first. */
			std::array<float, 4> Texels(const FEdges& Ways) const
			{
				std::array<float, 4> Edges{};
				for (std::size_t Each = 0; Each < 2; ++Each)
				{
					const auto [Left, Right] = std::minmax({TexelAcross[Each] * Ways.Left, TexelAcross[Each] * Ways.Right});
					const auto [Top, Bottom] = std::minmax({TexelDown[Each] * Ways.Top, TexelDown[Each] * Ways.Bottom});
					Edges[Each] = Texel[Each] + Left + Top;
					Edges[Each + 2] = Texel[Each] + Right + Bottom;
				}
				return Edges;
			}
		};

		std::optional<FLaid> LaidOf(const FFan& Fan, const FPlannedSprite& Part)
		{
			const FCorner &Middle = Fan[0], &First = Fan[1], &Second = Fan[2], &Last = Fan[4];
			const auto Same = [](float A, float B, float Most) { return std::fabs(A - B) <= Most; };
			// Seen from the front; and a GPU may leave out what is nearer than the nearest or farther than the farthest.
			if (!std::ranges::all_of(Fan, [&](const FCorner& Corner)
				{
					return Corner.IsBefore() && Same(Corner.Divisor, Middle.Divisor, 1.0e-4f * Middle.Divisor) && 0.0f <= Corner.Depth && Corner.Depth <= 1.0f;
				}))
			{
				return std::nullopt;
			}
			const std::array<float, 2> Across{Second.X - First.X, Second.Y - First.Y}, Down{Last.X - First.X, Last.Y - First.Y};
			const float Area = Across[0] * Down[1] - Across[1] * Down[0];
			// A smaller one hides too little to be worth the look: it is a page's ground that hides a stage.
			constexpr float SmallestArea = 400.0f * 400.0f;
			if (!(SmallestArea <= std::fabs(Area)))
			{
				return std::nullopt;
			}
			FLaid Laid;
			Laid.X = First.X;
			Laid.Y = First.Y;
			Laid.Across = {Down[1] / Area, -Down[0] / Area};
			Laid.Down = {-Across[1] / Area, Across[0] / Area};
			Laid.Texel = {First.U, First.V};
			Laid.TexelAcross = {Second.U - First.U, Second.V - First.V};
			Laid.TexelDown = {Last.U - First.U, Last.V - First.V};
			// Its other corners and its middle lie where the two ways lead, and the picture with them; or as good as there, for one that is
			// blended of poses is bent a little.
			float Bent = 0.0f;
			const auto LiesAt = [&](const FCorner& Corner, float AlongAcross, float AlongDown)
			{
				constexpr float MostBent = 0.5f, TexelSlack = 0.5f;
				Bent = std::max({Bent, std::fabs(First.X + Across[0] * AlongAcross + Down[0] * AlongDown - Corner.X), std::fabs(First.Y + Across[1] * AlongAcross + Down[1] * AlongDown - Corner.Y)});
				return Bent <= MostBent
					&& (!Part.bTextured
						|| (Same(Corner.U, Laid.Texel[0] + Laid.TexelAcross[0] * AlongAcross + Laid.TexelDown[0] * AlongDown, TexelSlack * Part.InverseTextureSize[0])
							&& Same(Corner.V, Laid.Texel[1] + Laid.TexelAcross[1] * AlongAcross + Laid.TexelDown[1] * AlongDown, TexelSlack * Part.InverseTextureSize[1])));
			};
			const FEdges Within = Laid.Ways({Middle.X, Middle.Y, Middle.X, Middle.Y});
			if (!LiesAt(Fan[3], 1.0f, 1.0f) || !LiesAt(Fan[5], 0.0f, 0.0f) || !LiesAt(Middle, Within.Left, Within.Top))
			{
				return std::nullopt;
			}
			const float Edge = (Slack + 2.0f * Bent) / std::fabs(Area);
			Laid.AcrossEdge = Edge * std::hypot(Down[0], Down[1]);
			Laid.DownEdge = Edge * std::hypot(Across[0], Across[1]);
			return Laid.Holds(Within) == EFilled::Whole ? std::optional(Laid) : std::nullopt;
		}

		/** What is drawn before a part is hidden where it is opaque. */
		void FillWith(FHiddenCells& Cells, const FFan& Fan, const FPlannedSprite& Part, const FEdges& Box, const FPictureOpacities& Opacities)
		{
			const std::optional<FLaid> Laid = LaidOf(Fan, Part);
			const FPictureOpacity* const Opacity = Laid && Part.bTextured ? Opacities(Part.Texture) : nullptr;
			if (!Laid || (Part.bTextured && Opacity == nullptr))
			{
				return;
			}
			const auto HalfPixel = [](const std::array<float, 2>& Way) { return (std::fabs(Way[0]) + std::fabs(Way[1])) * LargestPixel * 0.5f; };
			const float AcrossPixel = HalfPixel(Laid->Across), DownPixel = HalfPixel(Laid->Down);
			Cells.Fill(Box, [&](const FEdges& Cell)
			{
				const FEdges Ways = Laid->Ways(Cell);
				const EFilled Filled = Laid->Holds(Ways);
				if (Filled != EFilled::Whole || Opacity == nullptr)
				{
					return Filled;
				}
				// A pixel reads all the art it covers, though none past the part's own.
				const FEdges Read = CutTo({Ways.Left - AcrossPixel, Ways.Top - DownPixel, Ways.Right + AcrossPixel, Ways.Bottom + DownPixel}, {0.0f, 0.0f, 1.0f, 1.0f});
				return Opacity->IsOpaque(Laid->Texels(Read)) ? EFilled::Whole : EFilled::Not;
			});
		}

		std::optional<FEdges> BoxOf(const FFramePlan& Plan, const FPlannedMesh& Part)
		{
			// A line's or a point's pixels reach beyond its corners.
			if (Part.Primitive != FPlannedMesh::EPrimitive::Triangles)
			{
				return std::nullopt;
			}
			std::vector<FCorner> Corners;
			for (std::size_t Vertex = 0; Vertex < Part.VertexCount; ++Vertex)
			{
				const FNumbers4& At = Plan.MeshVertices[(Part.FirstVertex + Vertex) * FPlannedMesh::VertexNumbers];
				Corners.push_back(Placed(Plan, Part.Transform, At[0], At[1], At[2]));
			}
			return Around(Corners);
		}

		/** Goes through a step's parts from the last to the first and keeps those that show. */
		template <typename TPart, typename TShows>
		void KeepShown(std::vector<TPart>& Parts, const TShows& Shows)
		{
			auto Kept = Parts.end();
			for (auto Part = Parts.end(); Part != Parts.begin();)
			{
				--Part;
				if (Shows(*Part) && --Kept != Part) { *Kept = std::move(*Part); }
			}
			Parts.erase(Parts.begin(), Kept);
		}
	}

	void LeaveOutHidden(FFramePlan& Plan, const FPictureOpacities& Opacities)
	{
		const FPixelBox Screen{0, 0, static_cast<int32>(Plan.ScreenWidth), static_cast<int32>(Plan.ScreenHeight)};
		FHiddenCells Cells(Plan.ScreenWidth, Plan.ScreenHeight);
		for (FPlanStep& Step : Plan.Steps | std::views::reverse)
		{
			const FEdges Scissor = EdgesOf(Step.Scissor);
			switch (Step.Kind)
			{
			case EPlanStep::Clear: break;
			case EPlanStep::Sprites:
				if (Step.Viewport != Screen) { break; }
				KeepShown(Step.Sprites, [&](const FPlannedSprite& Part)
				{
					const auto [Least, Most] = AlphaOf(Plan, Part);
					if (Most <= 0.0f && BlendsByItsAlpha(Part.Blend))
					{
						return false;
					}
					const FFan Fan = FanOf(Plan, Part);
					const std::optional<FEdges> Box = Around(Fan);
					if (!Box)
					{
						return true;
					}
					const FEdges Seen = CutTo(*Box, Scissor);
					if (Cells.Hide(Seen))
					{
						return false;
					}
					if (1.0f <= Least && LaysOver(Part.Blend) && !Part.bMasked)
					{
						FillWith(Cells, Fan, Part, Seen, Opacities);
					}
					return true;
				});
				break;
			case EPlanStep::Meshes:
				if (Step.Viewport != Screen) { break; }
				KeepShown(Step.Meshes, [&](const FPlannedMesh& Part)
				{
					const std::optional<FEdges> Box = BoxOf(Plan, Part);
					return !Box || !Cells.Hide(CutTo(*Box, Scissor));
				});
				break;
			case EPlanStep::Group:
				// Its box is drawn to whole pixels.
				if (Cells.Hide(CutTo(Grown(EdgesOf(Step.Box), LargestPixel), Scissor))) { Step.Sprites.clear(); }
				break;
			default:
				// What was drawn until then is read, or what follows is drawn elsewhere.
				Cells.Clear();
				break;
			}
		}
		std::erase_if(Plan.Steps, [](const FPlanStep& Step)
		{
			return Step.Kind == EPlanStep::Meshes ? Step.Meshes.empty() : (Step.Kind == EPlanStep::Sprites || Step.Kind == EPlanStep::Group) && Step.Sprites.empty();
		});
	}
}
