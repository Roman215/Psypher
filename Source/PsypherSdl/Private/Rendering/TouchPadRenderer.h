#pragma once

#include "Kit/Gpu/GpuResource.h"
#include "Rendering/PlanRenderer.h"

#include <SDL3/SDL_gpu.h>

#include <memory>

namespace Psypher::Sdl
{
	class FTouchPad;

	/** Draws the touch pad over a finished frame. */
	class FTouchPadRenderer
	{
	public:
		/** For pictures of a format; null where the GPU cannot make what it draws with (SDL_GetError says why). */
		static std::unique_ptr<FTouchPadRenderer> Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat Format);

		/** So strongly, from 0 to 1. */
		void Draw(SDL_GPUCommandBuffer* Commands, const FTouchPad& Pad, float Strength, const FDrawnInto& Output) const;

	private:
		FTouchPadRenderer() = default;

		SdlKit::FGpuPipeline Pipeline;
	};
}
