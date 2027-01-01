#pragma once

#include "Foundation/Types.h"
#include "Simulation/Classic/ClassicMixing.h"

#include <array>
#include <list>
#include <optional>

namespace Psypher::Simulation
{
	class FClassicBag;
	class FClassicBagBoard;
	class FClassicBags;
	class FClassicFlags;
	class FClassicPurse;
	class FClassicPad;
	class FClassicWorld;
	class IClassicFight;
	class IClassicSounds;

	/**
	 * What a player looks for in the bag she has open: the things lie in a ring about her hand and are turned until the one she
	 * wants lies before her. It comes when she has asked for it and goes once she has answered. A phial taken from it is mixed:
	 * it is held beside her hand while she looks for what goes with it; and it makes way for the board on which her bags are put
	 * in order, and lies open again after it. At a seller's it is opened to pay out of her purse, or
	 * to sell what she chooses out of her bags.
	 */
	class FClassicItemRing
	{
	public:
		using FPoint = std::array<float, 2>;
		/** What she wants done with what is chosen. */
		enum class EAnswer : uint8 { PutsDown, Uses, Leaves };
		/** What it is opened for: to use what is chosen, to pay a seller, to sell to one. */
		enum class EMode : uint8 { Uses, Pays, Sells };
		/** Whose bags they are, and what is asked of them. */
		struct FHers
		{
			FClassicBags& Bags;
			FClassicPurse& Purse;
			const FClassicPad& Pad;
			const FClassicFlags& Flags;
			/** The way she looks: the ring turns with the hand that turns it. */
			float Side;
			/** Who plays what is heard, and who tells her that something cannot be (nobody: null). */
			IClassicSounds* Sounds;
			IClassicFight* Fight;
			/** Where she mixes, on the screen from its middle: as it comes, and as it follows her hand (her picture shows no hand:
			 * none, it stays); and the layer she is on, which what is made comes down on. */
			FClassicWorld& World;
			FPoint MixesAt;
			std::optional<FPoint> MixingFollows;
			uint8 Layer;
			FClassicBagBoard& Board;
		};
		/** The steps the things take to go on by one place. */
		static constexpr int32 TurnsFor = 10;

		/** It comes with its next step, for that. */
		void Ask(EMode For = EMode::Uses)
		{
			bAsked = true;
			Asked = For;
		}
		EMode Mode() const { return Asked; }
		PSYPHERCORE_API void Step(const FHers& Of);

		/** Nothing of it is there; it lies open; she mixes; it has made way for the board of her bags; and she has answered, whether
		 * it has gone yet or not. */
		bool IsShut() const { return State == EState::Shut; }
		bool IsOpen() const { return State == EState::Open; }
		bool IsMixing() const { return State == EState::Mixes; }
		bool MakesWay() const { return State == EState::MakesWay; }
		bool IsAnswered() const { return State == EState::Shut || State == EState::Closes; }
		EAnswer Answer() const { return Told; }
		/** How far the things have turned, in steps: towards the next place below 0. */
		int32 Turned() const { return Turns; }
		/** How far it has come out, or is in again: of `ComesFor` steps. */
		int32 Out() const { return Clock; }
		static constexpr int32 ComesFor = 4;
		/** Where she mixes, while it is there (it is not: null). */
		const FClassicMixing* Mixing() const { return Mixer ? &*Mixer : nullptr; }
		/** Where she backed out of mixing, still closing as she mixes again. */
		const std::list<FClassicMixing>& EarlierMixings() const { return Earlier; }

	private:
		enum class EState : uint8 { Shut, Comes, Open, Mixes, Closes, MakesWay };
		/** What is heard: nothing to answer, something taken, put down, she leaves it, or asks for the board; at a seller's, up or
		 * down. */
		enum class EHeard : uint8 { Nothing, Takes, PutsDown, Leaves, Board, Up, Down };
		/** The phial is taken; she looks for what goes with it; she has it, and the two are mixed. */
		enum class ELine : uint8 { Opens, Chooses, Mixes };

		/** Its own step, before that of the mixing. */
		void Runs(const FHers& Of);
		/** As it lies open: it hears her, and turns. */
		EHeard Looks(const FHers& Of);
		EHeard Listen(const FHers& Of);
		/** What she does as she looks for what goes with the phial, in the bag that was open as the step began. */
		void Chooses(const FHers& Of, EHeard Heard, const FClassicBag& Bag);
		void Ends(EAnswer With, EState To);
		static void Plays(const FHers& Of, int32 Sound);
		/** The bag it turns: her purse while she pays, else the bag she has open. */
		FClassicBag& Turning(const FHers& Of) const;
		/** At a seller's: she pays, a coin of the kind before her hand at a time; she chooses what to sell, and answers whether. */
		void Pays(const FHers& Of);
		void Sells(const FHers& Of);

		EState State = EState::Shut;
		EAnswer Told = EAnswer::Leaves;
		bool bAsked = false;
		EMode Asked = EMode::Uses;
		/** Selling, she has been asked whether she sells what she chose; and that from this step on. */
		bool bAsksSale = false;
		bool bSaleBegins = false;
		/** It hears nothing in the step it has come to rest in. */
		bool bHears = false;
		int32 Clock = 0;
		int32 Turns = 0;
		/** Which way it turns. */
		int32 Way = 0;
		/** The steps it still says that no more bags can be carried. */
		int32 SaysNoMore = 0;
		/** As it begins to go it is heard. */
		bool bShutHeard = false;
		ELine Line = ELine::Opens;
		/** Once she has mixed or backed out of it, what it does next waits for the next step whenever it changes. */
		bool bChangesWait = false;
		std::optional<FClassicMixing> Mixer;
		std::list<FClassicMixing> Earlier;
	};
}
