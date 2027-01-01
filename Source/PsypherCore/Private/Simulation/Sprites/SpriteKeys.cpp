#include "Simulation/Sprites/Sprite.h"

namespace Psypher::Simulation
{
	int32 FSprite::FindAnimation(std::string_view Name) const
	{
		if (!Set || Name.empty()) { return -1; }
		for (std::size_t I = 0; I < Set->Animations.size(); ++I)
		{
			if (Set->Animations[I].Name == Name) { return static_cast<int32>(I); }
		}
		return -1;
	}

	void FSprite::ShowTrack(int32 Track, bool bShown)
	{
		if (0 <= Track && static_cast<std::size_t>(Track) < Tracks.size())
		{
			uint16& TrackFlags = Tracks[static_cast<std::size_t>(Track)].Flags;
			TrackFlags = static_cast<uint16>(bShown ? TrackFlags & ~SpriteTrackFlags::Hidden
				: TrackFlags | SpriteTrackFlags::Hidden);
		}
	}

	void FSprite::RestoreTrackKey(int32 Key)
	{
		if (!Set) { return; }
		for (auto& Track : Tracks)
		{
			Track.Key = 0;
			if (Track.Sequence >= Set->Sequences.size()) { continue; }
			const auto& Sequence = Set->Sequences[Track.Sequence];
			// The original includes the signed start in the acceptance limit, then adds it again for lookup.
			if (Key >= 0 && Key < Sequence.Keys + Track.Start) { Track.Key = static_cast<int16>(Key); }
			const int32 Relative = Track.Start + Track.Key;
			const int32 Index = Sequence.FirstKey + Relative;
			if (Relative < Sequence.Keys && Index >= 0 && static_cast<std::size_t>(Index) < Set->Keys.size())
			{
				Track.Duration = Set->Keys[Index].Duration;
				Track.Remaining = Track.Duration * 1000;
			}
		}
	}
}
