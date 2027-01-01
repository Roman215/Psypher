#include "Sound/SoundEffects.h"

#include "SoundPlacement.h"

#include "Simulation/Math/SingleFloat.h"
#include "Sound/Cri/AtomExCueSheet.h"
#include "Sound/Cri/AtomExLibrary.h"
#include "Sound/Cri/AtomExPlayer.h"
#include "Sound/SoundManager.h"

namespace Psypher
{
	namespace
	{
		constexpr uint32 SlotBits = 0x3F;
		/** A handle above this names a playing slot; at or below it, a slot's number alone. */
		constexpr uint32 SlotNumbers = 0xFF;
		constexpr uint32 HandleStep = 0x100;
		/** The mark of a cue the effects damp by how long ago it last started. */
		constexpr char DampedMark = 'c';
	}

	FSoundEffects::FSoundEffects(FSoundManager& Manager)
		: Manager(Manager)
	{
		Free.reserve(Slots);
		Playing.reserve(Slots);
		for (uint32 Index = 0; Index < Slots; ++Index)
		{
			FSlot& Slot = SlotList[Index];
			Slot.Player = &Manager.Library().CreatePlayer();
			Slot.Handle = Index;
			Ready(Slot);
			Free.push_back(static_cast<uint8>(Index));
		}
	}

	int32 FSoundEffects::Play(int32 Cue, int32 FadeInTime, const FSoundPoint* Point, int32 Level, uint32 StartTime,
		bool bUndamped)
	{
		if (Cue < 0)
		{
			return 0;
		}
		if (Manager.IsOverBudget())
		{
			return VoicesSpent;
		}
		Cri::FAtomExCueSheet* Sheet = Manager.FindSheet(Cue);
		if (!Sheet)
		{
			return 0;
		}
		const Cri::FWaveform* Waveform = Sheet->CueWaveform(static_cast<uint32>(Cue));
		if (!Waveform || Waveform->bStreamed)
		{
			return 0;
		}
		float Damped = 1.0f;
		if (!bUndamped)
		{
			const bool bMarked = Sheet->Sheet().FindCue(static_cast<uint32>(Cue))->UserData.find(DampedMark)
				!= std::string::npos;
			Damped = Damping(Cue, bMarked);
			if (Damped < 0.0f)
			{
				return 0;
			}
		}
		const uint32 Handle = TakeSlot();
		if (Handle == 0)
		{
			return 0;
		}
		FSlot& Slot = SlotList[Handle & SlotBits];
		Slot.Damping = Damped;
		Slot.Cue = Cue;
		Slot.Started = Frames;
		Cri::FAtomExPlayer& Player = *Slot.Player;
		Player.ResetParameters();
		if (FadeInTime >= 0)
		{
			Player.AttachFader();
			Player.SetFadeInTime(FadeInTime);
		}
		Player.SetCue(*Sheet, static_cast<uint32>(Cue));
		Slot.Level = static_cast<float>(Level) / 127.0f;
		Place(Slot, Slot.Level * Slot.Damping, Point);
		Player.SetPitch(Slot.Pitch);
		Player.Update();
		Player.SetVoicePool(Cri::FAtomExLibrary::EffectPool);
		Player.SetStartTime(StartTime);
		Player.Start();
		Player.Pause(false);
		return static_cast<int32>(Handle);
	}

	void FSoundEffects::Stop(uint32 Handle, int32 FadeOutTime)
	{
		if (FSlot* Slot = Find(Handle))
		{
			if (FadeOutTime >= 0)
			{
				Slot->Player->SetFadeOutTime(FadeOutTime);
			}
			Slot->Player->Stop();
		}
	}

	bool FSoundEffects::IsDone(uint32 Handle) const
	{
		return Handle == 0 || SlotList[Handle & SlotBits].Handle != Handle || Handle <= SlotNumbers;
	}

	void FSoundEffects::Move(uint32 Handle, const FSoundPoint* Point)
	{
		if (FSlot* Slot = Find(Handle))
		{
			Place(*Slot, Slot->Level * Slot->Damping, Point);
			Slot->Player->SetPitch(Slot->Pitch);
			Slot->Player->Update();
		}
	}

	void FSoundEffects::SetLevel(uint32 Handle, int32 Level)
	{
		if (FSlot* Slot = Find(Handle))
		{
			Slot->Level = static_cast<float>(Level) / 127.0f;
		}
	}

	void FSoundEffects::Mute(uint32 Handle)
	{
		if (FSlot* Slot = Find(Handle))
		{
			Slot->Player->SetVolume(0);
			Slot->Player->Update();
		}
	}

	void FSoundEffects::SetPitch(uint32 Handle, float Cents)
	{
		if (FSlot* Slot = Find(Handle)) { Slot->Pitch = Cents; }
	}

	void FSoundEffects::PauseAll(bool bPause)
	{
		for (FSlot& Slot : SlotList)
		{
			if (Slot.Handle > SlotNumbers && Manager.IsLoop(Slot.Cue))
			{
				Slot.Player->Pause(bPause);
			}
		}
	}

	void FSoundEffects::StopCue(int32 Cue)
	{
		for (FSlot& Slot : SlotList)
		{
			if (Slot.Cue == Cue && Slot.Handle != 0)
			{
				Slot.Player->Stop();
			}
		}
	}

	void FSoundEffects::StopAll()
	{
		for (const uint8 Index : Playing)
		{
			SlotList[Index].Player->Stop();
		}
	}

	void FSoundEffects::SetOwner(uint32 Handle, uint64 Owner)
	{
		if (FSlot* Slot = Find(Handle))
		{
			Slot->Owner = Owner;
		}
	}

	void FSoundEffects::StopOwner(uint64 Owner)
	{
		for (FSlot& Slot : SlotList)
		{
			if (Slot.Owner == Owner && Slot.Handle != 0)
			{
				Slot.Player->Stop();
			}
		}
	}

	void FSoundEffects::StopCueOfOwner(int32 Cue, uint64 Owner)
	{
		for (FSlot& Slot : SlotList)
		{
			if (Slot.Cue == Cue && Slot.Owner == Owner && Slot.Handle != 0)
			{
				Slot.Player->Stop();
			}
		}
	}

	void FSoundEffects::SetNumber(uint32 Handle, int64 Number)
	{
		if (FSlot* Slot = Find(Handle))
		{
			Slot->Number = Number;
		}
	}

	uint32 FSoundEffects::FindCue(int32 Cue) const
	{
		for (const FSlot& Slot : SlotList)
		{
			if (Slot.Cue == Cue)
			{
				return Slot.Handle;
			}
		}
		return 0;
	}

	uint32 FSoundEffects::FindCueOfOwner(int32 Cue, uint64 Owner) const
	{
		for (const FSlot& Slot : SlotList)
		{
			if (Slot.Cue == Cue && Slot.Owner == Owner)
			{
				return Slot.Handle;
			}
		}
		return 0;
	}

	void FSoundEffects::Step()
	{
		++Frames;
		for (std::size_t At = 0; At < Playing.size();)
		{
			const uint8 Index = Playing[At];
			FSlot& Slot = SlotList[Index];
			Slot.Player->Update();
			const Cri::EAtomExPlayerStatus Status = Slot.Player->Status();
			if (Status == Cri::EAtomExPlayerStatus::Preparing || Status == Cri::EAtomExPlayerStatus::Playing)
			{
				++At;
				continue;
			}
			Playing.erase(Playing.begin() + static_cast<std::ptrdiff_t>(At));
			Free.push_back(Index);
			Slot.Handle &= SlotNumbers;
			Ready(Slot);
		}
	}

	FSoundEffects::FSlot* FSoundEffects::Find(uint32 Handle)
	{
		// A free slot's number finds it as well.
		FSlot& Slot = SlotList[Handle & SlotBits];
		return Handle != 0 && Slot.Handle == Handle ? &Slot : nullptr;
	}

	const FSoundEffects::FSlot* FSoundEffects::Find(uint32 Handle) const
	{
		const FSlot& Slot = SlotList[Handle & SlotBits];
		return Handle != 0 && Slot.Handle == Handle ? &Slot : nullptr;
	}

	uint32 FSoundEffects::TakeSlot()
	{
		if (Free.empty())
		{
			return 0;
		}
		const uint8 Index = Free.back();
		Free.pop_back();
		Playing.push_back(Index);
		const uint32 Count = Taken;
		Taken = Count + HandleStep > SlotNumbers ? Count + HandleStep : HandleStep;
		FSlot& Slot = SlotList[Index];
		Slot.Handle &= SlotNumbers;
		Ready(Slot);
		Slot.Handle |= Count & ~SlotNumbers;
		return Slot.Handle;
	}

	void FSoundEffects::Ready(FSlot& Slot)
	{
		Slot.Player->ResetParameters();
		Slot.Player->SetVolume(1.0f);
		Slot.Player->SetPitch(0.0f);
		Slot.Player->Update();
		Slot.Owner = 0;
		Slot.Volume = 1.0f;
	}

	float FSoundEffects::Damping(int32 Cue, bool bMarked) const
	{
		float Damped = 1.0f;
		for (const FSlot& Slot : SlotList)
		{
			if (Slot.Handle <= SlotNumbers || Slot.Cue != Cue)
			{
				continue;
			}
			if (!bMarked)
			{
				if (Slot.Started == Frames)
				{
					return -1.0f;
				}
				continue;
			}
			if (Frames - 30 < Slot.Started)
			{
				if (Frames - 20 >= Slot.Started)
				{
					Damped = Simulation::MinimumOf(Damped, 0.75f);
				}
				else if (Frames - 3 < Slot.Started)
				{
					return -1.0f;
				}
				else
				{
					Damped = Simulation::MinimumOf(Damped, 0.5f);
				}
			}
		}
		return Damped;
	}

	void FSoundEffects::Place(FSlot& Slot, float Volume, const FSoundPoint* Point) const
	{
		Slot.Volume = PlaceSound(*Slot.Player, Volume, Point, Manager.Attenuation());
	}
}
