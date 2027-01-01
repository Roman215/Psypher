#pragma once

#include "Simulation/Math/SingleFloat.h"
#include "Sound/SoundEffects.h"
#include "Support/Outcome.h"

namespace Psypher::Tests
{
	inline void WriteEffects(FOutcome& Out, const FSoundEffects& Effects)
	{
		for (uint32 Index = 0; Index < FSoundEffects::Slots; ++Index)
		{
			const auto& Slot = Effects.Slot(Index);
			Out.U32(Slot.Handle);
			Out.U32(static_cast<uint32>(Slot.Cue));
			Out.U32(static_cast<uint32>(Slot.Started));
			Out.U32(Simulation::FloatBits(Slot.Volume));
			Out.U32(Simulation::FloatBits(Slot.Damping));
			Out.U32(Simulation::FloatBits(Slot.Level));
			Out.U32(0xffffffffu); // These players use the cue's own loop count.
		}
		for (const auto* List : {&Effects.FreeSlots(), &Effects.PlayingSlots()})
		{
			Out.U32(static_cast<uint32>(List->size()));
			for (uint8 Index : *List) { Out.U8(Index); }
		}
		Out.U32(Effects.HandleCount());
		Out.U32(static_cast<uint32>(Effects.Frame()));
	}
}
