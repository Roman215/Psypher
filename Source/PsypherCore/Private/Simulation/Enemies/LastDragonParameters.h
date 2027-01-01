#pragma once

#include <cstddef>

namespace Psypher::LastDragonParameter
{
	/** The last dragon's bite: its wind-up's pace, the frame it sets off at, its speed and slowing, its scale, the frames it
	 * is at that scale between and the share of the way there it takes a frame. */
	constexpr std::size_t BitePace = 0x15D5, BiteStart = 0x15D6, BiteSpeed = 0x15D7, BiteSlowing = 0x15D8;
	constexpr std::size_t BiteScale = 0x15D9, BiteScaleFrom = 0x15DA, BiteScaleTo = 0x15DB, BiteScaleRate = 0x15DC;
	/** How far apart its thunder falls; the frames between its tail's whips. */
	constexpr std::size_t ThunderApart = 0x15DD, TailEvery = 0x15DE;
	/** Its lightning along the ground: how many, each how much later, how long alive, how far apart. */
	constexpr std::size_t BoltCount = 0x15DF, BoltDelay = 0x15E0, BoltFrames = 0x15E1, BoltsApart = 0x15E2;
	/** Its bullets: how many, how far off their way each part of it is drawn, how far off their places about the player; the
	 * frames before they steer, how near they need not, the speed they gain steering (and lose in the end); their speeds
	 * setting off and at most; the frames it waits after them. */
	constexpr std::size_t BulletCount = 0x15E3, BulletScatter = 0x15E4, BulletSpread = 0x15E5;
	constexpr std::size_t BulletSteersAfter = 0x15E6, BulletNear = 0x15E7, BulletSteering = 0x15E8;
	constexpr std::size_t BulletStart = 0x15E9, BulletTop = 0x15EA, BulletWait = 0x15EB;
	/** What its retreat gains a frame. */
	constexpr std::size_t RetreatGain = 0x15EC;
	/** How far it wafts about its place, and the share of that each way. */
	constexpr std::size_t WaftRadius = 0x15ED, WaftAcross = 0x15EE, WaftDown = 0x15EF;
	/** The share of the way to its place it takes a frame, each way; its place while nothing of it is gone, and once its
	 * first part is. */
	constexpr std::size_t FollowAcross = 0x15F0, FollowDown = 0x15F1;
	constexpr std::size_t FirstX = 0x15F2, FirstY = 0x15F3, SecondX = 0x15F4, SecondY = 0x15F5;
}
