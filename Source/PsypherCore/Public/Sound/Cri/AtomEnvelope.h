#pragma once

#include "Foundation/Types.h"

namespace Psypher::Cri
{
	enum class EAtomEnvelopeStage : uint32
	{
		Attack,
		Hold,
		Decay,
		Sustain,
		Release,
		Done,
	};

	/** The envelope's parameters, by the numbers the library sets them by. */
	enum class EAtomEnvelopeParameter : uint32
	{
		Attack,
		Hold,
		Decay,
		Release,
		Sustain,
	};

	/**
	 * CRI's mixer's envelope, whose level is a voice's gain: linear stages from 0 to 1 (the attack), held, down to the
	 * sustain level (the decay), held while the voice plays, then to 0 (the release); each stage's length the
	 * milliseconds it is given at the envelope's rate. Single precision, in the original's order. A plain value.
	 */
	struct FAtomEnvelope
	{
		float Rate = 0.0f;
		float Level = 0.0f;
		/** What the level moves by each frame of the stage. */
		float Step = 0.0f;
		uint32 FramesLeft = 0;
		/** The stages' times (milliseconds) and the sustain level. */
		float Attack = 0.0f;
		float Hold = 0.0f;
		float Decay = 0.0f;
		float ReleaseTime = 0.0f;
		float Sustain = 1.0f;
		EAtomEnvelopeStage Stage = EAtomEnvelopeStage::Attack;

		/** An envelope at a rate, every time 0 and its sustain level 1. */
		PSYPHERCORE_API static FAtomEnvelope Made(uint32 Rate);

		PSYPHERCORE_API void Set(EAtomEnvelopeParameter Parameter, float Value);

		/** From 0 through the attack, as a voice starts. */
		PSYPHERCORE_API void Start();

		/** To 0 from where it is, over the release time (at least 5 ms), unless already releasing or done. */
		PSYPHERCORE_API void Release();

		/** Moved on by Frames frames, through as many stages as they cover. */
		PSYPHERCORE_API void Advance(uint32 Frames);
	};
}
