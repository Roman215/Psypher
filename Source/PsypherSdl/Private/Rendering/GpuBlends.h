#pragma once

#include "Presentation/GpuState.h"

#include <SDL3/SDL_gpu.h>

namespace Psypher::Sdl
{
	/** One of the core's blends as SDL's GPU API takes it. */
	SDL_GPUColorTargetBlendState BlendOf(const Presentation::FBlendState& Blend);
}
