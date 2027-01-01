#pragma once

#include <cstddef>

namespace Psypher::GalonParameter
{
	/** The frames it waits after an action, by its heads left (one, two, three). */
	constexpr std::size_t IdleFrames = 0x1594;
	/** Its nearest, short, middle and long ranges. */
	constexpr std::size_t Ranges = 0x1597;
	/** The frames it walks back, and on: the fewest, the most. */
	constexpr std::size_t BackLeast = 0x159B, BackMost = 0x159C, OnLeast = 0x159D, OnMost = 0x159E;
	/** The chance in a hundred that its chest opens, with one head left, with more. */
	constexpr std::size_t ChestChanceOne = 0x15A0, ChestChanceMore = 0x15A1;
	/** The frames its chest stays open, by its heads left (none, one, two). */
	constexpr std::size_t ChestFrames = 0x15A2;
	/** The ghouls, and the haunts, its opening chest calls: before its gauge has broken twice, after, and without one. */
	constexpr std::size_t ChestGhouls = 0x15A5, ChestHaunts = 0x15A8;
	/** The frames its chest stays shut once a head is lost, by how often its gauge has broken (0 to 2). */
	constexpr std::size_t ChestShut = 0x15AB;
	/** The frames its tongue waits, by its heads left (one, two, three). */
	constexpr std::size_t TongueWait = 0x15AE;
	/** Its wraith: how far ahead of its target it stands, how long it waits, the sacrificed wait; the frames its call takes
	 * at least, and the one the wraith comes at. */
	constexpr std::size_t WraithAhead = 0x15B1, WraithWait = 0x15B2, SacrificeWait = 0x15B3;
	constexpr std::size_t CallFrames = 0x15B4, CallAt = 0x15B5;
	/** Its necks underground: the frames before they go, and each of their turns. */
	constexpr std::size_t NecksWait = 0x15B6, NecksSpread = 0x15B7, NecksBrake = 0x15B8, NecksDrill = 0x15B9;
	constexpr std::size_t NecksDrawIn = 0x15BA;
	/** The share of what its chains, screws and drill are struck for that their head takes. */
	constexpr std::size_t LimbDamage = 0x15BB;
	/** A chain's row, and a screw's: how many follow the first, the frames between them, how far ahead the first rises, how
	 * far apart they are, the frames one takes to sink. */
	constexpr std::size_t ChainsFollow = 0x15BC, ChainsWait = 0x15BD, ChainsAhead = 0x15BE, ChainsApart = 0x15BF;
	constexpr std::size_t ChainsSink = 0x15C0;
	constexpr std::size_t ScrewsFollow = 0x15C1, ScrewsWait = 0x15C2, ScrewsAhead = 0x15C3, ScrewsApart = 0x15C4;
	constexpr std::size_t ScrewsSink = 0x15C5;
	/** Its drill: the frames it shows itself before it strikes, those it strikes for, how far behind its target it rises. */
	constexpr std::size_t DrillShows = 0x15C6, DrillFrames = 0x15C7, DrillBehind = 0x15C8;
	/** Its walls: no other within this of a new one; the frames one stands; how far the beast must be, and its target may be,
	 * as it falls; the frames it shows that it will (raised as it walks, as its chest opens); how near the beast ends a
	 * fallen one, and the frames that burns. */
	constexpr std::size_t WallsApart = 0x15C9, WallFrames = 0x15CA, WallFromBody = 0x15CB, WallToTarget = 0x15CC;
	constexpr std::size_t WallShows = 0x15CD, WallShowsByChest = 0x15CE, WallEndsNear = 0x15CF, WallBurns = 0x15D0;
	/** The most ghouls, and haunts, about at once. */
	constexpr std::size_t MostGhouls = 0x15D1, MostHaunts = 0x15D2;
}
