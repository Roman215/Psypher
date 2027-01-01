#pragma once

#include "Foundation/Types.h"

#include <array>
#include <optional>

namespace Psypher::Cri
{
	/** The sound library's parameters that this game's banks and calls set, by the library's numbers. */
	enum class EAtomExParameter : uint16
	{
		/** A factor, whole at 1. */
		Volume = 0,
		/** Cents. */
		Pitch = 3,
		/** Degrees clockwise from the front. */
		PanAngle = 4,
		/** The levels sent to the centre and the low-frequency speakers besides the pan's. */
		CentreLevel = 10,
		LowFrequencyLevel = 11,
		/** Milliseconds, but the sustain's level. */
		EnvelopeAttack = 0x76,
		EnvelopeHold = 0x77,
		EnvelopeDecay = 0x78,
		EnvelopeRelease = 0x79,
		EnvelopeSustain = 0x7A,
		/** Milliseconds into its wave a sound starts: what a start time left of its play. */
		StartTime = 0x71,
		/** A fader's factor of the volume, which a player's fader gives the playbacks it fades. */
		FaderVolume = 0x85,
		/** 1 while the category of the sound is paused. */
		CategoryPaused = 0x87,
	};

	/** A send to one of the rack's buses at a level. */
	struct FAtomExSend
	{
		uint8 Bus = 0;
		float Level = 0.0f;
	};

	/**
	 * The parameters one of the library's sources gives a sound (a cue's sequence, a track, a synth, the playback the game
	 * started with its own, the cue's category), each set or not. A sound's own are its sources' merged in that order,
	 * each by the library's rule: volumes (the fader's too) and the centre and low-frequency levels multiplied, pitches
	 * and pan angles added, the envelope's times taken from the first source that sets them, a paused category's mark
	 * kept, the start time taken from the first source that sets it, sends to the same bus multiplied, the voices'
	 * priorities added. The merged parameters' arithmetic is the library's (single precision, in its order). A source
	 * may also hold AISAC controls, which are not merged: an AISAC reads its control from the sources themselves.
	 */
	class FAtomExParameters
	{
	public:
		static constexpr uint32 MostSends = 8;
		static constexpr uint32 MostControls = 8;

		PSYPHERCORE_API void Set(EAtomExParameter Parameter, float Value);
		/** Set, as the library stores a value it is given: whether it changed (it was unset, or held another value). */
		PSYPHERCORE_API bool Store(EAtomExParameter Parameter, float Value);
		PSYPHERCORE_API std::optional<float> Find(EAtomExParameter Parameter) const;

		/** A send, its level replacing any to the same bus. */
		PSYPHERCORE_API void SetSend(uint8 Bus, float Level);
		uint32 SendCount() const { return Sends; }
		const FAtomExSend& Send(uint32 Index) const { return SendList[Index]; }

		/** The priority of a sound's voice against others of its voice limit group: a whole number, 0 when unset. */
		void SetPriority(int32 Value)
		{
			PriorityValue = Value;
			bPriority = true;
		}
		int32 Priority() const { return bPriority ? PriorityValue : 0; }

		void Clear() { *this = FAtomExParameters{}; }

		/** Next merged after these, as the library merges a sound's sources in turn. */
		PSYPHERCORE_API void Merge(const FAtomExParameters& Next);

		/** A value an AISAC's graph gives Parameter, combined with the merged one by its rule (a multiplied parameter
		 * multiplied, an added one added, any other replaced), or taken as it is where the parameter is unset (but the
		 * centre's and the low-frequency speaker's levels, which stay unset). */
		PSYPHERCORE_API void ApplyAisac(EAtomExParameter Parameter, float Value);

		/** An AISAC control's value (its id 1000 and up); whether it changed: a control new to these, or another value. */
		PSYPHERCORE_API bool SetControl(uint16 Id, float Value);
		PSYPHERCORE_API std::optional<float> FindControl(uint16 Id) const;

	private:
		static constexpr uint32 Count = 13;
		static uint32 Slot(EAtomExParameter Parameter);

		std::array<float, Count> Values{};
		uint16 Present = 0;
		std::array<FAtomExSend, MostSends> SendList{};
		uint32 Sends = 0;
		int32 PriorityValue = 0;
		bool bPriority = false;

		struct FControl
		{
			uint16 Id = 0;
			float Value = 0.0f;
		};
		std::array<FControl, MostControls> ControlList{};
		uint32 Controls = 0;
	};
}
