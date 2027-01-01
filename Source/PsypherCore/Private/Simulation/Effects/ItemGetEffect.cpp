#include "Simulation/Effects/ItemGetEffect.h"

#include "Presentation/StageItemPose.h"
#include "Simulation/ArrangementDrops.h"
#include "Simulation/Combat/CombatRandom.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/Math/TableArctangent.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Text/GameTables.h"

#include "../Objects/StagePlaces.h"

#include <cmath>

namespace Psypher
{
	namespace
	{
		/** The icon's parameters (PLAYER.GETITEMEFFECT_*): the frames before it homes, its speed, its homing's first rate
		 * and the frames it sharpens over, its hop, its fall, its bob's swing, the frames it bobs and the bob's period. */
		constexpr std::size_t HomingWait = 347, FlightSpeed = 348, HomingRate = 349, HomingRateFrames = 350,
			FloatHop = 351, FloatGravity = 352, FloatSwing = 353, FloatFrames = 354, FloatPeriod = 355;
		/** Held up: its sway's period and swing, the frames before its window, and how far up it hangs. */
		constexpr std::size_t HangPeriod = 356, HangSwing = 357, HangFrames = 358, HangOffset = 359;

		/** Its sequence's steps (the second level): floating, held up, rising, homing, bursting; a window shown at the
		 * hang's and the burst's third level, and the end of either. */
		constexpr uint16 Floating = 0, Hanging = 1, Rising = 2, Homing = 3, Bursting = 4, WindowUp = 1, PageUp = 2,
			PauseAsked = 3, Over = 4;
		/** The pause menu's start on its skills. */
		constexpr int32 PauseOnSkills = 1;

		/** The interface's view the held up icon is drawn in. */
		constexpr int32 InterfaceView = 0x2E;

		/** The round's on-memory sprite's icon frame it starts as; the common effects' glow under it, its sparkles (four
		 * looks), its streak and its bursts (four looks). */
		constexpr int32 IconFrame = 0x1F9, GlowAnimation = 0xA4, Sparkles = 0xA5, Streak = 0xA9, Bursts = 0xAA;

		/** It is near enough to burst on the player. */
		constexpr float Reached = 32.0f;
		constexpr float Epsilon = 1.1920929e-07f;

		/** The kinds whose taking a window tells of; and of those, what the player holds up. */
		constexpr int32 BagKind = 5, PrismKind = 9, TextKind = 12;
		bool IsDirectReward(int32 Kind) { return Kind == BagKind || (8 <= Kind && Kind <= 13); }
		bool IsHeldUp(int32 Kind) { return 8 <= Kind && Kind <= 11; }

		/** The windows' messages: a thing got, a text got, another page of one, a bigger bag. */
		constexpr int32 ThingGot = 117, TextGot = 118, PageGot = 119, BagGrown = 120;

		/** A wave's height at an age, of a period in frames. */
		float WaveAt(uint32 Age, int32 Period)
		{
			const int32 Phase = ((static_cast<int32>(Age) % Period) << 16) / Period;
			return Simulation::TableSine(GameQuarterSine(), static_cast<uint16>(Phase + 0x4000));
		}
	}

	FItemGetEffect::FItemGetEffect(FStageEffects& Manager, int32 Kind, uint16 Serial, FRefinedObjects& InObjects,
		int32 Item, int8 Grade)
		: FStageEffect(Manager, Kind, Serial), Objects(InObjects), Number(Item), ItemGrade(Grade),
		  bUnshownInFlight(10 <= ItemKind(Item) && ItemKind(Item) <= 13)
	{
	}

	void FItemGetEffect::ClassStep(uint16)
	{
		// The player's damage centre, across the stage's loop nearer the icon, is what it homes on.
		const FRefinedObject* Player = Objects.Player();
		std::array<float, 2> Target = Player != nullptr ? Player->DamageCentre() : Place;
		Target[0] = StagePlaces::NearerX(&Objects.Stage(), Place[0], Target[0]);
		switch (Sequence.Steps()[1])
		{
		case Floating:
			Float();
			break;
		case Hanging:
			Hang();
			break;
		case Rising:
			Rise();
			break;
		case Homing:
			Home(Target);
			break;
		case Bursting:
			Burst();
			break;
		default:
			break;
		}
		PlaceGlow();
		if (bTrails)
		{
			Objects.LeadTrail(Streaming.In(Objects.Trails(), &Effects == &Objects.Effects()), Place,
				(Sequence.Ages()[0] & 4u) == 0);
		}
	}

	void FItemGetEffect::Float()
	{
		const FRefinedParameters& Parameters = Objects.Parameters();
		switch (Sequence.Steps()[2])
		{
		case 0:
			if (Sequence.OnEntry(2, true))
			{
				// The item's own icon, its grade shown; a hop up; the glow under it; it fades in.
				Presentation::ChangeItemAnimation(EffectSprite, Number, &Events);
				if (UsesAuthoredDropGrade(Number))
				{
					Presentation::ApplyItemGrade(EffectSprite, ItemGrade);
				}
				Speed[0] = 0.0f;
				Speed[1] = Parameters.Float(FloatHop);
				Glow = Objects.HitEffects().MakeCommon(StageEffectKind::Plain, GlowAnimation, Place).weak_from_this();
				constexpr FSpriteColour Clear{255, 255, 255, 0}, White{255, 255, 255, 255};
				EffectSprite.Colours[0] = Clear;
				if (bHeldUp)
				{
					Sequence.SetStep(1, Hanging);
					return;
				}
				EffectSprite.ColourTargets[0] = White;
				EffectSprite.ColourFades[0] = 20;
			}
			Speed[1] = Parameters.Float(FloatGravity) + Speed[1];
			if (-1.0f <= Speed[1])
			{
				Sequence.SetStep(2, 1);
			}
			return;
		case 1:
		{
			// It slows to a stand.
			const float Length = std::sqrt(Speed[0] * Speed[0] + Speed[1] * Speed[1]);
			if (0.0f < Length)
			{
				Speed = {Speed[0] * 0.9f, Speed[1] * 0.9f};
			}
			else
			{
				Speed = {0.0f, 0.0f};
			}
			if (std::sqrt(Speed[0] * Speed[0] + Speed[1] * Speed[1]) <= 0.1f)
			{
				Sequence.SetStep(2, 2);
			}
			return;
		}
		case 2:
		{
			// It bobs, its fall swung by the wave over its period; then it sparkles and lets its glow go.
			Speed[1] = WaveAt(Sequence.Ages()[2], Parameters.Int(FloatPeriod)) * Parameters.Float(FloatSwing) + Speed[1];
			if (static_cast<int32>(Sequence.Ages()[2]) < Parameters.Int(FloatFrames))
			{
				return;
			}
			Sparkle();
			Sequence.SetStep(1, Rising);
			return;
		}
		default:
			return;
		}
	}

	void FItemGetEffect::Sparkle()
	{
		const int32 Look = Sparkles + static_cast<int32>(Effects.Random().Next() & 3u);
		Objects.HitEffects().MakeCommon(StageEffectKind::Plain, Look, Place).Turn = 0.0f;
		if (const std::shared_ptr<FStageEffect> Under = Glow.lock())
		{
			Under->End();
		}
		Glow.reset();
	}

	void FItemGetEffect::Hang()
	{
		const FRefinedParameters& Parameters = Objects.Parameters();
		if (Sequence.OnEntry(1, true))
		{
			constexpr FSpriteColour White{255, 255, 255, 255};
			View = InterfaceView;
			EffectSprite.ColourTargets[0] = White;
			EffectSprite.ColourFades[0] = 40;
			Place[1] = Parameters.Float(HangOffset) + Place[1];
			if (ItemKind(Number) == PrismKind)
			{
				Scale = {1.0f, 1.0f};
			}
		}
		Speed[1] = Parameters.Float(HangSwing) * WaveAt(Sequence.Ages()[1], Parameters.Int(HangPeriod));
		switch (Sequence.Steps()[2])
		{
		case 0:
			if (Parameters.Int(HangFrames) <= static_cast<int32>(Sequence.Ages()[1]))
			{
				Sequence.SetStep(2, IsHeldUp(ItemKind(Number)) ? WindowUp : Over);
			}
			return;
		case WindowUp:
			if (ShowWindow(3))
			{
				Sequence.SetStep(2, PageUp);
			}
			return;
		case PageUp:
			if (ShowPage(3))
			{
				Sequence.SetStep(2, PauseAsked);
			}
			return;
		case PauseAsked:
			// A prism's skill is hers to learn: the pause menu is asked until it opens, on her skills, and the prism hangs
			// until it has closed.
			if (ItemKind(Number) != PrismKind)
			{
				Sequence.SetStep(2, Over);
			}
			else if (Sequence.Steps()[3] == 0)
			{
				if (Objects.AskPause(PauseOnSkills))
				{
					Sequence.NextStep(3);
				}
			}
			else if (!Objects.MenuAsked())
			{
				Sequence.SetStep(2, Over);
			}
			return;
		case Over:
		{
			Sparkle();
			constexpr FSpriteColour Clear{255, 255, 255, 0};
			EffectSprite.ColourTargets[0] = Clear;
			EffectSprite.ColourFades[0] = 10;
			Sequence.SetStep(1, Bursting);
			return;
		}
		default:
			return;
		}
	}

	bool FItemGetEffect::ShowWindow(uint32 Level)
	{
		FMessageDialog& Message = Objects.Screens.Message;
		enum : uint16 { Asking, Reading };
		switch (Sequence.Steps()[Level])
		{
		case Asking:
		{
			const FRefinedPlayer* Player = Objects.Player() != nullptr ? Objects.Player()->AsPlayer() : nullptr;
			if (Player == nullptr)
			{
				return true;
			}
			const int32 Kind = ItemKind(Number);
			Message.Dismiss();
			// On a stage flown through it goes by itself.
			const auto Tell = [&](int32 Words, std::array<int32, 2> Figures = {})
			{
				constexpr int32 FlownFrames = 60;
				if (Objects.Flown())
				{
					Message.ShowFor(Words, FlownFrames, Number, Figures);
				}
				else
				{
					Message.Show(Words, Number, Figures);
				}
			};
			if (Kind == BagKind)
			{
				// How many things it held, and holds now, beside the places its stacks keep.
				constexpr int32 StackPlaces = 34;
				const int32 Now = FPlayerInventory::Capacity(Player->Progress) - StackPlaces;
				Tell(BagGrown, {Now - FPlayerInventory::Growth(Number), Now});
			}
			else
			{
				Tell(Kind < 10 ? ThingGot : Player->Progress.HasFurtherPages(Number) ? PageGot : TextGot);
			}
			if (Kind != TextKind)
			{
				Message.LetStagePlay();
			}
			Sequence.NextStep(Level);
			return false;
		}
		case Reading:
			return Message.Gone();
		default:
			return false;
		}
	}

	bool FItemGetEffect::ShowPage(uint32 Level)
	{
		const std::optional<int32> Text = FInventoryProgress::TextPlace(Number);
		const FRefinedPlayer* Player = Objects.Player() != nullptr ? Objects.Player()->AsPlayer() : nullptr;
		if (!Text || Player == nullptr)
		{
			return true;
		}
		if (Sequence.Steps()[Level] == 0)
		{
			if (Objects.AskTextPage(FBookshelfScreen::EntryOf(Player->Progress, *Text)))
			{
				Sequence.NextStep(Level);
			}
			return false;
		}
		return !Objects.MenuAsked();
	}

	void FItemGetEffect::Rise()
	{
		const FRefinedParameters& Parameters = Objects.Parameters();
		if (Sequence.OnEntry(1, true))
		{
			// Sent off upward, a little to either side, as the streak of the stage's common effects.
			View = StageView;
			const float Across = Combat::RandomBetween(Effects.Random(), -10.0f, 10.0f);
			const float Length = std::sqrt(Across * Across + 100.0f);
			if (Epsilon <= Length)
			{
				const float Rate = Parameters.Float(FlightSpeed) / Length;
				Speed = {Across * Rate, Rate * -10.0f};
			}
			else
			{
				Speed = {0.0f, 0.0f};
			}
			if (const FSpriteAnimationSet* Common = Effects.CommonEffects())
			{
				ResetSprite(*Common, Streak);
			}
			if (bUnshownInFlight)
			{
				EffectSprite.Colours[0].A = 0;
			}
			bTrails = true;
		}
		Turn = Simulation::VectorAngle(Speed, 0.0f, Turn);
		if (static_cast<uint32>(Parameters.Int(HomingWait)) <= Sequence.Ages()[1])
		{
			Sequence.SetStep(1, Homing);
		}
	}

	void FItemGetEffect::Home(std::array<float, 2> Target)
	{
		const FRefinedParameters& Parameters = Objects.Parameters();
		if (HomeOn(Target, Parameters.Float(FlightSpeed), Parameters.Float(HomingRate), Reached,
			Parameters.Int(HomingRateFrames)))
		{
			Sequence.SetStep(1, Bursting);
		}
	}

	void FItemGetEffect::Burst()
	{
		switch (Sequence.Steps()[2])
		{
		case 0:
		{
			const bool bDirect = IsDirectReward(ItemKind(Number));
			if (Sequence.OnEntry(2, true))
			{
				// It moves on with the player, who flashes gold, as she moves, unturned, in one of the bursts' four looks.
				if (FRefinedObject* Player = Objects.Player())
				{
					Player->Flash(bDirect ? 20 : 60, {0xFF, 0xF0, 0x34, 0xB4});
					Speed = Player->Velocity();
				}
				Turn = 0.0f;
				if (!bHeldUp)
				{
					const int32 Look = Bursts + Combat::RandomInt(Effects.Random(), 0, 4);
					Events = {};
					SetRefinedSpritePose(EffectSprite, Look, 0.0f, &Events);
				}
				if (bUnshownInFlight)
				{
					EffectSprite.Colours[0].A = 0;
				}
			}
			Flags |= StageEffectFlags::OutlivesAnimation;
			// A reward taken at once stays twice as long; then the player holds it up, or its window is shown.
			const uint32 Stay = bDirect ? 40u : 20u;
			FRefinedPlayer* Player = Objects.Player() != nullptr ? Objects.Player()->AsPlayer() : nullptr;
			// It waits out her finishing art.
			if (Sequence.Ages()[2] < Stay || (Player != nullptr && Player->InFinishingArt()))
			{
				return;
			}
			const bool bToHoldUp = bDirect && IsHeldUp(ItemKind(Number)) && !Objects.Flown();
			if (!bHeldUp && bToHoldUp && Player != nullptr)
			{
				Player->QueueRewardToHoldUp(Number);
			}
			Sequence.SetStep(2, !bHeldUp && bDirect && !bToHoldUp ? WindowUp : Over);
			return;
		}
		case WindowUp:
			Objects.Screens.bCockpitAwayNow = true;
			if (ShowWindow(3))
			{
				Sequence.SetStep(2, PageUp);
			}
			return;
		case PageUp:
			Objects.Screens.bCockpitAwayNow = true;
			if (ShowPage(3))
			{
				Sequence.SetStep(2, Over);
			}
			return;
		case Over:
			End();
			return;
		default:
			return;
		}
	}

	void FItemGetEffect::PlaceGlow()
	{
		if (const std::shared_ptr<FStageEffect> Under = Glow.lock())
		{
			Under->View = EffectSprite.DisplayList;
			Under->Layer = EffectSprite.Priority;
			Under->Place = Place;
			Under->Scale = {Scale[0] * 0.5f, Scale[1] * 0.5f};
		}
	}

	FItemGetEffect* MakeItemGetEffect(FRefinedObjects& Objects, bool bMoney, int32 Item, int8 Grade,
		std::array<float, 2> Place)
	{
		const FSpriteAnimationSet* OnMemory = Objects.ItemAnimations();
		if (OnMemory == nullptr)
		{
			return nullptr;
		}
		FStageEffects& Manager = bMoney ? Objects.Effects() : Objects.HitEffects();
		FItemGetEffect& Effect = Manager.MakeOf<FItemGetEffect>(StageEffectKind::ItemGet, Objects, Item, Grade);
		Effect.SetAnimation(*OnMemory, IconFrame);
		Effect.Layer = 4;
		Effect.View = FStageEffect::StageView;
		Effect.Place = Place;
		return &Effect;
	}
}
