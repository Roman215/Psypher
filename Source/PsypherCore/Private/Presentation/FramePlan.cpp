#include "Presentation/FramePlan.h"

#include "Formats/SpriteAnimation.h"
#include "Presentation/RefinedViews.h"
#include "Presentation/ShapeDraw.h"
#include "Presentation/TextDraw.h"
#include "Presentation/ViewDraw.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <span>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr std::size_t FanVertices = 6;

		FNumbers4 Four(const float* From) { return {From[0], From[1], From[2], From[3]}; }

		template <std::size_t Count>
		std::array<FNumbers4, Count> Rows(const float* From)
		{
			std::array<FNumbers4, Count> Made;
			for (std::size_t Row = 0; Row < Count; ++Row) { Made[Row] = Four(From + Row * 4); }
			return Made;
		}

		template <typename TNumber>
		FPixelBox BoxOf(const std::array<TNumber, 4>& Edges) { return {Edges[0], Edges[1], Edges[2], Edges[3]}; }

		/** A part's vertex streams gathered from the animation's tables; false when a record lies outside them. */
		bool GatherVertices(const FSpriteAnimationSet& Set, const FSpritePartDraw& Source, int32& Poses, std::vector<FNumbers4>& Vertices)
		{
			constexpr std::size_t MostPoses = 4;
			std::array<const FSpritePointFan*, MostPoses> Positions{};
			std::array<const FSpriteColourFan*, MostPoses> Colours{};
			std::size_t PositionCount = 0, ColourCount = 0;
			const FSpritePointFan* Texels = nullptr;
			for (const FSpriteStream& Stream : Source.Streams)
			{
				switch (Stream.Table)
				{
				case ESpriteStream::Positions:
					if (Stream.Record >= Set.PositionFans.size() || PositionCount == MostPoses) { return false; }
					Positions[PositionCount++] = &Set.PositionFans[Stream.Record];
					break;
				case ESpriteStream::Colours:
					if (Stream.Record >= Set.ColourFans.size() || ColourCount == MostPoses) { return false; }
					Colours[ColourCount++] = &Set.ColourFans[Stream.Record];
					break;
				case ESpriteStream::TextureCoordinates:
					if (Stream.Record >= Set.TextureFans.size()) { return false; }
					Texels = &Set.TextureFans[Stream.Record];
					break;
				}
			}
			if ((PositionCount != 1 && PositionCount != 2 && PositionCount != 4) || ColourCount != PositionCount)
			{
				return false;
			}
			Poses = static_cast<int32>(PositionCount);
			for (std::size_t Vertex = 0; Vertex < FanVertices; ++Vertex)
			{
				const auto PoseAt = [&](std::size_t Pose) { return Pose < PositionCount ? (*Positions[Pose])[Vertex] : FSpritePoint{}; };
				Vertices.push_back({PoseAt(0).X, PoseAt(0).Y, PoseAt(1).X, PoseAt(1).Y});
				Vertices.push_back({PoseAt(2).X, PoseAt(2).Y, PoseAt(3).X, PoseAt(3).Y});
				for (std::size_t Pose = 0; Pose < MostPoses; ++Pose)
				{
					const FSpriteColour Colour = Pose < ColourCount ? (*Colours[Pose])[Vertex] : FSpriteColour{};
					Vertices.push_back({static_cast<float>(Colour.R), static_cast<float>(Colour.G), static_cast<float>(Colour.B), static_cast<float>(Colour.A)});
				}
				const FSpritePoint Texel = Texels != nullptr ? (*Texels)[Vertex] : FSpritePoint{};
				Vertices.push_back({Texel.X, Texel.Y, 0.0f, 0.0f});
			}
			return true;
		}

		/** The part of a draw of an animation's, its vertices put on the plan's end; none when a record lies outside its tables. */
		std::optional<FPlannedSprite> PlanSprite(const FSpriteAnimationSet& Set, const FSpritePartDraw& Source, std::vector<FNumbers4>& Vertices)
		{
			FPlannedSprite Part;
			Part.FirstVertex = static_cast<uint32>(Vertices.size() / FPlannedSprite::VertexNumbers);
			if (!GatherVertices(Set, Source, Part.Poses, Vertices))
			{
				return std::nullopt;
			}
			Part.Blend = Source.Blend;
			if (16 <= Source.Transform.size())
			{
				Part.Transform = Rows<4>(Source.Transform.data());
			}
			for (std::size_t Weight = 0; Weight < 4 && 16 + Weight < Source.Transform.size(); ++Weight)
			{
				Part.Weights[Weight] = Source.Transform[16 + Weight];
			}
			Part.MaterialColour = Source.MaterialColour;
			Part.bTextured = Source.TextureSize.has_value();
			if (Part.bTextured && (*Source.TextureSize)[0] > 0.0f && (*Source.TextureSize)[1] > 0.0f)
			{
				Part.InverseTextureSize = {1.0f / (*Source.TextureSize)[0], 1.0f / (*Source.TextureSize)[1]};
			}
			Part.bMasked = Source.MaskRectangle.has_value();
			if (Part.bMasked)
			{
				Part.MaskRectangle = *Source.MaskRectangle;
			}
			for (const FSpriteTextureBinding& Binding : Source.Textures)
			{
				const bool bPicture = Part.bTextured && Binding.Slot == 0;
				(bPicture ? Part.Texture : Part.MaskTexture) = Binding.Texture;
				if (bPicture)
				{
					Part.bBilinear = Binding.Bilinear;
				}
			}
			if (Source.Fog)
			{
				Part.bFog = true;
				Part.FogColour = *Source.Fog;
			}
			if (Source.ColourMatrix)
			{
				Part.bColourMatrix = true;
				Part.ColourMatrix = Rows<3>(Source.ColourMatrix->data());
			}
			if (Source.Grey)
			{
				Part.bGrey = true;
				Part.GreyRate = *Source.Grey;
			}
			if (Source.ToneCurves)
			{
				Part.bTone = true;
				Part.ToneCurves = Rows<16>(Source.ToneCurves->data());
			}
			return Part;
		}
	}

	namespace
	{
		FPlannedMesh NewMesh(const std::array<float, 16>& Transform, const std::optional<FScreenMask>& Mask, const std::vector<FNumbers4>& Vertices)
		{
			FPlannedMesh Part;
			Part.FirstVertex = static_cast<uint32>(Vertices.size() / FPlannedMesh::VertexNumbers);
			Part.Transform = Rows<4>(Transform.data());
			if (Mask)
			{
				Part.MaskTexture = Mask->Texture;
				Part.MaskRectangle = {Mask->X, Mask->Y, Mask->Width, Mask->Height};
			}
			return Part;
		}

		void SetTexture(FPlannedMesh& Part, const FTextureReference& Texture, const FSampler& Sampler, const FTextureSizes& Sizes)
		{
			Part.Texture = Texture;
			Part.Sampler = Sampler;
			const FTextureSize Size = Sizes(Texture);
			if (Sampler.Texels && 0 < Size.Width && 0 < Size.Height)
			{
				Part.TexelScale = {1.0f / static_cast<float>(Size.Width), 1.0f / static_cast<float>(Size.Height)};
			}
		}

		/** A part whose vertices are the plan's last. It goes on with the one before where they differ in nothing but their vertices: a light's
		 * trail is hundreds of pieces, and each draw costs a GPU's driver as much as all of them together. */
		void AddPart(std::vector<FPlannedMesh>& Parts, const FPlannedMesh& Part)
		{
			if (Part.VertexCount == 0)
			{
				return;
			}
			if (!Parts.empty())
			{
				FPlannedMesh Longer = Part;
				Longer.FirstVertex = Parts.back().FirstVertex;
				Longer.VertexCount = Parts.back().VertexCount;
				if (Longer == Parts.back())
				{
					Parts.back().VertexCount += Part.VertexCount;
					return;
				}
			}
			Parts.push_back(Part);
		}

		/** The order a primitive's vertices are read in as a list of whole triangles, lines or points. */
		std::vector<std::size_t> ListOrder(EPrimitive Primitive, std::size_t Count, FPlannedMesh::EPrimitive& List)
		{
			std::vector<std::size_t> Order;
			const auto Add = [&Order](std::initializer_list<std::size_t> Corners) { Order.insert(Order.end(), Corners); };
			List = FPlannedMesh::EPrimitive::Triangles;
			switch (Primitive)
			{
			case EPrimitive::Points:
				List = FPlannedMesh::EPrimitive::Points;
				for (std::size_t Index = 0; Index < Count; ++Index) { Add({Index}); }
				break;
			case EPrimitive::Lines:
				List = FPlannedMesh::EPrimitive::Lines;
				for (std::size_t Index = 0; Index + 1 < Count; Index += 2) { Add({Index, Index + 1}); }
				break;
			case EPrimitive::LineStrip:
				List = FPlannedMesh::EPrimitive::Lines;
				for (std::size_t Index = 0; Index + 1 < Count; ++Index) { Add({Index, Index + 1}); }
				break;
			case EPrimitive::Triangles:
				for (std::size_t Index = 0; Index + 2 < Count; Index += 3) { Add({Index, Index + 1, Index + 2}); }
				break;
			case EPrimitive::TriangleStrip:
				for (std::size_t Index = 0; Index + 2 < Count; ++Index) { Add({Index, Index + 1, Index + 2}); }
				break;
			case EPrimitive::TriangleFan:
				for (std::size_t Index = 1; Index + 1 < Count; ++Index) { Add({0, Index, Index + 1}); }
				break;
			case EPrimitive::Quads:
				for (std::size_t Index = 0; Index + 3 < Count; Index += 4) { Add({Index, Index + 1, Index + 2, Index, Index + 2, Index + 3}); }
				break;
			}
			return Order;
		}

		/** A text's letters that show, a part for each run of them on a page, their vertices put on the plan's end. */
		void PlanText(const FTextDrawItem& Item, const FDrawView& View, const FTextureSizes& Sizes, std::vector<FPlannedMesh>& Parts, std::vector<FNumbers4>& Vertices)
		{
			const FTextDraw Drawn = DrawText(Item, View);
			FPlannedMesh Run;
			for (const FTextQuad& Quad : Drawn.Quads)
			{
				if (Run.Texture != Quad.Texture)
				{
					AddPart(Parts, Run);
					Run = NewMesh(Drawn.Transform, Drawn.Mask, Vertices);
					Run.Blend = Item.Blend;
					SetTexture(Run, Quad.Texture, TextPageSampler, Sizes);
				}
				for (const std::size_t Corner : {0, 1, 2, 0, 2, 3})
				{
					const FTextVertex& Vertex = Quad.Vertices[Corner];
					Vertices.push_back({Vertex.Position[0], Vertex.Position[1], 0.0f, 0.0f});
					Vertices.push_back({Vertex.Colour[0], Vertex.Colour[1], Vertex.Colour[2], Vertex.Colour[3]});
					Vertices.push_back({Vertex.Texel[0], Vertex.Texel[1], 0.0f, 0.0f});
					++Run.VertexCount;
				}
			}
			AddPart(Parts, Run);
		}

		/** A shape's part, its vertices put on the plan's end (nothing for a kind that draws nothing); false for a shape that asks for
		 * what no part has: culling, or a test against the depth drawn. */
		bool PlanShape(const FShapeDrawItem& Item, const FDrawView& View, const FTextureSizes& Sizes, std::vector<FPlannedMesh>& Parts, std::vector<FNumbers4>& Vertices)
		{
			const FShapeDraw Drawn = DrawShape(Item, View);
			if (Drawn.CullBack || Drawn.Depth.Compare != EDepthCompare::Always)
			{
				return false;
			}
			if (!Drawn.Primitive)
			{
				return true;
			}
			FPlannedMesh Part = NewMesh(Drawn.Transform, Drawn.Mask, Vertices);
			Part.bShape = true;
			Part.Blend = Item.Blend;
			if (Drawn.Texture)
			{
				SetTexture(Part, *Drawn.Texture, Drawn.Sampler, Sizes);
				if ((*Drawn.Texture == StagePicture || *Drawn.Texture == ScreenPicture) && Drawn.Sampler.Texels)
				{
					// As large as the screen.
					Part.TexelScale = {1.0f / View.Width, 1.0f / View.Height};
				}
				Part.bOpaqueTexture = (Item.Flags & ShapeDrawFlags::OpaqueTexture) != 0;
			}
			const std::vector<std::size_t> Order = ListOrder(*Drawn.Primitive, Drawn.Vertices.size(), Part.Primitive);
			for (const std::size_t Index : Order)
			{
				constexpr float ByteScale = 1.0f / 255.0f;
				const FShapeVertex& Vertex = Drawn.Vertices[Index];
				Vertices.push_back({Vertex.Position[0], Vertex.Position[1], Vertex.Position[2], 0.0f});
				Vertices.push_back({Vertex.Colour[0] * ByteScale, Vertex.Colour[1] * ByteScale, Vertex.Colour[2] * ByteScale, Vertex.Colour[3] * ByteScale});
				Vertices.push_back({Vertex.Texel[0], Vertex.Texel[1], 0.0f, 0.0f});
			}
			Part.VertexCount = static_cast<uint32>(Order.size());
			AddPart(Parts, Part);
			return true;
		}

		EPlanStep StepOf(FScreenPassItem::EPass Pass)
		{
			using EPass = FScreenPassItem::EPass;
			return Pass == EPass::Take ? EPlanStep::TakeScreen : Pass == EPass::Blank ? EPlanStep::TakeBlank
				: Pass == EPass::Subtract ? EPlanStep::SubtractScreen : EPlanStep::GiveScreenBack;
		}
	}

	FFramePlan FFramePlan::Of(const FDisplayFrame& Frame, const FTextureSizes& Sizes)
	{
		FFramePlan Plan;
		Plan.ScreenWidth = Frame.Screen().Width;
		Plan.ScreenHeight = RefinedScreenHeight;
		Plan.ShownWidth = Frame.Screen().Shown;
		FPixelBox Viewport{0, 0, static_cast<int32>(Plan.ScreenWidth), static_cast<int32>(Plan.ScreenHeight)};
		FPixelBox Scissor = Viewport;
		const auto NewStep = [&](EPlanStep Kind) -> FPlanStep&
		{
			FPlanStep& Step = Plan.Steps.emplace_back();
			Step.Kind = Kind;
			Step.Viewport = Viewport;
			Step.Scissor = Scissor;
			return Step;
		};
		// The items of a kind that follow one another in one viewport and scissor are drawn in one step.
		const auto SameStep = [&](EPlanStep Kind) -> FPlanStep&
		{
			const bool bGoesOn = !Plan.Steps.empty() && Plan.Steps.back().Kind == Kind && Plan.Steps.back().Viewport == Viewport && Plan.Steps.back().Scissor == Scissor;
			return bGoesOn ? Plan.Steps.back() : NewStep(Kind);
		};

		for (const FDisplayView& View : Frame.Views())
		{
			const FViewBegin Begin = BeginView(View.Settings);
			if (Begin.Viewport)
			{
				Scissor = Viewport = BoxOf(*Begin.Viewport);
			}
			// A view clears the screen even with nothing queued.
			if (Begin.ClearScreen)
			{
				FNumbers4& Colour = NewStep(EPlanStep::Clear).Colour;
				std::ranges::transform(Begin.ClearColour, Colour.begin(), [](uint8 Byte) { return Byte / 255.0f; });
			}
			if (View.Items.empty())
			{
				continue;
			}
			const FDrawView DrawView = DrawViewOf(View.Settings, Plan.ScreenWidth, Plan.ScreenHeight);
			for (const FDisplayItem& Item : View.Items)
			{
				if (const auto* Text = std::get_if<FTextDrawItem>(&Item))
				{
					PlanText(*Text, DrawView, Sizes, SameStep(EPlanStep::Meshes).Meshes, Plan.MeshVertices);
					continue;
				}
				if (const auto* Shape = std::get_if<FShapeDrawItem>(&Item))
				{
					Plan.Undrawn += PlanShape(*Shape, DrawView, Sizes, SameStep(EPlanStep::Meshes).Meshes, Plan.MeshVertices) ? 0 : 1;
					continue;
				}
				if (const auto* Box = std::get_if<FScissorItem>(&Item))
				{
					Scissor = BoxOf(ScissorRectangle(*Box, View.Settings, Plan.ScreenWidth, Plan.ScreenHeight));
					continue;
				}
				if (const auto* Snapshot = std::get_if<FSnapshotItem>(&Item); Snapshot != nullptr && Snapshot->Destination == KeptPicture
					&& Snapshot->Rectangle[0] == 0 && Snapshot->Rectangle[1] == 0
					&& Snapshot->Rectangle[2] == Plan.ScreenWidth && Snapshot->Rectangle[3] == Plan.ScreenHeight)
				{
					NewStep(EPlanStep::Keep);
					continue;
				}
				if (const auto* Target = std::get_if<ERenderTarget>(&Item))
				{
					NewStep(*Target == ERenderTarget::Stage ? EPlanStep::StageTarget : EPlanStep::FrameTarget);
					continue;
				}
				if (const auto* Pass = std::get_if<FScreenPassItem>(&Item))
				{
					FPlanStep& Step = NewStep(StepOf(Pass->Pass));
					if (Pass->ToneCurves)
					{
						Step.ToneCurves = Rows<16>(ToneCurveConstants(*Pass->ToneCurves).data());
					}
					continue;
				}
				const auto* const Sprite = std::get_if<FSpriteDrawItem>(&Item);
				if (Sprite == nullptr || Sprite->Animation == nullptr)
				{
					++Plan.Undrawn;
					continue;
				}
				const FSpriteDraw Drawn = DrawSprite(*Sprite, DrawView, Sprite->Animation->Parts, Sizes);
				if (!Drawn.Visible)
				{
					continue;
				}
				FPlanStep& Step = Drawn.Group ? NewStep(EPlanStep::Group) : SameStep(EPlanStep::Sprites);
				if (Drawn.Group)
				{
					Step.Box = BoxOf(Drawn.Group->Box);
					Step.bAdding = Drawn.Group->Adding;
					Step.Alpha = Drawn.Group->Alpha;
					Step.Blend = Drawn.Group->Blend;
				}
				for (const FSpritePartDraw& PartDraw : Drawn.Parts)
				{
					if (const std::optional<FPlannedSprite> Part = PlanSprite(*Sprite->Animation, PartDraw, Plan.SpriteVertices))
					{
						Step.Sprites.push_back(*Part);
					}
				}
			}
		}
		return Plan;
	}

	FPixelBox FFramePlan::PlaceIn(int32 WindowWidth, int32 WindowHeight) const
	{
		const double Shape = static_cast<double>(ScreenWidth) / static_cast<double>(ScreenHeight);
		const auto Whole = [](double Value) { return static_cast<int32>(std::floor(Value + 0.5)); };
		int32 Width = std::min(WindowWidth, Whole(WindowHeight * Shape)), Height = std::min(WindowHeight, Whole(WindowWidth / Shape));
		// A screen of whole pixels may miss the window's shape by as little as this.
		constexpr int32 AsGoodAsFull = 2;
		if (WindowWidth - Width <= AsGoodAsFull && WindowHeight - Height <= AsGoodAsFull)
		{
			Width = WindowWidth;
			Height = WindowHeight;
		}
		const int32 Left = (WindowWidth - Width) / 2, Top = (WindowHeight - Height) / 2;
		return {Left, Top, Left + Width, Top + Height};
	}

	FPixelBox FPixelBox::CutTo(const FPixelBox& Other) const
	{
		return {std::max(Left, Other.Left), std::max(Top, Other.Top), std::min(Right, Other.Right), std::min(Bottom, Other.Bottom)};
	}

	FPixelBox FPlanScale::Of(const FPixelBox& Box) const
	{
		return {static_cast<int32>(std::floor(static_cast<float>(Box.Left) * X)), static_cast<int32>(std::floor(static_cast<float>(Box.Top) * Y)),
			static_cast<int32>(std::ceil(static_cast<float>(Box.Right) * X)), static_cast<int32>(std::ceil(static_cast<float>(Box.Bottom) * Y))};
	}

	FPixelBox FPlanScale::Cut(const FPixelBox& Box) const
	{
		const auto Whole = [](int32 Edge, float By) { return static_cast<int32>(std::floor(static_cast<float>(Edge) * By + 0.5f)); };
		return {Whole(Box.Left, X), Whole(Box.Top, Y), Whole(Box.Right, X), Whole(Box.Bottom, Y)};
	}
}
