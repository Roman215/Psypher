#pragma once

#include <cstddef>

namespace Psypher::LeventhanParameter
{
	/** Leventhan's parameters: its idles and its states' seconds (normal, weakened, berserk). */
	constexpr std::size_t IdleFrames = 0x14A6, WeakIdleFrames = 0x14A7, BerserkIdleFrames = 0x14A8;
	constexpr std::size_t NormalSeconds = 0x14A9, WeakSeconds = 0x14AA, BerserkSeconds = 0x14AB;
	/** Its move and its run (speed, gain, slowing); its height aloft. */
	constexpr std::size_t MoveSpeed = 0x14AC, MoveGain = 0x14AD, MoveSlowing = 0x14AE;
	constexpr std::size_t DashSpeed = 0x14AF, DashGain = 0x14B0, DashSlowing = 0x14B1;
	constexpr std::size_t FlyHeight = 0x14B2;
	/** Its leap back: aloft across; on the ground across and up; its slowing. */
	constexpr std::size_t AvoidSpeed = 0x14B3, AvoidLandSpeed = 0x14B4, AvoidLandRise = 0x14B5, AvoidSlowing = 0x14B6;
	/** Its tail swipe (speed, slowing); its kick (its rise's animation rate, its rise, its speed down). */
	constexpr std::size_t TailSpeed = 0x14B7, TailSlowing = 0x14B8;
	constexpr std::size_t KickRate = 0x14B9, KickRise = 0x14BA, KickSpeed = 0x14BB;
	/** Its smash (rate, speed, slowing); its roll (wind, speed, gain, slowing, frames to stop). */
	constexpr std::size_t SmashRate = 0x14BC, SmashSpeed = 0x14BD, SmashSlowing = 0x14BE;
	constexpr std::size_t RollWind = 0x14BF, RollSpeed = 0x14C0, RollGain = 0x14C1, RollSlowing = 0x14C2,
		RollStop = 0x14C3;
	/** Its somersault (wind, speeds across and up, slowing). */
	constexpr std::size_t SomersaultWind = 0x14C4, SomersaultAcross = 0x14C5, SomersaultUp = 0x14C6,
		SomersaultSlowing = 0x14C7;
	/** Its tackle (speed, gain, slowing, its rise's slowing, its least frames). */
	constexpr std::size_t TackleSpeed = 0x14C8, TackleGain = 0x14C9, TackleSlowing = 0x14CA, TackleRiseSlowing = 0x14CB,
		TackleFrames = 0x14CC;
	/** Its fireball (its height above the floor, the speed it is sent back at and its slowing). */
	constexpr std::size_t FireballHeight = 0x14CD, FireballKickback = 0x14CE, FireballKickbackSlowing = 0x14CF;
	/** Its short and long lasers: the wait before firing, the least and most frames it fires, its length and its
	 * stretch a frame; the long laser's kickback. */
	constexpr std::size_t ShortLaserWait = 0x14D0, ShortLaserLeast = 0x14D1, ShortLaserMost = 0x14D2,
		ShortLaserLength = 0x14D3, ShortLaserStretch = 0x14D4;
	constexpr std::size_t LongLaserWait = 0x14D5, LongLaserLeast = 0x14D6, LongLaserMost = 0x14D7,
		LongLaserKickback = 0x14D8, LongLaserLength = 0x14D9, LongLaserStretch = 0x14DA;
	/** Its swept laser: its height above the floor, its speeds across and down, gain and slowing, least and most
	 * frames. */
	constexpr std::size_t SweepHeight = 0x14DB, SweepAcross = 0x14DC, SweepDown = 0x14DD, SweepGain = 0x14DE,
		SweepSlowing = 0x14DF, SweepLeast = 0x14E0, SweepMost = 0x14E1;
	/** Its glide: its height, its dive (across, frames), its run (speed, gain), its climb (frames, slowing), its
	 * catch's slowing. */
	constexpr std::size_t GlideHeight = 0x14E2, GlideDownAcross = 0x14E3, GlideDownFrames = 0x14E4,
		GlideStaySpeed = 0x14E5, GlideStayGain = 0x14E6, GlideUpFrames = 0x14E7, GlideUpSlowing = 0x14E8,
		GlideCatchSlowing = 0x14E9;
	/** Its cry: its frames, how many friends it wants about, the spacing of the salamanders it calls. */
	constexpr std::size_t CryFrames = 0x14EA, CrySummons = 0x14EB, CrySpacing = 0x14EC;
	/** Its ranges (nearest, short, middle, long) and heights (far, limit). */
	constexpr std::size_t RangeNearest = 0x14ED, RangeShort = 0x14EE, RangeMiddle = 0x14EF, RangeLong = 0x14F0;
	constexpr std::size_t FarHeight = 0x14F1, LimitHeight = 0x14F2;
	/** A test setting of the original's: aloft it only spits fireballs. */
	constexpr std::size_t FireballOnly = 0x14F3;
}
