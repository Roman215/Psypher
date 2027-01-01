#pragma once

#include "Simulation/StageCameraSequence.h"

#include <functional>

namespace Psypher
{
	struct FRefinedParameters;

	struct FPlayerCameraStyle
	{
		struct FMovement { float Front, Time, Acceleration, Deceleration; };
		float StartDistance;
		FMovement Melee, Ranged;
		float EnemyRange;

		static PSYPHERCORE_API FPlayerCameraStyle FromParameters(const FRefinedParameters& Parameters);
	};

	struct FPlayerCameraEnemy
	{
		std::array<float, 2> Position{}, Anchor{};
		int32 ObjectType = 0, ZoomClass = 0;
		/** Results of the object's inclusion and exclusion predicates. */
		bool Eligible = false, Excluded = false;
		bool Priority = false, ForceBaseZoom = false;
	};

	struct FPlayerCameraMotion
	{
		std::array<float, 2> Position{}, Velocity{}, Facing{1, 1};
		float PreviousX = 0;
		int32 Character = 0, Action = 0;
		bool Grounded = false, BlockLeft = false, BlockRight = false;
		bool UseMeleeLead = false, StartLead = false, SkipTracking = false;
	};

	struct FPlayerCameraOptions
	{
		bool DisableLead = false;
		uint8 ZoomSetting = 0;
	};

	using FCameraFloorHeight = std::function<float(float X, float Y)>;

	struct FPlayerCameraFrame
	{
		FPlayerCameraMotion Motion;
		/** Objects from the player's range query in their original order. */
		std::span<const FPlayerCameraEnemy> Enemies;
		FCameraFloorHeight FloorHeight;
		FPlayerCameraOptions Options;
	};

	enum class EPlayerCameraFraming : int32 { Initial = -1, Facing, Enemies };
	enum class EPlayerCameraSide : int32 { Left, Centre, Right };

	/** State carried by one Refined player. Positions and offsets are in stage units. */
	struct FPlayerCameraTracking
	{
		EPlayerCameraFraming Framing = EPlayerCameraFraming::Initial;
		EPlayerCameraSide Side = EPlayerCameraSide::Left;
		struct FCounts { uint32 FarLeft, FarRight, NearLeft, NearRight; } Counts{};
		bool NearbyEnemy = false;
		FStageCameraPose Pose{0,0,1};
		std::array<float, 2> Target{}, Lead{}, PreviousFacing{}, Offset{};
		float TargetLeadX = 0, StartLeadX = 0, LeadTime = 0, LeadSpeed = 1;
		int32 LandingDelay = 0, LandingTicks = 0;
		float LandingFraction = 0;
		bool WasGrounded = false, SnapHorizontal = false, StartLead = false;
		float TargetZoom = 1, ZoomVelocity = 0;
		std::array<float, 2> Point{};
		float PointWeight = 0, PointWeightStart = 0, PointWeightEnd = 0;
		int32 PointTime = 0, PointDuration = 0;

		PSYPHERCORE_API void Reset(const FStageCameraPlayer& Player);
		PSYPHERCORE_API void Advance(const FStageCameraLayout& Stage, const FStageCameraSequence& Camera,
			const FPlayerCameraMotion& Motion, std::span<const FPlayerCameraEnemy> Enemies,
			const FCameraFloorHeight& FloorHeight, const FPlayerCameraStyle& Style, FPlayerCameraOptions Options);
	};
}
