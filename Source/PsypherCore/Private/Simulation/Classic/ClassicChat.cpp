#include "Simulation/Classic/ClassicChat.h"

#include "Simulation/Classic/ClassicPlayer.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <cmath>
#include <string_view>

namespace Psypher::Simulation
{
	FClassicChatPlace::FClassicChatPlace(FClassicWorld& InWorld, IClassicChat& InChat, float Up, EFaces InFaces)
		: FClassicActor(InWorld), Has(InChat), Height(Up), Faces(InFaces)
	{
		constexpr std::string_view Sign = "HEAR_01";
		constexpr uint8 LayerOfSign = 7;
		constexpr float Usual = 260.0f;
		if (Height == 0.0f) { Height = Usual; }
		UseArt(World.FindArt(Art));
		SetLayer(LayerOfSign);
		SetAnimation(FindAnimation(Sign));
		bNoShadow = true;
		Fade = 0.0f;
	}

	void FClassicChatPlace::Act()
	{
		constexpr float Gravity = 0.7f, MostFall = 32.0f, Near = 180.0f;
		if (State() == ComesDown)
		{
			if (!Fall(Gravity, MostFall)) { return; }
			Place[1] -= Height;
			SetState(Stays);
		}
		bHere = false;
		if (World.Played == nullptr) { return; }
		const float X = World.bGoesRound ? GoRound(World.Played->Place[0], Place[0], World.Width) : World.Played->Place[0];
		const bool bFaces = Faces == EFaces::Any || (Faces == EFaces::Left) == (World.Played->Side < 0.0f);
		bHere = bFaces && std::fabs(X - Place[0]) < Near;
	}

	void FClassicChatPlace::Prepare(bool bHeld)
	{
		constexpr int32 Whole = 255, Each = 0x20;
		const FClassicPlayer* const Her = World.Played != nullptr ? World.Played->AsPlayer() : nullptr;
		const bool bAway = Her != nullptr && (Her->IsInTalk() || 0 < Her->Ailment(EClassicAilment::Frog));
		const bool bShows = !bAway && !Has.IsPlaying() && !Has.HasHer() && !bHeld && !World.HoldsOthers();
		Seen = std::clamp(Seen + (bShows ? Each : -Each), 0, Whole);
		Fade = static_cast<float>(Seen) / static_cast<float>(Whole);
	}
}
