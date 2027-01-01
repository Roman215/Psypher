#include "CockpitGauges.h"

#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 StatePicture = 0xE4, BlessingPicture = 0xE5, BlessingClock = 0xE6;
		/** How wide an icon's place grows, a step a frame; how far down the blessings make way. */
		constexpr float PlaceWidth = 50.0f, MakesWay = 20.0f;
		constexpr int32 StateFadesIn = 10, StateFadesOut = 30, BlessingStays = 900;
		/** The icons' keyframes by the states' numbers. */
		constexpr int32 StateKeys[] = {1, 2, 3, 0, 4, 5, 0, 6};

		struct FBlessing
		{
			int32 Kind;
			/** Its track of the picture. */
			int32 Track;
		};
		constexpr FBlessing Blessings[] = {{0x10, 5}, {0x11, 8}, {0x12, 6}, {0x13, 14}, {0x14, 16}, {0x15, 17}, {0x16, 20},
			{0x17, 15}, {0x18, 4}, {0x19, 0}, {0x1A, 11}, {0x1B, 24}, {0x1C, 25}, {0x1D, 12}, {0x1E, 22}, {0x1F, 2},
			{EffectKind::FoodInTurn, 26}};

		bool SuffersAny(const FRefinedPlayer& Player)
		{
			for (int32 State = 0; State < StatusNumber::Count; ++State)
			{
				if (Player.HasEffect(StatusNumber::EffectOf(State)))
				{
					return true;
				}
			}
			return false;
		}
	}

	FStatesShown StatesUpon(const FRefinedPlayer& Player)
	{
		constexpr int32 LevelTime = 100;
		FStatesShown Upon;
		for (int32 State = 0; State < StatusNumber::Count; ++State)
		{
			const FAttachedEffect* Effect = Player.FindEffect(StatusNumber::EffectOf(State));
			if (Effect == nullptr)
			{
				continue;
			}
			// One that makes her small has no levels: all of its time is told.
			const bool bWhole = State == StatusNumber::Small;
			const int32 Time = static_cast<int32>(Effect->Time());
			Upon[static_cast<std::size_t>(State)] = bWhole ? FStateShown{1, Effect->ShareLeft()}
				: FStateShown{Time / LevelTime + 1, static_cast<float>(Time % LevelTime) / LevelTime};
		}
		return Upon;
	}

	class FStateIcons::FIcon final : public FWidget
	{
	public:
		FIcon(const FInterfaceArtwork& Artwork, int32 InState)
			: State(InState), Picture(Carry<FSpriteWidget>(Artwork, StatePicture))
		{
			bHidden = true;
		}

		void Follow(const FStateShown& Upon)
		{
			Show(Upon);
			if (Upon.Levels == 0)
			{
				FadeOut(StateFadesOut);
				if (!Colour.Fading())
				{
					bHidden = Width <= 0.0f;
					Width = std::max(Width - 1.0f, 0.0f);
				}
				return;
			}
			bHidden = false;
			if (PlaceWidth <= Width)
			{
				FadeIn(StateFadesIn);
			}
			else
			{
				Width += 1.0f;
			}
		}

		float Width = 0.0f;

	private:
		/** Its picture at the share of the state's level that is left, its levels beside it. */
		void Show(const FStateShown& Upon)
		{
			if (Upon.Levels != 0)
			{
				Levels = Upon.Levels;
				Share = Upon.Share;
			}
			else if (State != StatusNumber::Small)
			{
				Share = 0.0f;
			}
			Picture.StandAt(Share);
			Picture.SetTrackKey(0, StateKeys[State]);
			Picture.SetTrackKey(1, Levels - 1);
		}

		int32 State;
		FSpriteWidget& Picture;
		int32 Levels = 0;
		float Share = 0.0f;
	};

	FStateIcons::FStateIcons(const FInterfaceArtwork& Artwork)
	{
		for (int32 State = 0; State < StatusNumber::Count; ++State)
		{
			Icons.push_back(&Carry<FIcon>(Artwork, State));
		}
	}

	void FStateIcons::Follow(const FCockpitFrame& Frame) { Show(StatesUpon(Frame.Player)); }

	void FStateIcons::Show(const FStatesShown& Upon)
	{
		float X = 0.0f;
		for (std::size_t State = 0; State < Icons.size(); ++State)
		{
			FIcon* const Icon = Icons[State];
			Icon->Follow(LeftOut.test(State) ? FStateShown() : Upon[State]);
			Icon->Position = {X, 0.0f};
			X += Icon->Width;
		}
	}

	class FBlessingIcons::FIcon final : public FTimedWidget
	{
	public:
		FIcon(const FInterfaceArtwork& Artwork, const FBlessing& InBlessing)
			: FTimedWidget(BlessingStays), Blessing(InBlessing), Picture(Carry<FSpriteWidget>(Artwork, BlessingPicture)),
			Clock(Carry<FSpriteWidget>(Artwork, BlessingClock))
		{
			bHidden = true;
		}

		void Follow(const FCockpitFrame& Frame, bool bSuffers)
		{
			const FAttachedEffect* Effect = Frame.Player.FindEffect(Blessing.Kind);
			if (Effect != nullptr)
			{
				Show(*Effect, Frame.Screens);
				bHidden = false;
				Width = std::min(Width + 1.0f, PlaceWidth);
			}
			else
			{
				Clock.StandAtTime(0.0f);
				Clock.SetTrackKey(0, Level);
				if (!Colour.Fading())
				{
					bHidden = Width <= 0.0f;
					Width = std::max(Width - 1.0f, 0.0f);
				}
			}
			if (bSuffers)
			{
				Lowered = std::min(Lowered + 1.0f, MakesWay);
			}
			else if (!Colour.Fading())
			{
				Lowered = std::max(Lowered - 1.0f, 0.0f);
			}
			if (!bHidden)
			{
				FTimedWidget::Follow(Effect != nullptr && ShownByPlay(Frame));
			}
		}

		float Width = 0.0f, Lowered = 0.0f;

	private:
		void Show(const FAttachedEffect& Effect, const FStageScreens& Screens)
		{
			float Share = Effect.ShareLeft();
			Level = Effect.Grade;
			if (Blessing.Kind == EffectKind::FoodInTurn)
			{
				// A meal of several dishes: those still to come of all that were laid out.
				const int32 Dishes = Screens.Food.Count();
				Share = static_cast<float>(Dishes) / (Effect.Values[0] != 0.0f ? Effect.Values[0] : 1.0f);
				Level = Dishes - 1;
			}
			Clock.StandAtTime(Share * 100.0f);
			Clock.SetTrackKey(0, Level);
			Picture.HideTracks();
			Picture.ShowTrack(Blessing.Track);
		}

		FBlessing Blessing;
		FSpriteWidget &Picture, &Clock;
		int32 Level = 0;
	};

	FBlessingIcons::FBlessingIcons(const FInterfaceArtwork& Artwork)
	{
		for (const FBlessing& Blessing : Blessings)
		{
			Icons.push_back(&Carry<FIcon>(Artwork, Blessing));
		}
	}

	void FBlessingIcons::Follow(const FCockpitFrame& Frame)
	{
		const bool bSuffers = SuffersAny(Frame.Player);
		float X = 0.0f;
		for (FIcon* Icon : Icons)
		{
			Icon->Follow(Frame, bSuffers);
			Icon->Position = {X, Icon->Lowered};
			X += Icon->Width;
		}
	}
}
