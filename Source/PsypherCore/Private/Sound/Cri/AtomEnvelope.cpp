#include "Sound/Cri/AtomEnvelope.h"

#include "Simulation/Math/SingleFloat.h"

namespace Psypher::Cri
{
	namespace
	{
		/** A stage's frames: truncated to a 64-bit integer as the x86 converts one, then cut to its low 32 bits. */
		uint32 StageFrames(float Time, float Rate)
		{
			return static_cast<uint32>(Simulation::TruncateToInt64(Time * Rate / 1000.0f));
		}

		/** The level moved by up to Available frames of a stage with Left frames left; whether the stage is over. */
		bool Move(FAtomEnvelope& Envelope, uint32 Left, uint32 Available, uint32& Used)
		{
			Used = Left <= Available ? Left : Available;
			Envelope.Level = static_cast<float>(Used) * Envelope.Step + Envelope.Level;
			Envelope.FramesLeft = Left - Used;
			return Envelope.FramesLeft == 0;
		}
	}

	FAtomEnvelope FAtomEnvelope::Made(uint32 Rate)
	{
		FAtomEnvelope Envelope;
		Envelope.Rate = static_cast<float>(Rate);
		return Envelope;
	}

	void FAtomEnvelope::Set(EAtomEnvelopeParameter Parameter, float Value)
	{
		switch (Parameter)
		{
		case EAtomEnvelopeParameter::Attack:
			Attack = Value;
			break;
		case EAtomEnvelopeParameter::Hold:
			Hold = Value;
			break;
		case EAtomEnvelopeParameter::Decay:
			Decay = Value;
			break;
		case EAtomEnvelopeParameter::Release:
			ReleaseTime = Value;
			break;
		case EAtomEnvelopeParameter::Sustain:
			Sustain = Value;
			break;
		}
	}

	void FAtomEnvelope::Start()
	{
		Stage = EAtomEnvelopeStage::Attack;
		FramesLeft = StageFrames(Attack, Rate);
		Step = FramesLeft != 0 ? 1.0f / static_cast<float>(FramesLeft) : 0.0f;
		Level = 0.0f;
		Advance(0);
	}

	void FAtomEnvelope::Release()
	{
		if (Stage > EAtomEnvelopeStage::Sustain)
		{
			return;
		}
		const float Time = ReleaseTime > 5.0f ? ReleaseTime : 5.0f;
		FramesLeft = StageFrames(Time, Rate);
		Step = (0.0f - Level) / static_cast<float>(FramesLeft);
		Stage = EAtomEnvelopeStage::Release;
	}

	void FAtomEnvelope::Advance(uint32 Frames)
	{
		uint32 Consumed = 0;
		uint32 Used = 0;
		uint32 Left = FramesLeft;
		switch (Stage)
		{
		case EAtomEnvelopeStage::Attack:
			if (Left != 0)
			{
				Used = Left < Frames ? Left : Frames;
				Level = static_cast<float>(Used) * Step + Level;
				FramesLeft = Left - Used;
				if (FramesLeft != 0)
				{
					return;
				}
				Consumed = Left;
			}
			Stage = EAtomEnvelopeStage::Hold;
			Left = StageFrames(Hold, Rate);
			FramesLeft = Left;
			Level = 1.0f;
			Step = 0.0f;
			break;
		case EAtomEnvelopeStage::Hold:
			break;
		case EAtomEnvelopeStage::Decay:
			if (Left != 0 && !Move(*this, Left, Frames, Used))
			{
				return;
			}
			Stage = EAtomEnvelopeStage::Sustain;
			Level = Sustain;
			Step = 0.0f;
			return;
		case EAtomEnvelopeStage::Release:
			if (Left != 0 && !Move(*this, Left, Frames, Used))
			{
				return;
			}
			Stage = EAtomEnvelopeStage::Done;
			Level = 0.0f;
			return;
		default:
			return;
		}
		if (Left != 0)
		{
			if (!Move(*this, Left, Frames - Consumed, Used))
			{
				return;
			}
			Consumed += Used;
		}
		Stage = EAtomEnvelopeStage::Decay;
		Left = StageFrames(Decay, Rate);
		FramesLeft = Left;
		Step = Decay > 0.0f ? (Sustain + -1.0f) / static_cast<float>(Left) : 0.0f;
		if (Left != 0 && !Move(*this, Left, Frames - Consumed, Used))
		{
			return;
		}
		Stage = EAtomEnvelopeStage::Sustain;
		Level = Sustain;
		Step = 0.0f;
	}
}
