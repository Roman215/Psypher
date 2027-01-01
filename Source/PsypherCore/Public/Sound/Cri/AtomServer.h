#pragma once

#include "Foundation/Types.h"
#include "Sound/Cri/AtomPlayer.h"
#include "Sound/Cri/AtomRack.h"

#include <utility>
#include <vector>

namespace Psypher::Cri
{
	/**
	 * The sound library's server, called once a frame, in the library's order: every player stepped, every decoder's
	 * packets filled, the players still preparing or waiting to be resumed stepped twice more, every voice given its
	 * turn, then the output mixed. Players are taken in the order they were added, as the library takes them in the
	 * order it made them.
	 */
	class FAtomServer
	{
	public:
		explicit FAtomServer(FAtomRack& Into) : Rack(Into) {}

		void Add(FAtomPlayer& Player) { Players.push_back(&Player); }

		/** A call: Frames frames of output mixed and given to Take in chunks (see FAtomRack::Step). */
		template <typename FTake>
		void Run(uint32 Frames, FTake&& Take)
		{
			Run(Frames, std::forward<FTake>(Take), [] {});
		}

		/** A call, with Between run after the players' second step, where the library's upper level takes its turn. */
		template <typename FTake, typename FBetween>
		void Run(uint32 Frames, FTake&& Take, FBetween&& Between)
		{
			for (FAtomPlayer* Player : Players)
			{
				Player->Serve(false);
			}
			for (FAtomPlayer* Player : Players)
			{
				Player->Decoder().Fill();
			}
			for (uint32 Pass = 0; Pass < 2; ++Pass)
			{
				if (Pass == 1)
				{
					Between();
				}
				for (FAtomPlayer* Player : Players)
				{
					Player->Serve(true);
				}
			}
			for (FAtomPlayer* Player : Players)
			{
				Player->Voice().Serve();
			}
			Rack.Step(Frames, std::forward<FTake>(Take));
		}

	private:
		FAtomRack& Rack;
		std::vector<FAtomPlayer*> Players;
	};
}
