#pragma once

#include "Foundation/Types.h"
#include "Kit/Gpu/GpuBuffers.h"
#include "Kit/Gpu/GpuResource.h"
#include "Presentation/FramePlan.h"

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_platform_defines.h>

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <vector>

namespace Psypher::Sdl
{
	class FGamePictures;

	/** What a finished frame is drawn into. */
	struct FDrawnInto
	{
		SDL_GPUTexture* Texture = nullptr;
		int32 Width = 0, Height = 0;
	};

	/** Draws the game's frames as the core plans them (`FFramePlan`), whatever GPU SDL has found. */
	class FPlanRenderer
	{
	public:
		/** For finished pictures of a format; null where the GPU cannot make what it draws with (SDL_GetError says why). The device
		 * outlasts it. */
		static std::unique_ptr<FPlanRenderer> Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat Format);
		~FPlanRenderer();
		FPlanRenderer(const FPlanRenderer&) = delete;
		FPlanRenderer& operator=(const FPlanRenderer&) = delete;

		/** The frame as large as Output holds it, in its middle, on black; its art read by the display's own pixels, crisper than the
		 * original's sampler has it, or as the original does. Where MostLines is not 0, no more lines are drawn, and enlarged at the end. */
		void Draw(SDL_GPUCommandBuffer* Commands, const Presentation::FFramePlan& Plan, FGamePictures& Pictures, bool bSharpArt, const FDrawnInto& Output,
			int32 MostLines = 0);
		/** No game's frame: black. */
		void DrawNothing(SDL_GPUCommandBuffer* Commands, const FDrawnInto& Output) const;
		/** A number in a corner of what was drawn. */
		void DrawNumber(SDL_GPUCommandBuffer* Commands, int32 Number, const FDrawnInto& Output);

	private:
		class FFrameDraw;

		enum class EProgram : uint8 { Sprite1, Sprite2, Sprite4, Mesh, MeshPoints, Fill, Copy, ToneCopy, Show, Count };
		/** Over which states a program is made into a pipeline. */
		struct FPipelineKind
		{
			EProgram Program = EProgram::Fill;
			bool bSharp = false;
			Presentation::FBlendState Blend;
			SDL_GPUPrimitiveType Primitive = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
			SDL_GPUTextureFormat Format = SceneFormat;

			uint64 Key() const;
		};

		/** The screen and the group buffer clamp each blend to [0, 1] as the original's byte buffers do, in finer steps than a byte: but on a
		 * phone, whose memory is the slowest of all it draws with, in bytes too. */
#if defined(SDL_PLATFORM_ANDROID) || defined(SDL_PLATFORM_IOS)
		static constexpr SDL_GPUTextureFormat SceneFormat = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
#else
		static constexpr SDL_GPUTextureFormat SceneFormat = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_UNORM;
#endif

		FPlanRenderer(SDL_GPUDevice* InDevice, SDL_GPUTextureFormat InFormat);

		struct FPipeline
		{
			SdlKit::FGpuPipeline Made;
			bool bReady = false;
		};

		/** Made as it is first asked for, on whichever thread; null where it cannot be, which is told once. */
		SDL_GPUGraphicsPipeline* Pipeline(const FPipelineKind& Kind);
		SdlKit::FGpuPipeline Make(const FPipelineKind& Kind) const;
		/** What the game's frames are drawn with, the most common first. A phone takes up to four frames' time over each. */
		std::vector<FPipelineKind> UsualKinds() const;
		/** They are made beside the game from its start on, so that none is waited for in play. */
		void MakeAhead();
		SDL_GPUSampler* Sampler(const Presentation::FSampler& Sampler) const;
		/** A picture as large as the frame, for the use its place is for. */
		SDL_GPUTexture* Target(SdlKit::FGpuTexture& Place);

		SDL_GPUDevice* Device;
		SDL_GPUTextureFormat OutputFormat;
		std::array<std::array<SdlKit::FGpuShader, 2>, static_cast<std::size_t>(EProgram::Count)> Vertices, Pixels;
		std::mutex PipelinesLock;
		std::condition_variable PipelineReady;
		std::unordered_map<uint64, FPipeline> Pipelines;
		std::array<std::thread, 2> Makers;
		std::atomic<std::size_t> NextKind{0};
		std::atomic<bool> bEnds{false};
		/** Across, down, and nearest or between the pixels. */
		std::array<std::array<std::array<SdlKit::FGpuSampler, 2>, 3>, 3> Samplers;
		/** One pixel, for what is drawn without a picture or a mask. */
		SdlKit::FGpuTexture WhitePixel;
		SdlKit::FStreamBuffer SpriteVertices{SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ}, MeshVertices{SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ};

		/** The frame's own pictures, all of its size. */
		int32 Width = 0, Height = 0;
		SdlKit::FGpuTexture SceneTarget, GroupTarget, StageTarget, TakenTarget;
	};
}
