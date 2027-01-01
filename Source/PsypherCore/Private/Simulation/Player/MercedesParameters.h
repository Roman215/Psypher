#pragma once

#include <cstddef>

/** The Refined parameters Mercedes's class reads (MERCEDES.*), by their index in the game's table. */
namespace Psypher::MercedesParameter
{
	/** Square looses her shots (else its tap does); her magazine never runs out; her magazine's limit lifted. */
	constexpr std::size_t SquareShot = 837, EndlessBolts = 838, NoMagazineLimit = 839;
	/** Frames the POW gauge's recovery is held after a shot; the share of its most her flight spends each second. */
	constexpr std::size_t ShotRecoveryHold = 840, FlightCost = 841;
	/** The POW a bolt, the charged shot's homing bolts and its crawler cost. */
	constexpr std::size_t RapidCost = 842, ChargedCost = 843, CrawlerCost = 845;
	/** Frames until her shot is charged again after one; the charge's second and third levels' frames. */
	constexpr std::size_t ShotChargeTime = 846, ChargeSecondTime = 847, ChargeThirdTime = 848;
	/** The charged shot's homing bolts: the first's angle, the step between them, how many, the most they turn a
	 * frame, the frames before they turn, their scale; the crawler's scale. */
	constexpr std::size_t ChargedAngle = 849, ChargedStep = 850, ChargedCount = 851, ChargedTurn = 852,
		ChargedWait = 853, ChargedScale = 854, CrawlerScale = 855;
	/** Her slide's launch and the share of its speed it loses a frame. */
	constexpr std::size_t SlideLaunch = 863, SlideFriction = 864;
	constexpr std::size_t MagazineSize = 865;
	/** Her powder in flight: its frames between, the share her speed shortens them by; the dash's powder's speed and
	 * the landing's. */
	constexpr std::size_t PowderTiming = 866, PowderQuickening = 867, PowderSpeed = 868, LandingPowderAcross = 869,
		LandingPowderDown = 870;
	/** Her flight's evade: its speed back, its slowing across and down in its two poses, its first pose's frames. */
	constexpr std::size_t EvadeSpeed = 871, EvadeSlowingAcross = 872, EvadeSlowingDown = 873, EvadeFrames = 874,
		EvadeEndSlowingAcross = 875, EvadeEndSlowingDown = 876;
	/** Frames she keeps flying once she has touched the ground. */
	constexpr std::size_t LandingWait = 877;
	/** Her flight's pushes across and down, and their top speeds: moving, dashing, slow (its first pose), and each
	 * with R1 held (free). */
	constexpr std::size_t MoveAcross = 878, MoveTop = 879, MoveDown = 880, DashAcross = 882, DashTop = 883,
		DashDown = 884, SlowAcross = 886, SlowTop = 887, SlowDown = 888;
	constexpr std::size_t ShotSlowingAcross = 894, ShotSlowingDown = 895;
	constexpr std::size_t FreeMoveAcross = 896, FreeMoveTop = 897, FreeMoveDown = 898, FreeSlowAcross = 900,
		FreeSlowTop = 901, FreeSlowDown = 902;
	/** Her flight's hold (the boost's reach): its pushes and top speed. */
	constexpr std::size_t HoldAcross = 910, HoldDown = 911, HoldTop = 912;
	/** On a stage flown through, her speed moving and dashing (FLIGHTSTAGE_MOVE_SPD, _DASH_SPD), and the pace of her
	 * rides in and out (SHOOTING_IN_ANIM_SPD, SHOOTING_OUT_ANIM_SPD). */
	constexpr std::size_t FlownMove = 919, FlownDash = 920, RideInPace = 1012, RideOutPace = 1013;
	/** Her hover: its slowing across and down, its top speed, its gravity. */
	constexpr std::size_t HoverSlowingAcross = 913, HoverSlowingDown = 914, HoverTop = 915, HoverGravity = 916;
	/** Frames between a rapid fire's bolts; the spread's least and most drop, its degrees; the aim's step and its
	 * reach up, ahead and down, on the ground and in the air. */
	constexpr std::size_t RapidFrames = 940, SpreadLeast = 941, SpreadMost = 942, SpreadDegrees = 943, AimStep = 944,
		AimUp = 945, AimAhead = 946, AimDown = 947, AirAimUp = 948, AirAimAhead = 949, AirAimDown = 950;
	/** Her boost: its push across and down, their limits, the share it keeps a frame. */
	constexpr std::size_t BoostAcross = 951, BoostDown = 952, BoostAcrossLimit = 953, BoostDownLimit = 954,
		BoostKept = 955;
	/** The frames the power aura and the rapid aura add to and take from a rapid fire's. */
	constexpr std::size_t PowerAuraFrames = 997, RapidAuraFrames = 998;
	/** The most her shot's recoil carries her back, and the faster aura's push and share. */
	constexpr std::size_t RecoilTop = 999;
	constexpr std::size_t AuraQuickening = 1049, AuraRecoil = 1050;
	/** The scale of the burst a charged bolt raises as it lands (the mortar shot's). */
	constexpr std::size_t BurstScale = 1047;
	/** The landing powder ends this near the floor. */
	constexpr std::size_t LandingPowderReach = 1014;
	/** The player's walk: its acceleration and top speed (every character's). */
	constexpr std::size_t WalkAcceleration = 255, WalkTop = 256;

	// Her skills.
	/** The mandragora march: its first shot's angle, the step between them, how many, the frames they steer, the most
	 * they turn a frame, the frames before they turn, their scale. */
	constexpr std::size_t MarchAngle = 856, MarchStep = 857, MarchCount = 858, MarchSteer = 859, MarchTurn = 860,
		MarchWait = 861, MarchScale = 862;
	/** The frame the phozon burst is loosed, and a blessing given, in their pose. */
	constexpr std::size_t PhozonBurstFrame = 959, BlessingFrame = 960;
	/** Her crossbow skills: the frame her camera starts leading, how far behind it leads as she gathers, how far ahead
	 * as she looses. */
	constexpr std::size_t SkillCameraFrame = 963, SkillCameraGather = 964, SkillCameraLoose = 965;
	/** The hunter shot: how many, their fan's reach (degrees each way), the frames they fly before they turn. */
	constexpr std::size_t HunterCount = 968, HunterReach = 969, HunterWait = 970;
	/** The flash shot's angle up from ahead, and its fall. */
	constexpr std::size_t FlashShotDegrees = 983, FlashShotGravity = 984;
	/** The spread shot: its sweep's step down, its angles from and to on the ground and in the air, the step its
	 * sweep turns by and the shots between each turn. */
	constexpr std::size_t SpreadSweep = 989, SpreadFromGround = 991, SpreadToGround = 992, SpreadFromAir = 993,
		SpreadToAir = 994, SpreadTurn = 995, SpreadTurns = 996;
	/** Her cast: the frames past its charge it holds, its glow's scale from and to, its flash's scale. */
	constexpr std::size_t CastHold = 1018, CastGlowFrom = 1019, CastGlowTo = 1020, CastFlashScale = 1021;
	/** The round shot's three bolts: their scales across and down, then their speeds. */
	constexpr std::size_t RoundScales[] = {1024, 1026, 1028}, RoundSpeeds[] = {1030, 1031, 1032};
	/** Burst rain: the sprinkler's angle down, the share of its speed it keeps, the spread of its rain, its frames
	 * between bolts. */
	constexpr std::size_t SprinklerDegrees = 1038, SprinklerKeep = 1039, SprinklerSpread = 1041,
		SprinklerInterval = 1042;
	/** How many of their leader's last places a spirit trails behind. */
	constexpr std::size_t SpiritLag = 1048;
	/** Earth roar's shockwaves: the step between them, how many each way, the first's delay and the delay between. */
	constexpr std::size_t ShockwaveStep = 1051, ShockwaveCount = 1052, ShockwaveDelay = 1055,
		ShockwaveInterval = 1056;
	/** The bounce shot's bounces. */
	constexpr std::size_t BounceShotBounces = 1058;
	/** A pod's place from hers, across and down, and the second's further; the pixie's mortar's angle and its
	 * second's. */
	constexpr std::size_t PodAcross = 1061, PodDown = 1062, PodStepAcross = 1063, PodStepDown = 1064,
		PixieDegrees = 1067, PixieStep = 1068;
	/** The frames the slip slide and the lunarside shot gather before they set off. */
	constexpr std::size_t SlipSlideGather = 1070, LunarsideGather = 1071;
	/** The lunarside shot: its leap across and up, its gravity, the degrees its aim turns a frame, its frames
	 * between bolts. */
	constexpr std::size_t LunarsideAcross = 1072, LunarsideUp = 1073, LunarsideGravity = 1074,
		LunarsideTurn = 1075, LunarsideInterval = 1076;
	/** The slip slide: its speed, its drag, its frames between bolts, its frames. */
	constexpr std::size_t SlipSlideSpeed = 1077, SlipSlideDrag = 1078, SlipSlideInterval = 1079,
		SlipSlideFrames = 1080;
	/** The flash shot's frames before it bursts, and its burst's scale. */
	constexpr std::size_t FlashShotFrames = 1087, FlashShotScale = 1088;
}
