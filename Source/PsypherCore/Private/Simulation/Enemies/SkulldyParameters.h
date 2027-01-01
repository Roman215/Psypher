#pragma once

#include <cstddef>

namespace Psypher::SkulldyParameter
{
	/** SKULLDY.*: its idle, its paces. */
	constexpr std::size_t IdleFrames = 0xE1A;
	constexpr std::size_t MoveSpeed = 0xE1B, MoveGain = 0xE1C, MoveSlowing = 0xE1D;
	constexpr std::size_t DashSpeed = 0xE1E, DashGain = 0xE1F, DashSlowing = 0xE20, DashFrom = 0xE21;
	/** Its bolts: their frames, chant frames, pairs and angles. */
	constexpr std::size_t FireFrames = 0xE22, FireChant = 0xE23, FirePairs = 0xE24, FireAngle = 0xE25;
	constexpr std::size_t IceFrames = 0xE26, IceChant = 0xE27, IcePairs = 0xE28, IceAngle = 0xE29;
	/** Its sparks: the spell's frames, those it looses them in, its chant, the frames between them; each spark's wait
	 * before it homes, the frames it homes, its turn a frame; its scale as made and the most it grows by. */
	constexpr std::size_t SparkFrames = 0xE2A, SparkLoosing = 0xE2B, SparkChant = 0xE2C, SparkEvery = 0xE2D;
	constexpr std::size_t SparkHomingWait = 0xE2E, SparkHomingFrames = 0xE2F, SparkHomingTurn = 0xE30;
	constexpr std::size_t SparkScale = 0xE31, SparkGrowth = 0xE32;
	/** Its tornadoes: the spell's frames, those it looses them in, its chant, the frames between pairs, their gravity. */
	constexpr std::size_t TornadoFrames = 0xE33, TornadoLoosing = 0xE34, TornadoChant = 0xE35, TornadoEvery = 0xE36;
	constexpr std::size_t TornadoGravity = 0xE37;
	/** Its sword circle: a sword's wait at its place and search, the spell's frames, its chant, the circle's width on
	 * the ground and in the air, its swords and the frames between them. */
	constexpr std::size_t SwordWait = 0xE38, SwordSearchRange = 0xE39, SwordFrames = 0xE3A, SwordChant = 0xE3B;
	constexpr std::size_t CircleRadius = 0xE3C, CircleRadiusFlying = 0xE3D, CircleSwords = 0xE3E;
	constexpr std::size_t CircleInterval = 0xE3F;
	/** Its walls: the spell's frames, those it raises them in, its chant, the frames between pairs. */
	constexpr std::size_t WallFrames = 0xE40, WallRaising = 0xE41, WallChant = 0xE42, WallEvery = 0xE43;
}
