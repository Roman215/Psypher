#pragma once

#include <cstddef>

namespace Psypher::OdinParameter
{
	/** Odin's parameters: his idles (as he stands, holding the Balor, as the brigand king); his hop back; his jump. */
	constexpr std::size_t IdleFrames = 0xB34, BalorIdleFrames = 0xB35, BrigandIdleFrames = 0xB36;
	constexpr std::size_t AvoidSpeed = 0xB37, AvoidSlowing = 0xB38;
	constexpr std::size_t JumpAcross = 0xB39, JumpUp = 0xB3A;
	/** His quick move: its speed and its after-images (every, held, faded). */
	constexpr std::size_t QuickSpeed = 0xB3B, QuickImageEvery = 0xB3C, QuickImageFrames = 0xB3D, QuickImageFade = 0xB3E;
	/** His mantle's swing: its wind-up's rate, its speed, its active frames. */
	constexpr std::size_t MantleRate = 0xB3F, MantleSpeed = 0xB40, MantleFrames = 0xB41;
	/** His jump punch: the share it is used from and its wait; its speeds off, slowings and least speed across; its
	 * wait aloft, its fall; its landing's waves either way; its after-images (every, held, faded). */
	constexpr std::size_t PunchFromShare = 0xB42, PunchWait = 0xB43, PunchAcross = 0xB44, PunchUp = 0xB45,
		PunchSlowingX = 0xB46, PunchSlowingY = 0xB47, PunchLeastX = 0xB48, PunchHang = 0xB49, PunchFall = 0xB4A,
		PunchWaves = 0xB4B, PunchImageEvery = 0xB4C, PunchImageFrames = 0xB4D, PunchImageFade = 0xB4E;
	/** His uppercut: its wind-up, its speed; its waves' scale, count, frames apart and distance apart. */
	constexpr std::size_t UpperWindUp = 0xB4F, UpperSpeed = 0xB50, UpperWaveScale = 0xB51, UpperWaves = 0xB52,
		UpperWaveEvery = 0xB53, UpperWaveApart = 0xB54;
	/** His combination: its wind-up, its three strikes' speeds. */
	constexpr std::size_t ComboWindUp = 0xB55, Combo1Speed = 0xB56, Combo2Speed = 0xB57, Combo3Speed = 0xB58;
	/** His smash: its wind-up, its speed, the double smash's speed, its waves along the ground. */
	constexpr std::size_t SmashWindUp = 0xB59, SmashSpeed = 0xB5A, DoubleSmashSpeed = 0xB5B, SmashWaves = 0xB5C;
	/** His dash punch: its wind-up, speed and slowing. */
	constexpr std::size_t DashWindUp = 0xB5D, DashSpeed = 0xB5E, DashSlowing = 0xB5F;
	/** His magic: the share it is used from and its wait. */
	constexpr std::size_t MagicFromShare = 0xB60, MagicWait = 0xB61;
	/** His beams: chant, frames, frames loosing, every; their homing (wait, frames, turn) and their bolts' speed. */
	constexpr std::size_t BeamChant = 0xB62, BeamFrames = 0xB63, BeamLoosing = 0xB64, BeamEvery = 0xB65,
		BeamHomingWait = 0xB66, BeamHomingFrames = 0xB67, BeamTurn = 0xB68, BeamBoltSpeed = 0xB69;
	/** His soul bullets: chant, frames, frames loosing, every, scale; their homing (wait, frames, turn). */
	constexpr std::size_t SoulChant = 0xB6A, SoulFrames = 0xB6B, SoulLoosing = 0xB6C, SoulEvery = 0xB6D,
		SoulScale = 0xB6E, SoulHomingWait = 0xB6F, SoulHomingFrames = 0xB70, SoulTurn = 0xB71;
	/** His summons: chant, frames, frames calling, every; the wait between summons. */
	constexpr std::size_t SummonChant = 0xB72, SummonFrames = 0xB73, SummonCalling = 0xB74, SummonEvery = 0xB75,
		SummonWait = 0xB76;
	/** His volley: chant, frames, shots, frames apart, its first and last angles. */
	constexpr std::size_t VolleyChant = 0xB77, VolleyFrames = 0xB78, VolleyShots = 0xB79, VolleyEvery = 0xB7A,
		VolleyFrom = 0xB7B, VolleyTo = 0xB7C;
	/** His straight shots: chant, frames, shots, frames apart, frames between bursts, the bursts' angles. */
	constexpr std::size_t StraightChant = 0xB7D, StraightFrames = 0xB7E, StraightShots = 0xB7F, StraightEvery = 0xB80,
		StraightBurstEvery = 0xB81, StraightAngle1 = 0xB82, StraightAngle2 = 0xB83, StraightAngle3 = 0xB84;
	/** The Balor: the share it is taken up from, its wait before it is taken up again, how long it is held. */
	constexpr std::size_t BalorFromShare = 0xB85, BalorWait = 0xB86, BalorHeld = 0xB87;
	/** Its smash: its wind-up, its waves either way (the short swing's, the long swing's). */
	constexpr std::size_t BalorSmashWindUp = 0xB88, BalorShortWaves = 0xB89, BalorLongWaves = 0xB8A;
	/** Its swings: their waits, their least and most frames, their pulls. */
	constexpr std::size_t ShortSwingWait = 0xB8B, ShortSwingLeast = 0xB8C, ShortSwingMost = 0xB8D,
		ShortSwingPull = 0xB8E, LongSwingWait = 0xB8F, LongSwingLeast = 0xB90, LongSwingMost = 0xB91,
		LongSwingPull = 0xB92;
	/** Its throw: wind-up and recovery. Its throw kept: wind-up, frames kept, pull, the wind's scale. Its ball thrown:
	 * wind-up and recovery. */
	constexpr std::size_t ThrowWindUp = 0xB93, ThrowRecovery = 0xB94;
	constexpr std::size_t KeepWindUp = 0xB95, KeepFrames = 0xB96, KeepPull = 0xB97, KeepWindScale = 0xB98;
	constexpr std::size_t BallWindUp = 0xB99, BallRecovery = 0xB9A;
	/** The Balor's ball: its bounces and its speeds off the ground. */
	constexpr std::size_t BallBounces = 0xB9B, BallAcross = 0xB9C, BallUp = 0xB9D;
	/** The smash's waves along the ground: the first's delay, the frames apart, the distance apart, the step. */
	constexpr std::size_t WaveFirst = 0xB9E, WaveEvery = 0xB9F, WaveApart = 0xBA0, WaveStep = 0xBA1;
	constexpr std::size_t RangeNearest = 0xBA2, RangeShort = 0xBA3, RangeMiddle = 0xBA4, RangeLong = 0xBA5;
	constexpr std::size_t FarHeight = 0xBA6, LimitHeight = 0xBA7;
	/** The hip press (no action of his asks for it) and his drop attack: speed and wait. */
	constexpr std::size_t HipPressSpeed = 0xBA8, HipPressWait = 0xBA9, DropSpeed = 0xBAA, DropWait = 0xBAB;
	/** At his last gauge his waits are this much shorter. */
	constexpr std::size_t LastGaugeRate = 0xBAC;
	/** His items: the share they are used from and the wait between; the share his magic does more from. */
	constexpr std::size_t ItemFromShare = 0xBAD, ItemWait = 0xBAE, MoreMagicFromShare = 0xBAF;
}
