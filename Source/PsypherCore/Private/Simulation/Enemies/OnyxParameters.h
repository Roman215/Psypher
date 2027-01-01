#pragma once

#include <cstddef>

namespace Psypher::OnyxParameter
{
	/** Onyx's parameters: his idle. */
	constexpr std::size_t IdleFrames = 0xC14;
	/** His uppercut (its wind, cooldown, speed and bullets), his swing back (wind, speed, bullets), his smash (wind,
	 * speed). */
	constexpr std::size_t UpperWind = 0xC15, UpperCooldown = 0xC16, UpperSpeed = 0xC17, UpperBullets = 0xC18;
	constexpr std::size_t SwingWind = 0xC19, SwingSpeed = 0xC1A, SwingBullets = 0xC1B;
	constexpr std::size_t SmashWind = 0xC1C, SmashSpeed = 0xC1D;
	/** His straight punches (wind, cooldown); his punches on the move (wind, frames). */
	constexpr std::size_t StraightWind = 0xC1E, StraightCooldown = 0xC1F;
	constexpr std::size_t MoveStraightWind = 0xC20, MoveStraightFrames = 0xC21;
	/** His rush: its start's animation rate, its wind, its frames, its finishing punch's rate. */
	constexpr std::size_t RushStartRate = 0xC22, RushWind = 0xC23, RushFrames = 0xC24, RushFinishRate = 0xC25;
	/** His jump press: its speed and its wait above the view. */
	constexpr std::size_t PressSpeed = 0xC26, PressWait = 0xC27;
	/** His tackle: its most frames as an action, its least and most frames charging, its gain, slowing and top speed,
	 * its leap's speeds across and up. */
	constexpr std::size_t TackleMostAction = 0xC28, TackleLeast = 0xC29, TackleMost = 0xC2A, TackleGain = 0xC2B,
		TackleSlowing = 0xC2C, TackleTop = 0xC2D, TackleLeapAcross = 0xC2E, TackleLeapUp = 0xC2F;
	/** His small and large splashes' winds. */
	constexpr std::size_t SmallSplashWind = 0xC30, LargeSplashWind = 0xC31;
	/** His prominence: its rate while he holds his arms up, its seeds and the bullets with each; its seed's wait before
	 * it flares, its flare's frames before the wall rises, the wall's frames; the seeds' gravity. */
	constexpr std::size_t ProminenceRate = 0xC32, ProminenceSeeds = 0xC33, ProminenceBullets = 0xC34;
	constexpr std::size_t WallBaseFrames = 0xC35, WallFireFrames = 0xC36, WallFrames = 0xC37;
	constexpr std::size_t SeedGravity = 0xC38;
	/** His rocket punch: its wait between uses, its wind, the speed it sends him back. */
	constexpr std::size_t RocketWait = 0xC39, RocketWind = 0xC3A, RocketKickback = 0xC3B;
	/** His fists' after-images in their dash (every, held, fade); their slam's waves (each way, delay, spacing, the
	 * height they keep to). */
	constexpr std::size_t FistImageEvery = 0xC3C, FistImageFrames = 0xC3D, FistImageFade = 0xC3E;
	constexpr std::size_t FistWaves = 0xC3F, FistWaveDelay = 0xC40, FistWaveSpacing = 0xC41, FistWaveStep = 0xC42;
	/** His ranges (nearest, short, middle, long) and heights (far, limit). */
	constexpr std::size_t RangeNearest = 0xC43, RangeShort = 0xC44, RangeMiddle = 0xC45, RangeLong = 0xC46;
	constexpr std::size_t FarHeight = 0xC47, LimitHeight = 0xC48;
	/** A fist struck down: its most speed across, its speed up, its gravity, its frames, its spin a frame (degrees). */
	constexpr std::size_t FistStruckAcross = 0xC49, FistStruckUp = 0xC4A, FistStruckGravity = 0xC4B,
		FistStruckFrames = 0xC4C, FistStruckSpin = 0xC4D;
	/** The height above the stage his fists fly back at. */
	constexpr std::size_t FistRoof = 0xC50;
}
