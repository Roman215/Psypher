#pragma once

#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Games/GameId.h"

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace Psypher
{
	/**
	 * The kind of an item of the stage editor's trees: a round's (.orb), a stage's (.osb) or its enemies' (.oeb). A
	 * file's root is one of the three trees; the other kinds lie below it. The numbers are the files'.
	 */
	enum class EItemKind : uint8
	{
		RoundTree = 1,
		StageTree = 2,
		EnemyTree = 4,
		Stage = 5,
		Lane = 6,
		Layer = 7,
		Floor = 8,
		Sprite = 9,
		CameraEvent = 10,
		Portal = 11,
		CameraLimit = 12,
		MirrorFloor = 13,
		AI = 14,
		StageCharacter = 15,
		Text = 16,
		EnemyStage = 17,
		Scroll = 18,
		Character = 19,
		Round = 20,
		MapStage = 21,
		MapPortal = 22,
	};

	/** A colour as the game holds it, whichever console's file it came from. */
	struct FItemColour
	{
		uint8 Red = 0;
		uint8 Green = 0;
		uint8 Blue = 0;
		uint8 Alpha = 0;

		bool operator==(const FItemColour&) const = default;
	};

	/**
	 * A field's text, read from a fixed width (a name 16 bytes, a longer text 64), ending at its first zero byte;
	 * Shift-JIS where it is not plain ASCII. ItemLabelWidth and ItemTextWidth are the two widths.
	 */
	inline constexpr std::size_t ItemLabelWidth = 16;
	inline constexpr std::size_t ItemTextWidth = 64;

	/**
	 * A list whose count precedes it in the file, as a TCount's type, with the room the game's object has for it (0:
	 * the game allocates the list by its count).
	 */
	template <typename TCountType, std::size_t TCapacity>
	struct TItemCount
	{
		using Type = TCountType;
		static constexpr std::size_t Capacity = TCapacity;
	};

	// Each kind's fields follow, in the file's order: VisitFields hands each to a visitor in that order (a text with
	// its width, a counted list with its TItemCount). The names are the game's own.

	/** The radar (the stage's mini-map), as the stage tree keeps it. */
	struct FStageTreeFields
	{
		/** One radar picture's size in pixels, the pictures across the stage, and the world width one picture spans
		 * (five units a pixel). */
		uint32 RadarWidth = 0;
		uint32 RadarHeight = 0;
		uint32 RadarPictures = 0;
		float RadarWorldWidth = 0.0f;
		/** The stage's size in the radar's pixels. */
		uint32 RadarStageWidth = 0;
		uint32 RadarStageHeight = 0;
		/** Four values, (-100, -100, 100, x) or (0, -100, 0, x). */
		std::array<float, 4> RadarBounds{};

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(RadarWidth);
			Visit(RadarHeight);
			Visit(RadarPictures);
			Visit(RadarWorldWidth);
			Visit(RadarStageWidth);
			Visit(RadarStageHeight);
			Visit(RadarBounds);
		}

		bool operator==(const FStageTreeFields&) const = default;
	};

	/** A shadow's shape, as a stage's default and a floor's two ends give it. */
	struct FItemShadow
	{
		float H0 = 0.0f;
		float H1 = 0.0f;
		uint8 A0 = 0;
		uint8 A1 = 0;
		uint8 A2 = 0;
		float Angle = 0.0f;
		float Scale = 0.0f;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(H0);
			Visit(H1);
			Visit(A0);
			Visit(A1);
			Visit(A2);
			Visit(Angle);
			Visit(Scale);
		}

		bool operator==(const FItemShadow&) const = default;
	};

	/** The stage: the camera's limits and zoom, its loops, its default shadow, its radar picture. */
	struct FStageFields
	{
		std::array<float, 2> CamLimitMin{};
		std::array<float, 2> CamLimitMax{};
		uint8 MasterLoopTimes = 0;
		float MinCameraZoom = 0.0f;
		bool SmokeOff = false;
		bool PoisonDamage = false;
		bool CameraWallOff = false;
		float ShadowCut = 0.0f;
		uint16 ShadowFlag = 0;
		uint8 ShadowType = 0;
		FItemShadow Shadow;
		float MaxCameraZoom = 0.0f;
		/** The radar picture's resource. */
		uint16 RadarFtxResID = 0;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(CamLimitMin);
			Visit(CamLimitMax);
			Visit(MasterLoopTimes);
			Visit(MinCameraZoom);
			Visit(SmokeOff);
			Visit(PoisonDamage);
			Visit(CameraWallOff);
			Visit(ShadowCut);
			Visit(ShadowFlag);
			Visit(ShadowType);
			Visit(Shadow);
			Visit(MaxCameraZoom);
			Visit(RadarFtxResID);
		}

		bool operator==(const FStageFields&) const = default;
	};

	/** A lane: a plane of the stage scrolled by its factors, looping, which may hold the characters or water. */
	struct FLaneFields
	{
		float ScrollX = 0.0f;
		float ScrollY = 0.0f;
		float LoopX = 0.0f;
		bool CharaLane = false;
		bool WaterLane = false;
		bool LoopLane = false;
		bool SyncCharaLane = false;
		bool SyncMasterLoop = false;
		bool InvGameZoom = false;
		bool LoopRightToLeft = false;
		bool AttachSpotTarget = false;
		bool AttachPlayer = false;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(ScrollX);
			Visit(ScrollY);
			Visit(LoopX);
			Visit(CharaLane);
			Visit(WaterLane);
			Visit(LoopLane);
			Visit(SyncCharaLane);
			Visit(SyncMasterLoop);
			Visit(InvGameZoom);
			Visit(LoopRightToLeft);
			Visit(AttachSpotTarget);
			Visit(AttachPlayer);
		}

		bool operator==(const FLaneFields&) const = default;
	};

	/** A layer: a group of a lane's items, with a state and a camera event's layer. */
	struct FLayerFields
	{
		int16 OrgStateNo = 0;
		std::string CeLayerLabel;
		bool MemoryOff = false;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(OrgStateNo);
			Visit(CeLayerLabel, ItemLabelWidth);
			Visit(MemoryOff);
		}

		bool operator==(const FLayerFields&) const = default;
	};

	/** A floor: a segment the characters stand on, its links and cliffs at each end, its material and shadows. */
	struct FFloorFields
	{
		std::array<float, 2> Point0{};
		std::array<float, 2> Point1{};
		/** Bits: ride-through, wall, poison, a fall to a portal, hidden from the radar. */
		uint32 Flags = 0;
		float LinkXL = 0.0f;
		float LinkXR = 0.0f;
		float CliffXL = 0.0f;
		float CliffXR = 0.0f;
		int32 Material = 0;
		uint8 ShadowGroup = 0;
		bool ShadowFade = false;
		uint16 ShadowFlagL = 0;
		uint8 ShadowType = 0;
		FItemShadow ShadowL;
		uint16 ShadowFlagR = 0;
		FItemShadow ShadowR;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(Point0);
			Visit(Point1);
			Visit(Flags);
			Visit(LinkXL);
			Visit(LinkXR);
			Visit(CliffXL);
			Visit(CliffXR);
			Visit(Material);
			Visit(ShadowGroup);
			Visit(ShadowFade);
			Visit(ShadowFlagL);
			Visit(ShadowType);
			Visit(ShadowL);
			Visit(ShadowFlagR);
			Visit(ShadowR);
		}

		bool operator==(const FFloorFields&) const = default;
	};

	/** A sprite placed in the stage: its animation file and picture (resources), pose, colours and animation. */
	struct FItemSprite
	{
		std::array<float, 2> Scale{};
		std::array<float, 2> Pos{};
		std::array<float, 2> Skew{};
		uint16 MbsResID = 0;
		uint16 FtxResID = 0;
		float RotZ = 0.0f;
		FItemColour Color;
		FItemColour Fog;
		bool ReverseX = false;
		bool ReverseY = false;
		int32 Anime = 0;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(Scale);
			Visit(Pos);
			Visit(Skew);
			Visit(MbsResID);
			Visit(FtxResID);
			Visit(RotZ);
			Visit(Color);
			Visit(Fog);
			Visit(ReverseX);
			Visit(ReverseY);
			Visit(Anime);
		}

		bool operator==(const FItemSprite&) const = default;
	};

	/** A sprite of the scenery: its animation's wait, its scroll, its light, its collisions. */
	struct FSpriteFields
	{
		FItemSprite Sprite;
		uint16 AnimeWait = 0;
		int32 SyncStageScrollVal = 0;
		FItemColour LightColor;
		bool ColCheck = false;
		bool ColFloor = false;
		bool ColRideFloor = false;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(Sprite);
			Visit(AnimeWait);
			Visit(SyncStageScrollVal);
			Visit(LightColor);
			Visit(ColCheck);
			Visit(ColFloor);
			Visit(ColRideFloor);
		}

		bool operator==(const FSpriteFields&) const = default;
	};

	/** A corner of a camera event's area: its place, the colour and fog it gives, its animation's rate. */
	struct FCameraEventCorner
	{
		std::array<float, 2> Point{};
		FItemColour Color;
		FItemColour FogColor;
		float AnimeRate = 0.0f;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(Point);
			Visit(Color);
			Visit(FogColor);
			Visit(AnimeRate);
		}

		bool operator==(const FCameraEventCorner&) const = default;
	};

	/** A camera event: an area of four corners that colours and fogs what the camera sees within it. */
	struct FCameraEventFields
	{
		std::array<FCameraEventCorner, 4> Corners{};
		bool LaneCoord = false;
		bool ApplyToChara = false;
		bool IgnoreX = false;
		bool IgnoreY = false;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(Corners);
			Visit(LaneCoord);
			Visit(ApplyToChara);
			Visit(IgnoreX);
			Visit(IgnoreY);
		}

		bool operator==(const FCameraEventFields&) const = default;
	};

	/** A portal of the stage: where it stands, where it is checked, its kind. */
	struct FPortalFields
	{
		std::array<float, 2> Pos{};
		std::array<float, 2> CheckPos{};
		float Param0 = 0.0f;
		int32 PortalType = 0;
		bool PortalHide = false;
		bool DispWarpEffect = false;
		int16 DisableMsgID = 0;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(Pos);
			Visit(CheckPos);
			Visit(Param0);
			Visit(PortalType);
			Visit(PortalHide);
			Visit(DispWarpEffect);
			Visit(DisableMsgID);
		}

		bool operator==(const FPortalFields&) const = default;
	};

	/** A camera limit: a segment the camera keeps to. */
	struct FCameraLimitFields
	{
		std::array<float, 2> Point0{};
		std::array<float, 2> Point1{};

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(Point0);
			Visit(Point1);
		}

		bool operator==(const FCameraLimitFields&) const = default;
	};

	/** A mirror floor: a reflecting segment (water, ice), its wobble, colours and drawing. */
	struct FMirrorFloorFields
	{
		std::array<float, 2> Point0{};
		std::array<float, 2> Point1{};
		/** The reflection's wobble. */
		float Yuragi = 0.0f;
		FItemColour Color;
		FItemColour FogColor;
		float MirrorScaleY = 0.0f;
		int32 EffectType = 0;
		bool MainScissorOff = false;
		bool MirrorScissorOff = false;
		bool UseLandHeight = false;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(Point0);
			Visit(Point1);
			Visit(Yuragi);
			Visit(Color);
			Visit(FogColor);
			Visit(MirrorScaleY);
			Visit(EffectType);
			Visit(MainScissorOff);
			Visit(MirrorScissorOff);
			Visit(UseLandHeight);
		}

		bool operator==(const FMirrorFloorFields&) const = default;
	};

	/** A rule of the stage: a trigger (of an item by its label) and the action it takes (on an item by its label). */
	struct FAIFields
	{
		std::string TriggerLabel;
		int32 Trigger = 0;
		std::string TriggerParamStr0;
		int32 TriggerParam0 = 0;
		int32 TriggerParam1 = 0;
		uint8 AndOr = 0;
		std::string ActionLabel;
		std::string ActionParamStr0;
		int32 Action = 0;
		int32 ActionParam0 = 0;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(TriggerLabel, ItemLabelWidth);
			Visit(Trigger);
			Visit(TriggerParamStr0, ItemTextWidth);
			Visit(TriggerParam0);
			Visit(TriggerParam1);
			Visit(AndOr);
			Visit(ActionLabel, ItemLabelWidth);
			Visit(ActionParamStr0, ItemTextWidth);
			Visit(Action);
			Visit(ActionParam0);
		}

		bool operator==(const FAIFields&) const = default;
	};

	/** A character placed with the stage itself (a breakable object): its sprite, its animations, what it drops. */
	struct FStageCharacterFields
	{
		FItemSprite Sprite;
		/** Nine animation numbers (-1 none), the first the sprite's own in every file. */
		std::array<int32, 9> Animes{};
		uint32 Flags = 0;
		uint8 CharaParam = 0;
		uint8 DamagedType = 0;
		uint8 AtkSkill = 0;
		std::string DropLabel;
		int16 MsgID = 0;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(Sprite);
			Visit(Animes);
			Visit(Flags);
			Visit(CharaParam);
			Visit(DamagedType);
			Visit(AtkSkill);
			Visit(DropLabel, ItemLabelWidth);
			Visit(MsgID);
		}

		bool operator==(const FStageCharacterFields&) const = default;
	};

	/** A text of the stage: a message at a place. The file holds the place twice; the second is the one kept. */
	struct FTextFields
	{
		std::array<float, 2> Pos{};
		int16 MsgID = 0;
		bool IgnoreDist = false;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(Pos);
			Visit(MsgID);
			Visit(Pos);
			Visit(IgnoreDist);
		}

		bool operator==(const FTextFields&) const = default;
	};

	/** A scroll of the enemies' arrangement: a wave, started when its trigger is met, of the characters below it. */
	struct FScrollFields
	{
		/** Bits: by the enemies' count, by a crossing of TriggerPos's x, by a character's death, portals not locked,
		 * locked from the start. */
		uint32 Flags = 0;
		std::array<float, 2> TriggerPos{};
		uint8 TriggerEnemyNum = 0;
		std::string TriggerCharaDieLabel;
		uint16 Delay = 0;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(Flags);
			Visit(TriggerPos);
			Visit(TriggerEnemyNum);
			Visit(TriggerCharaDieLabel, ItemLabelWidth);
			Visit(Delay);
		}

		bool operator==(const FScrollFields&) const = default;
	};

	/** A character of a wave: an enemy or a person, how and where it appears, what it drops, what it says or sells. */
	struct FCharacterFields
	{
		uint8 AppearSide = 0;
		int32 ObjType = 0;
		int32 VariType = 0;
		uint8 AppearAct = 0;
		uint8 CreateNum = 0;
		std::array<float, 2> AbsPos{};
		bool AbsPosUse = false;
		bool WaitPlayer = false;
		bool MiddleBoss = false;
		bool RoundClearBoss = false;
		bool StageChara = false;
		bool LoopParam = false;
		bool UseInterval = false;
		uint16 AppearWaitTime = 0;
		uint16 AppearInterval = 0;
		float AppearCamR = 0.0f;
		int8 LevelOffset = 0;
		std::string StageCharaLabel;
		int16 DropTableIndex = 0;
		int16 DropItemID = 0;
		uint16 DropItemGrade = 0;
		uint16 SaveFlagIndex = 0;
		int32 OffsetZ = 0;
		int32 NpcReact = 0;
		/** The character's scene (a resource). */
		uint16 OdbResID = 0;
		float NpcWalkRange = 0.0f;
		uint16 NpcShopIndex = 0;
		std::string NpcLabel;
		bool Npc = false;
		uint16 CharaIndex = 0;
		std::string ParamStr;
		int32 Param0 = 0;
		int32 Param1 = 0;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(AppearSide);
			Visit(ObjType);
			Visit(VariType);
			Visit(AppearAct);
			Visit(CreateNum);
			Visit(AbsPos);
			Visit(AbsPosUse);
			Visit(WaitPlayer);
			Visit(MiddleBoss);
			Visit(RoundClearBoss);
			Visit(StageChara);
			Visit(LoopParam);
			Visit(UseInterval);
			Visit(AppearWaitTime);
			Visit(AppearInterval);
			Visit(AppearCamR);
			Visit(LevelOffset);
			Visit(StageCharaLabel, ItemLabelWidth);
			Visit(DropTableIndex);
			Visit(DropItemID);
			Visit(DropItemGrade);
			Visit(SaveFlagIndex);
			Visit(OffsetZ);
			Visit(NpcReact);
			Visit(OdbResID);
			Visit(NpcWalkRange);
			Visit(NpcShopIndex);
			Visit(NpcLabel, ItemLabelWidth);
			Visit(Npc);
			Visit(CharaIndex);
			Visit(ParamStr, ItemLabelWidth);
			Visit(Param0);
			Visit(Param1);
		}

		bool operator==(const FCharacterFields&) const = default;
	};

	/** A check point of the round's map: two numbers. */
	/** A check point of the round: its map stage, by its place among the round's, and its door among the stage's. */
	struct FRoundCheckPoint
	{
		int32 Stage = 0;
		int32 Portal = 0;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(Stage);
			Visit(Portal);
		}

		bool operator==(const FRoundCheckPoint&) const = default;
	};

	/** The round: its map's picture and its lists of targets and check points. */
	struct FRoundFields
	{
		uint16 OedResID = 0;
		uint16 TexIndex = 0;
		std::vector<int32> AiTargets;
		std::vector<FRoundCheckPoint> CheckPoints;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(OedResID);
			Visit(TexIndex);
			Visit(AiTargets, TItemCount<uint16, 8>{});
			Visit(CheckPoints, TItemCount<uint16, 16>{});
		}

		bool operator==(const FRoundFields&) const = default;
	};

	/** A treasure slot of a map stage: its rank, item, count and grade. */
	struct FMapStageTreasure
	{
		int32 TrRank = 0;
		int32 TrItemID = 0;
		uint16 TrItemNum = 0;
		uint16 TrItemGrade = 0;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(TrRank);
			Visit(TrItemID);
			Visit(TrItemNum);
			Visit(TrItemGrade);
		}

		bool operator==(const FMapStageTreasure&) const = default;
	};

	/** A state of a map stage, by its label: the save flag that keeps it, and the key (an item and a count) a portal
	 * of the same key label asks. */
	struct FMapStageState
	{
		std::string StateFlagLabel;
		uint16 StateFlagIndex = 0;
		int32 KeyItem = 0;
		uint16 KeyCount = 0;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(StateFlagLabel, ItemLabelWidth);
			Visit(StateFlagIndex);
			Visit(KeyItem);
			Visit(KeyCount);
		}

		bool operator==(const FMapStageState&) const = default;
	};

	/**
	 * A stage of the round's map: its box, its kind and difficulty, its files (the stage, its enemies, its scenes'
	 * sheet: resources), its treasures, its states, and every resource it loads.
	 */
	struct FMapStageFields
	{
		std::array<float, 2> StageBoxMin{};
		std::array<float, 2> StageBoxMax{};
		bool LoopStage = false;
		std::vector<uint16> OedDrops;
		bool PortalLock = false;
		bool RoundStart = false;
		bool HomePoint = false;
		bool DarkStage = false;
		bool SmokeOff = false;
		bool Hidden = false;
		bool FirstRoundStart = false;
		int32 StageType = 0;
		/** Its place on the round's map. */
		std::array<float, 2> Pos{};
		/** The editor's source files (named, never loaded) and the files the stage loads, as resources (65535 none). */
		uint16 OsdResID = 0;
		uint16 OedResID = 0;
		uint16 OsbResID = 0;
		uint16 OebResID = 0;
		uint16 DramaFmsResID = 0;
		int32 Difficulty = 0;
		int32 StageBattle = 0;
		float Rotate = 0.0f;
		float RotateTreasure = 0.0f;
		int16 LevelOffset = 0;
		uint16 PlayerVariType = 0;
		uint16 StageDispFlag = 0;
		uint8 MandraIndex = 0;
		uint8 TutorialIndex = 0;
		std::array<FMapStageTreasure, 6> Treasures{};
		std::string DramaText;
		std::vector<FMapStageState> StateFlags;
		std::vector<uint16> Resources;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(StageBoxMin);
			Visit(StageBoxMax);
			Visit(LoopStage);
			Visit(OedDrops, TItemCount<uint8, 6>{});
			Visit(PortalLock);
			Visit(RoundStart);
			Visit(HomePoint);
			Visit(DarkStage);
			Visit(SmokeOff);
			Visit(Hidden);
			Visit(FirstRoundStart);
			Visit(StageType);
			Visit(Pos);
			Visit(OsdResID);
			Visit(OedResID);
			Visit(OsbResID);
			Visit(OebResID);
			Visit(DramaFmsResID);
			Visit(Difficulty);
			Visit(StageBattle);
			Visit(Rotate);
			Visit(RotateTreasure);
			Visit(LevelOffset);
			Visit(PlayerVariType);
			Visit(StageDispFlag);
			Visit(MandraIndex);
			Visit(TutorialIndex);
			Visit(Treasures);
			Visit(DramaText, ItemTextWidth);
			Visit(StateFlags, TItemCount<uint16, 0>{});
			Visit(Resources, TItemCount<uint16, 0>{});
		}

		bool operator==(const FMapStageFields&) const = default;
	};

	/** A portal of the round's map: where it leads (a map stage's portal, by their labels), its key, its lines on the
	 * map. */
	struct FMapPortalFields
	{
		std::array<float, 2> WorldPos{};
		int16 PortalType = 0;
		std::string PortalLabel;
		std::string LinkMsLabel;
		std::string LinkPtLabel;
		int32 PortalDst = 0;
		bool StageStartPortal = false;
		bool AppearOnly = false;
		bool AppearLeftDir = false;
		/** The state of its map stage whose key opens it (none if empty). */
		std::string KeyLabel;
		std::vector<std::array<float, 2>> ConPts;
		uint16 CheckPointIndex = 0;

		template <typename TVisitor>
		void VisitFields(TVisitor&& Visit)
		{
			Visit(WorldPos);
			Visit(PortalType);
			Visit(PortalLabel, ItemLabelWidth);
			Visit(LinkMsLabel, ItemLabelWidth);
			Visit(LinkPtLabel, ItemLabelWidth);
			Visit(PortalDst);
			Visit(StageStartPortal);
			Visit(AppearOnly);
			Visit(AppearLeftDir);
			Visit(KeyLabel, ItemLabelWidth);
			Visit(ConPts, TItemCount<uint16, 4>{});
			Visit(CheckPointIndex);
		}

		bool operator==(const FMapPortalFields&) const = default;
	};

	/** An item's own fields, by its kind (none for the round's and enemies' trees and an enemy stage). */
	using FItemFields = std::variant<std::monostate, FStageTreeFields, FStageFields, FLaneFields, FLayerFields,
		FFloorFields, FSpriteFields, FCameraEventFields, FPortalFields, FCameraLimitFields, FMirrorFloorFields, FAIFields,
		FStageCharacterFields, FTextFields, FScrollFields, FCharacterFields, FRoundFields, FMapStageFields,
		FMapPortalFields>;

	/** An item of a tree: its kind, the editor's label and group every item has, its own fields, its children. */
	struct FItem
	{
		EItemKind Kind = EItemKind::RoundTree;
		std::string Label;
		int16 Group = 0;
		FItemFields Fields;
		std::vector<FItem> Children;

		bool operator==(const FItem&) const = default;
	};

	/** A tree: the paths of the files its items name by number (their ResIDs), and its root. */
	struct FItemTree
	{
		std::vector<std::string> Resources;
		FItem Root;

		std::string_view ResourcePath(uint16 Id) const
		{
			if (Id == 0xffff || Id >= Resources.size()) { return {}; }
			return Resources[Id];
		}

		bool operator==(const FItemTree&) const = default;
	};

	/**
	 * A round's, stage's or enemies' file (.orb, .osb, .oeb), in its console's byte order: a 16-byte header the game
	 * skips; the resources' table (a count, its size, offsets from its start, the paths); then the root and its
	 * descendants, each a header of its kind, its fields' size, its child count and a word, its fields, its children.
	 * Refused when an item's fields do not fill its size, a list outgrows the game's room for it, a text has no end, a
	 * kind is unknown or out of place, or the tree does not end the file.
	 */
	PSYPHERCORE_API TResult<FItemTree> ReadItemTree(std::span<const uint8> Bytes, EPlatform Platform);
}
