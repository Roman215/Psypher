#include "Presentation/SpriteDraw.h"

#include "Support/GpuRecord.h"
#include "Support/SpriteDrawCases.h"
#include "Support/SpriteDrawDigests.h"

#include <catch_amalgamated.hpp>

#include <span>
#include <string>

using namespace Psypher;
using namespace Psypher::Tests;

namespace
{
	// What the original's draw asks of the GPU around the parts, as fixed as the sprites set it: its primitive set-up
	// (triangles both ways, nothing culled), its depth test (always passing, nothing written), the fans' primitive and
	// their six indices.
	constexpr uint32 PrimitiveSetup = 0x240;
	constexpr Presentation::FDepthState Depth = {true, false, Presentation::EDepthCompare::Always};
	constexpr uint32 FanIndices = 6;

	std::string Digest(uint32 Index)
	{
		const FSpriteDrawCase Case(Index);
		const Presentation::FSpriteDraw Draw = Presentation::DrawSprite(Case.Item, Case.View, Case.Parts,
			[&Case](const Presentation::FTextureReference& Texture) {
				return Case.Textures[static_cast<uint32>(Texture.Index) % FSpriteDrawCase::TextureCount];
			});
		FGpuRecord Record;
		if (Draw.Group)
		{
			Record.Event(Draw.Group->Adding ? "begin_adding" : "begin_over");
			Record.Box(Draw.Group->Box);
		}
		if (Draw.Visible)
		{
			Record.Event("primitive_setup");
			Record.Number(PrimitiveSetup);
			Record.Event("depth");
			Record.Number(FGpuRecord::DepthWord(Depth));
		}
		for (const Presentation::FSpritePartDraw& Part : Draw.Parts)
		{
			Record.Event("reset");
			Record.Event("vertex_shader");
			Record.Number(Part.VertexShader);
			Record.Event("pixel_shader");
			Record.Number(Part.PixelShader);
			for (const Presentation::FSpriteTextureBinding& Binding : Part.Textures)
			{
				Record.Texture(1, Binding.Slot, Binding.Texture.Set * FSpriteDrawCase::TextureCount
					+ static_cast<uint32>(Binding.Texture.Index) % FSpriteDrawCase::TextureCount);
				Record.Sampler(1, Binding.Slot, {.Bilinear = Binding.Bilinear});
			}
			Record.Constants(2, 0, Part.Transform);
			Record.Constants(2, 7, Part.MaterialColour);
			if (Part.TextureSize)
			{
				Record.Constants(2, 5, *Part.TextureSize);
			}
			if (Part.MaskRectangle)
			{
				Record.Constants(2, 6, *Part.MaskRectangle);
			}
			if (Part.Fog)
			{
				Record.Constants(1, 1, *Part.Fog);
			}
			if (Part.ColourMatrix)
			{
				Record.Constants(1, 2, *Part.ColourMatrix);
			}
			if (Part.Grey)
			{
				Record.Constants(1, 3, std::span<const float>(&*Part.Grey, 1));
			}
			if (Part.ToneCurves)
			{
				Record.Constants(1, 4, *Part.ToneCurves);
			}
			Record.Blend(Presentation::BlendForMode(Part.Blend));
			Record.Event("primitive");
			Record.Number(FGpuRecord::PrimitiveType(Presentation::EPrimitive::TriangleFan));
			Record.Event("streams");
			Record.Number(2);
			Record.Number(0);
			Record.Word(static_cast<uint32>(Part.Streams.size()));
			for (const Presentation::FSpriteStream& Stream : Part.Streams)
			{
				Record.Word(2);
				Record.Word(static_cast<uint32>(Stream.Table));
				Record.Word(Stream.Record);
			}
			Record.Event("index_size");
			Record.Event("draw");
			Record.Number(FanIndices);
		}
		if (Draw.Group)
		{
			Record.Event("end");
			Record.Box(Draw.Group->Box);
			Record.Number(Draw.Group->Alpha);
			Record.Number(static_cast<uint32>(Draw.Group->Blend));
		}
		return Record.Digest();
	}
}

TEST_CASE("A sprite's keyframe asks the GPU for what the original's draw asks", "[Presentation]")
{
	static_assert(SpriteDrawDigests::Draw.size() == FSpriteDrawCase::Count);
	for (uint32 Index = 0; Index < FSpriteDrawCase::Count; ++Index)
	{
		INFO("case " << Index);
		CHECK(Digest(Index) == SpriteDrawDigests::Draw[Index]);
	}
}
