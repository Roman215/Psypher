#pragma once

#include <cstddef>

namespace Psypher::OswaldEnemyParameter
{
	/** Oswald fought as an enemy: his parameters (in berserk as B_). What berserk multiplies his speeds and ranges by. */
	constexpr std::size_t BerserkRate = 0xAA0;
	constexpr std::size_t IdleFrames = 0xAA1, LongIdleFrames = 0xAA2, AppealFrames = 0xAA3;
	constexpr std::size_t RangeNearest = 0xAA4, RangeShort = 0xAA5, RangeMiddle = 0xAA6, RangeLong = 0xAA7;
	/** The heights above and beyond which his target counts as high. */
	constexpr std::size_t BoundaryHeight = 0xAA8, LimitHeight = 0xAA9;
	constexpr std::size_t CallFrom = 0xAAA, CallEvery = 0xAAB, CallMost = 0xAAC;
	constexpr std::size_t AbsorbStartCount = 0xAAD, AbsorbStayCount = 0xAAE;
	constexpr std::size_t MoveSpeed = 0xAAF, MoveGain = 0xAB0, MoveSlowing = 0xAB1;
	constexpr std::size_t DashSpeed = 0xAB2, DashSlowing = 0xAB3;
	constexpr std::size_t SlidePace = 0xAB4, SlideSpeed = 0xAB5, SlideSlowing = 0xAB6;
	/** His four strikes on the ground and four in the air: each its speed and its slowing; the air strikes' pace. */
	constexpr std::size_t StrikeSpeed = 0xAB7, AirStrikePace = 0xABF, AirStrikeSpeed = 0xAC0;
	constexpr std::size_t SlashUpperPace = 0xAC8, KickJumpSpeedX = 0xAC9, KickJumpSpeedY = 0xACA;
	constexpr std::size_t SlashDashPace = 0xACB, SlashDashSpeed = 0xACC, SlashDashSlowing = 0xACD,
		SlashDashBrakeFrom = 0xACE, SlashDashBrake = 0xACF, SlashDashEndSpeed = 0xAD0, SlashDashEndSlowing = 0xAD1,
		SlashDashImageEvery = 0xAD2, SlashDashImageFrames = 0xAD3, SlashDashImageFade = 0xAD4;
	constexpr std::size_t ThrustPace = 0xAD5, ThrustGravity = 0xAD6, ThrustRiseX = 0xAD7, ThrustRiseY = 0xAD8,
		ThrustSpeed = 0xAD9;
	constexpr std::size_t RushWait = 0xADA, RushAirWait = 0xADB, RushFrames = 0xADC, RushSpeed = 0xADD,
		RushSlowing = 0xADE, RushLeast = 0xADF, RushFinishSpeed = 0xAE0, RushFinishSlowing = 0xAE1;
	constexpr std::size_t KickUpperWait = 0xAE2, KickUpperAirWait = 0xAE3, KickUpperSpeed = 0xAE4,
		KickUpperSlowing = 0xAE5, KickUpperBrake = 0xAE6, KickUpperEndPace = 0xAE7;
	constexpr std::size_t KickFallWait = 0xAE8, KickFallRise = 0xAE9, KickFallRiseSlowing = 0xAEA,
		KickFallSpeed = 0xAEB, KickFallGain = 0xAEC, KickFallEndPace = 0xAED;
	constexpr std::size_t AbsorbHoldWait = 0xAEE, AbsorbHoldSpeed = 0xAEF, AbsorbHoldSlowing = 0xAF0,
		AbsorbHoldFireEvery = 0xAF1, AbsorbHoldFrames = 0xAF2, AbsorbHoldHeal = 0xAF3, AbsorbHoldPhozons = 0xAF4;
	constexpr std::size_t DrawRiseStart = 0xAF5, DrawRiseFrames = 0xAF6, DrawRisePullFrom = 0xAF7, DrawRisePullUntil = 0xAF8,
		DrawRisePull = 0xAF9;
	constexpr std::size_t FireWaveStart = 0xAFA, FireWaveCount = 0xAFB, FireWaveEvery = 0xAFC;
	constexpr std::size_t ThrowHoldWait = 0xAFD, ThrowHoldSpeed = 0xAFE, ThrowHoldSlowing = 0xAFF,
		ThrowHoldPace = 0xB00;
	constexpr std::size_t RocketFrames = 0xB01, RocketRiseX = 0xB02, RocketFirstRiseLeast = 0xB03,
		RocketFirstRiseMost = 0xB04, RocketRiseLeast = 0xB05, RocketRiseMost = 0xB06, RocketLeastFrames = 0xB07,
		RocketMostFrames = 0xB08, RocketSpeed = 0xB09, RocketGain = 0xB0A, RocketSlowing = 0xB0B;
	constexpr std::size_t KnifePace = 0xB0C, KnifeWait = 0xB0D, KnifeSecondWait = 0xB0E, KnifeSpinWait = 0xB10,
		KnifeBack = 0xB11, KnifeFlight = 0xB12;
	constexpr std::size_t BDashBackX = 0xB13, BDashBackY = 0xB14, BDashBeginGravity = 0xB15,
		BDashBeginSlowing = 0xB16, BDashSpeed = 0xB17, BDashStruckLimit = 0xB18, BDashKeep = 0xB19,
		BDashEndKeep = 0xB1A, BDashEndKeepStruck = 0xB1B, BDashAngle = 0xB1C, BDashFrames = 0xB1D,
		BDashGravity = 0xB1E, BDashEndRise = 0xB1F, BDashEndGravity = 0xB20;
	constexpr std::size_t WarpSpeedX = 0xB21, WarpSpeedY = 0xB22, WarpFrames = 0xB23;
	/** His jumps, and in berserk: speed across, up from the ground and up in the air; the gravity rising and falling;
	 * the least and most frames he falls before jumping again. */
	constexpr std::size_t JumpSpeedX = 0xB24, JumpGroundSpeedY = 0xB25, JumpAirSpeedY = 0xB26, JumpRiseGravity = 0xB27,
		JumpFallGravity = 0xB28, JumpFallLeast = 0xB29, JumpFallMost = 0xB2A;
	constexpr std::size_t BJumpSpeedX = 0xB2B, BJumpGroundSpeedY = 0xB2C, BJumpAirSpeedY = 0xB2D,
		BJumpRiseGravity = 0xB2E, BJumpFallGravity = 0xB2F, BJumpFallLeast = 0xB30, BJumpFallMost = 0xB31;
	/** The waits after his power skills and after his fire wave. */
	constexpr std::size_t PowerSkillWait = 0xB32, PhozonSkillWait = 0xB33;
}
