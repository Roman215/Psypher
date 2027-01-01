#pragma once

#include "Simulation/Classic/ClassicCharacter.h"

namespace Psypher::Simulation
{
	class FClassicPlayer;

	/** Bursts in a row where a mix came down: each strikes who is in it, with fire or with poison, and while more are to come it makes
	 * the next a little farther on. Or one burst of phozons, where she cast it. */
	class PSYPHERCORE_API FClassicBursts final : public FClassicCharacter
	{
	public:
		enum class EKind : uint8 { Flames, Poison, Phozons };

		/** The first of a row, somebody's (nobody's: null), looking to a side, with so many more to come after it. */
		static FClassicBursts& Burst(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter* By, EKind Kind, const FPoint& At,
			float Towards, int32 More);

		FClassicBursts(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter* By, EKind InKind);

	private:
		void Do() override;

		EKind Of;
		int32 More = 0;
		/** It is drawn as the spells of those whose psypher has the second look. */
		bool bSecondLook = false;
	};

	/** A mist where a mix came down, which comes and goes slowly: one curses by chance whoever is in it, one feeds the trees about it
	 * with all the phozons they ask for. Only a few are about at once; the oldest go. A whirl she casts goes on ahead and strikes whom
	 * it meets; only five of them are about at once, and the first goes. */
	class PSYPHERCORE_API FClassicMist final : public FClassicCharacter
	{
	public:
		enum class EKind : uint8 { Curses, Feeds, Whirls };

		/** One of somebody's (nobody's: null), looking the way they do. */
		static FClassicMist& Rise(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter* By, EKind Kind, const FPoint& At);

		FClassicMist(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter* By, EKind InKind);

		FClassicMist* AsMist() override { return this; }

	private:
		void Do() override;
		void Curses();
		void Feeds();
		void Whirls();

		EKind Of;
		bool bSecondLook = false;
		/** The steps a whirl has been where there is no ground. */
		uint16 Ungrounded = 0;
		/** The steps since it rose. */
		uint32 Age = 0;
		/** It has lasted long enough, and fades away. */
		bool bEnds = false;
	};

	/** A light of frost over all, poured from a mix: while it shines, now and again the first foe that may be frozen is, however far.
	 * A new one puts out the one before, and every such shot goes out with the newest light. */
	class PSYPHERCORE_API FClassicFrost final : public FClassicCharacter
	{
	public:
		static FClassicFrost& Pour(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter& By);

		FClassicFrost(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter& By);

	private:
		void Do() override;
		void Lights();
		void Freezes();
		/** The light's own step, after its shot's: held while the bodies stand still for a blow, as the shot is not. */
		void ShinesOn();

		/** Which of the lights of frost it made (none yet: 0). */
		uint32 Light = 0;
	};

	/** What works on somebody for a time, from a mix they had: it comes about them slowly and goes so, and while it lasts what they
	 * do asks for it by its number. One of a number puts out the one before. */
	class PSYPHERCORE_API FClassicCharm : public FClassicCharacter
	{
	public:
		static FClassicCharm& Cast(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter& On, int32 Number);

		FClassicCharm(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter& On, int32 InNumber);

		const FClassicCharm* AsCharm() const final { return this; }
		int32 Number() const { return Of; }
		/** It has worked long enough, or is used up: it fades away. */
		void WearsOff() { bEnds = true; }
		/** It is the sign of something worn. */
		virtual bool IsWorn() const { return false; }

	protected:
		/** One of other art (none: null), by its drawing there. */
		FClassicCharm(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter& On, int32 InNumber, const FClassicArtFiles* Art,
			int32 Drawing);
		bool Ends() const { return bEnds; }

	private:
		void Do() override;
		/** What its number does while it lasts, and for how long: counted anew as it comes, stays and goes. */
		void Works();

		int32 Of;
		bool bEnds = false;
		/** The part of it in which it last darkened whom it hides. */
		int32 Darkened = -1;
	};

	/** Luck with a blow of hers: all stand still while images of her close in on her; then the blow breaks any guard and strikes
	 * three times as hard, and as it ends, or has struck somebody, luck leaves her. */
	class PSYPHERCORE_API FClassicLuck final : public FClassicCharm
	{
	public:
		static void Strike(FClassicWorld& World, const FClassicFlags& Flags, FClassicPlayer& Her);

		FClassicLuck(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter& Her);

	private:
		void Do() override;
		/** She is covered in white, seen through it once, and it goes, all while the others stand. */
		void Prepare(bool bHeld) override;
		void Shines();
	};

	/** A shadow of her blow, as a charm has her strike: hidden a while where she struck, then playing the blow again as it draws
	 * after her, and gone once it is over. Each blow makes three, each later and darker than the one before. */
	class PSYPHERCORE_API FClassicShadow final : public FClassicCharacter
	{
	public:
		/** The three of a blow she begins, by the animation she strikes it with; without a skill nobody is struck by them. */
		static void Follow(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter& Her, int32 Animation, const FClassicSkill* Skill);

		FClassicShadow(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter& Her, int32 InAnimation, const FClassicSkill* InSkill,
			int32 InHidden);

	private:
		void Do() override;

		int32 Shows;
		const FClassicSkill* Blow;
		/** The steps it is hidden still. */
		int32 Hidden;
	};

	/** The sign of what she wears: it comes from her hand to a corner of the screen, smaller as it nears it, and stays there; it bursts
	 * when what she wears is lost, and fades there as it comes off. What she does asks for its number as for a charm's. */
	class PSYPHERCORE_API FClassicWornSign final : public FClassicCharm
	{
	public:
		/** The sign of a number, come from a place on the screen (from its middle). */
		static FClassicWornSign& Show(FClassicWorld& World, const FClassicFlags& Flags, FClassicPlayer& On, int32 Number, const FPoint& From);

		FClassicWornSign(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicPlayer& On, int32 InNumber);

		bool IsWorn() const override { return true; }

	private:
		void Do() override;

		FClassicPlayer& Wearer;
	};

	class FClassicOrbs;

	/** An orb of fire or of ice that goes round her for its keeper: it comes, turns as she turns, and goes as its last drawing ends
	 * once it has been kept long enough, or at once when it is spent. It strikes nobody and nobody strikes it. */
	class PSYPHERCORE_API FClassicOrb final : public FClassicCharacter
	{
	public:
		enum class EKind : uint8 { Ice, Flames };

		FClassicOrb(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter& By, EKind InKind);
		~FClassicOrb() override;

	private:
		friend class FClassicOrbs;

		void Do() override;
		void GoesRound();

		EKind Of;
		/** Who keeps it, while it is one of theirs. */
		FClassicOrbs* Keeper = nullptr;
		/** It has been kept long enough, and goes as its last drawing ends. */
		bool bGoes = false;
		/** It is spent, and gone after its next step. */
		bool bSpent = false;
	};

	/** The keeper of the orbs a mix poured about her, three at most and all of a kind, which works on her as a charm: it puts them
	 * about her each step, and a blow that would strike her spends one instead and burns or freezes who struck. Orbs of the other
	 * kind put these out first; with none left it is gone. */
	class PSYPHERCORE_API FClassicOrbs final : public FClassicCharm
	{
	public:
		/** One orb more of a kind about her, and its keeper (none when three are about already). */
		static FClassicOrbs* Pour(FClassicWorld& World, const FClassicFlags& Flags, FClassicCharacter& By, FClassicOrb::EKind Kind);

		FClassicOrbs(FClassicWorld& InWorld, const FClassicFlags& InFlags, FClassicCharacter& On, FClassicOrb::EKind InKind);
		~FClassicOrbs() override;

		/** A blow that would strike her: who struck burns or freezes, and the first orb is spent. */
		void TakeBlow(FClassicCharacter& By);
		/** How many orbs it keeps about her. */
		std::size_t Count() const { return Orbs.size(); }

	private:
		friend class FClassicOrb;

		void Do() override;
		void Spend();

		FClassicOrb::EKind Holds;
		/** Its orbs in the order they came; one gone by itself stays counted until it is taken away. */
		std::vector<FClassicOrb*> Orbs;
	};
}
