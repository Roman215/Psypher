#pragma once

#include "Simulation/Classic/ClassicCamera.h"
#include "Simulation/Classic/ClassicFade.h"
#include "Simulation/Classic/ClassicFoe.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Support/ClassicPlay.h"
#include "Support/ClassicQuietFight.h"

namespace Psypher::Tests
{
	/** One of Classic's players (Gwendolyn, when none is named), led by a pad, and a foe (or up to three) left to their own plans, on the flat ground. */
	struct FEncounter
	{
		static constexpr float Beyond = 100.0f;
		/** What the floor of an area is: the view keeps over it, and nobody drops through. */
		static constexpr uint32 AreasFloor = 4;

		FClassicWorld World;
		FClassicFlags Flags;
		FClassicPad Pad;
		FClassicPlayer* Her = nullptr;
		/** What is seen, where that is asked (else none: null). */
		FClassicCamera* Camera = nullptr;
		/** The colour that who leads it lays over all that is seen. */
		FClassicFade Screen;
		/** A fight whose view goes where those who fight have it go. */
		struct FViewedFight final : FQuietFight
		{
			void ShakeView(const FCameraShakeWave& Wave) override { View->ShakeToo(Wave); }
			void LookTo(const FClassicLook& Look) override { View->LookTo(Look); }
			void LookAside(const std::array<float, 2>& At, float Share) override { View->LookAside(At, Share); }
			bool LooksBack() override { return View->LooksBack(); }

			FClassicCamera* View = nullptr;
		};
		FViewedFight Viewed;
		/** Her and the foes, as they came; and after the first step what one of many parts is made of. */
		std::vector<const FClassicActor*> First;
		struct FAilsComing { int32 Step = 0; int32 Who = 0; int32 Which = 0; int32 Degree = 0; };
		/** What comes in place of an ailment that gives its body so much life, all it has. */
		static constexpr int32 LifeComes = 100;
		/** What comes in place of an ailment that leaves its body so many hundredths of all its life. */
		static constexpr int32 LifeStays = 101;
		/** What comes in place of an ailment that lets its body bear so much shock already. */
		static constexpr int32 ShockComes = 102;
		/** What comes in place of an ailment that gives its body a state. */
		static constexpr int32 StateComes = 103;
		std::vector<FAilsComing> Coming;

		FEncounter(std::function<FClassicArt(const FClassicArtFiles&)> FindArt, const std::string& Words, std::array<uint16, 3> Kinds, int32 Variant, float Apart,
			std::array<int32, 2> Levels, std::string_view Whom = {}, int32 SeenIn = 0)
		{
			const auto IsAmong = [&Kinds](uint16 Kind) { return std::ranges::find(Kinds, Kind) != Kinds.end(); };
			const bool bOnCoils = IsAmong(ClassicFoeKinds::Leavanthan), bAtCauldron = IsAmong(ClassicFoeKinds::Cauldron);
			// Velvet hangs from her hooks, and lets her chains through, over a ground as high as her area's.
			const float Height = IsAmong(ClassicFoeKinds::Velvet) ? 100.0f : 1000.0f;
			SetWords(Flags, Words);
			PlayOnFlatGround(World, std::move(FindArt), Height);
			World.Bounds = {0.0f, -1e6f, World.Width, 2000.0f};
			if (bOnCoils) { GoAboutHisTower(); }
			else if (SeenIn != 0 || bAtCauldron)
			{
				World.Area = bAtCauldron ? ClassicArea::Quaking : SeenIn;
				World.bGoesRound = true;
				LookOn();
			}
			if (bAtCauldron)
			{
				FClassicArea Area = FlatGround(Height);
				Area.Lanes[0].Floors[0].Kind = AreasFloor;
				World.Floors = FClassicFloors(Area);
				Viewed.View = Camera;
				World.Fight = &Viewed;
			}
			Her = &AddPlayer(World, Pad, Flags, MakerOf(Whom));
			Her->Place = bOnCoils ? OverCoil(static_cast<std::size_t>(Apart)) : FClassicActor::FPoint{5000.0f, Height};
			if (Camera != nullptr)
			{
				Camera->Leader = Her;
				Camera->Place = Her->Place;
			}
			World.Played = Her;
			World.Camera = Her->Place;
			// What Onyx sends goes once it is out of sight: for him a view goes along with her.
			if (IsAmong(ClassicFoeKinds::Onyx))
			{
				World.IsOutOfSight = [this](const std::array<float, 4>& Box)
				{
					constexpr float OverHer = 100.0f;
					constexpr std::array<float, 2> Half{400.0f, 224.0f};
					const std::array<float, 2> Middle{Her->Place[0], Her->Place[1] - OverHer};
					return Box[2] - Middle[0] < -Half[0] || Half[0] < Box[0] - Middle[0] || Box[3] - Middle[1] < -Half[1] || Half[1] < Box[1] - Middle[1];
				};
			}
			for (const uint16 Kind : Kinds)
			{
				if (Kind == 0) { continue; }
				// The ground is the end of a flinge.
				const float Over = Kind == ClassicFoeKinds::Flinge ? 200.0f : 0.0f;
				// A valkyrie that comes with a leader is no leader herself.
				const bool bLed = Kind == ClassicFoeKinds::Valkyrie && World.Actors().size() > 1;
				std::unique_ptr<FClassicFoe> Made = MakeClassicFoe(World, Flags, Kind, bLed ? 0 : Variant);
				if (Kind == ClassicFoeKinds::Brigand || Kind == ClassicFoeKinds::Ordyne || Kind == ClassicFoeKinds::Vulcan || Kind == ClassicFoeKinds::Mercedes)
				{
					Made->ChooseFirst();
				}
				World.Add(std::move(Made)).Place = {5000.0f + Apart, Height - Over};
				Apart += Beyond;
			}
			for (const auto& Each : World.Actors())
			{
				// What one brought with it is of its area's levels.
				if (Each.get() == Camera || Each->Parent != nullptr) { continue; }
				First.push_back(Each.get());
				Each->AsCharacter()->SetLevels(Levels[0], Levels[1]);
			}
		}

		/** Leavanthan's own area: a ring with nothing to stand on but his coils, seen as he has it seen. */
		void GoAboutHisTower()
		{
			constexpr float Width = 4800.0f, Height = 219.0f;
			constexpr std::array<float, 4> Ends{-100000.0f, -5456.0f, 100000.0f, 122.0f};
			FClassicArea Area = FlatGround(Height);
			Area.Width = Area.Lanes[0].Floors[0].To[0] = Width;
			Area.Lanes[0].Floors[0].Kind = AreasFloor;
			World.Floors = FClassicFloors(Area);
			World.Width = Width;
			World.bGoesRound = true;
			World.Area = ClassicArea::Groundless;
			World.Bounds = Ends;
			LookOn();
		}
		/** All is seen as the game's own camera has it, which goes with her. */
		void LookOn()
		{
			World.OnScreen = [this](const std::array<float, 2>& At)
			{ return std::array{(At[0] - World.View[0]) * World.Zoom, (At[1] - World.View[1]) * World.Zoom}; };
			World.FromScreen = [this](const std::array<float, 2>& At)
			{ return FromView(World.View, World.Zoom, At); };
			World.IsOutOfSight = [this](const std::array<float, 4>& Box)
			{
				const std::array<float, 2> Half{400.0f / World.Zoom, 224.0f / World.Zoom};
				return Box[2] - World.View[0] < -Half[0] || Half[0] < Box[0] - World.View[0] || Box[3] - World.View[1] < -Half[1] || Half[1] < Box[1] - World.View[1];
			};
			Camera = static_cast<FClassicCamera*>(&World.Add(std::make_unique<FClassicCamera>(World)));
			Camera->Bounds = World.Bounds;
			World.Screen = &Screen;
		}
		/** A place from which she comes down onto one of them. */
		static FClassicActor::FPoint OverCoil(std::size_t Which)
		{
			constexpr float Falls = 200.0f;
			constexpr std::array<FClassicActor::FPoint, 11> Coils{{{2600.0f, -4900.0f}, {2380.0f, -3800.0f}, {2200.0f, -3000.0f}, {2380.0f, -2200.0f}, {2200.0f, -1400.0f},
				{2380.0f, -600.0f}, {1645.0f, -122.0f}, {1645.0f, -122.0f}, {-1599.0f, -122.0f}, {-1599.0f, -122.0f}, {88.0f, -122.0f}}};
			return {Coils[Which][0], Coils[Which][1] - Falls};
		}

		/** One of the first, as long as it is there. */
		FClassicCharacter* Who(int32 Number) const
		{
			const auto Is = std::ranges::find(World.Actors(), First[static_cast<std::size_t>(Number)], [](const auto& Each) { return Each.get(); });
			return Is == World.Actors().end() ? nullptr : (*Is)->AsCharacter();
		}

		void CountParts()
		{
			for (const auto& Each : World.Actors())
			{
				const FClassicCharacter* const Whose = Each->Parent != nullptr ? Each->Parent->AsCharacter() : nullptr;
				const FClassicFoe* const Foe = Whose != nullptr ? Whose->AsFoe() : nullptr;
				if (Foe != nullptr && (Foe->Kind() == ClassicFoeKinds::Galon || Foe->Kind() == ClassicFoeKinds::Darkover || Foe->Kind() == ClassicFoeKinds::Leavanthan
					|| Foe->Kind() == ClassicFoeKinds::Cauldron)) { First.push_back(Each.get()); }
			}
		}

		std::string Line() const
		{
			const auto Bears = [](const FClassicCharacter& Who)
			{
				uint32 Ails = 0;
				for (uint32 Which = 0; Which < 7; ++Which) { Ails |= static_cast<uint32>(Who.Ailment(static_cast<EClassicAilment>(Which))) << Which * 2; }
				char Text[96];
				std::snprintf(Text, sizeof(Text), " life=%d calm=%d shock=%d unrest=%d ails=%x", Who.Life(), Who.CalmFor(), Who.ShockBorne(),
					Who.Restless(), Ails);
				return std::string(Text);
			};
			char Stone[64];
			std::snprintf(Stone, sizeof(Stone), " stock=%d learnt=%d level=%d", Her->Stock(), Her->Experience(), Her->StrengthLevel());
			std::string Told = TellPlayer(*Her) + Bears(*Her) + Stone, Lights;
			for (const auto& Actor : World.Actors())
			{
				const FClassicCharacter* Each = Actor->AsCharacter();
				if (Each == Her) { continue; }
				const uint16 Kind = Each != nullptr && Each->AsFoe() != nullptr ? Each->AsFoe()->Kind() : uint16{0};
				if (Kind != 0 && Each->bHidden && (Kind == ClassicFoeKinds::LeavanthanPart || Kind == ClassicFoeKinds::CauldronPart)) { continue; }
				char Text[256];
				// Who sends foes has nothing to show.
				if (Each == nullptr && (!Actor->Name.empty() || (!Actor->Mote && Actor->Picture.Sprite.Set == nullptr))) { continue; }
				if (Each == nullptr && !Actor->Mote)
				{
					std::snprintf(Text, sizeof(Text), " | light x=%.9g y=%.9g seen=%.9g", Actor->Place[0], Actor->Place[1], Actor->Fade);
					Lights += Text;
					continue;
				}
				if (Each == nullptr)
				{
					std::snprintf(Text, sizeof(Text), " | phozon x=%.9g y=%.9g dx=%.9g dy=%.9g seen=%.9g", Actor->Place[0], Actor->Place[1],
						Actor->Speed[0], Actor->Speed[1], Actor->Mote->Opacity);
					Told += Text;
					continue;
				}
				std::snprintf(Text, sizeof(Text), " | x=%.9g y=%.9g dx=%.9g dy=%.9g side=%g anim=%d state=%d stands=%d", Each->Place[0], Each->Place[1],
					Each->Speed[0], Each->Speed[1], Each->Side, Each->Animation(), Each->State(), Each->bStands);
				Told += Text + Bears(*Each);
			}
			return Told + Lights;
		}

		/** "30:1:0:2 ...": what comes to ail whom before which step: at 30 the foe is poisoned in the second degree. */
		void AilsComing(const std::string& Text)
		{
			std::istringstream Each(Text);
			for (FAilsComing Next; Each >> Next.Step;)
			{
				for (int32* Part : {&Next.Who, &Next.Which, &Next.Degree})
				{
					char Colon = 0;
					Each >> Colon >> *Part;
				}
				Coming.push_back(Next);
			}
		}

		/** Step by step, with the cross that takes in the menus or the circle. */
		template <typename FTell>
		void Play(const std::string& Script, FTell&& Tell, bool bCrossTakes = true)
		{
			int32 Index = 0;
			for (const FPadState& Held : Tests::Script(Script))
			{
				for (const FAilsComing& Each : Coming)
				{
					FClassicCharacter* Whom = Each.Step == Index ? Who(Each.Who) : nullptr;
					if (Whom == nullptr) { continue; }
					if (Each.Which == LifeComes) { Whom->HaveLife(Each.Degree); }
					else if (Each.Which == LifeStays) { Whom->HaveLife(Whom->MostLife(), Whom->MostLife() * Each.Degree / 100); }
					else if (Each.Which == ShockComes) { Whom->BearShock(Each.Degree); }
					else if (Each.Which == StateComes) { Whom->SetState(static_cast<uint8>(Each.Degree)); }
					else { Whom->SetAilment(static_cast<EClassicAilment>(Each.Which), Each.Degree); }
				}
				Pad.TakeButtons(Flags);
				Pad.Advance(Held, bCrossTakes);
				World.Step(false);
				Screen.Step(false);
				World.Settle(false);
				World.Show(false);
				if (Index == 0) { CountParts(); }
				Tell(Index++);
			}
		}
	};
}
