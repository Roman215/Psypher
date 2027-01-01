#pragma once

#include "Presentation/Classic/ClassicFigures.h"
#include "Simulation/Classic/ClassicChain.h"

#include <array>
#include <memory>
#include <optional>

namespace Psypher::Simulation
{
	class FClassicCharacter;
	class FClassicFoe;
	class FClassicPlayer;
	class FClassicWorld;
}

namespace Psypher::Presentation
{
	struct FClassicLabels;

	/** How she stands, as her gauge tells it. */
	struct FClassicStanding
	{
		int32 Life = 0, MostLife = 0;
		/** The figure on her stone, and how full its bar is. */
		int32 Stone = 0;
		float StoneShare = 0.0f;
		/** Her levels, from 1, and how much of the next ones she has. */
		int32 LifeLevel = 1, StrengthLevel = 1;
		float LifeLevelShare = 0.0f, StrengthLevelShare = 0.0f;
		float PowShare = 0.0f;
		bool bPowSpent = false;
		/** Her bar is of shots, which light up as she is about to let one go. */
		bool bHasShots = false, bLetsGo = false;
		/** The phozons about, where they are told. */
		std::optional<int32> Phozons;

		PSYPHERCORE_API static FClassicStanding Of(const Simulation::FClassicPlayer& Her);
	};

	/** How she stands, in a corner of the screen: her life and her power, what her stone holds, and her two levels. */
	class FClassicHerGauge
	{
	public:
		/** The phozons about are told at the other side of the screen, and so with a pen of their own. */
		PSYPHERCORE_API FClassicHerGauge(const FClassicPen& InPen, const FClassicPen& InPenOfAbout);
		explicit FClassicHerGauge(const FClassicPen& InPen) : FClassicHerGauge(InPen, InPen) {}

		/** A step of it; `Frame` is the area's. True as the figure on her stone has risen. */
		PSYPHERCORE_API bool Step(const FClassicStanding& Her, uint32 Frame, Simulation::FLibraryRand& Random);
		PSYPHERCORE_API void Draw(FDisplayList& List);

		/** What it says: what is left of her life, all of it, the hundreds of her stone, the levels of her life and her strength. */
		enum EFigures : uint8 { Life, MostLife, Hundreds, LifeLevel, StrengthLevel, About, FiguresCount };
		const FClassicFigures& Says(EFigures Which) const { return Figures[Which]; }
		/** Its parts as they lie over each other; and how full one that is a bar is. */
		enum EPart : uint8 { Ground, LifeBar, StoneFrame, StoneBar, PowFrame, PowBar, PowFront, LifeLevelBar, StrengthLevelBar, PartCount };
		PSYPHERCORE_API float FullOf(EPart Bar) const;

	private:
		struct FBar
		{
			EPart Part;
			float Share = 0.0f;
		};

		FClassicPen Pen;
		std::array<Simulation::FSprite, PartCount> Parts;
		std::array<FBar, 5> Bars{FBar{LifeBar}, FBar{StoneBar}, FBar{PowBar}, FBar{LifeLevelBar}, FBar{StrengthLevelBar}};
		std::array<FClassicFigures, FiguresCount> Figures;
		/** What lies over the bar of shots is not there while none are left. */
		bool bNoFront = false;
		/** Over the stone's, as it comes to hold more. */
		std::optional<Simulation::FSprite> Flash;
		uint32 Clock = 0;
		/** Her life and the hundreds of her stone as the last step had them (none: there was none). */
		std::optional<std::array<int32, 2>> Before;
	};

	/** What ails her, a row each at the side of the screen: how badly, and how much is left of it. */
	class FClassicAilmentRows
	{
	public:
		static constexpr std::size_t Count = 5;
		enum ERow : uint8 { Dizzy, Flame, Freeze, Poison, Frog };
		/** An ailment as its row tells it: its degree (0: she has it not), and how much of that is left. */
		struct FShown
		{
			int32 Degree = 0;
			float Share = 0.0f;
		};

		PSYPHERCORE_API explicit FClassicAilmentRows(const FClassicPen& InPen);

		PSYPHERCORE_API static std::array<FShown, Count> Of(const Simulation::FClassicCharacter& Her);
		PSYPHERCORE_API void Step(const std::array<FShown, Count>& Upon);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		/** Some of a row is to be seen. */
		bool IsSeen(std::size_t Row) const { return Rows[Row].X != Away; }

	private:
		static constexpr float Away = -96.0f;
		struct FRow
		{
			Simulation::FSprite Ground, Degree, Bar;
			float X = Away, Share = 0.0f;
		};

		FClassicPen Pen;
		std::array<FRow, Count> Rows;
	};

	/** What is left of the life of a battle's bosses, or of the parts of one, as one bar: each one's length lies on after the one's before. */
	class FClassicBossGauge
	{
	public:
		static constexpr std::size_t Count = 8;

		PSYPHERCORE_API explicit FClassicBossGauge(const FClassicPen& InPen);

		/** One more of them, who may be gone at any time, in a place or (none) the first that is free; nobody has two of these. */
		PSYPHERCORE_API void Add(const Simulation::FClassicFoe& Of, std::optional<std::size_t> Place);
		PSYPHERCORE_API void Draw(FDisplayList& List);
		/** What is left of the life of each and all it had, in the places' order (all none: the place was never taken; one who is gone has
		 * nothing left). */
		struct FLife
		{
			int32 Left = 0, Most = 0;
		};
		using FLives = std::array<FLife, Count>;
		PSYPHERCORE_API FLives Lives() const;
		/** Some of them are there yet. */
		PSYPHERCORE_API bool IsUp() const;
		/** The same bar with others' lives on it. */
		PSYPHERCORE_API void Draw(FDisplayList& List, const FLives& Of);
		/** How long the bar is that one's life ends, of `Whole` (none: nobody has the place). */
		PSYPHERCORE_API std::optional<int32> Length(std::size_t Place) const;
		static constexpr int32 Whole = 600;

	private:
		struct FPlace
		{
			std::weak_ptr<const void> There;
			const Simulation::FClassicFoe* Who = nullptr;
			/** All of its life; that of one who is gone still counts. */
			int32 Most = 0;
			Simulation::FSprite Bar;
		};

		void DrawBar(FDisplayList& List, std::size_t Place, int32 Long);

		FClassicPen Pen;
		Simulation::FSprite Ground;
		std::array<FPlace, Count> Places;
	};

	/** Her blows one after another, as they are told. */
	class FClassicChainLine
	{
	public:
		/** `Labels` outlasts it. */
		PSYPHERCORE_API FClassicChainLine(const FClassicPen& InPen, const FClassicLabels& InLabels);

		void Add() { Chain.Add(); }
		int32 Count() const { return Chain.Count(); }
		const Simulation::FClassicChain& Row() const { return Chain; }
		PSYPHERCORE_API void Break();
		/** True as a whole ten is told. */
		PSYPHERCORE_API bool Step(Simulation::FLibraryRand& Random);
		/** A step of a row that is counted elsewhere: how many it is told of now, and how much of them is seen. */
		PSYPHERCORE_API void Follow(int32 Told, float Opacity, Simulation::FLibraryRand& Random);
		void Draw(FDisplayList& List) { Figures.Draw(List); }
		const std::string& Says() const { return Figures.Text(); }

	private:
		void Tell(int32 Blows);
		void Settle(float Opacity, Simulation::FLibraryRand& Random);

		const FClassicLabels& Labels;
		Simulation::FClassicChain Chain;
		/** What was told last of one counted elsewhere. */
		int32 Followed = 0;
		FClassicFigures Figures;
		/** The steps the colour of a whole ten is still seen for, and that. */
		int32 Glows = 0;
		FSpriteColour Glow;
	};

	/** What is left of a body's life, right under it in a view, and of her power over that; `bTwo`: in the colour both are told in. */
	PSYPHERCORE_API void DrawClassicLifeGauge(FDisplayList& List, uint32 View, const std::array<float, 2>& Feet, float Life, std::optional<float> Power, bool bTwo,
		uint8 Opacity = 255);
	/** What is left of the life of each in the area, right under them; hers with her power, if that is wanted. */
	PSYPHERCORE_API void DrawClassicLifeGauges(FDisplayList& List, const Simulation::FClassicWorld& World, const Simulation::FClassicPlayer* Her, bool bTwo);
}
