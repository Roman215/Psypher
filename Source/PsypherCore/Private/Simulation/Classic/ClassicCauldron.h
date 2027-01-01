#pragma once

#include "Simulation/Classic/ClassicFoes.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Classic/Data/ClassicFoeData.h"

#include <array>
#include <cstddef>
#include <span>

namespace Psypher::Simulation
{
	class FClassicCauldron;

	/**
	 * What the Cauldron is made of: its eye, its arms, the tentacles about it, the engines, and the core that comes out of it. It puts each where
	 * its drawing has a mark for it, and they are drawn, and strike, as it goes on itself.
	 */
	class FClassicCauldronPart : public FClassicFoe
	{
	public:
		enum EIs : uint8 { Eye, FirstArm, LastArm = 4, FirstTentacle, LastTentacle = 0xD, FirstEngine, LastEngine, Core, HowMany };
		/** What they all may be in; the eye has more of its own. */
		enum EDoing : uint8 { IsAbout = 0, Staggers = 6, IsBroken = 7, ComesBack = 0xE };

		FClassicCauldronPart(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCauldron& InOf, uint8 InIs);

		/** It has no life left and breaks, unless it is broken or only just comes back. */
		void Breaks();
		/** It has all its life again. */
		void Mends();
		/** It faces a way, and what it shows begins anew. */
		void ShowsAnew(float Towards);
		using FClassicFoe::Restart;

	protected:
		void Reflect() override;
		bool Carry(uint8 What) override;
		void Choose() override {}
		void Struck(FClassicCharacter* By) override;
		int32 HeardAsStruck(int32 Sound) const override;
		int32 Shown(int32 Index) const override;

		/** Its own part in what they all may be in, and whatever else it may be in. */
		virtual void BeAbout();
		virtual void ComeBack();
		virtual void BeElse(uint8) {}

		FClassicCauldron& Of;

	private:
		bool IsArm() const { return FirstArm <= Is && Is <= LastArm; }
		bool IsEngine() const { return Is == FirstEngine || Is == LastEngine; }
		/** An arm lies in wait for her on its side, and strikes; an engine fires now and then; the rest goes with the body's drawing. */
		void Reach();
		void Fire();
		void GoWithBody();

		uint8 Is;
	};

	/** How a blow on a tentacle is heard. */
	constexpr int32 OfTentacle = 0x271;

	/** Its eye, which shoots at her and draws in phozons, and whose end lays the Cauldron on its back. */
	class FClassicCauldronEye final : public FClassicCauldronPart
	{
	public:
		enum EOwn : uint8 { Rests = 8, Shoots, ShootsFive, Bursts, Dies, IsShown };

		FClassicCauldronEye(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCauldron& InOf) : FClassicCauldronPart(InWorld, InFlags, InOf, Eye) {}

		FPoint PhozonsGoTo() const override;
		/** A phozon comes from far over it. */
		void CallsPhozon();
		/** The view goes to it. */
		static void LooksAt(FClassicWorld& World, const FPoint& At);

	private:
		/** It draws phozons to the end of a step in which it began to do something else. */
		void Ask() override
		{
			FClassicCauldronPart::Ask();
			bDrawsPhozons = false;
		}
		void Reflect() override;
		void Struck(FClassicCharacter* By) override;
		void Forget(const FClassicCharacter& Gone) override;
		void BeAbout() override;
		void ComeBack() override;
		void BeElse(uint8 What) override;

		/** Dead: the Cauldron falls, unless it lies there already, and its arms break. */
		void IsBeaten();
		void Rest();
		void Shoot();
		void ShootFive();
		void Burst();
		void Die();
		void IsSeen();
		/** A ring of light that closes in on it, now and then as it gathers what it shoots with. */
		void Gathers();
		void LetsShotGo();
		void LetsFiveGo();
		/** The light of its blast, over all that is seen; and the sign that came before it is gone. */
		void Lights();
		void EndsSign();
		/** A line stands in the middle until it is taken back (0). */
		void Warns(int32 Message) const;

		/** Where the phozons go that it draws. */
		FPoint Draws{};
		/** The shots of a round that are gone; the steps until the next round, and the rounds since it rested. */
		int32 Shots = 0, Waits = 0, Rounds = 0;
		/** The game has shown her where it is. */
		bool bWasShown = false;
		/** The way the first of the next five goes. */
		float Fan = 0.0f;
		class FClassicFallenEye* Fallen = nullptr;
	};

	/** The eye as it has fallen off, which the view follows. */
	class FClassicFallenEye final : public FClassicFoe
	{
	public:
		FClassicFallenEye(FClassicWorld& InWorld, const FClassicFlags& InFlags);

		bool IsDown() const { return bDown; }

	private:
		bool Carry(uint8) override;
		void Choose() override {}

		bool bDown = false;
	};

	/** What its eye shoots: it bursts on the ground or on whom it meets. */
	class FClassicCauldronShot final : public FClassicFoe
	{
	public:
		FClassicCauldronShot(FClassicWorld& InWorld, const FClassicFlags& InFlags);

	private:
		enum EDoing : uint8 { Flies, BurstsBelow, BurstsHere };

		bool Carry(uint8 What) override;
		void Choose() override {}
		void Struck(FClassicCharacter*) override;
	};

	/** A tentacle that goes beneath the ground after her and comes up under her, while the Cauldron lies there. */
	class FClassicCauldronFoot final : public FClassicFoe
	{
	public:
		FClassicCauldronFoot(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicCauldron& InOf);

		/** It goes for good. */
		void Leaves() { SetState(Sinks); }

	private:
		enum EDoing : uint8 { GoesAfterHer, IsStruck, Sinks };
		enum EPart : uint8 { Aims, Creeps = 2, IsUp, GoesDown = 5 };

		void Reflect() override;
		bool Carry(uint8 What) override;
		void Choose() override {}
		void Struck(FClassicCharacter* By) override;
		int32 HeardAsStruck(int32) const override { return OfTentacle; }
		void GoAfterHer();
		void Creep();

		const FClassicCauldron& Of;
		/** How often it has gone past her before it comes up. */
		int32 Feints = 0;
	};

	/**
	 * The Cauldron, Ragnanival's machine of the last book: it runs at her until its eye is beaten and lies on its back for a while then, with its
	 * core out as it gets up again. Whatever of it is struck takes of its own life too, and the last of that ends it all.
	 */
	class FClassicCauldron final : public FClassicFoe
	{
	public:
		using FPart = FClassicCauldronPart;
		enum EDoing : uint8 { Runs, RunsOpen, Falls, LiesThere, TurnsUp, Rises };
		enum EBlows : std::size_t { OfFirstArm, OfShot = 4, OfBlast, OfFootComing, OfFoot, OfEngine, OfBody };
		static constexpr std::size_t HowManyFeet = 2;

		FClassicCauldron(FClassicWorld& InWorld, const FClassicFlags& InFlags);

		bool LiesOnBack() const { return Form == EForm::OnBack; }
		/** It loses as much as was taken of a part, but for the last of its life: with no more than that all is over. */
		void Loses(int32 Much);
		void BreakArms();
		int32 ArmsLeft() const;
		/** Its feet go; and more may come, or none. */
		void SendFeetAway();
		void LetFeetCome(bool bCome) { bFeetCome = bCome; }
		const std::array<FClassicCauldronFoot*, HowManyFeet>& TheFeet() const { return Feet; }
		/** Its eye has fallen off: it stays as it lies. */
		void EndsForGood()
		{
			LifeLeft = 0;
			SetState(StaysDead);
		}

	private:
		enum class EForm : uint8 { OnBack, Whole, Open };

		void ComesToBe() override;
		void Reflect() override;
		bool Carry(uint8 What) override;
		void Choose() override {}
		void Struck(FClassicCharacter*) override;
		void Forget(const FClassicCharacter& Gone) override;
		void AnimationSet() override;
		std::span<FClassicPicture* const> Over() override { return Held; }
		void ShowOver(bool bHeld) override;

		/** All of them but the core where its drawing has them. */
		void PutParts();
		void ShowLimbs(bool bShown);
		void MendArms();

		void Run();
		void RunOpen();
		void GoDown();
		void LieThere();
		void TurnUp();
		void Rise();
		/** Ahead on its wheels; the ground shakes as each comes down. */
		void Roll();
		void LetFootCome();

		std::array<FPart*, FPart::HowMany> Parts{};
		FClassicCauldronEye* ItsEye = nullptr;
		std::array<FClassicCauldronFoot*, HowManyFeet> Feet{};
		/** The frame from which on the place of one that is gone is another's: it ends in its own next turn, after his. */
		std::array<uint32, HowManyFeet> FreeFrom{};
		/** What of it is drawn besides, over it: the nearer half, and what is before that. */
		std::array<FClassicPicture, 2> Halves;
		std::array<FClassicPicture*, 2> Held{&Halves[0], &Halves[1]};
		bool bHalvesShown = true;
		EForm Form = EForm::OnBack;
		bool bFeetCome = true;
	};
}
