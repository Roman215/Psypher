#include "Rendering/TouchPadRenderer.h"

#include "Input/TouchPad.h"
#include "Kit/Gpu/FullscreenPipeline.h"
#include "Kit/Gpu/RenderPass.h"
#include "Rendering/GpuBlends.h"

#include "TouchControlMainPS.h"

#include <cmath>
#include <utility>

namespace Psypher::Sdl
{
	namespace
	{
		using namespace Presentation;

		/** TouchControl.hlsl's constants. */
		struct FParameters
		{
			float Middle[2] = {};
			float Radius = 0.0f;
			uint32 Sign = 0;
			float Knob[2] = {};
			uint32 Held = 0;
			float Strength = 1.0f;
		};
		static_assert(sizeof(FParameters) == 32);

		/** As the shader numbers them. */
		uint32 SignOf(const FTouchControl& Control, bool bCross)
		{
			if (!Control.Button) { return bCross ? 9 : 0; }
			switch (*Control.Button)
			{
			case EPadButton::Triangle: return 1;
			case EPadButton::Circle: return 2;
			case EPadButton::Cross: return 3;
			case EPadButton::Square: return 4;
			case EPadButton::L1: return 5;
			case EPadButton::R1: return 6;
			case EPadButton::Options: return 7;
			case EPadButton::L2: return 10;
			case EPadButton::R2: return 11;
			default: return 8;
			}
		}

		/** Its share of the stick's radius that the knob reaches past the bowl. */
		constexpr float KnobReaches = 0.45f;
	}

	std::unique_ptr<FTouchPadRenderer> FTouchPadRenderer::Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat Format)
	{
		constexpr FBlendEquation Weighed = {EBlendFactor::One, EBlendFunction::Add, EBlendFactor::OneMinusSourceAlpha};
		std::unique_ptr<FTouchPadRenderer> Made(new FTouchPadRenderer);
		Made->Pipeline = SdlKit::MakeFullscreenPipeline(Device, {TouchControlMainPSSpirv, TouchControlMainPSMsl, "MainPS"}, {0, 0, 0, 1}, Format,
			BlendOf({true, false, Weighed, {}}));
		return Made->Pipeline ? std::move(Made) : nullptr;
	}

	void FTouchPadRenderer::Draw(SDL_GPUCommandBuffer* Commands, const FTouchPad& Pad, float Strength, const FDrawnInto& Output) const
	{
		const SdlKit::FRenderPass Pass = SdlKit::FRenderPass::Over(Commands, Output.Texture, Output.Width, Output.Height);
		SDL_BindGPUGraphicsPipeline(Pass.Handle(), Pipeline.Get());
		const float Heights = static_cast<float>(Output.Height);
		for (const FTouchControl& Control : Pad.Controls())
		{
			const float X = Control.X * Heights, Y = Control.Y * Heights, Radius = Control.Radius * Heights;
			const float Far = Radius * (Control.Button || Pad.HasCross() ? 1.0f : 1.0f + KnobReaches) + 2.0f;
			const int Left = static_cast<int>(std::floor(X - Far)), Top = static_cast<int>(std::floor(Y - Far)), Across = static_cast<int>(std::ceil(Far * 2.0f)) + 1;
			if (!Pass.SetArea({Left, Top, Across, Across}))
			{
				continue;
			}
			const std::array<float, 2> Push = Control.Button ? std::array<float, 2>{} : Pad.Push();
			const FParameters Parameters{{X, Y}, Radius, SignOf(Control, Pad.HasCross()), {Push[0], Push[1]}, Pad.IsHeld(Control) ? 1u : 0u, Strength};
			SDL_PushGPUFragmentUniformData(Commands, 0, &Parameters, sizeof(Parameters));
			SDL_DrawGPUPrimitives(Pass.Handle(), 3, 1, 0, 0);
		}
	}
}
