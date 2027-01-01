#pragma once

#include "Simulation/StageCamera.h"
#include "Support/Outcome.h"

#include <bit>
#include <cmath>

namespace Psypher::Tests
{
	inline void RecordWalls(FOutcome& Out, const FStageWallCollision& Walls)
	{
		Out.U32(static_cast<uint32>(Walls.Segments().size()));
		for (const auto& W : Walls.Segments())
		{
			for (const auto P : {W.Min,W.Max,W.Start,W.End,W.Normal,W.Tangent})
			{
				for (float V : P) { Out.U32(std::bit_cast<uint32>(V)); }
			}
			Out.U32(W.Flags);
			Out.U32(W.SourceItem);
		}
	}

	inline void RecordMotion(FOutcome& Out, const FStageCameraLayout& Layout, const FStageMotionProbe& Probe)
	{
		auto Hit = Layout.Walls.Resolve(Probe, Layout.Floors ? &*Layout.Floors : nullptr);
		Out.U8(Hit.has_value());
		Out.U32(Hit ? Hit->Flags : 0);
		for (float V : Hit ? Hit->Position : FStagePoint{}) { Out.U32(std::bit_cast<uint32>(V)); }
	}

	inline void ProbeStageWalls(FOutcome& Out, const FStageCameraLayout& Layout)
	{
		const auto Mid = [](float A, float B) { return static_cast<float>(std::trunc((static_cast<double>(A)+B)*0.5)); };
		for (const auto& W : Layout.Walls.Segments())
		{
			const float X = Mid(W.Start[0],W.End[0]), Y = Mid(W.Start[1],W.End[1]);
			const float DX = W.Normal[0] > 0 ? 100.f : W.Normal[0] < 0 ? -100.f : 0.f;
			const float DY = W.Normal[1] > 0 ? 100.f : W.Normal[1] < 0 ? -100.f : 0.f;
			struct FCase { float Radius; uint32 Mask; bool Skip; };
			for (const auto C : {FCase{1,0,false},{10,0,false},{60,0,true},{10,0xa4,false}})
			{
				RecordMotion(Out, Layout, {{X+DX,Y+DY+C.Radius},{X-DX,Y-DY+C.Radius},C.Radius,C.Mask,C.Skip,~0u,{}});
			}
		}
		for (const auto& F : Layout.Floors->Segments())
		{
			const float X = Mid(F.Start[0],F.End[0]), Y = Mid(F.Start[1],F.End[1]);
			RecordMotion(Out, Layout, {{X-8,Y-30},{X+8,Y+30},10,0,false,0,{}});
		}
	}
}
