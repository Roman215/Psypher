#pragma once

#include "Formats/ItemTree.h"

#include <optional>

namespace Psypher
{
	struct FStageCameraLayout;

	namespace StageFloorFlags
	{
		inline constexpr uint32 RideThrough = 1, Solid = 2, Moving = 4, OpenLeft = 8, OpenRight = 16;
		/** The floor item marks its left end, its right end (its bits 0x400 and 0x800). */
		inline constexpr uint32 MarkedLeft = 32, MarkedRight = 64;
		inline constexpr uint32 Boundary = 128, NoLinkDistances = 256;
	}

	struct FStageFloorItem
	{
		const FFloorFields& Fields;
		int16 View = -1;
		bool UnderLane = true;
		int32 ItemIndex = 0;
	};

	struct FLinkedStageFloor
	{
		FFloorFields Fields;
		std::size_t SourceIndex;
		std::optional<std::size_t> Previous, Next;
		/** View resolved by the active stage item. */
		int16 FloorView = -1;
		/** Measured before the endpoint linker snaps the floor to its neighbours. */
		std::array<float,2> Normal{};
		int32 ItemIndex = 0;
		uint32 Occupants = 0;
	};

	/** Active floor items in tree order. Links index the result, including its separate ride-through group. */
	PSYPHERCORE_API std::vector<FLinkedStageFloor> LinkStageFloors(std::span<const FStageFloorItem> Floors,
		bool Loop, std::optional<float> CharacterLaneWidth, float FloorPeriod);

	struct FMovingFloor
	{
		std::array<float, 2> Start, End;
		bool RideThrough, ExtendLeft, ExtendRight;
		int16 Owner;
		uint8 Box, Edge;
		int32 Material;
		std::array<float,2> Normal{0,-1};
		/** The upper edges of actor barrier boxes clear both the solid and ride-through bits. */
		bool Solid = true;
	};

	struct FStageFloorContact
	{
		std::array<float, 2> Position{100000, 100000};
		int32 Material = 11;
		float LeftDistance = 100000, RightDistance = 100000;
		uint8 ShadowGroup = 0, ShadowType = 0;
		int16 FloorView = -1;
		bool RideThrough = false;
		std::optional<std::size_t> LinkedFloor;
		int16 Owner = -1;
		uint8 Box = 0, Edge = 0;
		float EdgeFraction = 0;
		/** Keeps the supporting item identifiable when active floor links are rebuilt. */
		int32 ItemIndex = 0;
	};

	struct FStageFloorSegment
	{
		std::array<float, 2> Start{}, End{};
		std::array<float, 2> Normal{};
		float MinX = 0, MaxX = 0, MinY = 0, MaxY = 0;
		uint32 Flags = 0;
		int32 Material = 11;
		int16 FloorView = -1, Owner = -1;
		uint8 Box = 0, Edge = 0;
		std::optional<std::size_t> LinkedFloor;
	};

	struct FStageFloorProbe
	{
		/** Reject records having any of these collision flags before calling Accept. */
		uint32 ExcludeFlags = 0;
		float EdgeMargin = 0;
		bool (*Accept)(const FStageFloorSegment&, const void*) = nullptr;
		const void* Context = nullptr;
	};

	struct FStageSupportPlane
	{
		std::array<float,2> Start{}, Normal{};
	};

	class FStageFloorCollision
	{
	public:
		static constexpr std::size_t Capacity = 192;

		/** Takes ownership of the snapped floors. The same list supplies the stage shadows. */
		static PSYPHERCORE_API TResult<FStageFloorCollision> Build(const FStageCameraLayout& Layout,
			std::vector<FLinkedStageFloor> Floors);
		std::span<const FLinkedStageFloor> LinkedFloors() const { return Floors; }
		std::span<const FStageFloorSegment> Segments() const { return {Slots.data(), Count}; }

		void BeginMovingFloors() { Count = StaticCount; }
		PSYPHERCORE_API void ClearOccupancy();
		PSYPHERCORE_API void RecordOccupant(const FStageFloorContact& Contact);
		PSYPHERCORE_API bool IsOccupied(int32 ItemIndex) const;
		PSYPHERCORE_API void AddMovingFloor(const FMovingFloor& Floor);
		PSYPHERCORE_API std::optional<float> CrossedFloor(std::array<float,2> From, std::array<float,2> To, uint32 ExcludeFlags) const;
		/** The fixed floor under the actor can suppress side-wall contacts on its back side. */
		PSYPHERCORE_API std::optional<FStageSupportPlane> SupportPlane(const FStageFloorContact& Contact) const;
		/** The nearest accepted floor below the sample, or solid ground above it. A miss returns 100000. */
		PSYPHERCORE_API float HeightAt(float X, float Y, FStageFloorProbe Probe = {},
			FStageFloorContact* Contact = nullptr) const;
		/**
		 * The place on a floor nearest a point: on the floor under it (the boundary extensions passed by); without one,
		 * on a stage that does not loop, 10 in from the nearest open or marked end of a floor (a ride-through floor the
		 * point lies below counts as far off); else the point itself, one at 10000 or lower taken at the stage's bottom.
		 */
		PSYPHERCORE_API std::array<float, 2> NearestFloorPlace(float X, float Y, float Bottom) const;

	private:
		std::optional<std::size_t> FindContactFloor(const FStageFloorContact& Contact) const;
		std::vector<FLinkedStageFloor> Floors;
		std::vector<FStageFloorSegment> Slots;
		std::size_t StaticCount = 0, Count = 0;
		float ClampLeft = -100000, ClampRight = 100000, StageWidth = 0;
		std::optional<float> LaneWidth;
		bool Loop = false;
	};
}
