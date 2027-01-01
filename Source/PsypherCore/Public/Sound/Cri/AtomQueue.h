#pragma once

#include "Foundation/Types.h"

namespace Psypher::Cri
{
	/**
	 * A first-in, first-out line of the sound library's packets, linked through each packet's own Link: a packet is in
	 * one line at a time. Packets are taken from the front and given to the back; one taken may be put back in front.
	 */
	template <typename TPacket>
	class TAtomQueue
	{
	public:
		bool IsEmpty() const { return Head == nullptr; }

		uint32 Count() const
		{
			uint32 Found = 0;
			for (const TPacket* Packet = Head; Packet != nullptr; Packet = Packet->Link)
			{
				++Found;
			}
			return Found;
		}

		/** The front packet, no longer in the line; none when it is empty. */
		TPacket* Take()
		{
			TPacket* Packet = Head;
			if (Packet != nullptr)
			{
				Head = Packet->Link;
				Packet->Link = nullptr;
				if (Head == nullptr)
				{
					Tail = nullptr;
				}
			}
			return Packet;
		}

		void Give(TPacket& Packet)
		{
			Packet.Link = nullptr;
			if (Tail == nullptr)
			{
				Head = &Packet;
			}
			else
			{
				Tail->Link = &Packet;
			}
			Tail = &Packet;
		}

		void PutBack(TPacket& Packet)
		{
			Packet.Link = Head;
			Head = &Packet;
			if (Tail == nullptr)
			{
				Tail = &Packet;
			}
		}

	private:
		TPacket* Head = nullptr;
		TPacket* Tail = nullptr;
	};
}
