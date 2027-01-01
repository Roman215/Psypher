#pragma once

#include "Simulation/Classic/ClassicCharacter.h"
#include "Simulation/Classic/ClassicItems.h"

#include <span>
#include <vector>

namespace Psypher::Simulation
{
	/** An item that lies about: it falls, rebounds and comes to rest, and may be taken by whoever stands over it. */
	class PSYPHERCORE_API FClassicItem : public FClassicCharacter
	{
	public:
		/** No more than this many lie about at once. */
		static constexpr std::size_t Most = 30;

		FClassicItem(FClassicWorld& InWorld, const FClassicFlags& InFlags, const FClassicCarried& InWhat);

		FClassicItem* AsItem() final { return this; }
		const FClassicCarried& What() const { return Is; }

		/** One let fall by somebody, up from where they are; the oldest is gone then when there are too many (no such item: null). */
		static FClassicItem* LetFall(FClassicWorld& World, const FClassicFlags& Flags, const FClassicActor& By, uint16 Item, int32 Degree);
		/** A thing by its number that comes to be somewhere of itself, looking to a side: what is spoilt is seen to wither first. */
		static FClassicItem& Comes(FClassicWorld& World, const FClassicFlags& Flags, uint8 Thing, const FPoint& At, float Towards);
		/** One that a player puts down where it is in her hand; or that is struck out of it (by nobody: null). */
		static FClassicItem& PutDown(FClassicWorld& World, const FClassicFlags& Flags, const FClassicCarried& What, const FPoint& At);
		static void StruckOut(FClassicWorld& World, const FClassicFlags& Flags, const FClassicCarried& What, const FPoint& At, const FClassicCharacter* By);
		/** One a seller holds up in its hand among its goods, unseen until it is the one marked. */
		static FClassicItem& HeldUp(FClassicWorld& World, const FClassicFlags& Flags, FClassicActor& By, const FClassicCarried& What);
		/** One a seller gives, from where it stands: it lies about at once and is not counted among the oldest. */
		static FClassicItem& Given(FClassicWorld& World, const FClassicFlags& Flags, const FClassicCarried& What, const FPoint& At);
		/** A bottle a player throws from her hand: it turns as it flies, and where it comes down the mix in it works and it bursts. */
		static void Thrown(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter& By, const FClassicCarried& What, const FPoint& At);
		/** Whether a mix thrown does its work where it comes down, as far as that is known. */
		static bool WorksThrown(int32 Mix);
		/** Each item that lies about but the coins becomes one of another, where it was and looking right. */
		static void AllBecome(FClassicWorld& World, const FClassicFlags& Flags, uint16 Item);
		/** One made by mixing: it stands on the screen where it was mixed, on a layer of the screen's, unseen, until it comes down. */
		/** One shown on a menu, on a layer of the screen's at a place there, held up by somebody so that it stays as it is. */
		static FClassicItem& Shown(FClassicWorld& World, const FClassicFlags& Flags, FClassicActor& By, const FClassicCarried& What, const FPoint& At, uint8 ScreenLayer);
		static FClassicItem& Mixed(FClassicWorld& World, const FClassicFlags& Flags, const FClassicCarried& What, const FPoint& OnScreen, uint8 ScreenLayer);
		/** It comes down at a place in the world, on a layer there, and is seen, so many phozons let go from it; then it lies about
		 * among the rest. */
		void ComesDown(const FPoint& At, uint8 OnLayer, int32 Phozons);

		std::span<FClassicPicture* const> Over() override;
		/** Not while it flies from a throw, nor while it is held up. */
		bool MayBeTaken() const { return bMayBeTaken && Holder == nullptr; }
		/** It is held up in somebody's hand and stays there, unmoved by anything else, until it is let be (nobody). */
		void HeldBy(FClassicActor* By) { Holder = By; }

	protected:
		void Do() override;
		void Struck(FClassicCharacter* By) override;
		void Prepare(bool bHeld) override;
		void ShowOver(bool bHeld) override;

	private:
		static FClassicItem& Lies(FClassicWorld& World, const FClassicFlags& Flags, const FClassicCarried& What, const FPoint& At);
		/** How it withers (it does not: -1). */
		int32 Withering() const;
		/** The oldest are gone when there are too many. */
		static void KeepTo(FClassicWorld& World);
		void FallsAndRebounds();
		/** Its drawing as a coin: another in the air than on the ground. */
		void Turns();
		void Flies();
		void Works();
		/** A draught of it gone as it breaks: none left, it is gone too. */
		void Bursts();

		FClassicCarried Is;
		/** How many had been let fall before it. */
		uint32 Order = 0;
		bool bMayBeTaken = true;
		/** The tens of what is in a phial, over it. */
		FClassicPicture Tens;
		FClassicPicture* const OverIt[1] = {&Tens};
	};

	/** A thing a player has thrown: it flies straight on and strikes who is in its way, until it fades. Struck itself, it flies back
	 * on the other side. */
	class PSYPHERCORE_API FClassicThrown final : public FClassicCharacter
	{
	public:
		/** Cores and the like; what breaks as it strikes something; and bones. */
		enum class EKind : uint8 { Core, Breaks, Bone };

		static void Throw(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter& By, const FClassicCarried& What, const FPoint& At);

		FClassicThrown(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter& By, EKind InKind);

	private:
		void Do() override;
		void Struck(FClassicCharacter* By) override;

		EKind Of;
	};

	/** A chest, out of which its blows let what it holds: one a foe leaves as it goes, which does not stay for ever, or one of what a
	 * battle brings by its rank, which stays. */
	class PSYPHERCORE_API FClassicChest final : public FClassicCharacter
	{
	public:
		/** Over whom it is, or of a battle won. */
		enum class EOf : uint8 { Dead, Battle };

		/** A little over who has died. */
		static FClassicChest& Come(FClassicWorld& World, const FClassicFlags& Flags, const FClassicActor& Dead);
		/** A battle's: somewhere ahead of her and over her, whence it falls to the ground. */
		static FClassicChest& Won(FClassicWorld& World, const FClassicFlags& Flags, const FClassicActor& Her);
		void Hold(uint16 Item, int32 Count, int32 Degree) { Holds.push_back({Item, Count, Degree}); }

		FClassicChest(FClassicWorld& InWorld, const FClassicFlags& InFlags, EOf InOf = EOf::Dead);

		bool IsChest() const override { return true; }
		bool IsWon() const { return Of == EOf::Battle; }

	private:
		enum EDoes : uint8 { Rests, IsStruck, FliesOpen, Opens };

		void Do() override;
		void Struck(FClassicCharacter* By) override;
		void LiesOrFalls();
		void IsThrown();
		/** A battle's chest struck: shaken along the ground, or tossed up; broken open by its last blow either way. */
		void IsShaken();
		void IsTossed();
		void GivesAll();

		struct FHeld
		{
			uint16 Item;
			int32 Count;
			int32 Degree;
		};
		std::vector<FHeld> Holds;
		EOf Of;
		/** The steps it stays there yet, and from each blow on (for good: less than 1). */
		int32 Stays = 0;
		int32 StaysStruck = 0;
	};
}
