#pragma once

#include "Presentation/Interface/SpriteWidget.h"
#include "Presentation/Interface/StageCockpit.h"
#include "Presentation/Interface/TextWidget.h"
#include "Presentation/Interface/TimedWidget.h"
#include "Presentation/Interface/ItemWidget.h"
#include "Simulation/Combat/AttachedEffects.h"
#include "Simulation/Interface/GaugeBar.h"

#include <bitset>
#include <map>

namespace Psypher
{
	class FBossGauges;
	struct FRefinedParameters;
}

/** The cockpit's gauges, each made by it and kept by the group of it they stand in. */
namespace Psypher::Presentation
{
	/** How she stands, as her gauge tells it. */
	struct FHerStanding
	{
		int32 HitPoints = 0, MostHitPoints = 0;
		float Power = 0.0f, MostPower = 0.0f, PhozonPoints = 0.0f, MostPhozonPoints = 0.0f;
		int32 Character = 0;
		/** Her level, from 1, and how much of the next one she has. */
		int32 Level = 1;
		float LevelShare = 0.0f;
	};

	/** Her hit points, her POW, her phozon points and her level. */
	class FMainGauge final : public FTimedWidget, public ICockpitGauge
	{
	public:
		explicit FMainGauge(const FInterfaceArtwork& Artwork);
		void Follow(const FCockpitFrame& Frame) override;
		/** Up whatever is played, as Classic's own is. */
		void Stand(const FHerStanding& Her);
		/** It goes on unseen, another in its place. */
		void Hide(bool bHides) { Picture.bHidden = bHides; }
		/** Refined's own reading of her. */
		static FHerStanding Of(const FCockpitFrame& Frame);

	protected:
		void StepOwn() override;

	private:
		void Show(const FHerStanding& Her);
		void ShowHitPoints(const FHerStanding& Her);
		void SoundAlarm(const FCockpitFrame& Frame);
		void ShowPower(const FHerStanding& Her);
		void ShowPhozonPoints(const FHerStanding& Her);
		bool Shows(const FCockpitFrame& Frame);

		FSpriteWidget& Picture;
		FGaugeBar Power;
		int32 SeenHitPoints = 0;
	};

	/** Another level of hers on a shield of its own, as her gauge has the one. */
	class FLevelShield final : public FWidget
	{
	public:
		explicit FLevelShield(const FInterfaceArtwork& Artwork);
		void Show(int32 Level, float Share);

	private:
		FSpriteWidget& Picture;
	};

	/** A count of what she has, up for a while as it changes and as long as she is at her items; away while she mixes, in a
	 * scene and at a counter. */
	class FCountWindow : public FTimedWidget, public ICockpitGauge
	{
	protected:
		explicit FCountWindow() : FTimedWidget(StaysFrames) {}
		/** Whether it stands: for her items, or woken by its count's change (or by `bWoken`), or by the windows' common rule
		 * where it has that one too. */
		bool Stands(const FCockpitFrame& Frame, int32 Count, bool bByPlay = false, bool bWoken = false);

	private:
		static constexpr int32 StaysFrames = 300;
		int32 Seen = 0;
	};

	/** Her phozons. */
	class FPhozonWindow final : public FCountWindow
	{
	public:
		explicit FPhozonWindow(const FInterfaceArtwork& Artwork);
		void Follow(const FCockpitFrame& Frame) override;

	private:
		FSpriteWidget& Picture;
	};

	/** Her purse. */
	class FPurseWindow final : public FCountWindow
	{
	public:
		explicit FPurseWindow(const FInterfaceArtwork& Artwork);
		void Follow(const FCockpitFrame& Frame) override;

	private:
		FTextWidget& Amount;
	};

	/** The items in her bag, of those it holds. */
	class FBagWindow final : public FCountWindow
	{
	public:
		explicit FBagWindow(const FInterfaceArtwork& Artwork);
		void Follow(const FCockpitFrame& Frame) override;

	private:
		FSpriteWidget& Picture;
	};

	/** A bad state as its icon tells it: its levels (0: she has it not), and how much of the last of them is left. */
	struct FStateShown
	{
		int32 Levels = 0;
		float Share = 0.0f;
	};
	/** By the states' numbers. */
	using FStatesShown = std::array<FStateShown, StatusNumber::Count>;
	FStatesShown StatesUpon(const FRefinedPlayer& Player);

	/** The bad states upon her in a row, each opening its place, fading in and closing it again once it is gone. */
	class FStateIcons final : public FWidget, public ICockpitGauge
	{
	public:
		explicit FStateIcons(const FInterfaceArtwork& Artwork);
		void Follow(const FCockpitFrame& Frame) override;
		void Show(const FStatesShown& Upon);

		/** Those that are told of elsewhere are left out. */
		std::bitset<StatusNumber::Count> LeftOut;

	private:
		class FIcon;
		std::vector<FIcon*> Icons;
	};

	/** The blessings upon her in a row of the same kind, which makes way for the bad states. */
	class FBlessingIcons final : public FWidget, public ICockpitGauge
	{
	public:
		explicit FBlessingIcons(const FInterfaceArtwork& Artwork);
		void Follow(const FCockpitFrame& Frame) override;

	private:
		class FIcon;
		std::vector<FIcon*> Icons;
	};

	/** A button's name on its plate. */
	class FButtonLabel final : public FWidget
	{
	public:
		FButtonLabel(const FInterfaceArtwork& Artwork, std::size_t Line);

		FSpriteWidget& Plate;
	};

	/** Oswald's power: how much of it has gathered, ready or let loose, and his second. */
	class FPowerUpGauge final : public FTimedWidget, public ICockpitGauge
	{
	public:
		explicit FPowerUpGauge(const FInterfaceArtwork& Artwork);
		void Follow(const FCockpitFrame& Frame) override;

	private:
		FSpriteWidget &Gathered, &State;
		FButtonLabel& Button;
		FSpriteWidget& Second;
		/** Frames it has followed, which the button's pulse goes by. */
		uint32 Frames = 0;
	};

	/** A boss as its bar tells of it. */
	struct FBossShown
	{
		bool bStands = false, bMain = false;
		std::array<uint8, 4> Colour{0xFF, 0xFF, 0xFF, 0xFF};
		/** Its level, from 1 (none: not told, or as it was last). */
		std::optional<int32> Level;
		int32 Bar = 0, BarMost = 0, Reserve = 0, ReserveMost = 0;
	};
	using FBossesShown = std::array<FBossShown, 4>;
	FBossesShown BossesOf(const FBossGauges& Gauges);

	/** The bosses' gauges, up to four beside each other, the more of them the smaller. */
	class FBossBars final : public FWidget, public ICockpitGauge
	{
	public:
		explicit FBossBars(const FInterfaceArtwork& Artwork);
		void Follow(const FCockpitFrame& Frame) override;
		/** `Pair`: of three, the first of two that stand together. */
		void Show(const FBossesShown& Shown, const std::optional<std::size_t>& Pair, const FRefinedParameters& Parameters);

	private:
		class FBoss;
		std::vector<FBoss*> Bosses;
		/** How many it has made room for, and which two of three stand together. */
		std::size_t InUse = 0;
		std::optional<std::size_t> Paired;
	};

	/** The foes told of as she meets them, in a list at each side of the picture: a row for each kind and level, with how
	 * many of them are left. */
	class FFoeLists final : public FWidget, public ICockpitGauge
	{
	public:
		explicit FFoeLists(const FInterfaceArtwork& InArtwork);
		~FFoeLists() override;
		void Follow(const FCockpitFrame& Frame) override;
		/** The two lists so much farther to their sides. */
		void StandApart(float By);
		/** The stage is left: their rows go with it. */
		void Clear();

	private:
		class FRow;
		class FList;

		const FInterfaceArtwork& Artwork;
		FList &Left, &Right;
		/** The foes on the stage that have been told of, by their arrivals. */
		std::vector<uint32> Told;
		/** The frames it has followed. */
		uint32 Clock = 0;
	};

	/** Her experience over her head as it comes in: how much of the level she has and how much she lacks. */
	class FExperienceWindow final : public FWidget, public ICockpitGauge
	{
	public:
		explicit FExperienceWindow(const FInterfaceArtwork& Artwork);
		void Follow(const FCockpitFrame& Frame) override;

	private:
		FSpriteWidget& Picture;
	};

	/** The gauge at a body's feet: a foe's hit points; or hers, with her POW. */
	class FFeetGauge final : public FSpriteWidget
	{
	public:
		FFeetGauge(const FInterfaceArtwork& Artwork, bool bInHers);
		/** The shares that are left; hers warns of few hit points. */
		void Show(float Points, float InPower = 1.0f);

		/** As it was last shown, for another to draw in its stead. */
		float PointsShare = 0.0f, PowerShare = 0.0f;
		bool bDrawnElsewhere = false;
		const bool bHers;

	protected:
		void DrawOwn(FDisplayList& List, const FPlaced& At) override;
	};

	/** What stands by the bodies on the stage: her hit points and POW at her feet, and what each foe has left at its own. */
	class FSmallGauges final : public FWidget, public ICockpitGauge
	{
	public:
		explicit FSmallGauges(const FInterfaceArtwork& InArtwork);
		void Follow(const FCockpitFrame& Frame) override;

		/** They are drawn as Classic draws its own. */
		bool bOfClassic = false;

	protected:
		void DrawOwn(FDisplayList& List, const FPlaced& At) override;

	private:
		void ShowHers(const FRefinedPlayer& Player);

		const FInterfaceArtwork& Artwork;
		FStageWindow &HerWindow, &FoeWindow;
		FFeetGauge& Hers;
		std::vector<FFeetGauge*> Foes;
	};

	/** What is left of a guard, beside her and every foe while they keep it up. */
	class FGuardGauges final : public FWidget, public ICockpitGauge
	{
	public:
		explicit FGuardGauges(const FInterfaceArtwork& InArtwork) : Artwork(InArtwork) {}
		void Follow(const FCockpitFrame& Frame) override;

	protected:
		void DrawOwn(FDisplayList& List, const FPlaced& At) override;
		void StepOwn() override;

	private:
		struct FOne
		{
			explicit FOne(const FInterfaceArtwork& Artwork);

			FSpriteWidget Picture;
			/** The frames before it opens. */
			int32 Waits;
			bool bKept = true;
		};

		const FInterfaceArtwork& Artwork;
		/** By the bodies' arrivals. */
		std::map<uint32, std::unique_ptr<FOne>> Guards;
	};

	/** The name of the item her crouch would take, over it: dim until it is within her reach. */
	class FReachedItemName final : public FWidget, public ICockpitGauge
	{
	public:
		explicit FReachedItemName(const FInterfaceArtwork& InArtwork);
		void Follow(const FCockpitFrame& Frame) override;

	private:
		const FInterfaceArtwork& Artwork;
		FStageWindow& Window;
		FNamePlate& Plate;
		/** The arrival of the item it names (0: none). */
		uint32 Named = 0;
	};

	/** Over each wild rose she is near, the phozons it has left of all it had; once its hint is gone. */
	class FRoseCounts final : public FWidget, public ICockpitGauge
	{
	public:
		explicit FRoseCounts(const FInterfaceArtwork& InArtwork);
		void Follow(const FCockpitFrame& Frame) override;

	private:
		struct FOne
		{
			FNamePlate* Plate;
			/** The arrival of the rose it counts for (0: none). */
			uint32 Rose = 0;
			bool bKept = false;
		};

		FOne& CountOf(uint32 Rose);

		const FInterfaceArtwork& Artwork;
		FStageWindow& Window;
		std::vector<FOne> Counts;
	};

	/** The hints in their bubbles, each over what it hangs on; none under a screen, nor when the player has put them
	 * off. */
	class FHintBubbles final : public FTimedWidget, public ICockpitGauge
	{
	public:
		explicit FHintBubbles(const FInterfaceArtwork& InArtwork) : Artwork(InArtwork) { Colour.FadeAlphaTo(0, 0); }
		void Follow(const FCockpitFrame& Frame) override;

	protected:
		void DrawOwn(FDisplayList& List, const FPlaced& At) override;
		void StepOwn() override;

	private:
		struct FOne
		{
			FOne(const FInterfaceArtwork& Artwork, int32 Number);

			FSpriteWidget Picture;
			FTextWidget& Words;
			bool bKept = true;
		};

		const FInterfaceArtwork& Artwork;
		/** By the bubbles' serials. */
		std::map<uint32, std::unique_ptr<FOne>> Bubbles;
		bool bCovered = false;
	};
}
