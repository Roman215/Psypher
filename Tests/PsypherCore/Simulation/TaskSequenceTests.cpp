#include "Simulation/TaskSequence.h"
#include "Support/Outcome.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;

TEST_CASE("Nested task steps repeat within a pass and advance their clocks once", "[Simulation][Tasks]")
{
	FTaskSequence Seq;
	Tests::FOutcome Out;
	const auto Record = [&](uint8 Event) {
		Out.U8(Event);
		for (auto Step : Seq.Steps()) { Out.U16(Step); }
		for (auto Age : Seq.Ages()) { Out.U32(Age); }
		Out.U8(Seq.Repeats());
		uint32 Flags = 0;
		for (uint32 I = 0; I < 4; ++I) { if (Seq.OnEntry(I)) { Flags |= 0x800u << I; } }
		if (Seq.StopRepeating) { Flags |= 0x8000; }
		if (Seq.ForceRepeat) { Flags |= 0x10000; }
		if (Seq.SkipBefore) { Flags |= 0x80000; }
		if (Seq.SkipStep) { Flags |= 0x100000; }
		if (Seq.SkipAfter) { Flags |= 0x200000; }
		Out.U32(Flags);
	};
	for (auto [Level,Step] : {std::pair{3u,99u}, {0u,7u}, {2u,5u}, {4u,22u}})
	{
		Seq.SetStep(Level,static_cast<uint16>(Step));
		Record(3);
	}
	for (int Tick = 0; Tick < 9; ++Tick)
	{
		if (Tick == 4) { Seq.SkipBefore = Seq.SkipStep = Seq.SkipAfter = true; }
		if (Tick == 5) { Seq.SkipBefore = Seq.SkipStep = false; }
		if (Tick == 7)
		{
			Seq.SkipStep = Seq.SkipAfter = Seq.ForceRepeat = false;
			Seq.SetStep(1,65535);
		}
		Seq.Update([&](ESequencePhase Phase) {
			Record(static_cast<uint8>(Phase));
			if (Phase != ESequencePhase::Step) { return true; }
			if (Tick == 0 && Seq.Repeats() < 2) { Seq.SetStep(2,static_cast<uint16>(11+Seq.Repeats())); }
			if (Tick == 1) { Seq.OnEntry(2,true); }
			if (Tick == 2 || Tick == 5) { Seq.ForceRepeat = true; }
			if (Tick == 3 && Seq.Repeats() == 2) { Seq.StopRepeating = true; }
			if (Tick == 6) { Seq.ForceRepeat = Seq.SkipStep = true; }
			return Tick != 5;
		});
		Record(4);
	}
	CHECK(Out.Digest() == "f0abd224616d63a3");
}
