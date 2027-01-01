#include "Rendering/PlanRenderer.h"

#include "Kit/Gpu/Gpu.h"
#include "Kit/Gpu/GpuTextures.h"
#include "MeshMainPS.h"
#include "MeshMainPS_SHARP.h"
#include "MeshMainVS.h"
#include "MeshMainVS_POINT_SIZE.h"
#include "MeshMainVS_SHARP.h"
#include "Presentation/ShapeDraw.h"
#include "Presentation/TextDraw.h"
#include "RectangleCopyPS.h"
#include "RectangleFillPS.h"
#include "RectangleRectangleVS.h"
#include "RectangleShowPS.h"
#include "RectangleToneCopyPS.h"
#include "Rendering/CounterDigits.h"
#include "Rendering/GamePictures.h"
#include "Rendering/GpuBlends.h"
#include "SpriteMainPS.h"
#include "SpriteMainPS_SHARP.h"
#include "SpriteMainVS.h"
#include "SpriteMainVS_POSES_2.h"
#include "SpriteMainVS_POSES_2_SHARP.h"
#include "SpriteMainVS_POSES_4.h"
#include "SpriteMainVS_POSES_4_SHARP.h"
#include "SpriteMainVS_SHARP.h"

#include <SDL3/SDL_log.h>

#include <algorithm>
#include <cmath>
#include <span>
#include <vector>

namespace Psypher::Sdl
{
	using namespace Presentation;

	namespace
	{
		constexpr FNumbers4 Black = {0.0f, 0.0f, 0.0f, 1.0f}, WhiteColour = {1.0f, 1.0f, 1.0f, 1.0f};
		constexpr FBlendState Opaque;
		/** The screen less a copy's colour, the copy's alpha unread. */
		constexpr FBlendState LessBlend = {true, true, {EBlendFactor::One, EBlendFunction::ReverseSubtract, EBlendFactor::One},
			{EBlendFactor::Zero, EBlendFunction::Add, EBlendFactor::One}};

		// The shaders' constants, each padded to the sixteen bytes they are counted in.

		struct FSpriteVertexConstants
		{
			std::array<FNumbers4, 4> Transform{};
			FNumbers4 Weights{}, MaterialColour{}, MaskRectangle{};
			std::array<float, 2> InverseTextureSize{};
			uint32 FirstVertex = 0;
			uint32 Unused = 0;
		};

		struct FSpritePixelConstants
		{
			FNumbers4 FogColour{};
			std::array<FNumbers4, 3> ColourMatrix{};
			std::array<FNumbers4, 16> ToneCurves{};
			float GreyRate = 0.0f;
			uint32 Features = 0;
			std::array<uint32, 2> Unused{};
		};

		struct FMeshVertexConstants
		{
			std::array<FNumbers4, 4> Transform{};
			FNumbers4 MaskRectangle{};
			std::array<float, 2> TexelScale{};
			uint32 FirstVertex = 0;
			uint32 Unused = 0;
		};

		struct FMeshPixelConstants
		{
			float TextureAlpha = 1.0f;
			std::array<float, 3> Unused{};
		};

		struct FRectangleVertexConstants
		{
			FNumbers4 Rectangle{}, SourceRectangle{};
			std::array<float, 2> TargetSize{}, Unused{};
		};

		struct FRectanglePixelConstants
		{
			FNumbers4 FillColour = WhiteColour;
			std::array<FNumbers4, 16> ToneCurves{};
		};

		struct FStage
		{
			SdlKit::FShaderCode Code;
			SdlKit::FShaderBindings Bindings;
		};

		constexpr SdlKit::FShaderBindings FromList = {0, 0, 1, 1}, FromCorners = {0, 0, 0, 1}, OfPictures = {2, 0, 0, 1}, OfOne = {1, 0, 0, 1};

		FNumbers4 Edges(const FPixelBox& Box)
		{
			return {static_cast<float>(Box.Left), static_cast<float>(Box.Top), static_cast<float>(Box.Right), static_cast<float>(Box.Bottom)};
		}

		SDL_GPUPrimitiveType PrimitiveOf(FPlannedMesh::EPrimitive Primitive)
		{
			switch (Primitive)
			{
			case FPlannedMesh::EPrimitive::Points: return SDL_GPU_PRIMITIVETYPE_POINTLIST;
			case FPlannedMesh::EPrimitive::Lines: return SDL_GPU_PRIMITIVETYPE_LINELIST;
			default: return SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
			}
		}

		SDL_GPUSamplerAddressMode AddressOf(ETextureAddress Address)
		{
			switch (Address)
			{
			case ETextureAddress::Mirror: return SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT;
			case ETextureAddress::Clamp: return SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
			default: return SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
			}
		}
	}

	uint64 FPlanRenderer::FPipelineKind::Key() const
	{
		uint64 Made = 0;
		const auto Add = [&Made](uint32 Value, int32 Bits) { Made = Made << Bits | Value; };
		Add(static_cast<uint32>(Program), 4);
		Add(bSharp ? 1 : 0, 1);
		Add(static_cast<uint32>(Primitive), 3);
		Add(static_cast<uint32>(Format), 8);
		Add(Blend.Enabled ? 1 : 0, 1);
		Add(Blend.SeparateAlpha ? 1 : 0, 1);
		for (const FBlendEquation& Each : {Blend.Colour, Blend.Alpha})
		{
			Add(static_cast<uint32>(Each.Source), 4);
			Add(static_cast<uint32>(Each.Function), 3);
			Add(static_cast<uint32>(Each.Destination), 4);
		}
		return Made;
	}

	FPlanRenderer::FPlanRenderer(SDL_GPUDevice* InDevice, SDL_GPUTextureFormat InFormat) : Device(InDevice), OutputFormat(InFormat) {}

#define PSYPHER_SHADER(Name, Entry) {Name##Spirv, Name##Msl, Entry}

	std::unique_ptr<FPlanRenderer> FPlanRenderer::Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat Format)
	{
		std::unique_ptr<FPlanRenderer> Made(new FPlanRenderer(Device, Format));
		bool bMade = true;
		const auto Add = [&](EProgram Program, bool bSharp, const FStage& Vertex, const FStage& Pixel)
		{
			const std::size_t At = static_cast<std::size_t>(Program), Sharp = bSharp ? 1 : 0;
			Made->Vertices[At][Sharp] = SdlKit::FGpuShader(Device, SdlKit::CreateShader(Device, Vertex.Code, SDL_GPU_SHADERSTAGE_VERTEX, Vertex.Bindings));
			Made->Pixels[At][Sharp] = SdlKit::FGpuShader(Device, SdlKit::CreateShader(Device, Pixel.Code, SDL_GPU_SHADERSTAGE_FRAGMENT, Pixel.Bindings));
			bMade = bMade && Made->Vertices[At][Sharp] && Made->Pixels[At][Sharp];
		};
		const FStage Sprite = {PSYPHER_SHADER(SpriteMainPS, "MainPS"), OfPictures}, SharpSprite = {PSYPHER_SHADER(SpriteMainPS_SHARP, "MainPS"), OfPictures};
		Add(EProgram::Sprite1, false, {PSYPHER_SHADER(SpriteMainVS, "MainVS"), FromList}, Sprite);
		Add(EProgram::Sprite1, true, {PSYPHER_SHADER(SpriteMainVS_SHARP, "MainVS"), FromList}, SharpSprite);
		Add(EProgram::Sprite2, false, {PSYPHER_SHADER(SpriteMainVS_POSES_2, "MainVS"), FromList}, Sprite);
		Add(EProgram::Sprite2, true, {PSYPHER_SHADER(SpriteMainVS_POSES_2_SHARP, "MainVS"), FromList}, SharpSprite);
		Add(EProgram::Sprite4, false, {PSYPHER_SHADER(SpriteMainVS_POSES_4, "MainVS"), FromList}, Sprite);
		Add(EProgram::Sprite4, true, {PSYPHER_SHADER(SpriteMainVS_POSES_4_SHARP, "MainVS"), FromList}, SharpSprite);
		const FStage Mesh = {PSYPHER_SHADER(MeshMainPS, "MainPS"), OfPictures};
		Add(EProgram::Mesh, false, {PSYPHER_SHADER(MeshMainVS, "MainVS"), FromList}, Mesh);
		Add(EProgram::Mesh, true, {PSYPHER_SHADER(MeshMainVS_SHARP, "MainVS"), FromList}, {PSYPHER_SHADER(MeshMainPS_SHARP, "MainPS"), OfPictures});
		Add(EProgram::MeshPoints, false, {PSYPHER_SHADER(MeshMainVS_POINT_SIZE, "MainVS"), FromList}, Mesh);
		const FStage Corners = {PSYPHER_SHADER(RectangleRectangleVS, "RectangleVS"), FromCorners};
		Add(EProgram::Fill, false, Corners, {PSYPHER_SHADER(RectangleFillPS, "FillPS"), FromCorners});
		Add(EProgram::Copy, false, Corners, {PSYPHER_SHADER(RectangleCopyPS, "CopyPS"), OfOne});
		Add(EProgram::ToneCopy, false, Corners, {PSYPHER_SHADER(RectangleToneCopyPS, "ToneCopyPS"), OfOne});
		Add(EProgram::Show, false, Corners, {PSYPHER_SHADER(RectangleShowPS, "ShowPS"), {1, 0, 0, 0}});

		constexpr std::array Addresses = {ETextureAddress::Wrap, ETextureAddress::Mirror, ETextureAddress::Clamp};
		for (const ETextureAddress Across : Addresses)
		{
			for (const ETextureAddress Down : Addresses)
			{
				for (const bool bBetween : {false, true})
				{
					SDL_GPUSamplerCreateInfo Info{};
					Info.min_filter = Info.mag_filter = bBetween ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
					Info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
					Info.address_mode_u = AddressOf(Across);
					Info.address_mode_v = AddressOf(Down);
					Info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
					SdlKit::FGpuSampler& Sampler = Made->Samplers[static_cast<std::size_t>(Across)][static_cast<std::size_t>(Down)][bBetween ? 1 : 0];
					Sampler = SdlKit::FGpuSampler(Device, SDL_CreateGPUSampler(Device, &Info));
					bMade = bMade && Sampler;
				}
			}
		}

		SDL_GPUCommandBuffer* const Commands = bMade ? SDL_AcquireGPUCommandBuffer(Device) : nullptr;
		if (Commands == nullptr)
		{
			return nullptr;
		}
		constexpr std::array<std::byte, 4> Pixel = {std::byte{255}, std::byte{255}, std::byte{255}, std::byte{255}};
		SDL_GPUCopyPass* const Copy = SDL_BeginGPUCopyPass(Commands);
		Made->WhitePixel = SdlKit::MakeFilledTexture(Device, Copy, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 1, 1, Pixel);
		SDL_EndGPUCopyPass(Copy);
		if (!SDL_SubmitGPUCommandBuffer(Commands) || !Made->WhitePixel)
		{
			return nullptr;
		}
		Made->MakeAhead();
		return Made;
	}

#undef PSYPHER_SHADER

	SdlKit::FGpuPipeline FPlanRenderer::Make(const FPipelineKind& Kind) const
	{
		SDL_GPUColorTargetDescription Colour{};
		Colour.format = Kind.Format;
		Colour.blend_state = BlendOf(Kind.Blend);
		SDL_GPUGraphicsPipelineCreateInfo Info{};
		Info.vertex_shader = Vertices[static_cast<std::size_t>(Kind.Program)][Kind.bSharp ? 1 : 0].Get();
		Info.fragment_shader = Pixels[static_cast<std::size_t>(Kind.Program)][Kind.bSharp ? 1 : 0].Get();
		Info.primitive_type = Kind.Primitive;
		Info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
		Info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
		Info.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
		Info.target_info.color_target_descriptions = &Colour;
		Info.target_info.num_color_targets = 1;
		SdlKit::FGpuPipeline Made(Device, SDL_CreateGPUGraphicsPipeline(Device, &Info));
		if (!Made)
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Something cannot be drawn: %s", SDL_GetError());
		}
		return Made;
	}

	SDL_GPUGraphicsPipeline* FPlanRenderer::Pipeline(const FPipelineKind& Kind)
	{
		std::unique_lock Lock(PipelinesLock);
		const auto [At, bNew] = Pipelines.try_emplace(Kind.Key());
		FPipeline& Found = At->second;
		if (bNew)
		{
			Lock.unlock();
			SdlKit::FGpuPipeline Made = Make(Kind);
			Lock.lock();
			Found.Made = std::move(Made);
			Found.bReady = true;
			PipelineReady.notify_all();
		}
		else
		{
			PipelineReady.wait(Lock, [&Found] { return Found.bReady; });
		}
		return Found.Made.Get();
	}

	std::vector<FPlanRenderer::FPipelineKind> FPlanRenderer::UsualKinds() const
	{
		std::vector<FPipelineKind> Kinds;
		const auto Add = [&Kinds](EProgram Program, bool bSharp, const FBlendState& Blend, SDL_GPUPrimitiveType Primitive = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST)
		{
			Kinds.push_back({Program, bSharp, Blend, Primitive, SceneFormat});
		};
		Add(EProgram::Show, false, Opaque);
		Kinds.back().Format = OutputFormat;
		Add(EProgram::Fill, false, Opaque);
		// Over, added and taken away; then, seldom seen, the same by what is drawn over.
		for (const std::array<int32, 3>& Modes : {std::array{0, 1, 2}, std::array{3, 4, 5}})
		{
			// What has no picture is never sharp, and with the option off nothing is.
			for (const bool bSharp : {true, false})
			{
				for (const EProgram Sprite : {EProgram::Sprite1, EProgram::Sprite2, EProgram::Sprite4})
				{
					for (const int32 Mode : Modes) { Add(Sprite, bSharp, BlendForMode(Mode)); }
				}
				for (const int32 Mode : Modes)
				{
					if (Mode < 3) { Add(EProgram::Mesh, bSharp, BlendForText(Mode)); }
				}
			}
			for (const int32 Mode : Modes) { Add(EProgram::Copy, false, BlendForMode(Mode)); }
		}
		for (const int32 Mode : {0, 1, 2})
		{
			Add(EProgram::Mesh, false, BlendForShape(Mode));
			Add(EProgram::Mesh, false, BlendForShape(Mode), SDL_GPU_PRIMITIVETYPE_LINELIST);
			Add(EProgram::MeshPoints, false, BlendForShape(Mode), SDL_GPU_PRIMITIVETYPE_POINTLIST);
		}
		Add(EProgram::Copy, false, Opaque);
		Add(EProgram::Copy, false, LessBlend);
		Add(EProgram::ToneCopy, false, Opaque);
		return Kinds;
	}

	void FPlanRenderer::MakeAhead()
	{
		for (std::thread& Maker : Makers)
		{
			Maker = std::thread([this, Kinds = UsualKinds()]
			{
				for (std::size_t Next = NextKind++; Next < Kinds.size() && !bEnds; Next = NextKind++) { Pipeline(Kinds[Next]); }
			});
		}
	}

	FPlanRenderer::~FPlanRenderer()
	{
		bEnds = true;
		for (std::thread& Maker : Makers)
		{
			if (Maker.joinable()) { Maker.join(); }
		}
	}

	SDL_GPUSampler* FPlanRenderer::Sampler(const FSampler& Sampler) const
	{
		return Samplers[static_cast<std::size_t>(Sampler.U)][static_cast<std::size_t>(Sampler.V)][Sampler.Bilinear ? 1 : 0].Get();
	}

	SDL_GPUTexture* FPlanRenderer::Target(SdlKit::FGpuTexture& Place)
	{
		if (!Place)
		{
			Place = SdlKit::MakeTexture(Device, SceneFormat, Width, Height, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
		}
		return Place.Get();
	}

	/** A frame's commands: the passes over its pictures, and what the GPU has bound in the one that is open. */
	class FPlanRenderer::FFrameDraw
	{
	public:
		FFrameDraw(FPlanRenderer& InRenderer, SDL_GPUCommandBuffer* InCommands, SDL_GPUTextureFormat InFormat, FPixelBox InWhole)
			: Renderer(InRenderer), Commands(InCommands), Format(InFormat), Whole(InWhole) {}
		~FFrameDraw() { End(); }
		FFrameDraw(const FFrameDraw&) = delete;
		FFrameDraw& operator=(const FFrameDraw&) = delete;

		void PlaySteps(const FFramePlan& Plan, FGamePictures& Pictures, bool bSharpArt);

		/** What is drawn next goes into a picture, over what it holds or on black. */
		void Into(SDL_GPUTexture* Target, bool bOnBlack = false);
		void End();

		/** What a rectangle is filled with: a picture's rectangle, or a colour alone. */
		struct FFilling
		{
			EProgram Program = EProgram::Fill;
			SDL_GPUTexture* Source = nullptr;
			/** Of the source, in its pixels, and how many it has. */
			FPixelBox From, SourceWhole;
			const std::array<FNumbers4, 16>* ToneCurves = nullptr;
			/** The rectangle has more pixels than what fills it. */
			bool bEnlarged = false;
		};
		/** A rectangle of the target in its pixels filled, cut to a scissor. */
		void Rectangle(const FPixelBox& Box, const FPixelBox& Scissor, const FNumbers4& Colour, const FFilling& With, const FBlendState& Blend = Opaque);

	private:
		void Place(const FPixelBox& Viewport, const FPixelBox& Scissor);
		bool Use(const FPipelineKind& Kind);
		void Bind(SDL_GPUTexture* Picture, SDL_GPUSampler* PictureSampler, SDL_GPUTexture* Mask, SDL_GPUSampler* MaskSampler);
		void Read(SDL_GPUBuffer* List);
		template <typename TVertex, typename TPixel>
		void Push(const TVertex& Vertex, const TPixel& Pixel);

		void Sprites(const std::vector<FPlannedSprite>& Parts);
		void Meshes(const std::vector<FPlannedMesh>& Parts, SDL_GPUTexture* Kept, SDL_GPUTexture* Stage);
		void CopyOver(SDL_GPUTexture* From, SDL_GPUTexture* To);
		/** One picture's whole laid over another's through tone curves, or as it is. */
		void GiveBack(SDL_GPUTexture* From, SDL_GPUTexture* To, const std::optional<std::array<FNumbers4, 16>>& ToneCurves);
		void Keep(FGamePictures& In);

		FPlanRenderer& Renderer;
		SDL_GPUCommandBuffer* Commands;
		/** The format of all it draws into, and their size. */
		SDL_GPUTextureFormat Format;
		FPixelBox Whole;
		FGamePictures* Pictures = nullptr;
		bool bSharp = false;

		SDL_GPURenderPass* Pass = nullptr;
		SDL_GPUTexture* Target = nullptr;
		SDL_GPUGraphicsPipeline* Bound = nullptr;
		SDL_GPUBuffer* List = nullptr;
		std::array<const void*, 4> Textures{};
		std::vector<std::byte> VertexConstants, PixelConstants;
	};

	void FPlanRenderer::FFrameDraw::Into(SDL_GPUTexture* Next, bool bOnBlack)
	{
		if (Pass != nullptr && Target == Next && !bOnBlack)
		{
			return;
		}
		End();
		SDL_GPUColorTargetInfo Colour{};
		Colour.texture = Next;
		Colour.clear_color = {0.0f, 0.0f, 0.0f, 1.0f};
		Colour.load_op = bOnBlack ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
		Colour.store_op = SDL_GPU_STOREOP_STORE;
		Pass = SDL_BeginGPURenderPass(Commands, &Colour, 1, nullptr);
		Target = Next;
	}

	void FPlanRenderer::FFrameDraw::End()
	{
		if (Pass != nullptr)
		{
			SDL_EndGPURenderPass(Pass);
			Pass = nullptr;
			Target = nullptr;
			Bound = nullptr;
			List = nullptr;
			Textures = {};
		}
	}

	void FPlanRenderer::FFrameDraw::Place(const FPixelBox& Viewport, const FPixelBox& Scissor)
	{
		const SDL_GPUViewport View = {static_cast<float>(Viewport.Left), static_cast<float>(Viewport.Top), static_cast<float>(Viewport.Width()),
			static_cast<float>(Viewport.Height()), 0.0f, 1.0f};
		const SDL_Rect Cut = {Scissor.Left, Scissor.Top, Scissor.Width(), Scissor.Height()};
		SDL_SetGPUViewport(Pass, &View);
		SDL_SetGPUScissor(Pass, &Cut);
	}

	bool FPlanRenderer::FFrameDraw::Use(const FPipelineKind& Kind)
	{
		SDL_GPUGraphicsPipeline* const Wanted = Renderer.Pipeline(Kind);
		if (Wanted != nullptr && Wanted != Bound)
		{
			SDL_BindGPUGraphicsPipeline(Pass, Wanted);
			Bound = Wanted;
		}
		return Wanted != nullptr;
	}

	void FPlanRenderer::FFrameDraw::Bind(SDL_GPUTexture* Picture, SDL_GPUSampler* PictureSampler, SDL_GPUTexture* Mask, SDL_GPUSampler* MaskSampler)
	{
		const std::array<const void*, 4> Wanted = {Picture, PictureSampler, Mask, MaskSampler};
		if (Wanted != Textures)
		{
			const std::array<SDL_GPUTextureSamplerBinding, 2> Bindings = {{{Picture, PictureSampler}, {Mask, MaskSampler}}};
			SDL_BindGPUFragmentSamplers(Pass, 0, Bindings.data(), Mask != nullptr ? 2 : 1);
			Textures = Wanted;
		}
	}

	void FPlanRenderer::FFrameDraw::Read(SDL_GPUBuffer* Next)
	{
		if (List != Next)
		{
			SDL_BindGPUVertexStorageBuffers(Pass, 0, &Next, 1);
			List = Next;
		}
	}

	template <typename TVertex, typename TPixel>
	void FPlanRenderer::FFrameDraw::Push(const TVertex& Vertex, const TPixel& Pixel)
	{
		// What was pushed last stays for all that follows.
		const auto IsNew = [](std::vector<std::byte>& Last, const auto& Constants)
		{
			const std::span<const std::byte> Bytes = std::as_bytes(std::span(&Constants, 1));
			if (std::ranges::equal(Last, Bytes))
			{
				return false;
			}
			Last.assign(Bytes.begin(), Bytes.end());
			return true;
		};
		if (IsNew(VertexConstants, Vertex))
		{
			SDL_PushGPUVertexUniformData(Commands, 0, &Vertex, sizeof(Vertex));
		}
		if (IsNew(PixelConstants, Pixel))
		{
			SDL_PushGPUFragmentUniformData(Commands, 0, &Pixel, sizeof(Pixel));
		}
	}

	void FPlanRenderer::FFrameDraw::Rectangle(const FPixelBox& Box, const FPixelBox& Scissor, const FNumbers4& Colour, const FFilling& With,
		const FBlendState& Blend)
	{
		FPipelineKind Kind;
		Kind.Program = With.Program;
		Kind.Blend = Blend;
		Kind.Format = Format;
		if (!Use(Kind))
		{
			return;
		}
		Place(Whole, Scissor);
		FRectangleVertexConstants Vertex;
		Vertex.Rectangle = Edges(Box);
		Vertex.TargetSize = {static_cast<float>(Whole.Right), static_cast<float>(Whole.Bottom)};
		if (With.Source != nullptr)
		{
			const float Across = static_cast<float>(With.SourceWhole.Right), Down = static_cast<float>(With.SourceWhole.Bottom);
			const FNumbers4 From = Edges(With.From);
			Vertex.SourceRectangle = {From[0] / Across, From[1] / Down, From[2] / Across, From[3] / Down};
			Bind(With.Source, Renderer.Sampler({ETextureAddress::Clamp, ETextureAddress::Clamp, With.bEnlarged}), nullptr, nullptr);
		}
		FRectanglePixelConstants Pixel;
		Pixel.FillColour = Colour;
		if (With.ToneCurves != nullptr)
		{
			Pixel.ToneCurves = *With.ToneCurves;
		}
		Push(Vertex, Pixel);
		SDL_DrawGPUPrimitives(Pass, 6, 1, 0, 0);
	}

	void FPlanRenderer::FFrameDraw::Sprites(const std::vector<FPlannedSprite>& Parts)
	{
		SDL_GPUTexture* const White = Renderer.WhitePixel.Get();
		for (const FPlannedSprite& Part : Parts)
		{
			FPipelineKind Kind;
			Kind.Program = Part.Poses == 1 ? EProgram::Sprite1 : Part.Poses == 2 ? EProgram::Sprite2 : EProgram::Sprite4;
			Kind.bSharp = bSharp && Part.bTextured;
			Kind.Blend = BlendForMode(Part.Blend);
			Kind.Format = Format;
			if (!Use(Kind))
			{
				continue;
			}
			SDL_GPUTexture* const Picture = Part.bTextured ? Pictures->Find(Part.Texture) : nullptr;
			SDL_GPUTexture* const Mask = Part.bMasked ? Pictures->Find(Part.MaskTexture) : nullptr;
			// The sprites' samplers wrap, as the framework's do (its pictures and masks alike).
			Bind(Picture != nullptr ? Picture : White, Renderer.Sampler({ETextureAddress::Wrap, ETextureAddress::Wrap, Part.bBilinear || Kind.bSharp}),
				Mask != nullptr ? Mask : White, Renderer.Sampler({}));
			Read(Renderer.SpriteVertices.Get());
			FSpriteVertexConstants Vertex;
			Vertex.Transform = Part.Transform;
			Vertex.Weights = Part.Weights;
			Vertex.MaterialColour = Part.MaterialColour;
			Vertex.MaskRectangle = Part.MaskRectangle;
			Vertex.InverseTextureSize = Part.InverseTextureSize;
			Vertex.FirstVertex = Part.FirstVertex;
			FSpritePixelConstants Pixel;
			Pixel.Features = (Part.bFog ? 1u : 0u) | (Part.bColourMatrix ? 2u : 0u) | (Part.bGrey ? 4u : 0u) | (Part.bTone ? 8u : 0u);
			Pixel.FogColour = Part.FogColour;
			Pixel.ColourMatrix = Part.ColourMatrix;
			Pixel.GreyRate = Part.GreyRate;
			Pixel.ToneCurves = Part.ToneCurves;
			Push(Vertex, Pixel);
			SDL_DrawGPUPrimitives(Pass, FPlannedSprite::DrawnVertices, 1, 0, 0);
		}
	}

	void FPlanRenderer::FFrameDraw::Meshes(const std::vector<FPlannedMesh>& Parts, SDL_GPUTexture* Kept, SDL_GPUTexture* Stage)
	{
		SDL_GPUTexture* const White = Renderer.WhitePixel.Get();
		const auto PictureOf = [&](const FPlannedMesh& Part) -> SDL_GPUTexture*
		{
			SDL_GPUTexture* const Found = !Part.Texture ? nullptr : *Part.Texture == KeptPicture ? Kept : *Part.Texture == StagePicture ? Stage
				: *Part.Texture == ScreenPicture ? Renderer.SceneTarget.Get() : Pictures->Find(*Part.Texture);
			// None is read while it is drawn into.
			return Found != nullptr && Found != Target ? Found : White;
		};
		for (const FPlannedMesh& Part : Parts)
		{
			FPipelineKind Kind;
			Kind.Program = Part.Primitive == FPlannedMesh::EPrimitive::Points ? EProgram::MeshPoints : EProgram::Mesh;
			// A shape's picture is a glow or the screen itself; a text's are its letters.
			Kind.bSharp = bSharp && !Part.bShape && Part.Texture.has_value();
			Kind.Blend = Part.bShape ? BlendForShape(Part.Blend) : BlendForText(Part.Blend);
			Kind.Primitive = PrimitiveOf(Part.Primitive);
			Kind.Format = Format;
			if (!Use(Kind))
			{
				continue;
			}
			SDL_GPUTexture* const Mask = Part.MaskTexture ? Pictures->Find(*Part.MaskTexture) : nullptr;
			Bind(PictureOf(Part), Renderer.Sampler(Kind.bSharp ? FSampler{ETextureAddress::Wrap, ETextureAddress::Wrap, true} : Part.Sampler),
				Mask != nullptr ? Mask : White, Renderer.Sampler(Part.bShape ? ShapeMaskSampler : TextMaskSampler));
			Read(Renderer.MeshVertices.Get());
			FMeshVertexConstants Vertex;
			Vertex.Transform = Part.Transform;
			Vertex.MaskRectangle = Part.MaskRectangle;
			Vertex.TexelScale = Part.TexelScale;
			Vertex.FirstVertex = Part.FirstVertex;
			FMeshPixelConstants Pixel;
			Pixel.TextureAlpha = Part.bOpaqueTexture ? 0.0f : 1.0f;
			Push(Vertex, Pixel);
			SDL_DrawGPUPrimitives(Pass, Part.VertexCount, 1, 0, 0);
		}
	}

	void FPlanRenderer::FFrameDraw::CopyOver(SDL_GPUTexture* From, SDL_GPUTexture* To)
	{
		End();
		SDL_GPUCopyPass* const Copy = SDL_BeginGPUCopyPass(Commands);
		SDL_GPUTextureLocation Source{}, Destination{};
		Source.texture = From;
		Destination.texture = To;
		SDL_CopyGPUTextureToTexture(Copy, &Source, &Destination, static_cast<Uint32>(Whole.Right), static_cast<Uint32>(Whole.Bottom), 1, false);
		SDL_EndGPUCopyPass(Copy);
	}

	void FPlanRenderer::FFrameDraw::GiveBack(SDL_GPUTexture* From, SDL_GPUTexture* To, const std::optional<std::array<FNumbers4, 16>>& ToneCurves)
	{
		if (!ToneCurves)
		{
			CopyOver(From, To);
			return;
		}
		Into(To);
		Rectangle(Whole, Whole, WhiteColour, {EProgram::ToneCopy, From, Whole, Whole, &*ToneCurves});
	}

	void FPlanRenderer::FFrameDraw::Keep(FGamePictures& In)
	{
		if (!In.Kept || In.KeptWidth != Whole.Right || In.KeptHeight != Whole.Bottom)
		{
			In.Kept = SdlKit::MakeTexture(Renderer.Device, Format, Whole.Right, Whole.Bottom, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
			In.KeptWidth = Whole.Right;
			In.KeptHeight = Whole.Bottom;
		}
	}

	void FPlanRenderer::FFrameDraw::PlaySteps(const FFramePlan& Plan, FGamePictures& InPictures, bool bSharpArt)
	{
		Pictures = &InPictures;
		bSharp = bSharpArt;
		SDL_GPUTexture* const Scene = Renderer.SceneTarget.Get();
		SDL_GPUTexture* Drawn = Scene;
		SDL_GPUTexture* Stage = nullptr;
		SDL_GPUTexture* Taken = nullptr;
		const FPlanScale Scale(Plan, Whole.Right, Whole.Bottom);
		Into(Scene, true);
		for (const FPlanStep& Step : Plan.Steps)
		{
			const FPixelBox Viewport = Scale.Of(Step.Viewport);
			// A scissor may leave nothing, or reach past the screen.
			const FPixelBox Scissor = Scale.Cut(Step.Scissor).CutTo(Whole);
			if (Scissor.IsEmpty())
			{
				continue;
			}
			switch (Step.Kind)
			{
			case EPlanStep::Clear:
				Into(Drawn);
				Rectangle(Viewport, Scissor, Step.Colour, {});
				break;
			case EPlanStep::Sprites:
				Into(Drawn);
				Place(Viewport, Scissor);
				Sprites(Step.Sprites);
				break;
			case EPlanStep::Meshes:
				Into(Drawn);
				Place(Viewport, Scissor);
				Meshes(Step.Meshes, InPictures.Kept.Get(), Stage);
				break;
			case EPlanStep::Keep:
				Keep(InPictures);
				if (InPictures.Kept)
				{
					CopyOver(Drawn, InPictures.Kept.Get());
				}
				break;
			case EPlanStep::StageTarget:
				Stage = Renderer.Target(Renderer.StageTarget);
				Drawn = Stage != nullptr ? Stage : Scene;
				Into(Drawn, true);
				break;
			case EPlanStep::FrameTarget:
				Drawn = Scene;
				Into(Drawn, true);
				break;
			case EPlanStep::TakeScreen:
				if (Taken = Renderer.Target(Renderer.TakenTarget); Taken != nullptr)
				{
					CopyOver(Scene, Taken);
					Drawn = Taken;
				}
				break;
			case EPlanStep::GiveScreenBack:
				if (Taken != nullptr)
				{
					GiveBack(Taken, Scene, Step.ToneCurves);
				}
				Drawn = Scene;
				break;
			case EPlanStep::TakeBlank:
				if (Taken = Renderer.Target(Renderer.TakenTarget); Taken != nullptr)
				{
					Into(Taken, true);
					Drawn = Taken;
				}
				break;
			case EPlanStep::SubtractScreen:
				if (Taken != nullptr)
				{
					Into(Scene);
					Rectangle(Whole, Whole, WhiteColour, {EProgram::Copy, Taken, Whole, Whole}, LessBlend);
				}
				Drawn = Scene;
				break;
			case EPlanStep::Group:
				if (SDL_GPUTexture* const Group = Renderer.Target(Renderer.GroupTarget))
				{
					const FPixelBox Box = Scale.Of(Step.Box);
					Into(Group);
					Rectangle(Box, Scissor, Step.bAdding ? FNumbers4{} : WhiteColour, Step.bAdding ? FFilling{} : FFilling{EProgram::Copy, Drawn, Box, Whole});
					Place(Viewport, Scissor);
					Sprites(Step.Sprites);
					Into(Drawn);
					Rectangle(Box, Scissor, {1.0f, 1.0f, 1.0f, static_cast<float>(Step.Alpha) / 255.0f}, {EProgram::Copy, Group, Box, Whole}, BlendForMode(Step.Blend));
				}
				break;
			}
		}
		End();
	}

	void FPlanRenderer::Draw(SDL_GPUCommandBuffer* Commands, const FFramePlan& Plan, FGamePictures& Pictures, bool bSharpArt, const FDrawnInto& Output,
		int32 MostLines)
	{
		const FPixelBox Placed = Plan.PlaceIn(Output.Width, Output.Height);
		if (Placed.IsEmpty())
		{
			DrawNothing(Commands, Output);
			return;
		}
		const bool bEnlarged = 0 < MostLines && MostLines < Placed.Height();
		const int32 Lines = bEnlarged ? MostLines : Placed.Height();
		const int32 Columns = bEnlarged ? std::max(1, Placed.Width() * Lines / Placed.Height()) : Placed.Width();
		if (Width != Columns || Height != Lines)
		{
			Width = Columns;
			Height = Lines;
			for (SdlKit::FGpuTexture* const Each : {&SceneTarget, &GroupTarget, &StageTarget, &TakenTarget})
			{
				Each->Reset();
			}
		}
		SDL_GPUCopyPass* const Copy = SDL_BeginGPUCopyPass(Commands);
		const bool bSprites = SpriteVertices.SendList(Device, Copy, Plan.SpriteVertices), bMeshes = MeshVertices.SendList(Device, Copy, Plan.MeshVertices);
		SDL_EndGPUCopyPass(Copy);
		if (!bSprites || !bMeshes || Target(SceneTarget) == nullptr)
		{
			DrawNothing(Commands, Output);
			return;
		}
		const FPixelBox Whole{0, 0, Width, Height};
		{
			FFrameDraw Frame(*this, Commands, SceneFormat, Whole);
			Frame.PlaySteps(Plan, Pictures, bSharpArt);
		}
		const auto Beside = [&Plan](int32 Of)
		{
			return static_cast<int32>(std::ceil((Plan.ScreenWidth - Plan.ShownWidth) * 0.5f * (static_cast<float>(Of) / Plan.ScreenWidth)));
		};
		const FPixelBox Shown{Beside(Width), 0, Width - Beside(Width), Height};
		FFrameDraw Finish(*this, Commands, OutputFormat, {0, 0, Output.Width, Output.Height});
		Finish.Into(Output.Texture, true);
		Finish.Rectangle({Placed.Left + Beside(Placed.Width()), Placed.Top, Placed.Right - Beside(Placed.Width()), Placed.Bottom}, Placed, WhiteColour,
			{EProgram::Show, SceneTarget.Get(), Shown, Whole, nullptr, bEnlarged});
	}

	void FPlanRenderer::DrawNothing(SDL_GPUCommandBuffer* Commands, const FDrawnInto& Output) const
	{
		SDL_GPUColorTargetInfo Colour{};
		Colour.texture = Output.Texture;
		Colour.clear_color = {0.0f, 0.0f, 0.0f, 1.0f};
		Colour.load_op = SDL_GPU_LOADOP_CLEAR;
		Colour.store_op = SDL_GPU_STOREOP_STORE;
		SDL_EndGPURenderPass(SDL_BeginGPURenderPass(Commands, &Colour, 1, nullptr));
	}

	void FPlanRenderer::DrawNumber(SDL_GPUCommandBuffer* Commands, int32 Number, const FDrawnInto& Output)
	{
		const FPixelBox Whole{0, 0, Output.Width, Output.Height};
		FFrameDraw Frame(*this, Commands, OutputFormat, Whole);
		Frame.Into(Output.Texture);
		const FCounterDigits Digits = CounterDigits(Number, Output.Width, Output.Height);
		for (const FPixelBox& Box : Digits.Shadow) { Frame.Rectangle(Box, Whole, Black, {}); }
		for (const FPixelBox& Box : Digits.Lit) { Frame.Rectangle(Box, Whole, WhiteColour, {}); }
	}
}
