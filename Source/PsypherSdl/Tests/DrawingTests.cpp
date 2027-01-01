#include "Rendering/CounterDigits.h"
#include "Rendering/GpuBlends.h"

#include <catch_amalgamated.hpp>

#include <algorithm>

using namespace Psypher;
using namespace Psypher::Sdl;
using namespace Psypher::Presentation;

TEST_CASE("The frame counter's digits stand in the upper right corner, larger on a larger picture", "[Sdl]")
{
	CHECK(CounterDigits(-1, 1920, 1080).Lit.empty());
	const FCounterDigits One = CounterDigits(1, 1920, 1080), Eighty = CounterDigits(81, 1920, 1080), Small = CounterDigits(81, 1280, 720);
	CHECK(One.Lit.size() == 8);
	REQUIRE(Eighty.Lit.size() == 13 + 8);
	CHECK(Eighty.Shadow.size() == Eighty.Lit.size());
	CHECK(Small.Lit[0].Width() < Eighty.Lit[0].Width());
	CHECK(std::ranges::all_of(Small.Lit, [](const FPixelBox& Box) { return 0 < Box.Top && !Box.IsEmpty(); }));
	const auto Right = [](const FCounterDigits& Digits) { return std::ranges::max(Digits.Lit, {}, &FPixelBox::Right).Right; };
	CHECK(Right(One) == Right(Eighty));
	CHECK(Right(Eighty) < 1920);
	CHECK(Right(Small) < 1280);
}

TEST_CASE("A blend goes to the GPU with its alpha's own rule, or the colour's where it has none", "[Sdl]")
{
	CHECK_FALSE(BlendOf({}).enable_blend);
	const FBlendState Over = {true, false, {EBlendFactor::SourceAlpha, EBlendFunction::Add, EBlendFactor::OneMinusSourceAlpha}, {}};
	const SDL_GPUColorTargetBlendState Shared = BlendOf(Over);
	CHECK(Shared.enable_blend);
	CHECK(Shared.src_color_blendfactor == SDL_GPU_BLENDFACTOR_SRC_ALPHA);
	CHECK(Shared.dst_color_blendfactor == SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA);
	CHECK(Shared.src_alpha_blendfactor == SDL_GPU_BLENDFACTOR_SRC_ALPHA);
	CHECK(Shared.dst_alpha_blendfactor == SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA);
	const FBlendState Less = {true, true, {EBlendFactor::One, EBlendFunction::ReverseSubtract, EBlendFactor::One},
		{EBlendFactor::Zero, EBlendFunction::Add, EBlendFactor::One}};
	const SDL_GPUColorTargetBlendState Apart = BlendOf(Less);
	CHECK(Apart.color_blend_op == SDL_GPU_BLENDOP_REVERSE_SUBTRACT);
	CHECK(Apart.alpha_blend_op == SDL_GPU_BLENDOP_ADD);
	CHECK(Apart.src_alpha_blendfactor == SDL_GPU_BLENDFACTOR_ZERO);
}
