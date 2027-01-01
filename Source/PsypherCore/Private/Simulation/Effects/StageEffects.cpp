#include "Simulation/Effects/StageEffects.h"

#include "Presentation/RefinedSpritePlacement.h"
#include "Simulation/Objects/RefinedObject.h"
#include "Simulation/RefinedSpriteEvents.h"
#include "Simulation/StageCamera.h"
#include "Simulation/StageCameraSequence.h"
#include "Simulation/StageFloors.h"
#include "Simulation/Math/TableArctangent.h"

#include "../Objects/StagePlaces.h"

#include <algorithm>
#include <cmath>

namespace Psypher
{
	namespace
	{
		/** The common effects' animations that come in pairs, the second the first's other look. */
		bool Paired(int32 Animation)
		{
			if (1 <= Animation && Animation <= 9)
			{
				return (Animation & 1) != 0;
			}
			for (const int32 First : {262, 294, 326})
			{
				if (First <= Animation && Animation <= First + 12)
				{
					return ((Animation - First) & 1) == 0;
				}
			}
			return false;
		}

		/** A fade's step: the value moved by the step, true once it would leave its range (and is held at its end). */
		bool FadeStep(uint8& Value, int32 Step)
		{
			const int32 Next = static_cast<int32>(Value) + Step;
			Value = static_cast<uint8>(std::clamp(Next, 0, 255));
			return Next < 0 || 255 < Next;
		}

		/** The view an effect's own number stands for once its animation is set: none it may keep as given. */
		constexpr int32 UnwrappedView = 0x3D;
	}

	int32 PairedLook(int32 Animation, Simulation::FMersenneTwister& Random)
	{
		return Paired(Animation) ? Animation + static_cast<int32>(Random.Next() % 2u) : Animation;
	}

	int32 CommonEffectOverWater(const FStageCameraLayout* Stage, int32 Animation, std::array<float, 2> Place)
	{
		// The common effects' ground waves and bursts (43-56, but for 47-50) turn to their splashes over water.
		constexpr int32 SplashBase = 43;
		constexpr int32 Splashes[] = {47, 48, 49, 50, -1, -1, -1, -1, 57, 58, 59, 60, 61, 62};
		const uint32 Wave = static_cast<uint32>(Animation - SplashBase);
		if (14 <= Wave || (Wave & ~3u) == 4 || Stage == nullptr || !Stage->Floors)
		{
			return Animation;
		}
		constexpr int32 Water = 8;
		FStageFloorContact Contact;
		const float Floor = Stage->Floors->HeightAt(Place[0], Place[1], {}, &Contact);
		if (Contact.Material == Water && Floor <= Place[1] && Floor < 100000.0f)
		{
			return Splashes[Wave];
		}
		return Animation;
	}

	int32 FStageEffectSerials::Since(int32 Kind, uint16 Serial) const
	{
		if (Kind < 0 || Serial == 0xFFFF)
		{
			return -1;
		}
		const int32 Count = Made[static_cast<std::size_t>(Kind)];
		return Count < Serial ? 0x8000 - Serial + Count : Count - Serial;
	}

	FStageEffect::FStageEffect(FStageEffects& Manager, int32 Kind, uint16 Serial)
		: Effects(Manager), EffectKind(Kind), KindSerial(Serial)
	{
		EffectSprite.Flags |= Simulation::SpriteFlags::Playing;
		++Effects.LiveCounts[static_cast<std::size_t>(Kind)];
	}

	FStageEffect::~FStageEffect()
	{
		if (HeldBy != nullptr)
		{
			HeldBy->Effect = nullptr;
		}
		int32& Live = Effects.LiveCounts[static_cast<std::size_t>(EffectKind)];
		if (0 < Live)
		{
			--Live;
		}
	}

	void FStageEffect::SetAnimation(const FSpriteAnimationSet& Set, int32 Number)
	{
		Animations = &Set;
		Animation = Number;
	}

	void FStageEffect::ChangeAnimation(int32 Number)
	{
		Animation = Number;
		if (EffectSprite.Set != nullptr)
		{
			SetRefinedSpritePose(EffectSprite, Number, 0.0f, &Events);
		}
	}

	void FStageEffect::Attach(const FRefinedObject& To, bool bTakesFacing, int32 Action)
	{
		Object = &To;
		ObjectAction = Action;
		Flags |= StageEffectFlags::Attached;
		Flags = bTakesFacing ? Flags | StageEffectFlags::TakesFacing : Flags & ~StageEffectFlags::TakesFacing;
		Flags &= ~(StageEffectFlags::AtFoot | StageEffectFlags::AtCentre | StageEffectFlags::AtCorner);
	}

	void FStageEffect::AttachAtCentre(const FRefinedObject& To, bool bTakesFacing, int32 Action)
	{
		Attach(To, bTakesFacing, Action);
		Flags |= StageEffectFlags::AtCentre;
	}

	void FStageEffect::AttachAtFoot(const FRefinedObject& To, bool bTakesFacing, int32 Action, float HeightLimit)
	{
		Attach(To, bTakesFacing, Action);
		Flags |= StageEffectFlags::AtFoot;
		FootLimit = HeightLimit;
	}

	void FStageEffect::AttachAtCorner(const FRefinedObject& To, uint32 BoxKind, uint32 Corner, bool bTakesFacing,
		int32 Action)
	{
		Attach(To, bTakesFacing, Action);
		Flags |= StageEffectFlags::AtCorner;
		CornerBox = BoxKind;
		CornerIndex = Corner;
	}

	void FStageEffect::Forget(const FRefinedObject& Gone)
	{
		if (Object == &Gone)
		{
			Object = nullptr;
		}
	}

	bool FStageEffect::HomeOn(std::array<float, 2> Point, float Pace, float FirstShare, float Reach, int32 Frames)
	{
		const auto Unit = [](std::array<float, 2> Vector)
		{
			const float Length = std::sqrt(Vector[0] * Vector[0] + Vector[1] * Vector[1]);
			if (Length < 1.1920929e-07f)
			{
				return std::array<float, 2>{0.0f, 0.0f};
			}
			const float Inverse = 1.0f / Length;
			return std::array<float, 2>{Vector[0] * Inverse, Vector[1] * Inverse};
		};
		const int32 Age = static_cast<int32>(Sequence.Ages()[1]);
		const float Share = Age < Frames
			? FirstShare + ((1.0f - FirstShare) * static_cast<float>(Age)) / static_cast<float>(Frames) : 1.0f;
		const std::array<float, 2> Way{Point[0] - Place[0], Point[1] - Place[1]};
		const float Distance = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1]);
		if (Distance < Reach)
		{
			return true;
		}
		const std::array<float, 2> Toward = Unit(Way), Along = Unit(Speed);
		const float Rest = 1.0f - Share;
		const std::array<float, 2> Heading = Unit({Share * Toward[0] + Rest * Along[0],
			Share * Toward[1] + Rest * Along[1]});
		Speed = {Pace * Heading[0], Pace * Heading[1]};
		Turn = Simulation::VectorAngle(Speed, 0.0f, Turn);
		return false;
	}

	void FStageEffect::FadeOut(int32 Frames)
	{
		Flags &= ~StageEffectFlags::Attached;
		Object = nullptr;
		Fade(Frames);
	}

	void FStageEffect::Fade(int32 Frames)
	{
		FadeFrames = Frames;
		Sequence.SetStep(0, 2);
	}

	void FStageEffect::FadeColour(FSpriteColour To, int32 Frames)
	{
		EffectSprite.ColourTargets[0] = To;
		EffectSprite.ColourFades[0] = static_cast<int16>(Frames);
	}

	void FStageEffect::ThirdPass()
	{
		Sequence.Update([this](ESequencePhase Phase)
		{
			if (Phase == ESequencePhase::After)
			{
				// It moves by its speed unless it stands where an object stands, kept within a looping stage.
				if ((Flags & StageEffectFlags::Attached) == 0)
				{
					Place[0] += Speed[0];
					Place[1] += Rise + Speed[1];
				}
				if (View != UnwrappedView)
				{
					Place[0] = StagePlaces::WrapX(&Effects.Stage(), Place[0]);
				}
				return true;
			}
			if (Phase == ESequencePhase::Step)
			{
				const uint16 Step = Sequence.Steps()[0];
				if (Step == 0)
				{
					LoadStep();
				}
				else
				{
					PlayStep(Step);
				}
				return !bEnded;
			}
			return true;
		});
	}

	bool FStageEffect::LoadStep()
	{
		switch (Sequence.Steps()[1])
		{
		case 0:
			if ((Flags & StageEffectFlags::KeepsSprite) != 0)
			{
				Sequence.SetStep(1, 3);
				return true;
			}
			// Without its files it ends; the stage's resident ones are loaded already.
			if (Animations == nullptr)
			{
				bEnded = true;
				return false;
			}
			Sequence.SetStep(1, 1);
			[[fallthrough]];
		case 1:
			Sequence.SetStep(1, 2);
			return true;
		case 2:
			if (Delay != 0 && --Delay != 0)
			{
				return true;
			}
			Sequence.SetStep(1, 3);
			return true;
		case 3:
			if (Sequence.OnEntry(1, true))
			{
				if ((Flags & StageEffectFlags::KeepsSprite) == 0)
				{
					int32 Number = Animation;
					if (Animations == Effects.CommonEffects() && 0 <= Number)
					{
						Number = PairedLook(Number, Effects.Random());
						Number = CommonEffectOverWater(&Effects.Stage(), Number, Place);
						Animation = Number;
					}
					EffectSprite.Set = Animations;
					Events = {};
					if (!SetRefinedSpritePose(EffectSprite, Number, StartTime, &Events))
					{
						bEnded = true;
						return false;
					}
				}
				Sequence.SetStep(1, 3);
			}
			// Its first colour as given, at once.
			const FSpriteColour Given{static_cast<uint8>(Colour), static_cast<uint8>(Colour >> 8),
				static_cast<uint8>(Colour >> 16), static_cast<uint8>(Colour >> 24)};
			EffectSprite.ColourTargets[0] = Given;
			EffectSprite.ColourFades[0] = 0;
			EffectSprite.Colours[0] = Given;
			// The stage's view becomes the stage's own character lane's (none without one).
			if (View == StageView)
			{
				View = static_cast<int32>(Effects.Stage().CharacterView.value_or(0));
			}
			Sequence.SetStep(0, static_cast<uint16>(Sequence.Steps()[0] + 1));
			return true;
		}
		return true;
	}

	void FStageEffect::PlayStep(uint16 Step)
	{
		// One attached lets go once its object has moved on, and fades.
		if ((Flags & StageEffectFlags::Attached) != 0 && !Follow())
		{
			Flags &= ~StageEffectFlags::Attached;
			Object = nullptr;
			Sequence.SetStep(0, 2);
		}
		if ((Flags & StageEffectFlags::OutlivesAnimation) == 0
			&& (EffectSprite.Flags & Simulation::SpriteFlags::Marked) != 0)
		{
			bEnded = true;
			return;
		}
		// Sparks, flashes and fragments fade quickly once sixteen newer ones of their kind are about.
		if (Step == 1 && (EffectKind == StageEffectKind::Hit || EffectKind == StageEffectKind::Fragment)
			&& 15 < Effects.Serials.Since(EffectKind, KindSerial))
		{
			FadeFrames = 10;
			Sequence.SetStep(0, 2);
			return;
		}
		if (0 < PlayFrames)
		{
			--PlayFrames;
		}
		if (Step != 2 && PlayFrames == 0)
		{
			Sequence.SetStep(0, 2);
		}
		if (Step == 2)
		{
			const int32 Fall = 0 < FadeFrames ? 255 / FadeFrames : 255;
			if (FadeStep(EffectSprite.Colours[0].A, -Fall))
			{
				bEnded = true;
			}
		}
		ClassStep(Step);
	}

	void FStageEffect::ResetSprite(const FSpriteAnimationSet& Set, int32 Number)
	{
		// Its files changed, the sprite is readied as a newly loaded one: no animation, at its pace, its colours white
		// and opaque with no fades; then posed in the animation.
		Animations = &Set;
		Animation = Number;
		EffectSprite.Set = &Set;
		EffectSprite.SetAnimation(-1, 0.0f, nullptr);
		EffectSprite.Speed = 1000;
		EffectSprite.Colours.fill(FSpriteColour{255, 255, 255, 255});
		EffectSprite.ColourFades = {};
		EffectSprite.Extent = {};
		EffectSprite.Matrix = Simulation::FMatrix44::Identity();
		EffectSprite.Flags |= Simulation::SpriteFlags::Playing;
		Events = {};
		SetRefinedSpritePose(EffectSprite, Number, 0.0f, &Events);
	}

	bool FStageEffect::Follow()
	{
		if (Object == nullptr || (ObjectAction != -1 && Object->Action() != static_cast<uint16>(ObjectAction)))
		{
			return false;
		}
		std::array<float, 2> At = Object->DrawnPlace();
		if ((Flags & StageEffectFlags::AtCentre) != 0)
		{
			At = Object->DrawnCentre();
		}
		else if ((Flags & StageEffectFlags::AtBodyTop) != 0)
		{
			const FStrikeBox& Box = Object->Boxes().Kinds[StrikeKind::Body];
			At = {At[0] + (Box.X0 + Box.X1) * 0.5f, At[1] + Box.Y0};
		}
		else if ((Flags & StageEffectFlags::AtFoot) != 0)
		{
			if (FootLimit < NoHeightLimit && FootLimit < Object->HeightAboveFloor())
			{
				PlayFrames = 1;
			}
			At = {Object->Body.Motion.Position[0], Object->Body.Ground.Contact.Position[1]};
		}
		else if ((Flags & StageEffectFlags::AtCorner) != 0)
		{
			const std::optional<std::array<float, 2>> Corner = Object->BoxCorner(CornerBox, CornerIndex);
			if (!Corner)
			{
				return false;
			}
			At = *Corner;
		}
		const std::array<float, 2> To{Offset[0] + At[0], Offset[1] + At[1]};
		Place = FollowShare == 1.0f ? To : std::array<float, 2>{Place[0] + (To[0] - Place[0]) * FollowShare,
			Place[1] + (To[1] - Place[1]) * FollowShare};
		if ((Flags & StageEffectFlags::TakesFacing) != 0)
		{
			Direction[0] = Object->Facing();
		}
		return true;
	}

	void FStageEffect::DrawPass()
	{
		using namespace Simulation::SpriteFlags;
		if (0.0f <= Direction[0])
		{
			EffectSprite.Flags &= ~MirrorX;
		}
		else
		{
			EffectSprite.Flags |= MirrorX;
		}
		EffectSprite.DisplayList = static_cast<int16>(View);
		EffectSprite.Depth = Depth + DepthOffset;
		EffectSprite.Priority = Layer;
		EffectSprite.Flags |= OffsetPriority | SortByDepth;
		if ((Flags & StageEffectFlags::Hidden) != 0)
		{
			return;
		}
		if ((Flags & StageEffectFlags::FillsView) != 0 && Effects.Camera != nullptr)
		{
			const FStageCameraPose& Seen = Effects.Camera->Pose;
			const float Kept = Seen.Zoom <= 0.0f ? 1.0f : 1.0f / Seen.Zoom;
			Place = {Seen.X, Seen.Y};
			Scale = {Kept, Kept};
		}
		Presentation::FRefinedSpritePlacement Placement;
		Placement.Position = Place;
		Placement.Scale = Scale;
		Placement.Rotation[2] = Turn;
		EffectSprite.Matrix = Presentation::RefinedSpriteMatrix(Placement, EffectSprite.Flags);
		EffectSprite.Pose();
	}

	void FStageEffect::FinalPass()
	{
		if ((Flags & StageEffectFlags::Unstepped) != 0 || EffectSprite.Set == nullptr)
		{
			return;
		}
		FSpriteSoundFrame Heard;
		Heard.PlaceSounds = bSoundsPlaced;
		Voice.Step(Effects.Sounds, EffectSprite, &Events, Heard);
		// An animation none of whose tracks loops lives on while a track still turns back, and ends some frames after.
		const FSpriteAnimationSet& Set = *EffectSprite.Set;
		if (EffectSprite.Animation < 0 || Set.Animations.size() <= static_cast<std::size_t>(EffectSprite.Animation))
		{
			return;
		}
		const FSpriteAnimation& Played = Set.Animations[static_cast<std::size_t>(EffectSprite.Animation)];
		for (uint32 Track = 0; Track < Played.Tracks; ++Track)
		{
			if (0 <= Set.Sequences[Played.FirstSequence + Track].LoopTime)
			{
				return;
			}
		}
		if (0 < Life)
		{
			--Life;
		}
		using namespace Simulation::SpriteTrackFlags;
		for (uint32 Track = 0; Track < Played.Tracks && Track < EffectSprite.Tracks.size(); ++Track)
		{
			if ((EffectSprite.Tracks[Track].Flags & (Turned | JumpedForward)) == Turned)
			{
				Life = LifeFrames;
				return;
			}
		}
		if (Life == 0)
		{
			bEnded = true;
		}
	}

	void FStageEffects::MuteSounds()
	{
		for (const std::shared_ptr<FStageEffect>& Effect : List)
		{
			Effect->Voice.Mute();
		}
	}

	FStageEffect& FStageEffects::Make(int32 Kind)
	{
		List.push_back(std::make_shared<FStageEffect>(*this, Kind, Serials.Take(Kind)));
		return *List.back();
	}

	FStageEffect& FStageEffects::MakeCommon(int32 Kind, int32 Animation, std::array<float, 2> Place)
	{
		FStageEffect& Effect = Make(Kind);
		if (Common != nullptr)
		{
			Effect.SetAnimation(*Common, Animation);
		}
		Effect.Layer = 4;
		Effect.Place = Place;
		return Effect;
	}

	FStageEffect* FStageEffects::Find(int32 Kind) const
	{
		for (const std::shared_ptr<FStageEffect>& Effect : List)
		{
			if (!Effect->Ended() && Effect->Kind() == Kind)
			{
				return Effect.get();
			}
		}
		return nullptr;
	}

	void FStageEffects::EndAll(int32 Kind)
	{
		for (const std::shared_ptr<FStageEffect>& Effect : List)
		{
			if (Effect->Kind() == Kind)
			{
				Effect->End();
			}
		}
	}

	void FStageEffects::Forget(const FRefinedObject& Gone)
	{
		for (const std::shared_ptr<FStageEffect>& Effect : List)
		{
			Effect->Forget(Gone);
		}
	}

	void FStageEffects::ThirdPass()
	{
		ForEachRunning([](FStageEffect& Effect)
		{
			if (!Effect.bHeldForMenu)
			{
				Effect.ThirdPass();
			}
		});
	}

	void FStageEffects::HoldForMenu(bool bHold)
	{
		for (const std::shared_ptr<FStageEffect>& Effect : List)
		{
			Effect->bHeldForMenu = bHold;
		}
	}

	void FStageEffects::DrawPass()
	{
		ForEachRunning([](FStageEffect& Effect) { Effect.DrawPass(); });
	}

	void FStageEffects::FinalPass()
	{
		ForEachRunning([](FStageEffect& Effect)
		{
			if (!Effect.bHeldForMenu)
			{
				Effect.FinalPass();
			}
		});
	}

	void FStageEffects::Clear()
	{
		for (int32 Kind = 0; Kind < StageEffectKind::Count; ++Kind)
		{
			EndAll(Kind);
		}
		Collect();
	}

	void FStageEffects::Collect()
	{
		std::erase_if(List, [](const std::shared_ptr<FStageEffect>& Effect) { return Effect->Ended(); });
	}
}
