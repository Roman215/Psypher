#pragma once

#include "Foundation/Types.h"

#include <array>
#include <vector>

namespace Psypher
{
	namespace Cri
	{
		class FAtomExPlayer;
	}

	class FSoundManager;

	/** Where a sound comes from: across the screen from its centre, then down and into it (the game's units). */
	struct FSoundPoint
	{
		float X = 0.0f;
		float Y = 0.0f;
		float Z = 0.0f;
	};

	/**
	 * The game's effects: sixty-four slots, each a player of the sound library and what the game keeps of its sound. A
	 * playing slot is named by its handle (the slot in its low six bits, the count of slots taken above them, from 0x100);
	 * a free slot's handle is its number alone. The free slots are a stack, the one freed last taken first; the playing
	 * ones a list in the order they were taken.
	 *
	 * A cue started again soon after itself is damped: a cue marked `c` gives no sound within 3 frames of a start of
	 * itself still playing, at most half its volume within 20, three quarters within 30; any other gives none in the
	 * frame of such a start. A placed sound is panned by its point across the screen and lowered by its distance from the
	 * centre. A slot keeps a fader once one is attached: a fade in attaches one, and nothing takes it away.
	 *
	 * Each step counts a frame, updates every playing slot's player and frees the slots whose sounds have ended or were
	 * stopped.
	 */
	class FSoundEffects
	{
	public:
		static constexpr uint32 Slots = 64;
		/** What Play gives when the manager's voices are spent; 0 when nothing plays. */
		static constexpr int32 VoicesSpent = -1;

		/** Its slots' players made in turn, the first of the library's players. */
		PSYPHERCORE_API explicit FSoundEffects(FSoundManager& Manager);
		FSoundEffects(const FSoundEffects&) = delete;
		FSoundEffects& operator=(const FSoundEffects&) = delete;

		/**
		 * A cue started on a free slot: faded in over FadeInTime ms (none when negative), placed at Point when given, at
		 * Level of 127, from StartTime ms into it, damped unless bUndamped. The slot's handle; 0 when nothing plays (no
		 * such cue, an empty or streamed one, damped away, no slot free); VoicesSpent when the manager's voices are.
		 */
		PSYPHERCORE_API int32 Play(int32 Cue, int32 FadeInTime, const FSoundPoint* Point, int32 Level, uint32 StartTime,
			bool bUndamped);

		/** A playing slot's sound stopped, faded out over FadeOutTime ms when it is not negative (its fader's time). */
		PSYPHERCORE_API void Stop(uint32 Handle, int32 FadeOutTime);
		/** Whether the handle's sound is over (its slot freed, or taken again since). */
		PSYPHERCORE_API bool IsDone(uint32 Handle) const;
		/** A playing slot's sound placed again, at its level and damping. */
		PSYPHERCORE_API void Move(uint32 Handle, const FSoundPoint* Point);
		/** Silence the player now. The next placement restores its level while playback continues. */
		PSYPHERCORE_API void Mute(uint32 Handle);
		/** Pitch in cents, applied on the next placement. */
		PSYPHERCORE_API void SetPitch(uint32 Handle, float Cents);
		/** A playing slot's level, for its next placing. */
		PSYPHERCORE_API void SetLevel(uint32 Handle, int32 Level);
		/** The sounds of every playing slot whose cue loops paused, or resumed. */
		PSYPHERCORE_API void PauseAll(bool bPause);
		/** Every slot whose cue last was Cue stopped (a free one's player as well). */
		PSYPHERCORE_API void StopCue(int32 Cue);
		/** Every playing slot's sound stopped. */
		PSYPHERCORE_API void StopAll();
		/** The owner a playing slot's sound belongs to (the game's own number for it). */
		PSYPHERCORE_API void SetOwner(uint32 Handle, uint64 Owner);
		/** Every slot owned by Owner stopped (a free one's player as well). */
		PSYPHERCORE_API void StopOwner(uint64 Owner);
		/** Every slot owned by Owner whose cue last was Cue stopped. */
		PSYPHERCORE_API void StopCueOfOwner(int32 Cue, uint64 Owner);
		/** The game's own number for a playing slot's sound, which a slot keeps until it is given another. */
		PSYPHERCORE_API void SetNumber(uint32 Handle, int64 Number);
		/** The handle of the first slot whose cue last was Cue, playing or not; 0 for none. */
		PSYPHERCORE_API uint32 FindCue(int32 Cue) const;
		/** The same of the first slot owned by Owner. */
		PSYPHERCORE_API uint32 FindCueOfOwner(int32 Cue, uint64 Owner) const;

		/** A frame: the playing slots' players updated, those over freed. */
		PSYPHERCORE_API void Step();

		/** What a slot keeps of its sound. */
		struct FSlot
		{
			Cri::FAtomExPlayer* Player = nullptr;
			uint32 Handle = 0;
			/** The volume last placed. */
			float Volume = 1.0f;
			float Damping = 1.0f;
			/** Its level, of one. */
			float Level = 1.0f;
			/** Cents. */
			float Pitch = 0.0f;
			/** The frame its sound started, and its cue. */
			int32 Started = 0;
			int32 Cue = 0;
			uint64 Owner = 0;
			int64 Number = 0;
		};

		const FSlot& Slot(uint32 Index) const { return SlotList[Index]; }
		/** The free slots, the next taken last; the playing ones, in the order taken. */
		const std::vector<uint8>& FreeSlots() const { return Free; }
		const std::vector<uint8>& PlayingSlots() const { return Playing; }
		/** The handles' count of slots taken, above the slot's bits. */
		uint32 HandleCount() const { return Taken; }
		int32 Frame() const { return Frames; }

	private:
		/** A playing slot by its handle, or null. */
		FSlot* Find(uint32 Handle);
		const FSlot* Find(uint32 Handle) const;
		/** The free slot taken last freed made playing, its player made ready; its new handle, or 0 with none free. */
		uint32 TakeSlot();
		/** A slot's player made ready for its next sound. */
		static void Ready(FSlot& Slot);
		/** The damping a start of Cue meets now, or a negative value for none at all. */
		float Damping(int32 Cue, bool bMarked) const;
		/** Its volume (Volume of one, lowered by its distance from the centre) and pan set from Point. */
		void Place(FSlot& Slot, float Volume, const FSoundPoint* Point) const;

		FSoundManager& Manager;
		std::array<FSlot, Slots> SlotList{};
		std::vector<uint8> Free;
		std::vector<uint8> Playing;
		uint32 Taken = 0x100;
		int32 Frames = 0;
	};
}
