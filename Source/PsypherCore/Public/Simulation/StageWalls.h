#pragma once

#include "Simulation/StageFloors.h"

namespace Psypher
{
	using FStagePoint = std::array<float,2>;

	struct FStageWall
	{
		FStagePoint Start{}, End{}, Normal{}, Tangent{};
		FStagePoint Min{}, Max{};
		/** Low bits select side or ceiling. Bits 2/3 filter actors, 4/5 distinguish floor and camera
		 * boundaries, 7 marks a camera ceiling, and 8 permits pushing stationary actors. */
		uint32 Flags = 0;
		int32 SourceItem = 0;
	};

	struct FStageMotionProbe
	{
		FStagePoint From{}, To{};
		float Radius = 1;
		uint32 ExcludeWalls = 0;
		bool IgnoreCeilings = false;
		uint32 ExcludeFloors = ~0u;
		std::optional<FStageSupportPlane> Support;
	};

	struct FStageMotionContact
	{
		FStagePoint Position{};
		/** 1 and 2 are opposite wall normals, 4 is a ceiling, and 8 is a crossed floor. */
		uint32 Flags = 0;
	};

	class PSYPHERCORE_API FStageWallCollision
	{
	public:
		static constexpr size_t Capacity = 192;
		static TResult<FStageWallCollision> Build(const FStageCameraLayout& Layout, const FStageFields& Stage,
			std::span<const FStageFloorItem> Items, bool HorizontalWall);
		std::span<const FStageWall> Segments() const { return {Slots.data(), Count}; }
		void BeginMovingWalls() { Count = StaticCount; HasPushingBoxes = false; }
		bool ChecksStationaryMotion() const { return HasPushingBoxes; }
		std::optional<FStageMotionContact> Resolve(const FStageMotionProbe& Probe, const FStageFloorCollision* Floors = nullptr) const;
		/** Insert one edge into the live list. A loop copy can have a different collision class from the original. */
		bool AddMovingWall(FStagePoint Start, FStagePoint End, FStagePoint Normal, uint32 Flags);
		void EnableStationaryContacts() { HasPushingBoxes = true; }
	private:
		std::vector<FStageWall> Slots = std::vector<FStageWall>(Capacity);
		size_t Count = 0, StaticCount = 0;
		bool HasPushingBoxes = false;
	};
}
