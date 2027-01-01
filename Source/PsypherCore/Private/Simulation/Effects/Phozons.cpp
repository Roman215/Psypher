#include "Simulation/Effects/Phozons.h"

#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Objects/RefinedObject.h"
#include "Simulation/Random/LibraryRandom.h"
#include "Simulation/Random/MersenneTwister.h"
#include "Simulation/StageFloors.h"

#include "../Combat/CombatRandom.h"
#include "../Objects/StagePlaces.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		constexpr float Epsilon = 1.1920929e-07f;
		/** The view's half-width and half-height at a zoom of 1; a phozon farther beyond it than the margin is out of
		 * sight, and the phozons owed appear the margin beyond it. */
		constexpr float HalfWidth = 400.0f, HalfHeight = 224.0f, Margin = 100.0f;
		constexpr int32 MostOwed = 999999;
		/** Frames the debts' repayment waits after a take that asks it to. */
		constexpr int32 HoldAfterTake = 30;
		/** Phozons drawn last frame beyond which no more owed ones are given. */
		constexpr int32 RepaidWhileFewerThan = 32;
		/** Newer phozons about before one fades out. */
		constexpr int32 Crowd = 31;
		/** The wander: frames between its points, how far it looks along its angle, and the heights it keeps to (it
		 * rises above -300 and away from a floor within 50 below, and sinks back from higher up). */
		constexpr int32 WanderFrames = 60;
		constexpr float WanderReach = 256.0f, WanderHeight = -300.0f, WanderFloorRoom = 50.0f;
		/** The pull: its share by the distance (out to 300), the reach at which the absorber takes it. */
		constexpr float PullReach = 300.0f, TakeReach = 32.0f;
		/** The parameter of how far above a body's place its floor is probed from. */
		constexpr std::size_t FloorProbeOffset = 207;
		/** Its trail's colour, and the share of its light the trail keeps a frame. */
		constexpr FLightTrail::FColour TrailColour{255, 0, 255, 255};
		constexpr float TrailKept = 0.92f;

		float Length(float X, float Y)
		{
			return std::sqrt(X * X + Y * Y);
		}

		struct FViewBounds
		{
			float Left, Right, Top, Bottom;
		};

		FViewBounds Bounds(const FStageCameraPose& Camera)
		{
			return {-HalfWidth / Camera.Zoom + Camera.X, HalfWidth / Camera.Zoom + Camera.X,
				-HalfHeight / Camera.Zoom + Camera.Y, HalfHeight / Camera.Zoom + Camera.Y};
		}
	}

	std::vector<int32> FPhozonPool::FreeSlots()
	{
		std::vector<int32> Slots(Capacity);
		for (int32 Slot = 0; Slot < Capacity; ++Slot)
		{
			Slots[static_cast<std::size_t>(Slot)] = Capacity - 1 - Slot;
		}
		return Slots;
	}

	FPhozon* FPhozonPool::Take(EPhozonOwner Owner, bool bHold)
	{
		if (Free.empty())
		{
			Owe(Owner);
			if (bHold)
			{
				Hold = HoldAfterTake;
			}
			return nullptr;
		}
		const int32 Slot = Free.back();
		Free.pop_back();
		FPhozon& Phozon = Phozons[static_cast<std::size_t>(Slot)];
		if (bHold)
		{
			Hold = HoldAfterTake;
		}
		Serials = static_cast<uint16>((Serials + 1u) & 0x7FFFu);
		Phozon.Serial = Serials;
		LiveSlots.insert(LiveSlots.begin(), Slot);
		if (TakenCount < 0xFFFFu)
		{
			++TakenCount;
		}
		Phozon.Owner = Owner;
		Phozon.Worth = Owner == EPhozonOwner::Enemy ? 1.0f : 0.0f;
		return &Phozon;
	}

	void FPhozonPool::AddAbsorber(FRefinedObject& Absorber)
	{
		if (!Absorber.bAbsorbsPhozons)
		{
			Absorber.bAbsorbsPhozons = true;
			Absorbers.push_back(&Absorber);
		}
	}

	void FPhozonPool::RemoveAbsorber(FRefinedObject& Absorber)
	{
		if (Absorber.bAbsorbsPhozons)
		{
			Absorber.bAbsorbsPhozons = false;
			std::erase(Absorbers, &Absorber);
		}
	}

	void FPhozonPool::SetDamper(const FRefinedObject& Which)
	{
		Damper = &Which;
	}

	void FPhozonPool::Forget(const FRefinedObject& Gone)
	{
		std::erase(Absorbers, &Gone);
		if (Damper == &Gone)
		{
			Damper = nullptr;
		}
		for (FPhozon& Phozon : Phozons)
		{
			if (Phozon.Absorber == &Gone)
			{
				Phozon.Absorber = nullptr;
			}
		}
	}

	void FPhozonPool::Clear()
	{
		for (const int32 Slot : LiveSlots)
		{
			End(Phozons[static_cast<std::size_t>(Slot)], false);
		}
		FirstPass();
		Debts = {};
	}

	void FPhozonPool::FirstPass()
	{
		std::erase_if(LiveSlots, [this](int32 Slot)
		{
			FPhozon& Phozon = Phozons[static_cast<std::size_t>(Slot)];
			if (!Phozon.bEnded)
			{
				return false;
			}
			// The next taken in its place drifts toward the point this one drifted to until it draws its own.
			const std::array<float, 2> WanderPoint = Phozon.WanderPoint;
			Phozon = FPhozon{};
			Phozon.WanderPoint = WanderPoint;
			Phozon.bLasts = bInLesson;
			Free.push_back(Slot);
			return true;
		});
	}

	void FPhozonPool::LogicPass()
	{
		if (0 < Hold)
		{
			--Hold;
		}
		for (const int32 Slot : LiveSlots)
		{
			FPhozon& Phozon = Phozons[static_cast<std::size_t>(Slot)];
			ChooseAbsorber(Phozon);
			Frame(Phozon);
		}
	}

	FRefinedObject* FPhozonPool::BestAbsorber(const FPhozon& Phozon, bool bSeedsOnly) const
	{
		// Of the absorbers alive and in play that take phozons now, the one that reaches farther, or else stands nearer
		// across, than every one before it in their order.
		FRefinedObject* Best = nullptr;
		float BestDistance = 100000.0f;
		int32 BestReach = 0;
		for (FRefinedObject* Absorber : Absorbers)
		{
			if (!Absorber->MayTakePhozons() || Absorber->RefusesPhozons() || (bSeedsOnly && !Absorber->IsPlantedSeed()))
			{
				continue;
			}
			const float Distance = std::fabs(Phozon.Place[0] - Absorber->AbsorbPoint(Phozon)[0]);
			const int32 Reach = Absorber->PhozonReach();
			if (BestReach < Reach || Distance < BestDistance)
			{
				Best = Absorber;
				BestDistance = Distance;
				BestReach = Reach;
			}
		}
		return Best;
	}

	void FPhozonPool::ChooseAbsorber(FPhozon& Phozon)
	{
		// One released for the planted seeds goes to one of them while any takes phozons, else to any absorber.
		FRefinedObject* Best = Phozon.bSeedsFirst ? BestAbsorber(Phozon, true) : nullptr;
		if (Best == nullptr)
		{
			Best = BestAbsorber(Phozon, false);
		}
		if (Best != nullptr && Phozon.Absorber == nullptr)
		{
			Phozon.PullGrowth = FPhozon::PullGrowthFrames;
		}
		Phozon.Absorber = Best;
	}

	void FPhozonPool::Frame(FPhozon& Phozon)
	{
		if (0 < Phozon.Life && !Phozon.bLasts)
		{
			--Phozon.Life;
		}
		if (Phozon.Life == 0)
		{
			End(Phozon, false);
			return;
		}
		if (Trails != nullptr && !Phozon.bEnded && !Phozon.bFading && (!Phozon.Trail || Phozon.Trail->Ended()))
		{
			Phozon.Trail = Trails->Make(TrailColour, TrailKept);
		}
		// Thirty-two newer ones about, it fades out.
		if (Phozon.Serial != FPhozon::NoSerial)
		{
			const int32 Newer = Serials < Phozon.Serial ? 0x8000 - Phozon.Serial + Serials : Serials - Phozon.Serial;
			if (Crowd < Newer)
			{
				Phozon.bFading = true;
				LetTrailGo(Phozon);
			}
		}
		std::array<float, 2>& Place = Phozon.Place;
		std::array<float, 2>& Speed = Phozon.Speed;
		// Every sixty frames of its life its wander turns by a draw of the C library's, and a new point lies along it.
		if (Phozon.Life % WanderFrames == 0)
		{
			const uint32 Turn = Library.Next() & 15u;
			Phozon.WanderAngle = static_cast<float>(Turn) * -1.57079637f / 15.0f + 0.785398185f + Phozon.WanderAngle;
			Phozon.WanderPoint[0] = Simulation::Cosf(Phozon.WanderAngle) * WanderReach + Place[0];
			FStageFloorProbe Probe;
			Probe.ExcludeFlags = StageFloorFlags::RideThrough;
			const float Floor = Layout.Floors ? Layout.Floors->HeightAt(Place[0], Place[1], Probe) : 100000.0f;
			const float Y = Place[1];
			if (WanderHeight < Y || Floor - Y <= WanderFloorRoom)
			{
				Phozon.WanderPoint[1] = Y + -WanderReach;
			}
			else if (Y < WanderHeight)
			{
				Phozon.WanderPoint[1] = Y + WanderReach;
			}
			else
			{
				Phozon.WanderPoint[1] = Simulation::Sinf(Phozon.WanderAngle) * WanderReach + Y;
			}
		}
		Phozon.WanderPoint[0] = StagePlaces::NearerX(&Layout, Place[0], Phozon.WanderPoint[0]);

		// It drifts toward its wander's point, or flies to its absorber once it may be absorbed.
		std::array<float, 2> Target = Phozon.WanderPoint;
		float Pull = 0.01f, Limit = 32.0f, Base = 1.0f;
		FRefinedObject* Absorber = Phozon.Absorber;
		if (Absorber != nullptr && (Absorber->HitPoints == 0 || !Absorber->bAbsorbsPhozons || Absorber->RefusesPhozons()))
		{
			Phozon.Absorber = Absorber = nullptr;
		}
		if (Absorber == nullptr || 0 < Phozon.AbsorbWait)
		{
			if (0 < Phozon.AbsorbWait)
			{
				--Phozon.AbsorbWait;
			}
			// A fast drift slows by a tenth.
			const float Fast = Length(Speed[0], Speed[1]);
			if (16.0f <= Fast)
			{
				std::array<float, 2> Way{};
				if (Epsilon <= Fast)
				{
					const float Inverse = 1.0f / Fast;
					Way = {Inverse * Speed[0], Inverse * Speed[1]};
				}
				Speed = {Fast * 0.9f * Way[0], Fast * 0.9f * Way[1]};
			}
		}
		else
		{
			Phozon.AbsorbWait = 0;
			Target = Absorber->AbsorbPoint(Phozon);
			Target[0] = StagePlaces::NearerX(&Layout, Place[0], Target[0]);
			const float Distance = Length(Place[0] - Target[0], Place[1] - Target[1]);
			// The pull strengthens as it nears (from a tenth at 270 or more, squared), and grows over its first frames
			// with this absorber unless the absorber pulls at full strength at once.
			const float Share = std::min(0.99f, std::max(0.1f, (PullReach - Distance) / PullReach));
			float Squared = Share * Share;
			if (Damper != nullptr)
			{
				// Its eighth power, squared three times over (the rounding is the game's).
				Squared = Squared * Squared;
				Squared = Squared * Squared;
				Squared = Squared * Squared;
			}
			Pull = std::max(Squared, 0.05f);
			if (0 < Phozon.PullGrowth)
			{
				const float Grown = Absorber->PullsAtOnce() ? 1.0f
					: std::min(1.0f, std::max(0.0f, static_cast<float>(Phozon.PullGrowth) / -120.0f + 1.0f));
				--Phozon.PullGrowth;
				Pull = Pull * (Grown * Grown);
			}
			if (Distance < TakeReach)
			{
				Absorber->TakePhozon(Phozon);
				End(Phozon, false);
				Target = Place;
				Speed = {0.0f, 0.0f};
			}
			Base = Phozon.PullGrowth == 0 ? 16.0f : 1.0f;
			Limit = std::min(Distance, 64.0f);
		}
		// Its speed turned toward the target, faster than it was by its base, blended by the pull, and held to its limit.
		const float ToX = Target[0] - Place[0], ToY = Target[1] - Place[1];
		const float ToTarget = Length(ToX, ToY);
		std::array<float, 2> Wanted{};
		if (Epsilon <= ToTarget)
		{
			const float Rate = (Base + Length(Speed[0], Speed[1])) / ToTarget;
			Wanted = {ToX * Rate, ToY * Rate};
		}
		std::array<float, 2> Next{Pull * Wanted[0] + (1.0f - Pull) * Speed[0], Pull * Wanted[1] + (1.0f - Pull) * Speed[1]};
		const float Fast = Length(Next[0], Next[1]);
		if (Limit < Fast)
		{
			Next = Epsilon <= Fast ? std::array<float, 2>{Next[0] * (Limit / Fast), Next[1] * (Limit / Fast)}
				: std::array<float, 2>{};
		}
		Speed = Next;
		// It moves (a body's move, which adds an impulse a phozon never has), its place kept in the camera's lap.
		Place[0] = Speed[0] + 0.0f + Place[0];
		Place[1] = Speed[1] + 0.0f + Place[1];
		Place[0] = NearerTheView(Place[0]);
		// It may not sink below a floor (a ride-through one aside): set on it, its fall stops.
		if (Layout.Floors)
		{
			FStageFloorProbe Probe;
			Probe.ExcludeFlags = StageFloorFlags::RideThrough;
			FStageFloorContact Contact;
			const float Floor = Layout.Floors->HeightAt(Place[0], Place[1] + Parameters.Float(FloorProbeOffset), Probe,
				&Contact);
			if (!(Place[1] <= Floor - 1.0f))
			{
				Place[1] = Floor;
				if (!(Speed[1] < 0.0f))
				{
					Speed[1] = 0.0f;
					// A bounce for a phozon below the floor's contact, which, set on the floor, it never is.
					if (Contact.Position[1] < Place[1])
					{
						Speed[1] = -std::max(std::fabs(Speed[1]), 2.0f);
					}
				}
			}
		}
		if (Phozon.Trail)
		{
			Phozon.Trail->Lead(Place, (Phozon.Life & 1) == 0, Layout, Camera.X);
		}
	}

	void FPhozonPool::LetTrailGo(FPhozon& Phozon)
	{
		if (Phozon.Trail)
		{
			Phozon.Trail->LetGo();
			Phozon.Trail.reset();
		}
	}

	float FPhozonPool::NearerTheView(float X) const
	{
		return StagePlaces::NearerX(&Layout, Camera.X, X);
	}

	void FPhozonPool::DrawPass()
	{
		const FViewBounds View = Bounds(Camera);
		int32 Count = 0;
		for (const int32 Slot : LiveSlots)
		{
			FPhozon& Phozon = Phozons[static_cast<std::size_t>(Slot)];
			const float X = NearerTheView(Phozon.Place[0]);
			const float Y = Phozon.Place[1];
			Phozon.bOutOfSight = View.Bottom + Margin < Y || Y < View.Top + -Margin || View.Right + Margin < X
				|| X < View.Left + -Margin;
			Draw(Phozon);
			++Count;
		}
		Drawn = Count;
	}

	void FPhozonPool::Draw(FPhozon& Phozon)
	{
		// In sight and not crowded out its glow eases up; else it fades a twentieth a frame (its crowding forgotten,
		// raised again by its next frame while it lasts), gone below one level of 255.
		if (!Phozon.bFading && !Phozon.bOutOfSight)
		{
			Phozon.Alpha = Phozon.Alpha + (1.0f - Phozon.Alpha) * 0.05f;
		}
		else
		{
			Phozon.bFading = false;
			Phozon.Alpha = Phozon.Alpha + Phozon.Alpha * -0.05f;
			if (Phozon.Alpha < 1.0f / 255.0f)
			{
				Phozon.Alpha = 0.0f;
			}
		}
		if (static_cast<uint8>(static_cast<int32>(Phozon.Alpha * 255.0f)) == 0)
		{
			End(Phozon, true);
		}
		else if (Phozon.Trail)
		{
			Phozon.Trail->Strength = Phozon.Alpha;
		}
	}

	void FPhozonPool::End(FPhozon& Phozon, bool bOwed)
	{
		if (!Phozon.bEnded && bOwed)
		{
			Owe(Phozon.Owner);
		}
		LetTrailGo(Phozon);
		Phozon.bEnded = true;
	}

	void FPhozonPool::Owe(EPhozonOwner Owner)
	{
		int32& Debt = Debts[static_cast<std::size_t>(Owner)];
		Debt = std::min(Debt + 1, MostOwed);
	}

	void FPhozonPool::RepayDebts()
	{
		if (Free.empty() || Hold != 0)
		{
			return;
		}
		const FViewBounds View = Bounds(Camera);
		int32 Budget = std::max(0, RepaidWhileFewerThan - Drawn);
		for (const EPhozonOwner Owner : {EPhozonOwner::Enemy, EPhozonOwner::Player})
		{
			if (Free.empty())
			{
				return;
			}
			if (Budget <= 0 || Debts[static_cast<std::size_t>(Owner)] == 0)
			{
				continue;
			}
			FPhozon* Phozon = Take(Owner, false);
			if (Phozon == nullptr)
			{
				continue;
			}
			--Debts[static_cast<std::size_t>(Owner)];
			// Above the view (anywhere across it), or beside it (anywhere down it), by a draw each.
			std::array<float, 2> At{};
			if ((Generator.Next() & 1u) == 0)
			{
				At[1] = View.Top + -Margin;
				At[0] = static_cast<float>(Combat::RandomInt(Generator, static_cast<int32>(View.Left),
					static_cast<int32>(View.Right)));
			}
			else
			{
				At[0] = (Generator.Next() & 1u) == 0 ? View.Right + Margin : View.Left + -Margin;
				At[1] = static_cast<float>(Combat::RandomInt(Generator, static_cast<int32>(View.Top),
					static_cast<int32>(View.Bottom)));
			}
			--Budget;
			Phozon->Place = At;
		}
	}

	int32 FPhozonPool::CountIn(const FStrikeBox& Box) const
	{
		if (Box.Empty())
		{
			return static_cast<int32>(LiveSlots.size());
		}
		const auto Within = [&Box](std::array<float, 2> Place, float Shift)
		{
			return Box.X0 - Shift <= Place[0] && Place[0] <= Box.X1 - Shift && Box.Y0 <= Place[1] && Place[1] <= Box.Y1;
		};
		int32 Count = 0;
		for (const int32 Slot : LiveSlots)
		{
			const std::array<float, 2>& Place = Phozons[static_cast<std::size_t>(Slot)].Place;
			bool bIn = Within(Place, 0.0f);
			// On a looping stage, a box reaching past the stage's ends counts it a lap round.
			if (!bIn && Layout.Loop && (Box.X0 < 0.0f || Layout.StageWidth < Box.X1))
			{
				bIn = Within(Place, (0.0f <= Box.X0 ? 1.0f : -1.0f) * Layout.StageWidth);
			}
			Count += bIn ? 1 : 0;
		}
		return Count;
	}

	std::vector<const FPhozon*> FPhozonPool::Live() const
	{
		std::vector<const FPhozon*> Out;
		Out.reserve(LiveSlots.size());
		for (const int32 Slot : LiveSlots)
		{
			Out.push_back(&Phozons[static_cast<std::size_t>(Slot)]);
		}
		return Out;
	}
}
