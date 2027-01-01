#include "Simulation/NpcTalk.h"

namespace Psypher
{
	int8 SceneTalkTrackSlot(const FScenePage& Page, std::string_view Speaker)
	{
		for (const auto& Track : Page.Tracks)
		{
			if (Track.Actor == Speaker) { return Track.Slot; }
		}
		return 0;
	}

	std::optional<uint16> FNpcTalkState::Dispatch(uint16 Action, Simulation::FSprite& Body)
	{
		if (Action != 127 && Action != 128) { return {}; }
		Request = Action == 127 ? 1 : 2;
		Phase = 0;
		if (Request == 1)
		{
			for (auto& Track : Body.Tracks) { Track.Flags &= static_cast<uint16>(~Simulation::SpriteTrackFlags::Paused); }
		}
		return uint16{0x5a};
	}
}
