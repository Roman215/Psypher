#pragma once

#include <cstddef>

namespace Psypher
{
	/** BATTLESHIP.*: its flight, its captain's times, its bombs, shield and lightning, its presses, its missile, its
	 * cannon, its flamethrower, its calls, its death, its trail, and its captain's spyglass and bombs; SHBATTLESHIP.*,
	 * its ways flown: its thunder, its shield's round, its flamethrower's flames and its missile's turn. */
	namespace BattleshipParameter
	{
		constexpr std::size_t FlyHeight = 0xEF5, ShieldedHeight = 0xEF6, HeightGain = 0xEF7, HeightSpeed = 0xEF8;
		constexpr std::size_t OrderWait = 0xEF9, AwaySeconds = 0xEFA, FlySpeed = 0xEFB, FlyGain = 0xEFC, FlySeconds = 0xEFD;
		constexpr std::size_t BombHeight = 0xEFE, BombCount = 0xEFF, BombInterval = 0xF00, BombScale = 0xF01,
			BombPull = 0xF02, BombSpeed = 0xF03, BombTurn = 0xF04, BombSpread = 0xF05, BombLandScale = 0xF06,
			StruckBombTurn = 0xF07, StruckBombAcross = 0xF08, StruckBombUp = 0xF09;
		constexpr std::size_t SignScale = 0xF0A, ShieldSign = 0xF0C;
		constexpr std::size_t BoltCount = 0xF0F, BoltSign = 0xF10, BoltTime = 0xF11, BoltTurnStart = 0xF12, BoltTurn = 0xF13;
		constexpr std::size_t PressBounds = 0xF14, PressStartHeight = 0xF15, PressAcross = 0xF16, PressFall = 0xF17,
			PressBoundUp = 0xF18, PressKeptAcross = 0xF19, PressKeptUp = 0xF1A, PressSlowing = 0xF1B, PressPull = 0xF1C,
			PressStop = 0xF1D, PressDustScale = 0xF1E, PressTurn = 0xF1F, PressDustEvery = 0xF20, PressDustSpeed = 0xF21,
			PressWaves = 0xF22, PressWaveTime = 0xF23, PressWaveApart = 0xF24;
		constexpr std::size_t SlowPressStop = 0xF26, SlowPressAcross = 0xF27, SlowPressGain = 0xF29, SlowPressFall = 0xF2A,
			SlowPressKept = 0xF2B, SlowPressSlowStart = 0xF2C, SlowPressFallStart = 0xF2D, SlowPressBounds = 0xF2E,
			SlowPressBoundUp = 0xF2F, FallTurn = 0xF31, FallTurnMost = 0xF32, RiseTurn = 0xF33, RiseTurnMost = 0xF34,
			LandTurn = 0xF35;
		constexpr std::size_t MissileHarmless = 0xF36, MissileIgnite = 0xF37, MissileGain = 0xF38, MissileSpeed = 0xF39,
			MissileTurn = 0xF3A, StruckMissileTurn = 0xF3B, MissileGroundPush = 0xF3C, MissileGroundWait = 0xF3D,
			MissileGroundTurn = 0xF3E, BlastCount = 0xF3F, BlastRadius = 0xF40, BlastSpread = 0xF41, BlastScale = 0xF42,
			BlastWait = 0xF43, BlastWaitSpread = 0xF44;
		constexpr std::size_t CannonAirReach = 0xF45, CannonFollow = 0xF46, CannonWait = 0xF48, CannonNearest = 0xF49,
			CannonFurthest = 0xF4A, CannonBlastWait = 0xF4B, CannonBlasts = 0xF4C, CannonBlastTime = 0xF4D,
			CannonBlastApart = 0xF4E, CannonMainScale = 0xF4F, CannonScale = 0xF50, CannonScaleStep = 0xF51;
		constexpr std::size_t FlameTime = 0xF52, FlameTurn = 0xF53, DownTurn = 0xF54, FlameScale = 0xF55,
			ReviveSeconds = 0xF56, FlameDelay = 0xF57;
		constexpr std::size_t CloseInGain = 0xF58, CloseInSpeed = 0xF59, CloseInReach = 0xF5A;
		constexpr std::size_t Warriors = 0xF5B, CallSeconds = 0xF5C;
		constexpr std::size_t DeathBurstEvery = 0xF5D, DeathBurstSpread = 0xF5E, DeathFallDepth = 0xF5F;
		constexpr std::size_t BerserkerAhead = 0xF61, BerserkerFocusTime = 0xF62, BerserkerFocusDown = 0xF63,
			BerserkerFocusZoom = 0xF64, BerserkerWait = 0xF65, BerserkerShelter = 0xF66;
		constexpr std::size_t LineStart = 0xF67, LineEnd = 0xF68, LineDown = 0xF69, LinePiece = 0xF6A, MarkerScale = 0xF6B;
		constexpr std::size_t TrailFrom = 0xF6C, TrailUntil = 0xF6D;
		constexpr std::size_t SpyglassSpeed = 0xF6E, SpyglassTime = 0xF6F;
		constexpr std::size_t CaptainBombs = 0xF70, CaptainBombSpread = 0xF71, CaptainBombSpeed = 0xF72,
			CaptainBombDown = 0xF73;
		constexpr std::size_t ThunderLoop = 0xF78, ThunderInterval = 0xF79, ThunderTime = 0xF7A, ThunderSpeed = 0xF7B,
			ThunderScale = 0xF7C;
		constexpr std::size_t RoundShieldScale = 0xF7D, RoundTime = 0xF7E, RoundAcross = 0xF7F, RoundDown = 0xF80;
		constexpr std::size_t FlameShotTime = 0xF81, FlameShotInterval = 0xF82, FlameShotSpeed = 0xF83,
			FlameShotScale = 0xF84, FlameShotFrames = 0xF85;
		constexpr std::size_t FlownMissileTurn = 0xF86;
	}
}
