#pragma once

#include "Simulation/Classic/ClassicCast.h"
#include "Simulation/Classic/ClassicCharacter.h"

#include <array>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace Psypher { struct FCameraShakeWave; }

namespace Psypher::Simulation
{
	/** Sixteen plans a foe draws its next from. */
	using FClassicPlans = std::array<uint8, 16>;

	/** What a foe is by its kind: its body, its art, and what it has in mind. */
	struct FClassicFoeKind
	{
		static constexpr std::size_t LivesLeft = 4, Ranges = 7;

		/** The number the areas' waves have it under. */
		uint16 Number = 0;
		FClassicKind Body;
		FClassicArtFiles Art;
		/** By how far she is (near, in the middle, far; or as its kind has them, up to seven), and in each by what is left of its
		 * life, in thirds: little first. */
		std::array<const FClassicPlans*, LivesLeft * Ranges> Plans{};
	};

	/** How a foe's body moves: what each step adds or takes and what it comes to, of its fall, its going and its flying. */
	struct FClassicFoeMotion
	{
		float Gravity = 0.7f, MostFall = 32.0f;
		float Gain = 0.0f, Most = 0.0f;
		float Slows = 0.0f, SlowsTo = 0.0f;
		float Lifts = 0.0f, MostLift = 0.0f;
		/** Going up or down while it does not fall. */
		float Hovers = 0.0f, HoversTo = 0.0f;
	};

	/**
	 * A foe of the Classic game. It presses buttons of its own: what it has in mind, its plan, is a row of moves, each made
	 * ready by what it presses and carried out by its body until it is over. Then it looks how far she is and chooses the next.
	 */
	class PSYPHERCORE_API FClassicFoe : public FClassicCharacter
	{
	public:
		/** How one of a wave comes: 500 to 1100 beside her, dropped from over the ground or risen out of it; 400 to 1000 beside
		 * her, from high over it; from where she is; or otherwise 500 to 1100 beside her, from high over the area. */
		enum class EComes : int32 { ByItsKind, FromBelow, FromAbove, WhereSheIs, FromHigher, FromTheSky };

		FClassicFoe(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicFoeKind& InKind);

		const FClassicFoe* AsFoe() const final { return this; }
		uint16 Kind() const { return OwnKind.Number; }
		/** The way its kind comes when nothing else is asked. */
		virtual EComes ComesBy() const { return EComes::FromBelow; }
		/** Not expired for as long as it is there. */
		std::weak_ptr<const void> Presence() const { return Token; }
		/** The area's last foe: it stays where it fell. */
		bool bBoss = false;
		/** What calls foes counts those it called by this, each sort for itself (0: nobody called it). */
		uint8 CalledAs = 0;

		/** What makes one in the course of play has it choose its first plan then, before it has a place. */
		void ChooseFirst();
		/** Another near it has seen her, and tells it. */
		virtual void IsToldOfHer() {}

	protected:
		void Ask() override
		{
			FClassicCharacter::Ask();
			bNear = bFloats = false;
		}

		/** What it presses, in one step or as long as a plan lasts, and what its body does of itself. */
		enum EPress : uint32
		{
			/** It falls; it slows on the ground, and off it; the same in this step alone. */
			FallsDown = 0x01, SlowsDown = 0x02, SlowsAloft = 0x04,
			FallsNow = 0x08, SlowsDownNow = 0x10, SlowsAloftNow = 0x20,
			Aloft = 0x40, KeepsGoing = 0x80, KeepsFlying = 0x100,
			GoesLeft = 0x200, GoesRight = 0x400, GoesUp = 0x800, GoesDown = 0x1000,
			/** What it strikes with, and that in another way. */
			Strikes = 0x2000, StrikesElse = 0x4000,
			Runs = 0x8000,
			/** It goes, and slows, as much each way as the straight one to its goal goes that way. */
			GoesStraight = 0x10000,
			/** Its move begins anew when it is over. */
			GoesOn = 0x20000,
			/** It has come down and not left the ground since; it has come to rest. */
			IsDown = 0x40000000, IsAtRest = 0x80000000,
			/** Those that stay from one step to the next. */
			Lasting = 0xFFFC0007,
			AnyWay = GoesLeft | GoesRight,
		};
		/** How far she is. */
		enum ERange : uint8 { IsNear, IsMiddling, IsFar };
		/** A part of the area about somebody, as they look to the right. */
		struct FZone
		{
			/** Where another is by it: over or under it, past it, in one of its quarters, nearer or behind. */
			enum EWhere : uint8 { OffHeight, Beyond, Farthest, Far, Near, Nearest, TooNear, HowMany };

			float Left = 0.0f, Top = 0.0f, Right = 0.0f, Bottom = 0.0f;

			/** Whether a place is in that about another who looks to a side. */
			bool Holds(const FPoint& Of, float Towards, const FPoint& At) const;
		};
		/** A zone about somebody whose own place counts as nearer to the ground: from so high over it on by so much. */
		struct FSpots
		{
			FZone Zone;
			float From = 0.0f, By = 0.0f;
		};

		void Do() override;
		const FClassicLeavings* Leavings() const override;
		/** In each step, before all else. */
		virtual void Reflect() {}
		/** A plan, or a move of one: each is a number its class knows. True once it is over. */
		virtual bool Carry(uint8 Number) = 0;
		/** Its plan is over: the next. */
		virtual void Choose() { NextPlan(); }
		/** One drawn by how far she is and what is left of its life; the first one it had is drawn again, thrice at most. */
		uint8 NextPlan() { return NextPlan(Range); }
		/** The same from the plans of a range given. */
		uint8 NextPlan(uint8 From);
		/** One of a row of its plans, as a number drawn has it. */
		uint8 PlanOf(std::size_t Row, uint32 Drawn) const;
		/** One drawn from the plans of a range, whichever it had. */
		uint8 DrawPlan(uint8 From);
		/** How long it rests where a plan has it do so; and true once it has, from the part's beginning on. */
		virtual int32 RestsFor() { return 30; }
		bool HasRested();
		/** A place in a zone about another, mirrored when that is for the left; as high as the other in one without bounds that way. */
		FPoint PlaceIn(const FZone& Zone, float Towards, const FPoint& Of);
		/** A place brought nearer to the ground beneath it: from so high over it on by so much, and lower by as great a share of its height. */
		static FPoint NearGround(const FPoint& At, float Under, float From, float By);
		/** Where whom it is after is by a zone ahead of it (nobody: over or under it), and whether they are in it. */
		FZone::EWhere WhereIn(const FZone& Zone) const;
		bool HasHerIn(const FZone& Zone) const { return Her() != nullptr && Zone.Holds(Place, Side, Her()->Place); }
		static FPoint LoweredBy(const FSpots& Spots, const FClassicCharacter& Of) { return NearGround(Of.Place, Of.Ground, Spots.From, Spots.By); }
		bool HasHerIn(const FSpots& Spots) const { return Her() != nullptr && Spots.Zone.Holds(LoweredBy(Spots, *this), Side, Her()->Place); }
		/** The moves of a plan one after another, each a part of it. */
		bool Row(std::span<const uint8> Moves);

		uint32 Presses() const { return Held | Now; }
		bool Presses(uint32 Which) const { return (Presses() & Which) != 0; }
		void Press(uint32 Which) { Now |= Which; }
		/** Not pressed in this step after all. */
		void Release(uint32 Which) { Now &= ~Which; }
		void Hold(uint32 Which) { Held = Which; }
		void HoldToo(uint32 Which) { Held |= Which; }
		void LetGoOf(uint32 Which) { Held &= ~Which; }
		/** It holds any. */
		bool Holds() const { return Held != 0; }
		/** The button that way. */
		uint32 WayTo(float X) const { return 0.0f < SideOf(X) ? GoesRight : GoesLeft; }
		uint32 WayAhead() const { return 0.0f < Side ? GoesRight : GoesLeft; }
		uint32 WayBack() const { return 0.0f < Side ? GoesLeft : GoesRight; }
		/** The buttons to a place, across and down; and those that way which go no nearer to it. */
		uint32 WaysTo(const FPoint& There) const;
		uint32 WaysPast(const FPoint& There) const;
		/** Against the way it faces. */
		bool PressesBack() const { return Presses(Side <= 0.0f ? GoesRight : GoesLeft) && Side != 0.0f; }
		/** As a part of its plan begins: toward her. */
		void TurnsToHer(uint8 InPart);
		/** A place lies still ahead of the way it goes. */
		bool IsAhead(float X) const;

		/** Faced a way (0: as it is), turning with an animation when it must; true once it is and that is over. */
		bool TurnsTo(float Way, int32 Turning);
		/** The same to its goal, or as it is within one of that. */
		bool TurnsToGoal(int32 Turning);
		/** The same away from it, without going round the area. */
		bool TurnsAwayFromGoal(int32 Turning);
		/** Its goal the middle of whom it is after. */
		void AimsAtHer();
		/** Faster the straight way to its goal, not past the most; true once it is there. */
		bool FliesToGoal(float By, float Most);
		/** Its flight turned nearer to the way to a place by so much, unless that lies farther off its own than so; what is left to turn. */
		float TurnsFlightTo(const FPoint& At, float Most, float Within = Boundless);
		/** Walked toward its goal, no faster than it is far; true when this step takes it there. */
		bool WalksToGoal(int32 Walking, float By, float Most);

		/** How much of its life is left, of 1. */
		float ShareOfLife() const { return static_cast<float>(Life()) / static_cast<float>(MostLife()); }

		/** Whom it is after (nobody: null), where they are, and whether they are within so far ahead of it and behind. */
		virtual FClassicCharacter* Her() const;
		float HerX() const;
		/** She is Mercedes, who keeps far off and shoots: some foes have an answer to that. */
		bool IsAfterMercedes() const;
		/** What Mercedes has shot that is still about; whoever else she is, none. */
		int32 ShotsAbout() const;
		bool IsWithin(float Ahead, float Behind) const;
		/** How far across from it a place is, the shorter way round; and how far they are. */
		float OffTo(float X) const;
		float OffHer() const;
		/** How far she is as things lie, height and all. */
		float StraightToHer() const;
		/** A place as it lies from it, the shorter way round. */
		float NearerX(float X) const;

		/** How fast a thing let go at an angle must be to come down so far from there by its fall, the long way round the area when
		 * it goes to the left; and in how many steps it does. */
		float LobSpeed(float Angle, float Gravity, const FPoint& Way) const;
		int32 LobSteps(float Angle, float Gravity, const FPoint& Way) const;

		/** The animation it shows when it is to show one. */
		virtual int32 Shown(int32 Animation) const { return Animation; }
		void Play(int32 Animation);
		void Restart(int32 Animation, float Time = 0.0f) { SetAnimation(Shown(Animation), Time); }
		/** One, or once in so many times another. */
		void RestartEither(int32 Animation, int32 Other, int32 OnceIn);

		/** Animations one after another, each a beat of its move and from its beginning when the beat is new; true once the last is over. */
		bool PlaysOut(std::initializer_list<int32> Animations);

		/** Its speed by its motion and what it presses. */
		void MoveBy(const FClassicFoeMotion& Motion);
		/** Faster the way it presses, across and up or down. */
		void GoBy(const FClassicFoeMotion& Motion);
		void RiseBy(const FClassicFoeMotion& Motion);
		/** Turned as it begins when it presses back, and over with the animation of that. */
		bool TurnsAbout(int32 Animation);
		/** Thrown: an animation until it is over, one until it falls, one until it is down, and one until it is over. */
		bool Blown(std::span<const int16> Animations);

		void ShakeView(const FCameraShakeWave& Wave) const;
		void SteadyView() const;

		uint8 Posture = 0;
		ERange Range = IsNear;
		/** Where it goes, and for how long it rests or does another thing. */
		FPoint Goal{};
		int32 Until = 0;

	private:
		bool StaysWhenDead() const final { return bBoss; }
		/** How much of the straight way to its goal is across, or down. */
		float ShareOfWay(std::size_t Axis) const;
		float LobAcross(float Angle, const FPoint& Way) const;

		const FClassicFoeKind& OwnKind;
		std::shared_ptr<const void> Token = std::make_shared<const char>();
		uint32 Now = 0;
		uint32 Held = 0;
		/** The next move of its row begins in this very step. */
		bool bMovesOn = false;
	};

	/** The kinds of foes, by the numbers the areas' waves have them under. */
	namespace ClassicFoeKinds
	{
		constexpr uint16 Belial = 0x17, UnicornKnight = 0x1A, ElfKnight = 0x1E, Butterfly = 0x28, Ooze = 0x2C, ElfHunter = 0x44, ElfWitch = 0x46,
			Grizzly = 0x02, Frogger = 0x13, Beehive = 0x14, Bee = 0x15, Goblin = 0x25, Paladin = 0x4B, Manticora = 0x08, Velvet = 0x51,
			Troll = 0x0A, SmallTroll = 0x34, Griffon = 0x0C, GriffonFeather = 0x0D, Flinge = 0x0E, Valkyrie = 0x41, Bugbear = 0x0F, Berserker = 0x1D,
			Brigand = 0x4D, BrigandValkyrie = 0x4F, Dwarf = 0x11, DwarfBomb = 0x12, Gargoyle = 0x3C, Warrior = 0x49, WarriorAxe = 0x4A,
			Creeps = 0x3B, Darkstalker = 0x57, Geist = 0x58, Ordyne = 0x2A, OrdynePart = 0x2B, Volcane = 0x1C, Burning = 0x27, Vulcan = 0x3D, Wagner = 0x35, WagnerThing = 0x36, Galon = 0x5E,
			Darkover = 0x5C, DarkoverPart = 0x5D, Onyx = 0x47, OnyxThing = 0x48, Leavanthan = 0x59, LeavanthanPart = 0x5A,
			Cauldron = 0x32, CauldronPart = 0x33, Salamander = 0x50, LeavanthanEgg = 0x23, Mercedes = 0x3F, MercedesShot = 0x40,
			GhoulDog = 0x38, GhoulBird = 0x39, GhoulFish = 0x3A, Penitente = 0x22, Odette = 0x2D, Wraith = 0x4C,
			Sorcerer = 0x2F, Mage = 0x53, Verdo = 0x55, Skulldy = 0x56, WizardEye = 0x30, SkulldyThing = 0x31,
			AxeKnight = 0x2E, Oswald = 0x43, Mandragora = 0x09,
			Sheep = 0x71, Hen = 0x72;
	}

	/** A kind by the name the scripts have for it, whatever its case, and the art its foes are drawn from (none of that name: nothing). */
	PSYPHERCORE_API std::optional<uint16> FindClassicFoe(std::string_view Name);
	PSYPHERCORE_API std::vector<FClassicArtFiles> ClassicFoeArts(uint16 Kind);

	/** A foe by its kind and variant (none of that kind: null). */
	PSYPHERCORE_API std::unique_ptr<FClassicFoe> MakeClassicFoe(FClassicWorld& World, const FClassicFlags& Flags, uint16 Kind, int32 Variant);

	/** The mandragoras hidden in an area's ground, drawn anew by one of the game's tables (0: none); by an option each may be of any
	 * sort, unless all are to be as the table tells them. */
	constexpr int32 ClassicMandragoraSorts = 5;
	PSYPHERCORE_API void PlaceClassicMandragoras(FClassicWorld& World, const FClassicFlags& Flags, int32 Table, bool bAsTold);

	/** How many oozes are about, the pieces of one too; and the variant of one of hers. */
	PSYPHERCORE_API int32 ClassicOozesAbout(const FClassicWorld& World);
	constexpr int32 HerOoze = 3;
}
