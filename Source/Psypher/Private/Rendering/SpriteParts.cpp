#include "Rendering/SpriteParts.h"

#include "CommonRenderResources.h"
#include "GlobalShader.h"
#include "PipelineStateCache.h"
#include "RHIStaticStates.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "Rendering/BlendStates.h"
#include "Rendering/GameTextures.h"
#include "Rendering/PlanNumbers.h"
#include "ShaderParameterStruct.h"
#include "ShaderPermutation.h"

namespace Draw = Psypher::Presentation;

namespace
{
	BEGIN_SHADER_PARAMETER_STRUCT(FSpriteParameters, )
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, Vertices)
		SHADER_PARAMETER(uint32, FirstVertex)
		SHADER_PARAMETER(FVector4f, Transform0)
		SHADER_PARAMETER(FVector4f, Transform1)
		SHADER_PARAMETER(FVector4f, Transform2)
		SHADER_PARAMETER(FVector4f, Transform3)
		SHADER_PARAMETER(FVector4f, Weights)
		SHADER_PARAMETER(FVector4f, MaterialColour)
		SHADER_PARAMETER(FVector2f, InverseTextureSize)
		SHADER_PARAMETER(FVector4f, MaskRectangle)
		SHADER_PARAMETER(FVector4f, FogColour)
		SHADER_PARAMETER_ARRAY(FVector4f, ColourMatrix, [3])
		SHADER_PARAMETER(float, GreyRate)
		SHADER_PARAMETER_ARRAY(FVector4f, ToneCurves, [16])
		SHADER_PARAMETER_TEXTURE(Texture2D, Picture)
		SHADER_PARAMETER_SAMPLER(SamplerState, PictureSampler)
		SHADER_PARAMETER_TEXTURE(Texture2D, Mask)
		SHADER_PARAMETER_SAMPLER(SamplerState, MaskSampler)
	END_SHADER_PARAMETER_STRUCT()

	class FPosesDimension : SHADER_PERMUTATION_SPARSE_INT("POSES", 1, 2, 4);
	class FTexturedDimension : SHADER_PERMUTATION_BOOL("TEXTURED");
	class FMaskedDimension : SHADER_PERMUTATION_BOOL("MASKED");
	class FFogDimension : SHADER_PERMUTATION_BOOL("FOG");
	class FColourMatrixDimension : SHADER_PERMUTATION_BOOL("COLOUR_MATRIX");
	class FGreyDimension : SHADER_PERMUTATION_BOOL("GREY");
	class FToneDimension : SHADER_PERMUTATION_BOOL("TONE");
	class FSharpDimension : SHADER_PERMUTATION_BOOL("SHARP");

	class FSpriteVS final : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FSpriteVS);
		SHADER_USE_PARAMETER_STRUCT(FSpriteVS, FGlobalShader);
		using FParameters = FSpriteParameters;
		using FPermutationDomain = TShaderPermutationDomain<FPosesDimension, FTexturedDimension, FMaskedDimension, FSharpDimension>;

		static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
		{
			const FPermutationDomain Domain(Parameters.PermutationId);
			return Domain.Get<FTexturedDimension>() || !Domain.Get<FSharpDimension>();
		}
	};

	class FSpritePS final : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FSpritePS);
		SHADER_USE_PARAMETER_STRUCT(FSpritePS, FGlobalShader);
		using FParameters = FSpriteParameters;
		using FPermutationDomain = TShaderPermutationDomain<FTexturedDimension, FMaskedDimension, FFogDimension,
			FColourMatrixDimension, FGreyDimension, FToneDimension, FSharpDimension>;

		static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
		{
			const FPermutationDomain Domain(Parameters.PermutationId);
			return Domain.Get<FTexturedDimension>() || !Domain.Get<FSharpDimension>();
		}
	};

	BEGIN_SHADER_PARAMETER_STRUCT(FSpritePartsPassParameters, )
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, Vertices)
		RENDER_TARGET_BINDING_SLOTS()
	END_SHADER_PARAMETER_STRUCT()
}

IMPLEMENT_GLOBAL_SHADER(FSpriteVS, "/Psypher/Private/Sprite.usf", "MainVS", SF_Vertex);
IMPLEMENT_GLOBAL_SHADER(FSpritePS, "/Psypher/Private/Sprite.usf", "MainPS", SF_Pixel);

namespace
{
	struct FSpritePartPass
	{
		FSpriteParameters Parameters;
		TShaderRef<FSpriteVS> VertexShader;
		TShaderRef<FSpritePS> PixelShader;
		FRHIBlendState* Blend = nullptr;
	};
}

void AddSpritePartsPass(FRDGBuilder& GraphBuilder, FRDGTextureRef Target, FRDGBufferSRVRef Vertices,
	const std::vector<Draw::FPlannedSprite>& Parts, const FIntRect& Viewport, const FIntRect& Scissor, const FGameTextures& Textures,
	bool bSharpArt)
{
	if (Parts.empty())
	{
		return;
	}
	FSpritePartsPassParameters* Pass = GraphBuilder.AllocParameters<FSpritePartsPassParameters>();
	Pass->Vertices = Vertices;
	Pass->RenderTargets[0] = FRenderTargetBinding(Target, ERenderTargetLoadAction::ELoad);
	const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
	FRHITexture* White = GWhiteTexture->TextureRHI;
	TArray<FSpritePartPass, SceneRenderingAllocator>* Draws = GraphBuilder.AllocObject<TArray<FSpritePartPass, SceneRenderingAllocator>>();
	for (const Draw::FPlannedSprite& Part : Parts)
	{
		FSpritePartPass& PartDraw = Draws->AddDefaulted_GetRef();
		FSpriteParameters& P = PartDraw.Parameters;
		P.Vertices = Vertices;
		P.FirstVertex = Part.FirstVertex;
		P.Transform0 = NumbersOf(Part.Transform[0]);
		P.Transform1 = NumbersOf(Part.Transform[1]);
		P.Transform2 = NumbersOf(Part.Transform[2]);
		P.Transform3 = NumbersOf(Part.Transform[3]);
		P.Weights = NumbersOf(Part.Weights);
		P.MaterialColour = NumbersOf(Part.MaterialColour);
		P.InverseTextureSize = FVector2f(Part.InverseTextureSize[0], Part.InverseTextureSize[1]);
		P.MaskRectangle = NumbersOf(Part.MaskRectangle);
		P.FogColour = NumbersOf(Part.FogColour);
		for (int32 Row = 0; Row < 3; ++Row)
		{
			P.ColourMatrix[Row] = NumbersOf(Part.ColourMatrix[Row]);
		}
		P.GreyRate = Part.GreyRate;
		for (int32 Row = 0; Row < 16; ++Row)
		{
			P.ToneCurves[Row] = NumbersOf(Part.ToneCurves[Row]);
		}
		FRHITexture* Picture = Part.bTextured ? Textures.Find(Part.Texture) : nullptr;
		FRHITexture* MaskTexture = Part.bMasked ? Textures.Find(Part.MaskTexture) : nullptr;
		P.Picture = Picture != nullptr ? Picture : White;
		P.Mask = MaskTexture != nullptr ? MaskTexture : White;
		// The sprites' samplers wrap, as the framework's do (its pictures and masks alike).
		const bool bSharp = bSharpArt && Part.bTextured;
		P.PictureSampler = Part.bBilinear || bSharp ? TStaticSamplerState<SF_Bilinear, AM_Wrap, AM_Wrap, AM_Wrap>::GetRHI()
			: TStaticSamplerState<SF_Point, AM_Wrap, AM_Wrap, AM_Wrap>::GetRHI();
		P.MaskSampler = TStaticSamplerState<SF_Point, AM_Wrap, AM_Wrap, AM_Wrap>::GetRHI();

		FSpriteVS::FPermutationDomain VertexPermutation;
		VertexPermutation.Set<FPosesDimension>(Part.Poses);
		VertexPermutation.Set<FTexturedDimension>(Part.bTextured);
		VertexPermutation.Set<FMaskedDimension>(Part.bMasked);
		VertexPermutation.Set<FSharpDimension>(bSharp);
		FSpritePS::FPermutationDomain PixelPermutation;
		PixelPermutation.Set<FTexturedDimension>(Part.bTextured);
		PixelPermutation.Set<FMaskedDimension>(Part.bMasked);
		PixelPermutation.Set<FFogDimension>(Part.bFog);
		PixelPermutation.Set<FColourMatrixDimension>(Part.bColourMatrix);
		PixelPermutation.Set<FGreyDimension>(Part.bGrey);
		PixelPermutation.Set<FToneDimension>(Part.bTone);
		PixelPermutation.Set<FSharpDimension>(bSharp);
		PartDraw.VertexShader = TShaderMapRef<FSpriteVS>(ShaderMap, VertexPermutation);
		PartDraw.PixelShader = TShaderMapRef<FSpritePS>(ShaderMap, PixelPermutation);
		PartDraw.Blend = BlendStateOf(Part.Blend);
	}
	GraphBuilder.AddPass(RDG_EVENT_NAME("SpriteParts"), Pass, ERDGPassFlags::Raster,
		[Draws, Viewport, Scissor](FRDGAsyncTask, FRHICommandList& RHICmdList)
		{
			RHICmdList.SetViewport(static_cast<float>(Viewport.Min.X), static_cast<float>(Viewport.Min.Y), 0.0f,
				static_cast<float>(Viewport.Max.X), static_cast<float>(Viewport.Max.Y), 1.0f);
			RHICmdList.SetScissorRect(true, Scissor.Min.X, Scissor.Min.Y, Scissor.Max.X, Scissor.Max.Y);
			for (const FSpritePartPass& PartDraw : *Draws)
			{
				FGraphicsPipelineStateInitializer State;
				RHICmdList.ApplyCachedRenderTargets(State);
				State.BlendState = PartDraw.Blend;
				State.RasterizerState = TStaticRasterizerState<FM_Solid, CM_None>::GetRHI();
				State.DepthStencilState = TStaticDepthStencilState<false, CF_Always>::GetRHI();
				State.BoundShaderState.VertexDeclarationRHI = GEmptyVertexDeclaration.VertexDeclarationRHI;
				State.BoundShaderState.VertexShaderRHI = PartDraw.VertexShader.GetVertexShader();
				State.BoundShaderState.PixelShaderRHI = PartDraw.PixelShader.GetPixelShader();
				State.PrimitiveType = PT_TriangleList;
				SetGraphicsPipelineState(RHICmdList, State, 0);
				SetShaderParameters(RHICmdList, PartDraw.VertexShader, PartDraw.VertexShader.GetVertexShader(), PartDraw.Parameters);
				SetShaderParameters(RHICmdList, PartDraw.PixelShader, PartDraw.PixelShader.GetPixelShader(), PartDraw.Parameters);
				RHICmdList.DrawPrimitive(0, Draw::FPlannedSprite::DrawnVertices / 3, 1);
			}
		});
}
