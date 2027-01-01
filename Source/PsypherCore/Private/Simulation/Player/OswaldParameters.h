#pragma once

#include <cstddef>

/** The Refined parameters Oswald's class reads (OSWALD.*), by their index in the game's table. A `B` name is the
 * berserk's own value, read in place of the other while he is in it. */
namespace Psypher::OswaldParameter
{
	/** The berserk's call: R1 held longer than cross rather than its own input; the frames it gathers for. */
	constexpr std::size_t BerserkInputR1 = 1089, BerserkChargeTime = 1141;
	/** The berserk's power: gained by a strike, by damage taken (its share of his most), by a guard; lost a second. */
	constexpr std::size_t PowerPerStrike = 1142, PowerPerDamage = 1143, PowerPerGuard = 1144, PowerDrain = 1146;

	/** The up attack: the frames before it may dive; its first rise and the fall's gravity; the kick's rise on the
	 * ground and in the air, its gravities rising and falling. */
	constexpr std::size_t UpperDiveWait = 1154, UpperRise = 1155, UpperFallGravity = 1156, KickRise = 1157,
		KickRiseAir = 1158, KickRiseGravity = 1159, KickFallGravity = 1160;
	constexpr std::size_t BUpperRise = 1161, BUpperFallGravity = 1162, BKickRise = 1163, BKickRiseAir = 1164,
		BKickFallGravity = 1166;

	/** His movement, and the berserk's. */
	constexpr std::size_t MoveAcceleration = 1167, MoveTopSpeed = 1168, JumpCarry = 1170, JumpLift = 1171,
		JumpLiftAir = 1172, JumpRiseGravity = 1173, JumpFallGravity = 1174, SlideLaunch = 1175, SlideFriction = 1176;
	constexpr std::size_t BJumpCarry = 1177, BJumpLift = 1178, BJumpLiftAir = 1179, BJumpRiseGravity = 1180,
		BJumpFallGravity = 1181, BMoveAcceleration = 1182, BMoveTopSpeed = 1183, BSlideLaunch = 1184,
		BSlideFriction = 1185;

	/** The berserk's side attack (a dash): its step back across and up, its gravity and slowing as it begins; its
	 * speed, its speed once it strikes, its keeping a frame, its slowing as it ends unstruck and struck; its angle, its
	 * frames, its gravity; its end's rise, gravity and drift. */
	constexpr std::size_t BDashBackX = 1203, BDashBackY = 1204, BDashBeginGravity = 1205, BDashBeginSlowing = 1206,
		BDashSpeed = 1208, BDashStruckLimit = 1209, BDashKeep = 1210, BDashEndKeep = 1211, BDashEndKeepStruck = 1212,
		BDashAngle = 1213, BDashTime = 1214, BDashGravity = 1215, BDashEndRise = 1217, BDashEndGravity = 1218,
		BDashEndDrift = 1219;

	/** The ground combo: each hit's launch and slowing (the fourth's two launches and rises), and the slowing once
	 * slow; the berserk's the same. */
	constexpr std::size_t ComboSpeed1 = 1230, ComboSlowing1 = 1231, ComboSpeed2 = 1232, ComboSlowing2 = 1233,
		ComboSpeed3 = 1234, ComboSlowing3 = 1235, ComboSpeed41 = 1236, ComboSpeed42 = 1237, ComboSlowing4 = 1238,
		ComboSlowBelow = 1239, ComboSlowSlowing = 1240, ComboRise41 = 1241, ComboRise42 = 1242;
	constexpr std::size_t BComboSpeed1 = 1243, BComboSlowing1 = 1244, BComboFirstSlowBelow = 1245,
		BComboFirstSlowSlowing = 1246, BComboSpeed2 = 1247, BComboSlowing2 = 1248, BComboSpeed3 = 1249,
		BComboSlowing3 = 1250, BComboSpeed4 = 1251, BComboSlowing4 = 1252, BComboSlowBelow = 1253,
		BComboSlowSlowing = 1254;
	/** The air combo: its launch; its gravities rising and falling; riding a struck body (its gravity, the share of his
	 * speed kept rising and falling); the berserk's the same. */
	constexpr std::size_t AirComboSpeed = 1255, AirComboRiseGravity = 1257, AirComboFallGravity = 1258,
		AirComboRideGravity = 1259, AirComboRideRising = 1260, AirComboRideFalling = 1261;
	constexpr std::size_t BAirComboSpeed = 1262, BAirComboRiseGravity = 1264, BAirComboFallGravity = 1265,
		BAirComboRideGravity = 1266, BAirComboRideRising = 1267, BAirComboRideFalling = 1268;

	/** The charged slash: its slash's lunge, slowing and the frame its attack changes; the thrust's lunge, its slowing,
	 * its frames; the slowing once it seized a body, and once it missed; the throw (and the throw a command cuts it
	 * short with); the berserk's power each draw adds (a share of its most); the draw's frames, the frames between its
	 * shots (and while square is mashed), and the frames it looses them for. */
	constexpr std::size_t SlashLunge = 1269, SlashSlowing = 1270, SlashSwitch = 1271, ThrustLunge = 1272,
		ThrustSlowing = 1273, ThrustTime = 1274, SeizedSlowing = 1275, MissedSlowing = 1276, ThrowX = 1277,
		ThrowY = 1278, CutThrowX = 1279, CutThrowY = 1280, DrawPower = 1281, DrawTime = 1282, DrawInterval = 1283,
		DrawIntervalMashed = 1284, DrawShotTime = 1285;
	/** The berserk's: its slash's lunge, slowing and switch; its dash's starting speed and slowing, its speed held, its
	 * frames, its slowing as it ends, the most it turns toward the stick. */
	constexpr std::size_t BSlashLunge = 1286, BSlashSlowing = 1287, BSlashSwitch = 1288, BDashStart = 1289,
		BDashStartSlowing = 1290, BDashHeld = 1291, BChargeDashTime = 1292, BChargeEndKeep = 1293, BChargeTurn = 1294;

	/** The side attack's knife: the frames before he flies to it once it struck, before the side attack may follow it,
	 * before a command may cut it, the frames he waits with square held; his step back; his flight's speed. */
	constexpr std::size_t KnifeWait = 1345, KnifeFollowWait = 1346, KnifeCutWait = 1347, KnifeSpinWait = 1348,
		KnifeBack = 1349, KnifeFlight = 1350;
	/** The warp: its speeds across and down, its frames. */
	constexpr std::size_t WarpAcross = 1354, WarpDown = 1355, WarpTime = 1356;
	/** The combo's fourth hit changes its attack after these frames, on the ground and in the air, and for a critical. */
	constexpr std::size_t FourthSwitch = 1357, FourthSwitchAir = 1358, FourthSwitchCritical = 1359,
		FourthSwitchAirCritical = 1360;
	/** The charge's first and second levels' frames. */
	constexpr std::size_t ChargeFirstTime = 1361, ChargeSecondTime = 1362;
	/** The second warp (a skill's): the most it turns a frame, its top and least speeds, its gain and loss, its frames. */
	constexpr std::size_t Warp2Turn = 1363, Warp2Top = 1364, Warp2Least = 1365, Warp2Gain = 1366, Warp2Loss = 1367,
		Warp2Time = 1368;

	/** The vertical dive: its gathering's frames (the berserk's), the share of its dive it first falls back by, its
	 * leap's rise and gravity, its dive across and down. */
	constexpr std::size_t DiveCharge = 1326, BDiveCharge = 1327, DiveBack = 1328, DiveLeap = 1329,
		DiveLeapGravity = 1330, DiveAcross = 1331, DiveDown = 1332;
	/** The phantom stance: the frames before it may strike, the frames it waits, its after-images. */
	constexpr std::size_t PhantomInvoke = 1130, PhantomWait = 1131, PhantomImages = 1132;
	/** The rising slash: its leap across and up, the share of its speed it keeps rising. */
	constexpr std::size_t FatalAcross = 1323, FatalUp = 1324, FatalKeep = 1325;
	/** The evil rush: its gathering's frames, its run's frames and speed (and the berserk's); its pace from its start to
	 * its most and the frames it takes; its second gathering's frames; a strike's jolt across (its size, its keeping,
	 * its frames) and its stop from start to most; its finishing lunge and the share of it lost a frame. */
	constexpr std::size_t RushCharge = 1305, BRushCharge = 1306, RushTime = 1307, BRushTime = 1308,
		RushSpeed = 1309, BRushSpeed = 1310, RushPaceStart = 1311, RushPaceMost = 1312, RushPaceTime = 1313,
		RushCharge2 = 1314, BRushCharge2 = 1315, RushJolt = 1316, RushJoltKeep = 1317, RushJoltTime = 1318,
		RushStopStart = 1319, RushStopMost = 1320, RushFinish = 1321, RushFinishLoss = 1322;
	/** The grip: its gathering's frames; its lunge's speed when the skill gives none and its frames (the berserk's
	 * each); the throw across and up; the second lunge; its slowing as it slams (the berserk's). */
	constexpr std::size_t GripCharge = 1105, GripLunge = 1106, BGripLunge = 1107, GripLunge2 = 1108, GripTime = 1109,
		BGripTime = 1110, GripThrowX = 1111, GripThrowY = 1112, GripSlowing = 1114, BGripSlowing = 1115;
	/** The rising void: its gathering's frames, its pillars' first frame, the frames it stays, the frames its pillars
	 * stay; their pull's area across and down and its power (each the berserk's after). */
	constexpr std::size_t VoidCharge = 1116, BVoidCharge = 1117, VoidShot = 1118, BVoidShot = 1119, VoidStay = 1120,
		BVoidStay = 1121, VoidShotStay = 1122, BVoidShotStay = 1123, VoidAreaX = 1124, VoidAreaY = 1125,
		BVoidAreaX = 1126, BVoidAreaY = 1127, VoidPower = 1128, BVoidPower = 1129;
	/** The gouache bane: its fires' count, how far apart, the frames between them; a fire's frames, and the frames
	 * before its flames. The shade reads the bane's frames between children for its own. */
	constexpr std::size_t BaneCount = 1090, BaneApart = 1091, BaneInterval = 1092, ShadeChildInterval = 1093,
		BaneFrames = 1095, FlameBegin = 1096;
	/** The bound grief: the frames between its bounds. */
	constexpr std::size_t GriefInterval = 1103;
	/** The eclipse: its shot's angle, frames and gravity; the share of his most hit points its burst gives back, and
	 * the berserk's power it gives. */
	constexpr std::size_t EclipseAngle = 1136, EclipseFrames = 1137, EclipseGravity = 1138, EclipseHeal = 1139,
		PowerPerEclipse = 1145;
	/** The pulser shade: its children's count (the berserk's after), the frames apart their trail is taken, the frames
	 * a last one flies (the berserk's after), the frames a child goes before the one ahead of it; its circle's turn a
	 * frame (degrees), its first radius and its growth a frame. */
	constexpr std::size_t PulserChildren = 1336, BPulserChildren = 1337, PulserChildInterval = 1338,
		PulserTimer = 1339, BPulserTimer = 1340, PulserChildDelete = 1341, PulserTurn = 1342, PulserRadius = 1343,
		PulserGrowth = 1344;
}
