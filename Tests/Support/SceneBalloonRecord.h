#pragma once

#include "Presentation/SceneBalloon.h"
#include "Presentation/DisplayList.h"
#include "Support/Outcome.h"

namespace Psypher::Tests
{
	inline void RecordBalloonShape(FOutcome& Out, const Presentation::FShapeDrawItem& Item, int32 Layer)
	{
		Out.U32(46);
		Out.U32(Layer);
		Out.U32(0);
		Out.U32(Item.Kind);
		Out.U32(Item.Blend);
		Out.U32(Item.AddressU);
		Out.U32(Item.AddressV);
		Out.U32(Item.Flags);
		Out.U32(static_cast<uint32>(Item.Vertices.size()));
		for (const auto& Row : Item.World.Rows)
		{
			for (const float V : Row) { Out.U32(Simulation::FloatBits(V)); }
		}
		for (const auto& Vertex : Item.Vertices)
		{
			for (const float V : Vertex.Position) { Out.U32(Simulation::FloatBits(V)); }
			for (const auto C : Vertex.Colour) { Out.U8(C); }
		}
	}

	inline void RecordBalloon(FOutcome& Out, const Presentation::FSceneBalloon& B)
	{
		for (const float V : {B.Position[0], B.Position[1], B.Text.Width, B.Text.Height, B.Scale, B.Scale,
			B.Text.RevealEnd, B.Text.RevealClock}) { Out.U32(Simulation::FloatBits(V)); }
		for (const uint32 V : {B.Seed, B.RandomState, static_cast<uint32>(B.Remaining), B.Flags}) { Out.U32(V); }
	}

	inline void RecordSpeechText(FOutcome& Out, const Presentation::FTextDrawItem& Item, int32 Layer)
	{
		Out.U32(46);
		Out.U32(Layer);
		Out.U32(0);
		Out.U32(Item.Blend);
		Out.U32(static_cast<uint32>(Item.Glyphs.size()));
		for (const auto& Row : Item.World.Rows) { for (const float V : Row) { Out.U32(Simulation::FloatBits(V)); } }
		for (const auto V : Item.Colour) { Out.U8(V); }
		for (const auto& Glyph : Item.Glyphs)
		{
			for (const auto& Points : {Glyph.Corners, Glyph.Texels})
			{
				for (const auto& XY : Points) { for (const float V : XY) { Out.U32(Simulation::FloatBits(V)); } }
			}
			for (const auto V : Glyph.Colour) { Out.U8(V); }
			Out.U8(Glyph.Page);
			Out.U8(Glyph.Flags);
		}
	}
}
