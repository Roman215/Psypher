#pragma once

#include "Simulation/Classic/ClassicActor.h"
#include "Simulation/Classic/ClassicFoe.h"

#include <array>
#include <memory>
#include <span>
#include <vector>

namespace Psypher::Simulation
{
	class FClassicFlags;

	/** Foes of a kind that a battle sends together; a wave is a row of them. */
	struct FClassicComing
	{
		enum class ERank : uint8 { Common, Boss, MiddleBoss };

		uint16 Kind = 0;
		int32 Count = 1;
		FClassicFoe::EComes How = FClassicFoe::EComes::ByItsKind;
		int32 Variant = 0;
		ERank Rank = ERank::Common;
	};

	/** A wave by its number, of so many; below 0 any of them by chance. */
	PSYPHERCORE_API std::size_t ChooseClassicWave(FClassicWorld& World, int32 Asked, std::size_t Waves);
	/** A wave's foes, about whoever is played: each kind of them on one side of her. */
	PSYPHERCORE_API void SendClassicWave(FClassicWorld& World, const FClassicFlags& Flags, std::span<const FClassicComing> Wave);
	/** Those that come back where a battle was won, by the area and for the player of a book: some that may there, by chance
	 * (nobody ever does: none). They come each kind on the other side of her than the one before. */
	PSYPHERCORE_API std::vector<FClassicComing> ClassicPartyBack(FClassicWorld& World, int32 Book);
	PSYPHERCORE_API void SendClassicParty(FClassicWorld& World, const FClassicFlags& Flags, std::span<const FClassicComing> Party);
	/** How many foes there are yet to beat, those of their shots that count as one too; and how many there are of a kind. */
	PSYPHERCORE_API int32 ClassicFoesLeft(const FClassicWorld& World);
	PSYPHERCORE_API int32 ClassicFoesOf(const FClassicWorld& World, uint16 Kind);
	/** One of those that came as a battle's boss lives. */
	PSYPHERCORE_API bool ClassicBossLives(const FClassicWorld& World);

	/** Where the foes a generator sends come to be, and how fast they go then: as several shapes together have it. */
	struct FClassicShape
	{
		enum class EForm : uint8
		{
			/** Where who is played was as the lot began. */
			Player,
			/** In a row from here to as far on the other side. */
			Row,
			/** On a circle about the place, from straight above it on. */
			Circle,
			/** The same from an angle on, each so many degrees past the one before. */
			Fan,
			/** So far, all alike; and by chance as far as that either way, by hundredths. */
			Same,
			About,
		};

		EForm Form = EForm::Player;
		std::array<float, 3> Numbers{};
		/** It tells their speed, not their place. */
		bool bSpeed = false;
	};

	/** What a generator sends, and when. */
	struct FClassicSending
	{
		uint16 Kind = 0;
		/** Its foes' variant: one of these two or between them. */
		std::array<int32, 2> Variants{};
		/** How many in all (below 0: without end), in each lot, and at most at a time (none: as many as there are in all). */
		int32 All = 1;
		int32 Lot = 1;
		int32 AtOnce = 1;
		/** The steps before the first lot, between two, and between the foes of one (0: all in one step). */
		int32 First = 0;
		int32 Between = 0;
		int32 Each = 0;
		/** The first lot waits for room as the others do. */
		bool bFirstWaits = false;
		/** It goes as soon as it has sent the last, not when the last it sent has gone. */
		bool bGoesWhenDone = false;
		/** It sends no lot of itself: whoever has it tells it to. */
		bool bOnlyWhenTold = false;
		/** How far beside its place by chance each comes, across and down. */
		std::array<int32, 2> Strewn{};
		std::vector<FClassicShape> Shapes;
	};

	/** Sends foes as a battle goes on, lot after lot, until it has sent all it has or is taken away. */
	class FClassicGenerator : public FClassicActor
	{
	public:
		PSYPHERCORE_API FClassicGenerator(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicSending& InSending);

		/** The time for a lot has come, and there is room for a whole one; one begins at once if there is; one is being sent. */
		bool IsDue() const;
		void SendLot();
		bool IsSending() const { return Part() == Sends; }
		/** A whole lot has room beside those of the others that are still there; and how many those are. */
		bool HasRoom() const { return Sending.Lot <= Room(); }
		int32 StillThere() const { return static_cast<int32>(Sent.size()); }
		/** What its next lots are. */
		void Tell(const FClassicSending& Next) { Sending = Next; }
		/** Another kind from here on, and one of it at once, unless none is left to send or there is no room (null). */
		void SendsNow(uint16 Kind, int32 Variant)
		{
			Sending.Kind = Kind;
			Sending.Variants = {Variant, 0};
		}
		FClassicFoe* SendOneNow();

	protected:
		/** The lot goes out, one after another; true once it has. */
		virtual bool SendsLot();
		int32 SentOfLot() const { return LotSent; }

		FClassicSending Sending;

	private:
		/** One is out, where it is to be and as fast as it is to go. */
		virtual void HasSent(FClassicFoe&) {}

		enum EPart : uint8 { WaitsAtFirst, WaitsBetween, Sends };

		void Act() override;
		int32 Room() const { return Sending.AtOnce - StillThere(); }
		void BeginLot();
		/** One of the lot; false once there is none to follow: the lot is sent, nothing is left, or there is no room. */
		bool SendOne() { return SendOneNow() != nullptr && ++LotSent != LotNow; }
		/** Where one is to come from its place, and how fast it is to go. */
		std::array<FPoint, 2> Shaped();

		const FClassicFlags& Flags;
		/** Those it sent that are still there. */
		std::vector<std::weak_ptr<const void>> Sent;
		/** Where she was as the lot began, how many the lot is, and how many of it have been sent. */
		FPoint About{};
		int32 LotNow = 0;
		int32 LotSent = 0;
	};
}
