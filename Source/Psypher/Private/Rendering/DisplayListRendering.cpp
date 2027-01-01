#include "Rendering/DisplayListRendering.h"

#include "CommonRenderResources.h"
#include "GlobalShader.h"
#include "PipelineStateCache.h"
#include "RHIStaticStates.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "Rendering/BlendStates.h"
#include "Rendering/GameTextures.h"
#include "Rendering/MeshParts.h"
#include "Rendering/PlanNumbers.h"
#include "Rendering/SpriteParts.h"
#include "ShaderParameterStruct.h"

namespace Draw = Psypher::Presentation;

namespace
{
	BEGIN_SHADER_PARAMETER_STRUCT(FRectangleParameters, )
		SHADER_PARAMETER(FVector4f, Rectangle)
		SHADER_PARAMETER(FVector2f, TargetSize)
		SHADER_PARAMETER(FVector4f, SourceRectangle)
		SHADER_PARAMETER(FVector4f, FillColour)
		SHADER_PARAMETER_ARRAY(FVector4f, ToneCurves, [16])
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Source)
		SHADER_PARAMETER_SAMPLER(SamplerState, SourceSampler)
		RENDER_TARGET_BINDING_SLOTS()
	END_SHADER_PARAMETER_STRUCT()

	class FRectangleVS final : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FRectangleVS);
		SHADER_USE_PARAMETER_STRUCT(FRectangleVS, FGlobalShader);
		using FParameters = FRectangleParameters;
	};

	class FFillPS final : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FFillPS);
		SHADER_USE_PARAMETER_STRUCT(FFillPS, FGlobalShader);
		using FParameters = FRectangleParameters;
	};

	class FCopyPS final : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FCopyPS);
		SHADER_USE_PARAMETER_STRUCT(FCopyPS, FGlobalShader);
		using FParameters = FRectangleParameters;
	};
}

namespace
{
	class FToneCopyPS final : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FToneCopyPS);
		SHADER_USE_PARAMETER_STRUCT(FToneCopyPS, FGlobalShader);
		using FParameters = FRectangleParameters;
	};

	class FShowPS final : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FShowPS);
		SHADER_USE_PARAMETER_STRUCT(FShowPS, FGlobalShader);
		using FParameters = FRectangleParameters;
	};
}

IMPLEMENT_GLOBAL_SHADER(FRectangleVS, "/Psypher/Private/Rectangle.usf", "RectangleVS", SF_Vertex);
IMPLEMENT_GLOBAL_SHADER(FFillPS, "/Psypher/Private/Rectangle.usf", "FillPS", SF_Pixel);
IMPLEMENT_GLOBAL_SHADER(FCopyPS, "/Psypher/Private/Rectangle.usf", "CopyPS", SF_Pixel);
IMPLEMENT_GLOBAL_SHADER(FToneCopyPS, "/Psypher/Private/Rectangle.usf", "ToneCopyPS", SF_Pixel);
IMPLEMENT_GLOBAL_SHADER(FShowPS, "/Psypher/Private/Rectangle.usf", "ShowPS", SF_Pixel);

FIntRect FPreparedDisplayFrame::PlaceIn(FIntPoint Window) const { return RectOf(Plan->PlaceIn(Window.X, Window.Y)); }

FPreparedDisplayFrame FPreparedDisplayFrame::Prepare(const Draw::FDisplayFrame& Frame, const FGameTextures& Textures)
{
	const Draw::FTextureSizes Sizes = [&Textures](const Draw::FTextureReference& Reference) { return Textures.Size(Reference); };
	return FPreparedDisplayFrame(std::make_shared<const Draw::FFramePlan>(Draw::FFramePlan::Of(Frame, Sizes)), false);
}

namespace
{
	template <typename TPixelShader>
	void AddRectanglePassWith(FRDGBuilder& GraphBuilder, FRectangleParameters* Parameters, FIntPoint TargetSize,
		const FIntRect& Scissor, FRHIBlendState* Blend)
	{
		const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
		TShaderMapRef<FRectangleVS> VertexShader(ShaderMap);
		TShaderMapRef<TPixelShader> PixelShader(ShaderMap);
		GraphBuilder.AddPass(RDG_EVENT_NAME("Rectangle"), Parameters, ERDGPassFlags::Raster,
			[Parameters, VertexShader, PixelShader, Blend, TargetSize, Scissor](FRDGAsyncTask, FRHICommandList& RHICmdList)
			{
				RHICmdList.SetViewport(0.0f, 0.0f, 0.0f, static_cast<float>(TargetSize.X), static_cast<float>(TargetSize.Y), 1.0f);
				RHICmdList.SetScissorRect(true, Scissor.Min.X, Scissor.Min.Y, Scissor.Max.X, Scissor.Max.Y);
				FGraphicsPipelineStateInitializer State;
				RHICmdList.ApplyCachedRenderTargets(State);
				State.BlendState = Blend != nullptr ? Blend : TStaticBlendState<>::GetRHI();
				State.RasterizerState = TStaticRasterizerState<FM_Solid, CM_None>::GetRHI();
				State.DepthStencilState = TStaticDepthStencilState<false, CF_Always>::GetRHI();
				State.BoundShaderState.VertexDeclarationRHI = GEmptyVertexDeclaration.VertexDeclarationRHI;
				State.BoundShaderState.VertexShaderRHI = VertexShader.GetVertexShader();
				State.BoundShaderState.PixelShaderRHI = PixelShader.GetPixelShader();
				State.PrimitiveType = PT_TriangleList;
				SetGraphicsPipelineState(RHICmdList, State, 0);
				SetShaderParameters(RHICmdList, VertexShader, VertexShader.GetVertexShader(), *Parameters);
				SetShaderParameters(RHICmdList, PixelShader, PixelShader.GetPixelShader(), *Parameters);
				RHICmdList.DrawPrimitive(0, 2, 1);
			});
	}

	/** The whole of a picture laid over another of its size, through tone curves when it has them. */
	void AddCopyPass(FRDGBuilder& GraphBuilder, FRDGTextureRef Target, FRDGTextureRef Source,
		const std::optional<std::array<Draw::FNumbers4, 16>>& ToneCurves)
	{
		if (!ToneCurves)
		{
			AddCopyTexturePass(GraphBuilder, Source, Target);
			return;
		}
		const FIntPoint Size = Target->Desc.Extent;
		FRectangleParameters* Parameters = GraphBuilder.AllocParameters<FRectangleParameters>();
		Parameters->Rectangle = FVector4f(0.0f, 0.0f, Size.X, Size.Y);
		Parameters->TargetSize = FVector2f(Size.X, Size.Y);
		Parameters->SourceRectangle = FVector4f(0.0f, 0.0f, 1.0f, 1.0f);
		Parameters->FillColour = FVector4f(1.0f, 1.0f, 1.0f, 1.0f);
		Parameters->Source = Source;
		Parameters->SourceSampler = TStaticSamplerState<SF_Point, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
		for (int32 Row = 0; Row < 16; ++Row)
		{
			Parameters->ToneCurves[Row] = NumbersOf((*ToneCurves)[Row]);
		}
		Parameters->RenderTargets[0] = FRenderTargetBinding(Target, ERenderTargetLoadAction::ELoad);
		AddRectanglePassWith<FToneCopyPS>(GraphBuilder, Parameters, Size, FIntRect(FIntPoint::ZeroValue, Size), nullptr);
	}

	/** A rectangle of Target filled with Colour, or with Source's rectangle times Colour (Colour's alpha its alpha), cut
	 * to the scissor. */
	template <typename TCopyShader = FCopyPS>
	void AddRectanglePass(FRDGBuilder& GraphBuilder, FRDGTextureRef Target, const FIntRect& Rect, const FIntRect& Scissor,
		FLinearColor Colour, FRDGTextureRef Source, const FIntRect& SourceRect, FRHIBlendState* Blend)
	{
		const FIntPoint TargetSize = Target->Desc.Extent;
		FRectangleParameters* Parameters = GraphBuilder.AllocParameters<FRectangleParameters>();
		Parameters->Rectangle = FVector4f(Rect.Min.X, Rect.Min.Y, Rect.Max.X, Rect.Max.Y);
		Parameters->TargetSize = FVector2f(TargetSize.X, TargetSize.Y);
		Parameters->FillColour = FVector4f(Colour.R, Colour.G, Colour.B, Colour.A);
		Parameters->SourceSampler = TStaticSamplerState<SF_Point, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
		Parameters->RenderTargets[0] = FRenderTargetBinding(Target, ERenderTargetLoadAction::ELoad);
		if (Source != nullptr)
		{
			const FIntPoint SourceSize = Source->Desc.Extent;
			Parameters->Source = Source;
			Parameters->SourceRectangle = FVector4f(SourceRect.Min.X / static_cast<float>(SourceSize.X),
				SourceRect.Min.Y / static_cast<float>(SourceSize.Y), SourceRect.Max.X / static_cast<float>(SourceSize.X),
				SourceRect.Max.Y / static_cast<float>(SourceSize.Y));
			AddRectanglePassWith<TCopyShader>(GraphBuilder, Parameters, TargetSize, Scissor, Blend);
		}
		else
		{
			// The fill reads no source; any texture keeps the shared parameters bound.
			Parameters->Source = RegisterExternalTexture(GraphBuilder, GWhiteTexture->TextureRHI, TEXT("White"));
			AddRectanglePassWith<FFillPS>(GraphBuilder, Parameters, TargetSize, Scissor, Blend);
		}
	}

}

void FPreparedDisplayFrame::AddPasses(FRDGBuilder& GraphBuilder, const FGameTextures& Textures, FRDGTextureRef Output,
	const FIntRect& Viewport) const
{
	const FIntPoint Size = Viewport.Size();
	if (Size.X <= 0 || Size.Y <= 0)
	{
		return;
	}
	// The screen and the group buffer clamp each blend to [0, 1] as the original's byte buffers do (a float buffer would
	// keep the added layers' excess and brighten what is later laid over it), in finer steps than a byte.
	const FRDGTextureDesc SceneDesc = FRDGTextureDesc::Create2D(Size, PF_R16G16B16A16_UNORM,
		FClearValueBinding(FLinearColor::Black), TexCreate_RenderTargetable | TexCreate_ShaderResource);
	FRDGTextureRef Scene = GraphBuilder.CreateTexture(SceneDesc, TEXT("GameScreen"));
	AddClearRenderTargetPass(GraphBuilder, Scene, FLinearColor(0.0f, 0.0f, 0.0f, 1.0f));
	FRDGTextureRef Group = nullptr;
	FRDGTextureRef Taken = nullptr;
	FRDGTextureRef Target = Scene;
	FDrawnPictures Drawn;
	Drawn.Kept = Textures.Kept ? GraphBuilder.RegisterExternalTexture(Textures.Kept) : nullptr;
	Drawn.Screen = Scene;
	const Draw::FPlanScale Scale(*Plan, Size.X, Size.Y);

	const auto VertexBuffer = [&GraphBuilder](const TCHAR* Name, const std::vector<Draw::FNumbers4>& Vertices) -> FRDGBufferSRVRef {
		return Vertices.empty() ? nullptr : GraphBuilder.CreateSRV(CreateStructuredBuffer(GraphBuilder, Name,
			sizeof(FVector4f), static_cast<uint32>(Vertices.size()), Vertices.data(), sizeof(FVector4f) * Vertices.size()));
	};
	static_assert(sizeof(Draw::FNumbers4) == sizeof(FVector4f));
	const FRDGBufferSRVRef SpriteBuffer = VertexBuffer(TEXT("SpriteVertices"), Plan->SpriteVertices);
	const FRDGBufferSRVRef MeshBuffer = VertexBuffer(TEXT("MeshVertices"), Plan->MeshVertices);
	for (const Draw::FPlanStep& Step : Plan->Steps)
	{
		const FIntRect StepViewport = RectOf(Scale.Of(Step.Viewport));
		// A scissor may leave nothing, or reach past the screen.
		const Draw::FPixelBox Cut = Scale.Cut(Step.Scissor).CutTo({0, 0, Size.X, Size.Y});
		if (Cut.IsEmpty())
		{
			continue;
		}
		const FIntRect StepScissor = RectOf(Cut);
		switch (Step.Kind)
		{
		case Draw::EPlanStep::Clear:
			AddRectanglePass(GraphBuilder, Target, StepViewport, StepScissor, FLinearColor(NumbersOf(Step.Colour)), nullptr, {}, nullptr);
			break;
		case Draw::EPlanStep::Sprites:
			AddSpritePartsPass(GraphBuilder, Target, SpriteBuffer, Step.Sprites, StepViewport, StepScissor, Textures, bSharpArt);
			break;
		case Draw::EPlanStep::Meshes:
			AddMeshPartsPass(GraphBuilder, Target, MeshBuffer, Step.Meshes, StepViewport, StepScissor, Textures, Drawn, bSharpArt);
			break;
		case Draw::EPlanStep::Keep:
			Drawn.Kept = GraphBuilder.CreateTexture(SceneDesc, TEXT("KeptPicture"));
			AddCopyTexturePass(GraphBuilder, Target, Drawn.Kept);
			GraphBuilder.QueueTextureExtraction(Drawn.Kept, &Textures.Kept);
			break;
		case Draw::EPlanStep::StageTarget:
		case Draw::EPlanStep::FrameTarget:
			if (Step.Kind == Draw::EPlanStep::StageTarget && Drawn.Stage == nullptr)
			{
				Drawn.Stage = GraphBuilder.CreateTexture(SceneDesc, TEXT("StageTarget"));
			}
			Target = Step.Kind == Draw::EPlanStep::StageTarget ? Drawn.Stage : Scene;
			AddClearRenderTargetPass(GraphBuilder, Target, FLinearColor(0.0f, 0.0f, 0.0f, 1.0f));
			break;
		case Draw::EPlanStep::TakeScreen:
			if (Taken == nullptr)
			{
				Taken = GraphBuilder.CreateTexture(SceneDesc, TEXT("TakenScreen"));
			}
			AddCopyPass(GraphBuilder, Taken, Scene, {});
			Target = Taken;
			break;
		case Draw::EPlanStep::GiveScreenBack:
			if (Taken != nullptr)
			{
				AddCopyPass(GraphBuilder, Scene, Taken, Step.ToneCurves);
			}
			Target = Scene;
			break;
		case Draw::EPlanStep::TakeBlank:
			if (Taken == nullptr)
			{
				Taken = GraphBuilder.CreateTexture(SceneDesc, TEXT("TakenScreen"));
			}
			AddClearRenderTargetPass(GraphBuilder, Taken, FLinearColor(0.0f, 0.0f, 0.0f, 1.0f));
			Target = Taken;
			break;
		case Draw::EPlanStep::SubtractScreen:
			if (Taken != nullptr)
			{
				// The screen less the copy's colour, the copy's alpha unread.
				const FIntRect Whole(FIntPoint::ZeroValue, Size);
				AddRectanglePass(GraphBuilder, Scene, Whole, Whole, FLinearColor::White, Taken, Whole,
					TStaticBlendState<CW_RGB, BO_ReverseSubtract, BF_One, BF_One>::GetRHI());
			}
			Target = Scene;
			break;
		case Draw::EPlanStep::Group:
		{
			if (Group == nullptr)
			{
				Group = GraphBuilder.CreateTexture(SceneDesc, TEXT("GroupBuffer"));
			}
			const FIntRect Box = RectOf(Scale.Of(Step.Box));
			if (Step.bAdding)
			{
				AddRectanglePass(GraphBuilder, Group, Box, StepScissor, FLinearColor(0.0f, 0.0f, 0.0f, 0.0f), nullptr, {},
					nullptr);
			}
			else
			{
				AddRectanglePass(GraphBuilder, Group, Box, StepScissor, FLinearColor::White, Target, Box, nullptr);
			}
			AddSpritePartsPass(GraphBuilder, Group, SpriteBuffer, Step.Sprites, StepViewport, StepScissor, Textures, bSharpArt);
			AddRectanglePass(GraphBuilder, Target, Box, StepScissor, FLinearColor(1.0f, 1.0f, 1.0f, Step.Alpha / 255.0f),
				Group, Box, BlendStateOf(Step.Blend));
			break;
		}
		}
	}
	const int32 Beside = FMath::CeilToInt32((Plan->ScreenWidth - Plan->ShownWidth) * 0.5f * Scale.X);
	if (0 < Beside)
	{
		AddRectanglePass(GraphBuilder, Output, Viewport, Viewport, FLinearColor::Black, nullptr, {}, nullptr);
	}
	const FIntRect Shown(Beside, 0, Size.X - Beside, Size.Y);
	AddRectanglePass<FShowPS>(GraphBuilder, Output, Shown + Viewport.Min, Viewport, FLinearColor::White, Scene, Shown, nullptr);
}
