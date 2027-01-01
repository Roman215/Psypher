#include "Presentation/RoundPortalMarker.h"
#include "Support/Outcome.h"

#include <bit>
#include <catch_amalgamated.hpp>

using namespace Psypher;
using namespace Psypher::Presentation;

TEST_CASE("Round map portals refresh both icons and their display flags", "[Presentation]")
{
	Tests::FOutcome Out;
	for (int N = 0; N < 640; ++N)
	{
		const int Flags = N % 128;
		FMapPortalFields Portal;
		Portal.PortalDst = (Flags & 8) ? 3 : 1;
		Portal.StageStartPortal = (Flags & 16) != 0;
		Portal.AppearOnly = (Flags & 32) != 0;
		if (Flags & 64) { Portal.KeyLabel = "A"; }
		const FRoundPortalState State{{N * 0.25f - 80.f,37.5f - N},N / 128 - 1,
			(Flags & 1) != 0,(Flags & 2) != 0,(Flags & 4) != 0};
		const auto Marker = MakeRoundPortalMarker(Portal,State);
		for (int Icon : {Marker.BaseIcon,Marker.OverlayIcon})
		{
			Out.U32(Icon);
			for (float Value : Marker.Position) { Out.U32(std::bit_cast<uint32>(Value)); }
		}
		for (float Value : Marker.Bounds) { Out.U32(std::bit_cast<uint32>(Value)); }
		const auto Tint = Marker.OverlayTint;
		for (uint8 Channel : {Tint.Red,Tint.Green,Tint.Blue,Tint.Alpha}) { Out.U8(Channel); }
		Out.U8(Marker.Visible);
		Out.U8(Marker.StartPortal);
		Out.U8(Marker.Highlight);
	}
	CHECK(Out.Digest() == "2b3d37eba8328262");
}
