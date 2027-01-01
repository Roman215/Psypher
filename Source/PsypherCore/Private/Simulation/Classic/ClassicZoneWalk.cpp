#include "Simulation/Classic/ClassicZoneWalk.h"

#include "Foundation/SaveArchive.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Classic/ClassicWorld.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Psypher::Simulation
{
	namespace
	{
		/** The stages whose winning can be kept: those of the first numbers. */
		constexpr int32 KeptStages = 32;
		constexpr std::size_t LongestName = 32;
		/** How near to a door she must be to take it, and how near she comes for it to count at all. */
		constexpr float Reach = 64.0f, Nearing = 600.0f;
		constexpr int32 NearSound = 0x14B, GateSound = 0x14C;
	}

	void FClassicZonePlace::Exchange(FSaveArchive& Archive)
	{
		Archive.List(File, LongestName, [&Archive](char& Letter) { Archive.Value(Letter); });
		Archive.Value(Place);
		Archive.Maybe(Stage, [&Archive](int32& Number) { Archive.Value(Number); });
		Archive.Value(Won);
		Archive.Value(Best);
		Archive.Value(Been);
	}

	FClassicZoneWalk::FClassicZoneWalk(FClassicZone InZone, const FClassicZonePlace& Kept)
		: Read(std::move(InZone)), Number(Read.Beginning()->Number), Won(Kept.Won), Best(Kept.Best), Been(Kept.Been)
	{
		if (!Kept.Stage || Read.Find(*Kept.Stage) == nullptr) { return; }
		Number = *Kept.Stage;
	}

	bool FClassicZoneWalk::Has(uint32 Bits, const FZoneStage& Stage)
	{
		return 0 <= Stage.Number && Stage.Number < KeptStages && (Bits >> Stage.Number & 1) != 0;
	}

	void FClassicZoneWalk::Set(uint32& Bits, int32 Number)
	{
		if (0 <= Number && Number < KeptStages) { Bits |= uint32{1} << Number; }
	}

	std::optional<float> FClassicZoneWalk::ComesTo() const
	{
		if (!By) { return std::nullopt; }
		const std::vector<FZoneDoor>& Doors = Now().Doors;
		const auto Door = std::ranges::find(Doors, *By, &FZoneDoor::Number);
		return Door == Doors.end() ? std::nullopt : std::optional(Door->X);
	}

	void FClassicZoneWalk::Arrive() { Set(Been, Number); }

	void FClassicZoneWalk::Win(bool bBest)
	{
		Set(Won, Number);
		if (bBest) { Set(Best, Number); }
	}

	bool FClassicZoneWalk::IsMastered() const
	{
		const auto IsRanked = [](const FZoneStage& Stage) { return IsOnMap(Stage) && Stage.Kind <= ZoneStageKinds::MiddleBoss; };
		const std::vector<FZoneStage>& Stages = Read.Stages;
		return std::ranges::any_of(Stages, IsRanked)
			&& std::ranges::all_of(Stages, [&](const FZoneStage& Stage) { return !IsRanked(Stage) || Has(Best, Stage); });
	}

	void FClassicZoneWalk::Go(const FZoneDoor::FWay& Way)
	{
		Number = Way.Stage;
		By = Way.Door;
		bMapOn = bShowsMap = false;
		At.reset();
	}

	void FClassicZoneWalk::Keep(FClassicZonePlace& Into) const
	{
		Into.Stage = Number;
		Into.Won = Won;
		Into.Best = Best;
		Into.Been = Been;
	}

	void FClassicZoneWalk::Look(const FWalker& She, const FClassicPad& Pad, const FAround& Around, FTold& Told)
	{
		if (Around.bHome) { bMapOn = false; }
		else if (Pad.Pressed(EClassicButton::ZoneMap)) { bMapOn = !bMapOn; }
		bShowsMap = bShowsMap || bMapOn;
		if (!She.bStands || She.bBusy) { return; }
		const std::vector<FZoneDoor>& Doors = Now().Doors;
		for (std::size_t Index = 0; Index < Doors.size(); ++Index)
		{
			const FZoneDoor& Door = Doors[Index];
			if (!Door.To) { continue; }
			const float Off = std::abs(GoRound(Door.X, Around.View, Around.Width) - She.X);
			if (Door.Side == EZoneDoorSide::Left || Door.Side == EZoneDoorSide::Right)
			{
				const bool bLeft = Door.Side == EZoneDoorSide::Left;
				if (Reach <= Off || !(bLeft ? She.Side < 0.0f : 0.0f < She.Side)) { continue; }
				bShowsMap = bShowsMap || She.Speed == 0.0f;
				if (Pad.Held(bLeft ? EClassicButton::Left : EClassicButton::Right) && Pad.Pressed(EClassicButton::Take))
				{
					Told.Taken = Door.To;
					return;
				}
				continue;
			}
			if (Nearing <= Off) { continue; }
			if (Reach <= Off)
			{
				bNear = false;
				continue;
			}
			if (!std::exchange(bNear, true)) { Told.Sound = NearSound; }
			if (Pad.Held(EClassicButton::Up)) { At = Index; }
		}
	}

	FClassicZoneWalk::FTold FClassicZoneWalk::Step(const FWalker& She, const FClassicPad& Pad, const FAround& Around)
	{
		FTold Told;
		if (!IsWon(Now()) && !Around.bHome && !Around.bOpen)
		{
			bMapOn = bShowsMap = false;
			return Told;
		}
		bShowsMap = bMapOn;
		const bool bHeld = At.has_value();
		if (!bHeld && Around.bPadFree) { Look(She, Pad, Around, Told); }
		if (!At || Told.Taken) { return Told; }
		const FZoneDoor& Door = Now().Doors[*At];
		/** Once the way up is let go the door is left, though it can still be taken in that step. */
		if (bHeld && !Pad.Held(EClassicButton::Up)) { At.reset(); }
		Told.bAtDoor = At.has_value();
		bShowsMap = true;
		if (!Pad.Pressed(EClassicButton::Take)) { return Told; }
		if (Door.Side == EZoneDoorSide::Gate) { Told.Sound = GateSound; }
		Told.Taken = Door.To;
		bShowsMap = false;
		return Told;
	}
}
