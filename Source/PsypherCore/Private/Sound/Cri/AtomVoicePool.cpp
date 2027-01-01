#include "Sound/Cri/AtomVoicePool.h"

namespace Psypher::Cri
{
	FAtomVoicePool::FAtomVoicePool(FAtomRack& Rack, uint32 Identifier, bool bStreaming, uint32 Voices, uint32 Channels,
		uint32 MostRate, uint32 ServerRate)
		: PoolIdentifier(Identifier)
		, bStreams(bStreaming)
		, ChannelCapacity(Channels)
		, RateCapacity(MostRate)
		, Owned(Voices, false)
	{
		PlayerList.reserve(Voices);
		for (uint32 Index = 0; Index < Voices; ++Index)
		{
			PlayerList.push_back(std::make_unique<FAtomPlayer>(Rack, Channels, MostRate, ServerRate));
		}
	}

	FAtomPlayer* FAtomVoicePool::Acquire()
	{
		if (Used >= PlayerList.size())
		{
			return nullptr;
		}
		std::size_t Chosen = PlayerList.size();
		for (std::size_t Index = 0; Index < PlayerList.size(); ++Index)
		{
			if (Owned[Index])
			{
				continue;
			}
			const EAtomPlayerStatus Status = PlayerList[Index]->Status();
			Chosen = Index;
			if (Status == EAtomPlayerStatus::Stopped || Status == EAtomPlayerStatus::Ended)
			{
				break;
			}
		}
		if (Chosen == PlayerList.size())
		{
			return nullptr;
		}
		Owned[Chosen] = true;
		++Used;
		return PlayerList[Chosen].get();
	}

	void FAtomVoicePool::Release(const FAtomPlayer& Player)
	{
		for (std::size_t Index = 0; Index < PlayerList.size(); ++Index)
		{
			if (PlayerList[Index].get() == &Player && Owned[Index])
			{
				Owned[Index] = false;
				--Used;
				return;
			}
		}
	}
}
