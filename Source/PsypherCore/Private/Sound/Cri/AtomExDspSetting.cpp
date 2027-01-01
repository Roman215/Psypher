#include "Sound/Cri/AtomExDspSetting.h"

#include "Sound/Cri/AtomRack.h"

#include <array>

namespace Psypher::Cri
{
	namespace
	{
		/** The configuration's reverb, and the parameters it stores (seventeen floats and a byte). */
		constexpr uint8 ReverbType = 14;
		constexpr std::size_t ReverbParameters = 17;
		/** A bus link's type by the routing's send kind: 0 direct and unscaled, 1 direct, 2 through the matrix. */
		constexpr std::array<uint8, 3> SendKinds = {2, 1, 0};
		/** A snapshot applied at once moves everything by the whole of the change. */
		constexpr float Whole = 1.0f;

		bool PanIsPlain(const FSoundBus& Bus)
		{
			return Bus.PanAngle == 0.0f && Bus.PanDistance == 1.0f && Bus.PanVolume == 1.0f;
		}

		int32 NumberOf(const FDspSetting& Setting, const std::string& Name)
		{
			for (const FSoundBus& Bus : Setting.Buses)
			{
				if (Bus.Name == Name)
				{
					return Bus.Number;
				}
			}
			return -1;
		}

		FAtomReverbParameters ReverbOf(const FBusEffect& Effect)
		{
			const std::vector<float>& P = Effect.Parameters;
			return {P[0], P[1], P[2], P[3], P[4], P[5], P[6], P[7], P[8], P[9], P[10], P[11], P[12], P[13], P[14], P[15],
				P[16]};
		}

		float Moved(float From, float To)
		{
			return From + (To - From) * Whole;
		}

		/** Every parameter moved alike (the delays by the change rounded down to tenths, which is whole too). */
		FAtomReverbParameters Moved(const FAtomReverbParameters& From, const FAtomReverbParameters& To)
		{
			return {Moved(From.Room, To.Room), Moved(From.RoomHighFrequency, To.RoomHighFrequency),
				Moved(From.DecayTime, To.DecayTime), Moved(From.DecayHighFrequencyRatio, To.DecayHighFrequencyRatio),
				Moved(From.Reflections, To.Reflections), Moved(From.ReflectionsDelay, To.ReflectionsDelay),
				Moved(From.Reverb, To.Reverb), Moved(From.ReverbDelay, To.ReverbDelay),
				Moved(From.Diffusion, To.Diffusion), Moved(From.Density, To.Density),
				Moved(From.HighFrequencyReference, To.HighFrequencyReference), Moved(From.FrontInput, To.FrontInput),
				Moved(From.BackInput, To.BackInput), Moved(From.CentreInput, To.CentreInput),
				Moved(From.FrontOutput, To.FrontOutput), Moved(From.BackOutput, To.BackOutput),
				Moved(From.CentreOutput, To.CentreOutput)};
		}
	}

	bool FAtomExDspSetting::Carried(const FDspSetting& Setting, uint32 BusCount)
	{
		const auto BusCarried = [&Setting](const FSoundBus& Bus)
		{
			for (const FBusEffect& Effect : Bus.Effects)
			{
				if (Effect.Type != ReverbType || Effect.Parameters.size() < ReverbParameters)
				{
					return false;
				}
			}
			for (const FBusSend& Send : Bus.Sends)
			{
				if (Send.Type >= SendKinds.size() || NumberOf(Setting, Send.Bus) < 0)
				{
					return false;
				}
			}
			return true;
		};
		if (Setting.Buses.size() > BusCount)
		{
			return false;
		}
		for (const FSoundBus& Bus : Setting.Buses)
		{
			if (!PanIsPlain(Bus) || !BusCarried(Bus))
			{
				return false;
			}
		}
		for (const FBusSnapshot& Snapshot : Setting.Snapshots)
		{
			for (const FSoundBus& Bus : Snapshot.Buses)
			{
				if (!BusCarried(Bus))
				{
					return false;
				}
			}
		}
		return true;
	}

	FAtomExDspSetting::FAtomExDspSetting(FAtomRack& Target, const FDspSetting& Attached)
		: Rack(Target)
		, Setting(Attached)
	{
		std::array<float, AtomSpeakers * AtomSpeakers> Identity{};
		for (uint32 Speaker = 0; Speaker < AtomSpeakers; ++Speaker)
		{
			Identity[Speaker * AtomSpeakers + Speaker] = 1.0f;
		}
		for (uint32 Index = 0; Index < Setting.Buses.size(); ++Index)
		{
			const FSoundBus& Bus = Setting.Buses[Index];
			FAtomRouting& Routing = Rack.Bus(Index).Routing;
			FBusState State;
			State.Volume = Bus.Volume;
			for (uint32 Slot = 0; Slot < Bus.Effects.size(); ++Slot)
			{
				Rack.AttachReverb(Index, Slot, Rack.OutputChannels(), false);
				State.Reverbs.push_back(ReverbOf(Bus.Effects[Slot]));
			}
			Routing.SetMatrix(AtomSpeakers, AtomSpeakers, Identity);
			Routing.SetGain(Bus.Volume);
			for (const FBusSend& Send : Bus.Sends)
			{
				Routing.SetSend(static_cast<int8>(NumberOf(Setting, Send.Bus)), Send.Level, SendKinds[Send.Type]);
				State.SendLevels.push_back(Send.Level);
			}
			Routing.CommitAtOnce();
			for (uint32 Slot = 0; Slot < State.Reverbs.size(); ++Slot)
			{
				Rack.Bus(Index).Effects[Slot]->SetParameters(State.Reverbs[Slot]);
			}
			Current.push_back(std::move(State));
		}
		Rack.UpdateOrder();
	}

	void FAtomExDspSetting::ApplySnapshot(std::string_view Name)
	{
		Pending = std::string(Name);
	}

	void FAtomExDspSetting::Serve()
	{
		if (!Pending)
		{
			return;
		}
		for (const FBusSnapshot& Snapshot : Setting.Snapshots)
		{
			if (Snapshot.Name == *Pending)
			{
				MoveTo(Snapshot);
				break;
			}
		}
		Pending.reset();
	}

	void FAtomExDspSetting::MoveTo(const FBusSnapshot& Snapshot)
	{
		for (uint32 Index = 0; Index < Snapshot.Buses.size() && Index < Current.size(); ++Index)
		{
			const FSoundBus& Target = Snapshot.Buses[Index];
			FBusState& State = Current[Index];
			FAtomBus& Bus = Rack.Bus(Index);
			State.Volume = Moved(State.Volume, Target.Volume);
			Bus.Routing.SetGain(State.Volume);
			for (uint32 Send = 0; Send < State.SendLevels.size() && Send < Target.Sends.size(); ++Send)
			{
				State.SendLevels[Send] = Moved(State.SendLevels[Send], Target.Sends[Send].Level);
				Bus.Routing.SetSendLevel(static_cast<int8>(NumberOf(Setting, Target.Sends[Send].Bus)),
					State.SendLevels[Send]);
			}
			for (uint32 Slot = 0; Slot < State.Reverbs.size() && Slot < Target.Effects.size(); ++Slot)
			{
				State.Reverbs[Slot] = Moved(State.Reverbs[Slot], ReverbOf(Target.Effects[Slot]));
				Bus.Effects[Slot]->SetParameters(State.Reverbs[Slot]);
			}
		}
	}
}
