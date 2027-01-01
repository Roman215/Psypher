#include "Rendering/MeshParts.h"

#include "CommonRenderResources.h"
#include "GlobalShader.h"
#include "PipelineStateCache.h"
#include "Presentation/ShapeDraw.h"
#include "Presentation/TextDraw.h"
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
	BEGIN_SHADER_PARAMETER_STRUCT(FMeshParameters, )
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, Vertices)
		SHADER_PARAMETER(uint32, FirstVertex)
		SHADER_PARAMETER(FVector4f, Transform0)
		SHADER_PARAMETER(FVector4f, Transform1)
		SHADER_PARAMETER(FVector4f, Transform2)
		SHADER_PARAMETER(FVector4f, Transform3)
		SHADER_PARAMETER(FVector2f, TexelScale)
		SHADER_PARAMETER(FVector4f, MaskRectangle)
		SHADER_PARAMETER(float, TextureAlpha)
		SHADER_PARAMETER_TEXTURE(Texture2D, Picture)
		SHADER_PARAMETER_SAMPLER(SamplerState, PictureSampler)
		SHADER_PARAMETER_TEXTURE(Texture2D, Mask)
		SHADER_PARAMETER_SAMPLER(SamplerState, MaskSampler)
	END_SHADER_PARAMETER_STRUCT()

	class FMeshTexturedDimension : SHADER_PERMUTATION_BOOL("TEXTURED");
	class FMeshMaskedDimension : SHADER_PERMUTATION_BOOL("MASKED");
	class FMeshSharpDimension : SHADER_PERMUTATION_BOOL("SHARP");

	class FMeshVS final : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FMeshVS);
		SHADER_USE_PARAMETER_STRUCT(FMeshVS, FGlobalShader);
		using FParameters = FMeshParameters;
		using FPermutationDomain = TShaderPermutationDomain<FMeshSharpDimension>;
	};

	class FMeshPS final : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FMeshPS);
		SHADER_USE_PARAMETER_STRUCT(FMeshPS, FGlobalShader);
		using FParameters = FMeshParameters;
		using FPermutationDomain = TShaderPermutationDomain<FMeshTexturedDimension, FMeshMaskedDimension, FMeshSharpDimension>;

		static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
		{
			const FPermutationDomain Domain(Parameters.PermutationId);
			return Domain.Get<FMeshTexturedDimension>() || !Domain.Get<FMeshSharpDimension>();
		}
	};

	BEGIN_SHADER_PARAMETER_STRUCT(FMeshPassParameters, )
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, Vertices)
		RDG_TEXTURE_ACCESS(Kept, ERHIAccess::SRVGraphics)
		RDG_TEXTURE_ACCESS(Stage, ERHIAccess::SRVGraphics)
		RDG_TEXTURE_ACCESS(Screen, ERHIAccess::SRVGraphics)
		RENDER_TARGET_BINDING_SLOTS()
	END_SHADER_PARAMETER_STRUCT()
}

IMPLEMENT_GLOBAL_SHADER(FMeshVS, "/Psypher/Private/Mesh.usf", "MainVS", SF_Vertex);
IMPLEMENT_GLOBAL_SHADER(FMeshPS, "/Psypher/Private/Mesh.usf", "MainPS", SF_Pixel);

namespace
{
	template <ESamplerFilter Filter, ESamplerAddressMode U>
	FRHISamplerState* SamplerDown(Draw::ETextureAddress V)
	{
		switch (V)
		{
		case Draw::ETextureAddress::Mirror: return TStaticSamplerState<Filter, U, AM_Mirror, AM_Clamp>::GetRHI();
		case Draw::ETextureAddress::Clamp: return TStaticSamplerState<Filter, U, AM_Clamp, AM_Clamp>::GetRHI();
		default: return TStaticSamplerState<Filter, U, AM_Wrap, AM_Clamp>::GetRHI();
		}
	}

	template <ESamplerFilter Filter>
	FRHISamplerState* SamplerAcross(const Draw::FSampler& Sampler)
	{
		switch (Sampler.U)
		{
		case Draw::ETextureAddress::Mirror: return SamplerDown<Filter, AM_Mirror>(Sampler.V);
		case Draw::ETextureAddress::Clamp: return SamplerDown<Filter, AM_Clamp>(Sampler.V);
		default: return SamplerDown<Filter, AM_Wrap>(Sampler.V);
		}
	}

	FRHISamplerState* SamplerOf(const Draw::FSampler& Sampler)
	{
		return Sampler.Bilinear ? SamplerAcross<SF_Bilinear>(Sampler) : SamplerAcross<SF_Point>(Sampler);
	}

	EPrimitiveType TopologyOf(Draw::FPlannedMesh::EPrimitive Primitive)
	{
		switch (Primitive)
		{
		case Draw::FPlannedMesh::EPrimitive::Points: return PT_PointList;
		case Draw::FPlannedMesh::EPrimitive::Lines: return PT_LineList;
		default: return PT_TriangleList;
		}
	}

	uint32 PrimitivesOf(const Draw::FPlannedMesh& Part)
	{
		switch (Part.Primitive)
		{
		case Draw::FPlannedMesh::EPrimitive::Points: return Part.VertexCount;
		case Draw::FPlannedMesh::EPrimitive::Lines: return Part.VertexCount / 2;
		default: return Part.VertexCount / 3;
		}
	}

	struct FMeshPartPass
	{
		FMeshParameters Parameters;
		TShaderRef<FMeshVS> VertexShader;
		TShaderRef<FMeshPS> PixelShader;
		FRHIBlendState* Blend = nullptr;
		EPrimitiveType Topology = PT_TriangleList;
		uint32 Primitives = 0;
		/** It is drawn from a picture of the frame's own. */
		FRDGTexture* Drawn = nullptr;
	};
}

void AddMeshPartsPass(FRDGBuilder& GraphBuilder, FRDGTextureRef Target, FRDGBufferSRVRef Vertices,
	const std::vector<Draw::FPlannedMesh>& Parts, const FIntRect& Viewport, const FIntRect& Scissor, const FGameTextures& Textures,
	const FDrawnPictures& Drawn, bool bSharpArt)
{
	if (Parts.empty())
	{
		return;
	}
	FMeshPassParameters* Pass = GraphBuilder.AllocParameters<FMeshPassParameters>();
	Pass->Vertices = Vertices;
	Pass->RenderTargets[0] = FRenderTargetBinding(Target, ERenderTargetLoadAction::ELoad);
	// The pass reads only those of the frame's pictures its parts are drawn from.
	const auto DrawnFor = [&Drawn, Pass](const Draw::FPlannedMesh& Part) -> FRDGTexture*
	{
		if (Part.Texture && *Part.Texture == Draw::KeptPicture)
		{
			Pass->Kept = Drawn.Kept;
			return Drawn.Kept;
		}
		if (Part.Texture && *Part.Texture == Draw::StagePicture)
		{
			Pass->Stage = Drawn.Stage;
			return Drawn.Stage;
		}
		if (Part.Texture && *Part.Texture == Draw::ScreenPicture)
		{
			Pass->Screen = Drawn.Screen;
			return Drawn.Screen;
		}
		return nullptr;
	};
	const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
	FRHITexture* White = GWhiteTexture->TextureRHI;
	TArray<FMeshPartPass, SceneRenderingAllocator>* Draws =
		GraphBuilder.AllocObject<TArray<FMeshPartPass, SceneRenderingAllocator>>();
	for (const Draw::FPlannedMesh& Part : Parts)
	{
		FMeshPartPass& PartDraw = Draws->AddDefaulted_GetRef();
		FMeshParameters& P = PartDraw.Parameters;
		P.Vertices = Vertices;
		P.FirstVertex = Part.FirstVertex;
		P.Transform0 = NumbersOf(Part.Transform[0]);
		P.Transform1 = NumbersOf(Part.Transform[1]);
		P.Transform2 = NumbersOf(Part.Transform[2]);
		P.Transform3 = NumbersOf(Part.Transform[3]);
		P.TexelScale = FVector2f(Part.TexelScale[0], Part.TexelScale[1]);
		P.MaskRectangle = NumbersOf(Part.MaskRectangle);
		P.TextureAlpha = Part.bOpaqueTexture ? 0.0f : 1.0f;
		FRHITexture* Picture = Part.Texture ? Textures.Find(*Part.Texture) : nullptr;
		FRHITexture* MaskTexture = Part.MaskTexture ? Textures.Find(*Part.MaskTexture) : nullptr;
		P.Picture = Picture != nullptr ? Picture : White;
		PartDraw.Drawn = DrawnFor(Part);
		P.Mask = MaskTexture != nullptr ? MaskTexture : White;
		// A shape's picture is a glow or the screen itself; a text's are its letters.
		const bool bSharp = bSharpArt && !Part.bShape && Part.Texture.has_value();
		P.PictureSampler = bSharp ? TStaticSamplerState<SF_Bilinear, AM_Wrap, AM_Wrap, AM_Clamp>::GetRHI() : SamplerOf(Part.Sampler);
		P.MaskSampler = SamplerOf(Part.bShape ? Draw::ShapeMaskSampler : Draw::TextMaskSampler);

		FMeshPS::FPermutationDomain Permutation;
		Permutation.Set<FMeshTexturedDimension>(Part.Texture.has_value());
		Permutation.Set<FMeshMaskedDimension>(Part.MaskTexture.has_value());
		Permutation.Set<FMeshSharpDimension>(bSharp);
		FMeshVS::FPermutationDomain VertexPermutation;
		VertexPermutation.Set<FMeshSharpDimension>(bSharp);
		PartDraw.VertexShader = TShaderMapRef<FMeshVS>(ShaderMap, VertexPermutation);
		PartDraw.PixelShader = TShaderMapRef<FMeshPS>(ShaderMap, Permutation);
		PartDraw.Blend = Part.bShape ? ShapeBlendState(Part.Blend) : TextBlendState(Part.Blend);
		PartDraw.Topology = TopologyOf(Part.Primitive);
		PartDraw.Primitives = PrimitivesOf(Part);
	}
	GraphBuilder.AddPass(RDG_EVENT_NAME("TextsAndShapes"), Pass, ERDGPassFlags::Raster,
		[Draws, Pass, Viewport, Scissor](FRDGAsyncTask, FRHICommandList& RHICmdList)
		{
			RHICmdList.SetViewport(static_cast<float>(Viewport.Min.X), static_cast<float>(Viewport.Min.Y), 0.0f,
				static_cast<float>(Viewport.Max.X), static_cast<float>(Viewport.Max.Y), 1.0f);
			RHICmdList.SetScissorRect(true, Scissor.Min.X, Scissor.Min.Y, Scissor.Max.X, Scissor.Max.Y);
			for (FMeshPartPass& PartDraw : *Draws)
			{
				if (PartDraw.Drawn != nullptr)
				{
					// Only now has the graph a texture behind it.
					PartDraw.Parameters.Picture = PartDraw.Drawn->GetRHI();
				}
				FGraphicsPipelineStateInitializer State;
				RHICmdList.ApplyCachedRenderTargets(State);
				State.BlendState = PartDraw.Blend;
				State.RasterizerState = TStaticRasterizerState<FM_Solid, CM_None>::GetRHI();
				State.DepthStencilState = TStaticDepthStencilState<false, CF_Always>::GetRHI();
				State.BoundShaderState.VertexDeclarationRHI = GEmptyVertexDeclaration.VertexDeclarationRHI;
				State.BoundShaderState.VertexShaderRHI = PartDraw.VertexShader.GetVertexShader();
				State.BoundShaderState.PixelShaderRHI = PartDraw.PixelShader.GetPixelShader();
				State.PrimitiveType = PartDraw.Topology;
				SetGraphicsPipelineState(RHICmdList, State, 0);
				SetShaderParameters(RHICmdList, PartDraw.VertexShader, PartDraw.VertexShader.GetVertexShader(), PartDraw.Parameters);
				SetShaderParameters(RHICmdList, PartDraw.PixelShader, PartDraw.PixelShader.GetPixelShader(), PartDraw.Parameters);
				RHICmdList.DrawPrimitive(0, PartDraw.Primitives, 1);
			}
		});
}
