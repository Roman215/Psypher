#include "Rendering/GpuBlends.h"

namespace Psypher::Sdl
{
	namespace
	{
		using Presentation::EBlendFactor;
		using Presentation::EBlendFunction;

		SDL_GPUBlendFactor FactorOf(EBlendFactor Factor)
		{
			switch (Factor)
			{
			case EBlendFactor::One: return SDL_GPU_BLENDFACTOR_ONE;
			case EBlendFactor::SourceColour: return SDL_GPU_BLENDFACTOR_SRC_COLOR;
			case EBlendFactor::OneMinusSourceColour: return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
			case EBlendFactor::SourceAlpha: return SDL_GPU_BLENDFACTOR_SRC_ALPHA;
			case EBlendFactor::OneMinusSourceAlpha: return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
			case EBlendFactor::DestinationAlpha: return SDL_GPU_BLENDFACTOR_DST_ALPHA;
			case EBlendFactor::OneMinusDestinationAlpha: return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA;
			case EBlendFactor::DestinationColour: return SDL_GPU_BLENDFACTOR_DST_COLOR;
			case EBlendFactor::OneMinusDestinationColour: return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR;
			default: return SDL_GPU_BLENDFACTOR_ZERO;
			}
		}

		SDL_GPUBlendOp FunctionOf(EBlendFunction Function)
		{
			switch (Function)
			{
			case EBlendFunction::Subtract: return SDL_GPU_BLENDOP_SUBTRACT;
			case EBlendFunction::Minimum: return SDL_GPU_BLENDOP_MIN;
			case EBlendFunction::Maximum: return SDL_GPU_BLENDOP_MAX;
			case EBlendFunction::ReverseSubtract: return SDL_GPU_BLENDOP_REVERSE_SUBTRACT;
			default: return SDL_GPU_BLENDOP_ADD;
			}
		}
	}

	SDL_GPUColorTargetBlendState BlendOf(const Presentation::FBlendState& Blend)
	{
		const Presentation::FBlendEquation& Alpha = Blend.SeparateAlpha ? Blend.Alpha : Blend.Colour;
		SDL_GPUColorTargetBlendState State{};
		State.enable_blend = Blend.Enabled;
		State.src_color_blendfactor = FactorOf(Blend.Colour.Source);
		State.dst_color_blendfactor = FactorOf(Blend.Colour.Destination);
		State.color_blend_op = FunctionOf(Blend.Colour.Function);
		State.src_alpha_blendfactor = FactorOf(Alpha.Source);
		State.dst_alpha_blendfactor = FactorOf(Alpha.Destination);
		State.alpha_blend_op = FunctionOf(Alpha.Function);
		return State;
	}
}
