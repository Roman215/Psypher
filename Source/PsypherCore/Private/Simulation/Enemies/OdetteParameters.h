#pragma once

#include <cstddef>

namespace Psypher::OdetteParameter
{
	/** Odette's parameters: her idle; her walk and her mist's move; her counter's wind-up. */
	constexpr std::size_t IdleFrames = 0xBB2;
	constexpr std::size_t MoveSpeed = 0xBB3, MoveGain = 0xBB4, MoveSlowing = 0xBB5;
	constexpr std::size_t MistSpeed = 0xBB6, MistGain = 0xBB7, MistSlowing = 0xBB8;
	constexpr std::size_t CounterWindUp = 0xBB9;
	/** Her drawing in of phozons: from a share of her hit points, the count about her it begins at and stops below. */
	constexpr std::size_t AbsorbFromShare = 0xBBA, AbsorbStartCount = 0xBBB, AbsorbStayCount = 0xBBC;
	/** Her summons: the most about her; the small and the large casts' chants. */
	constexpr std::size_t SummonMost = 0xBBD, SmallChant = 0xBBE, LargeChant = 0xBCD;
	/** The creeps' rows: the count either way, the frames and the distance between them. */
	constexpr std::size_t CreepsHalf = 0xBBF, CreepsEvery = 0xBC0, CreepsApart = 0xBC1;
	/** The geists', haunts' and dogs' rows (the count, the frames and the distance between; the share of her hit
	 * points from which she calls them). */
	constexpr std::size_t GeistCount = 0xBC2, GeistEvery = 0xBC3, GeistApart = 0xBC4, GeistFromShare = 0xBC5;
	constexpr std::size_t HauntCount = 0xBC6, HauntEvery = 0xBC7, HauntApart = 0xBC8, HauntFromShare = 0xBC9;
	constexpr std::size_t DogCount = 0xBCA, DogEvery = 0xBCB, DogApart = 0xBCC;
	/** The fish's, birds' and geist ladies' bullets: the frames she casts them and between them (the share she calls
	 * from). */
	constexpr std::size_t FishFrames = 0xBCE, FishEvery = 0xBCF;
	constexpr std::size_t BirdFrames = 0xBD0, BirdEvery = 0xBD1, BirdFromShare = 0xBD2;
	constexpr std::size_t LadyFrames = 0xBD3, LadyEvery = 0xBD4, LadyFromShare = 0xBD5;
	/** Her shadow moon: its wait, the share it is used from and moved from, its wind-up, the wait before her move, the
	 * move's speed and slowing, and its after-images (every, held, faded). */
	constexpr std::size_t MoonWait = 0xBD6, MoonFromShare = 0xBD7, MoonMoveFromShare = 0xBD8, MoonWindUp = 0xBD9,
		MoonMoveWait = 0xBDA, MoonSpeed = 0xBDB, MoonSlowing = 0xBDC, MoonImageEvery = 0xBDD, MoonImageFrames = 0xBDE,
		MoonImageFade = 0xBDF;
	/** Her somersault: its wait and the share it is used from. */
	constexpr std::size_t SomersaultWait = 0xBE0, SomersaultFromShare = 0xBE1;
	/** Her spider hidden in the mist: the share it is used from, its wait (in seconds), and its run's frames, legs
	 * (every, spread), speed, gain and slowing. */
	constexpr std::size_t HideFromShare = 0xBE2, HideWaitSeconds = 0xBE3, HideRunFrames = 0xBE4, HideLegEvery = 0xBE5,
		HideLegSpread = 0xBE6, HideSpeed = 0xBE7, HideGain = 0xBE8, HideSlowing = 0xBE9;
	/** Her phozon burst: the phozons it takes, its wind-up, its shot's delay and scale. */
	constexpr std::size_t BurstPhozons = 0xBEA, BurstWindUp = 0xBEB, BurstDelay = 0xBEC, BurstScale = 0xBED;
	/** Her spider form: the shares it is taken from and left at, its seconds and its wait's, its walk's pace, its hop
	 * back, its dash (wait, frames, speed) and its healing (frames, the frames from which a strike knocks it back,
	 * every, the share of her most). */
	constexpr std::size_t SpiderFromShare = 0xBEE, SpiderUntilShare = 0xBEF, SpiderSeconds = 0xBF0,
		SpiderWaitSeconds = 0xBF1, SpiderWalkPace = 0xBF2, HopAcross = 0xBF3, HopUp = 0xBF4;
	constexpr std::size_t DashWait = 0xBF5, DashFrames = 0xBF6, DashSpeed = 0xBF7;
	constexpr std::size_t HealFrames = 0xBF8, HealKnockedFrom = 0xBF9, HealEvery = 0xBFA, HealShare = 0xBFB;
	/** Her summons' bullets' homing (wait, turn); her soul bullets' (every, wait, turn). */
	constexpr std::size_t SummonBulletWait = 0xBFC, SummonBulletTurn = 0xBFD;
	constexpr std::size_t SoulEvery = 0xBFE, SoulWait = 0xBFF, SoulTurn = 0xC00;
	/** Her bone hands: the share they come from and their wait; their height above her target's floor; their soul
	 * bullets, poison clouds and phozon bursts (from, every, scale). */
	constexpr std::size_t HandFromShare = 0xC01, HandWait = 0xC02, HandLowest = 0xC03, HandHighest = 0xC04;
	constexpr std::size_t HandSoulFrom = 0xC05, HandSoulEvery = 0xC06, HandSoulScale = 0xC07;
	constexpr std::size_t HandCloudFrom = 0xC08, HandCloudEvery = 0xC09, HandCloudScale = 0xC0A;
	constexpr std::size_t HandBurstFrom = 0xC0B, HandBurstDelay = 0xC0C, HandBurstScale = 0xC0D;
	constexpr std::size_t RangeNearest = 0xC0E, RangeShort = 0xC0F, RangeMiddle = 0xC10, RangeLong = 0xC11;
}
