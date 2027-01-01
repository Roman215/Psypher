#pragma once

#include "Formats/RefinedParameters.h"
#include "Foundation/Types.h"
#include "Simulation/Combat/StrikeBoxes.h"
#include "Simulation/Effects/LightTrail.h"
#include "Simulation/StageCamera.h"

#include <array>
#include <memory>
#include <vector>

namespace Psypher
{
	class FRefinedObject;
	namespace Simulation
	{
		class FLibraryRand;
		class FMersenneTwister;
	}

	/** Whose phozon: an enemy's, which a defeat releases and which is worth a phozon to its absorber; or the player's
	 * own, given out of her stock, worth none. Each owner's phozons that could not be had are owed apart. */
	enum class EPhozonOwner : uint8 { Enemy, Player };

	/**
	 * A phozon: a mote of light that drifts about the stage, wandering, until an absorber draws it in and takes it, it
	 * fades out (crowded by newer ones, or out of the camera's sight) or its life ends.
	 */
	struct FPhozon
	{
		std::array<float, 2> Place{}, Speed{};
		int32 Life = LifeFrames;
		/** Frames before an absorber can draw it in. */
		int32 AbsorbWait = 0;
		/** Frames over which a newly chosen absorber's pull grows to its full strength, unless the absorber pulls at
		 * full strength at once. */
		int32 PullGrowth = PullGrowthFrames;
		/** Its wander: the angle it turns about, and the point it drifts toward. */
		float WanderAngle = 0.0f;
		std::array<float, 2> WanderPoint{};
		/** Its glow's opacity, 0 to 1. */
		float Alpha = 1.0f;
		/** What taking it is worth to its absorber. */
		float Worth = 1.0f;
		FRefinedObject* Absorber = nullptr;
		/** Its number among the phozons taken from the pool, which runs round at 32768 (none: 0xFFFF). */
		uint16 Serial = NoSerial;
		EPhozonOwner Owner = EPhozonOwner::Player;
		bool bEnded = false;
		/** Fading out: thirty-two newer phozons are about. Out of sight: beyond the camera's view by more than 100. */
		bool bFading = false, bOutOfSight = false;
		/** Released for the planted seeds: it goes to one of them while any takes phozons. */
		bool bSeedsFirst = false;
		/** Its place was given back while a lesson ran: its life does not run out. */
		bool bLasts = false;
		/** The light it trails while it lasts, uncrowded. */
		std::shared_ptr<FLightTrail> Trail;

		static constexpr int32 LifeFrames = 7200, PullGrowthFrames = 120;
		static constexpr uint16 NoSerial = 0xFFFF;
	};

	/**
	 * The stage's pool of 128 phozons: those taken from it live, newest first, until they end, when its first pass gives
	 * them back. It keeps the objects that absorb phozons (each phozon flies to the one it chooses) and, for each owner,
	 * the phozons owed (those it could not give, or that faded away unabsorbed), which it gives again at the camera's
	 * edges once a hold after the last asked-for take is over. It runs after the stage's effect managers and is held
	 * with the objects, but in its draw pass.
	 */
	class FPhozonPool
	{
	public:
		static constexpr int32 Capacity = 128;

		/** The stage its phozons drift on and its parameters, the C library's generator they wander by and the
		 * framework's they are given again by. */
		FPhozonPool(const FStageCameraLayout& Stage, const FRefinedParameters& StageParameters,
			Simulation::FLibraryRand& LibraryRandom, Simulation::FMersenneTwister& Random)
			: Layout(Stage), Parameters(StageParameters), Library(LibraryRandom), Generator(Random)
		{
		}

		/**
		 * A phozon of an owner, taken as the newest of the live ones, and (when asked) the debts' repayment held a while;
		 * none when every phozon is out, the owner then owed one more. An enemy's is worth a phozon.
		 */
		PSYPHERCORE_API FPhozon* Take(EPhozonOwner Owner, bool bHold);

		/** An object draws phozons in from now on (a second time changes nothing), or no longer. */
		PSYPHERCORE_API void AddAbsorber(FRefinedObject& Absorber);
		PSYPHERCORE_API void RemoveAbsorber(FRefinedObject& Absorber);
		/** An object is gone from the stage: no phozon flies to it, and it weakens their pull no more. */
		PSYPHERCORE_API void Forget(const FRefinedObject& Gone);
		/** The object on the stage that weakens every phozon's pull toward its absorber while it is there (Mercedes fought
		 * as an enemy; the latest made): the pull's share is taken to its eighth power. */
		PSYPHERCORE_API void SetDamper(const FRefinedObject& Which);

		/** The camera's view this frame, which the phozons measure their sight and the debts' places by. */
		void SetCamera(const FStageCameraPose& Pose) { Camera = Pose; }
		/** Where the trails of its phozons are kept (none trails any light without it). */
		void SetTrails(FLightTrails& Kept) { Trails = &Kept; }
		/** A lesson runs, or not: a phozon taken from a place given back while one does lasts. */
		void SetInLesson(bool bNow) { bInLesson = bNow; }

		/** The stage is left: every phozon given back, none owed any more. */
		PSYPHERCORE_API void Clear();

		/** The first pass: the phozons that ended given back. */
		PSYPHERCORE_API void FirstPass();
		/** The logic pass: the hold counted down, then each phozon's absorber chosen and its frame run. */
		PSYPHERCORE_API void LogicPass();
		/** The draw pass: whether the camera sees each phozon, and its glow's opacity eased (one that fades away ends,
		 * owed). */
		PSYPHERCORE_API void DrawPass();
		/** The phozons owed given again, one of each owner's at most, at the camera's edges, while fewer than 32 were
		 * drawn last frame and the hold is over. */
		PSYPHERCORE_API void RepayDebts();

		/** The live phozons, newest first. */
		PSYPHERCORE_API std::vector<const FPhozon*> Live() const;
		/** The phozons out (those ended this frame among them) within a box on the stage, a looping stage's lap
		 * further round too; all of them for an empty box. */
		PSYPHERCORE_API int32 CountIn(const FStrikeBox& Box) const;
		/** Phozons taken in all (to 65535), drawn last frame, owed to an owner; the hold's frames left. */
		uint32 TakenInAll() const { return TakenCount; }
		int32 DrawnLastFrame() const { return Drawn; }
		int32 Owed(EPhozonOwner Owner) const { return Debts[static_cast<std::size_t>(Owner)]; }
		int32 HoldFrames() const { return Hold; }

	private:
		/** A phozon's frame: its age, its crowding, its wander, its flight toward its absorber or its point, its move,
		 * its landing. */
		void Frame(FPhozon& Phozon);
		/** The absorber it flies to: the one that reaches farthest or stands nearest across, of those that absorb now
		 * (of the planted seeds first, for one released for them). */
		void ChooseAbsorber(FPhozon& Phozon);
		/** That one among the absorbers, or among the planted seeds only. */
		FRefinedObject* BestAbsorber(const FPhozon& Phozon, bool bSeedsOnly) const;
		void Draw(FPhozon& Phozon);
		/** Its trail led no more: it fades out where it is. */
		static void LetTrailGo(FPhozon& Phozon);
		/** It ends; owed again to its owner when asked, unless it had ended already. */
		void End(FPhozon& Phozon, bool bOwed);
		void Owe(EPhozonOwner Owner);
		/** A place across brought within the camera's lap of a looping stage. */
		float NearerTheView(float X) const;

		const FStageCameraLayout& Layout;
		const FRefinedParameters& Parameters;
		Simulation::FLibraryRand& Library;
		Simulation::FMersenneTwister& Generator;
		FStageCameraPose Camera{0.0f, 0.0f, 1.0f};
		std::array<FPhozon, Capacity> Phozons{};
		/** The free phozons' slots, the next to take last; the live ones' slots, newest first. */
		std::vector<int32> Free = FreeSlots();
		std::vector<int32> LiveSlots;
		/** The objects that absorb, in the order they began to. */
		std::vector<FRefinedObject*> Absorbers;
		const FRefinedObject* Damper = nullptr;
		FLightTrails* Trails = nullptr;
		std::array<int32, 2> Debts{};
		uint32 TakenCount = 0;
		int32 Drawn = 0;
		int32 Hold = 0;
		uint16 Serials = 0;
		bool bInLesson = false;

		static std::vector<int32> FreeSlots();
	};
}
