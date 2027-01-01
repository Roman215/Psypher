#include "Simulation/Classic/ClassicActor.h"

#include "Simulation/Classic/ClassicCharacter.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Math/LibraryMath.h"
#include "Simulation/Math/SingleFloat.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Psypher::Simulation
{
	namespace
	{
		/** A step begun anew by a change of state is taken no more often than this. */
		constexpr int32 MostRounds = 10;
		/** How far over the ground something still stands on it. */
		constexpr float NearReach = 1.0f;
		/** The kind of box that marks a point, and the flag of one that a shadow is measured by. */
		constexpr uint8 ShadowBox = 2;
		/** The height over the ground at which half its shadow's darkness is left, as a length and the least that stays. */
		constexpr float ShadowReach = 300.0f;
		constexpr float LeastShadow = 0.5f;
	/** How much of the way to its drawing's sides a steadied shadow goes in a step. */
	constexpr float ShadowFollows = 0.05f;
		constexpr float NoLength = 1.1920929e-07f;

		uint8 Cut(float Value) { return static_cast<uint8>(TruncateToInt32(Value)); }

		void SetColour(FSprite& Sprite, std::size_t Which, const std::array<float, 4>& Colour)
		{
			Sprite.Colours[Which] = Sprite.ColourTargets[Which] = {Cut(Colour[0] * 255.0f), Cut(Colour[1] * 255.0f),
				Cut(Colour[2] * 255.0f), Cut(Colour[3] * 255.0f)};
			Sprite.ColourFades[Which] = 0;
		}

		/** A speed brought nearer to another either way; none taken off leaves it where it is only within that. */
		bool Ease(float& Goes, float Amount, float To)
		{
			const bool bOn = 0.0f <= Goes;
			Goes += bOn ? -Amount : Amount;
			const bool bUpper = bOn == (0.0f < Amount);
			if (bUpper ? To <= Goes : Goes <= -To) { return false; }
			Goes = bUpper ? To : -To;
			return true;
		}

		std::array<float, 2> OfLength(float X, float Y, float Length)
		{
			const float Now = std::sqrt(X * X + Y * Y);
			return NoLength <= Now ? std::array{Length / Now * X, Length / Now * Y} : std::array{0.0f, 0.0f};
		}
	}

	void FClassicPicture::Use(const FClassicArt& Art)
	{
		Sprite.Set = Art.Animations;
		Sprite.Flags |= SpriteFlags::Playing;
		Picture = Art.Picture;
	}

	void FClassicPicture::Set(int32 Animation, float Time)
	{
		bDue = false;
		Sprite.SetAnimation(Animation, Time, nullptr);
	}

	void FClassicPicture::Change(int32 Animation)
	{
		if (Sprite.Animation != Animation) { Set(Animation); }
	}

	void FClassicPicture::Advance(ISpriteEvents* Events)
	{
		if (std::exchange(bDue, false)) { Sprite.Step(Events); }
	}

	void FClassicPicture::Pose(bool bHeld)
	{
		Advance();
		Sprite.Pose();
		bShown = true;
		bDue = !bHeld;
	}

	void FClassicTrail::Follow(bool bOn, const std::optional<std::array<float, 2>>& At, uint8 InLayer)
	{
		if (Left-- <= 1)
		{
			for (std::size_t Index = Places - 1; 0 < Index; --Index)
			{
				Points[Index] = Points[Index - 1];
				Sides[Index] = Sides[Index - 1];
			}
			Left = Interval;
		}
		bShown = bOn && At.has_value();
		Layer = InLayer;
		if (!bOn) { bNew = true; }
		if (!bShown) { return; }
		if (std::exchange(bNew, false))
		{
			Points.fill(*At);
			Sides.fill({});
		}
		Points[0] = *At;
		Sides[0] = OfLength(Points[0][1] - Points[1][1], Points[1][0] - Points[0][0], HalfWidth);
		Sides[1] = OfLength(Sides[0][0] + Sides[1][0], Sides[0][1] + Sides[1][1], HalfWidth);
	}

	void FClassicActor::SetState(uint8 Command)
	{
		if (Command != Doing) { DidBefore = std::exchange(Doing, Command); }
		Enter(0);
		bAgain = bStateGiven = true;
	}

	void FClassicActor::Enter(uint8 Number)
	{
		bAgain = Number <= Stage;
		bWaits = bStateGiven = false;
		Stage = Number;
		StepsGone = 0;
		bBegins = true;
		BeatNow = 0;
		BeatStepsGone = 0;
		bBeatBegins = true;
	}

	void FClassicActor::EnterBeat(uint8 Number)
	{
		bAgain = bAgain || Number <= BeatNow;
		BeatNow = Number;
		BeatStepsGone = 0;
		bBeatBegins = true;
	}

	void FClassicActor::Finish(int32 Index)
	{
		if (!TakeAnimation(Key)) { ChangeAnimation(Index); }
		SetState(InScene);
	}

	void FClassicActor::SetLayer(uint8 Above) { Layer = static_cast<uint8>(World.GroundLayer + Above); }

	void FClassicActor::SetTint(const FColour& Goal, int32 Steps)
	{
		TintGoal = Goal;
		TintSteps = Steps;
		if (Steps < 1) { TintNow = Goal; }
	}

	void FClassicActor::SetOpacity(float Goal, int32 Steps)
	{
		OpacityGoal = Goal;
		OpacitySteps = Steps;
	}

	void FClassicActor::SetAnimation(int32 Index, float Time)
	{
		if (Index < 0 || Picture.Sprite.Set == nullptr) { return; }
		if (World.Sounds != nullptr) { World.Sounds->EndLoops(Picture.Voice); }
		Picture.Sprite.SetAnimation(Index, Time, this);
		Picture.Sprite.Pose();
		AnimationSet();
	}

	void FClassicActor::Sounds(int32 Number)
	{
		if (World.Sounds != nullptr) { World.Sounds->PlayOf(*this, Number); }
	}

	void FClassicActor::EndsSound(int32 Number)
	{
		if (World.Sounds != nullptr) { World.Sounds->Stop(Picture.Voice, Number); }
	}

	void FClassicActor::OnSpriteEvent(const FSpriteEventValues& Values)
	{
		if (Values[2] == ClassicKeySound::Plays)
		{
			if (const int32 Number = static_cast<int32>(Values[3]); IsKeyHeard(Number)) { Sounds(SoundOfKey(Number)); }
		}
		else if (Values[2] == ClassicKeySound::Ends && World.Sounds != nullptr) { World.Sounds->Stop(Picture.Voice); }
	}

	void FClassicActor::ChangeAnimation(int32 Index, float Time)
	{
		if (Picture.Sprite.Animation != Index) { SetAnimation(Index, Time); }
	}

	bool FClassicActor::TakeAnimation(const FSceneKey& From)
	{
		FSprite& Sprite = Picture.Sprite;
		if (Sprite.Set == nullptr || From.Animation.empty()) { return false; }
		const int32 Found = Sprite.FindAnimation(From.Animation);
		if (Found < 0)
		{
			bHidden = true;
			return false;
		}
		const int16 Kept = Sprite.Tracks.empty() ? int16{0} : Sprite.Tracks.front().Key;
		float Time = (From.Options & 0x80) != 0 ? Sprite.Time : 0.0f;
		if ((From.Kind == ESceneKeyKind::Animate || From.Kind == ESceneKeyKind::Place) && 0 < From.Integers[0])
		{
			Time = static_cast<float>(From.Integers[0]);
		}
		if ((From.Options & 2) != 0) { ChangeAnimation(Found, Time); }
		else { SetAnimation(Found, Time); }
		if ((From.Options & 8) != 0) { Sprite.RestoreTrackKey(Kept); }
		return true;
	}

	std::optional<FClassicActor::FPoint> FClassicActor::MarkedPoint(std::size_t Corner) const { return BoxPoint(MarkedPointBox, Corner); }

	std::optional<FClassicActor::FPoint> FClassicActor::BoxPoint(uint32 Kind, std::size_t Corner) const
	{
		return bHidden ? std::nullopt : PointOfBox(Kind, 0, Corner);
	}

	std::optional<FClassicActor::FPoint> FClassicActor::PointOfBox(uint32 Kind, std::size_t Which, std::size_t Corner) const
	{
		const FSprite& Sprite = Picture.Sprite;
		for (std::size_t Index = 0; Index < Sprite.BoxesUsed && Index < Sprite.Boxes.size(); ++Index)
		{
			const FSpriteBoxResult& Box = Sprite.Boxes[Index];
			if (Box.Box.Kind != Kind || Sprite.Tracks.size() <= Box.Track || 0 < Which--) { continue; }
			return TransformPoint(Sprite.Tracks[Box.Track].World, Box.Corners[Corner].X, Box.Corners[Corner].Y);
		}
		return {};
	}

	std::optional<FClassicActor::FPoint> FClassicActor::MiddleOfBoxes(uint32 Kinds) const
	{
		const FSprite& Sprite = Picture.Sprite;
		std::array<float, 4> Span{Boundless, Boundless, -Boundless, -Boundless};
		bool bAny = false;
		for (std::size_t Index = 0; !bHidden && Index < Sprite.BoxesUsed && Index < Sprite.Boxes.size(); ++Index)
		{
			const FSpriteBoxResult& Box = Sprite.Boxes[Index];
			if ((Box.Box.Kind & Kinds) == 0 || Sprite.Tracks.size() <= Box.Track) { continue; }
			bAny = true;
			for (const FSpritePoint& Corner : Box.Corners)
			{
				const FPoint At = TransformPoint(Sprite.Tracks[Box.Track].World, Corner.X, Corner.Y);
				for (std::size_t Axis = 0; Axis < 2; ++Axis)
				{
					Span[Axis] = std::min(Span[Axis], At[Axis]);
					Span[Axis + 2] = std::max(Span[Axis + 2], At[Axis]);
				}
			}
		}
		if (!bAny) { return {}; }
		return FPoint{(Span[0] + Span[2]) * 0.5f, (Span[1] + Span[3]) * 0.5f};
	}

	void FClassicActor::GoOnShowing()
	{
		Picture.Sprite.Flags &= ~SpriteFlags::KeyEnded;
		// What it was made with is seen from its start in its first turn.
		if (Picture.Sprite.Set == nullptr || !bHadTurn) { return; }
		for (int32 Left = PictureSteps(); 0 < Left; --Left) { Picture.Sprite.Step(this); }
	}

	void FClassicActor::Step(bool bHeld)
	{
		LastPlace = Place;
		bHadTurn = true;
		if (bHeld) { return; }
		Ask();
		bCaughtRising = bGroundless = bMeetsFloors = bMeetsAll = false;
		for (RoundNow = 0; RoundNow < MostRounds; ++RoundNow)
		{
			bAgain = bStateGiven = false;
			// What else a round says of the ground holds in those after it too.
			bGrips = false;
			Act();
			if (!bAgain) { Move(); }
			// Whoever is gone begins nothing more.
			if (std::exchange(bWaits, false) || !bAgain || bGone) { break; }
		}
		++StepsGone;
		++BeatStepsGone;
	}

	void FClassicActor::Move()
	{
		Place[0] = Speed[0] + Place[0];
		Place[1] = Speed[1] + Place[1];
	}

	void FClassicActor::Settle(float Where)
	{
		if (!bBody || bGroundless) { return; }
		if (bMeetsFloors)
		{
			// Its head is as high as anybody's.
			constexpr float Head = 100.0f;
			constexpr uint32 Walls = ClassicBox::Solid | ClassicBox::Wall, Under = ClassicBox::Solid | ClassicBox::Platform;
			const auto Meets = [this](float Over, uint32 Kinds)
			{
				const std::optional<FPoint> At = World.InTheWay(*this, {LastPlace[0], LastPlace[1] - Over}, {Place[0], Place[1] - Over}, Kinds);
				if (At) { MeetsFloor({(*At)[0], (*At)[1] + Over}); }
				return At.has_value();
			};
			if (bMeetsAll) { bMetFloor = Meets(Head, Walls) || Meets(0.0f, Walls); }
			else if (0.0f <= Speed[1]) { bMetFloor = Meets(0.0f, Under); }
			else { bMetFloor = Meets(Head, bCaughtRising ? Walls | Under : Walls); }
		}
		ComeOutOfWalls();
		// High over an area without ground only platforms count for the one who is played, not the ground's floors.
		constexpr float HighOver = -200.0f;
		const bool bPlatformsOnly = World.Area == ClassicArea::Groundless && this == World.Played && Place[1] < HighOver;
		const uint32 Holds = bPlatformsOnly ? ClassicBox::Platform : ClassicBox::Solid | ClassicBox::Platform;
		const FClassicCharacter* const Fights = AsCharacter();
		const bool bOnOthers = !bFloats && (Fights == nullptr || Fights->IsHeldBySolids());
		// What is over it is no floor of its.
		float Highest = -Boundless;
		if (const auto Ceiling = bOnOthers ? World.Solids.Over(Where, Place[1] + 1.0f, Holds, Fights) : std::nullopt)
		{
			Highest = Ceiling->Height;
			if (this == World.Played)
			{
				constexpr float High = 100.0f;
				Highest += 1.0f;
				if ((Ceiling->Kind & ClassicBox::Solid) != 0 && Place[1] <= Highest + High)
				{
					Place[1] = Highest + High;
					Speed[1] = std::max(Speed[1], 0.0f);
				}
			}
		}
		const std::optional<FClassicFloors::FBeneath> Floor = bPlatformsOnly ? std::nullopt : World.Floors.Beneath(Where);
		const auto Top = bOnOthers
			? World.Solids.Beneath(Where, std::trunc(Highest), Place[1], Holds, Fights, Floor ? std::optional(Floor->Height) : std::nullopt)
			: std::nullopt;
		bStood = bStands;
		if (!Top && !Floor)
		{
			bStands = false;
			Bearer = nullptr;
			BearersLine = 0;
			return;
		}
		Ground = Top ? Top->Height : Floor->Height;
		StandsOn = Top ? 0 : Floor->Kind;
		const auto Stand = [this]
		{
			const float Within = bNear ? NearReach : std::exchange(Reaches, UsualReach);
			bStands = bGrips || ((0.0f <= Speed[1] || bCaughtRising) && Ground - Within <= Place[1]);
			if (bStands && !bFloats) { Place[1] = Ground; }
		};
		Stand();
		FClassicCharacter* const Of = Top ? Top->Of : nullptr;
		if (Top) { BearersSide = Top->Ends; }
		const uint32 Line = Top ? Top->Line : 0;
		if ((bStands && !bStood) || Of != Bearer || Line != BearersLine)
		{
			Stand();
			Bearer = Of;
			BearersLine = Line;
			AlongLine = Top ? Top->Share : 0.0f;
			BorneAt = Place;
			return;
		}
		if (!Top) { return; }
		// Over the same side as before, on it or not, it goes along with it.
		const auto& [Left, Right] = Top->Ends;
		const FPoint Was = BorneAt;
		BorneAt = {World.Around(Right[0] * AlongLine + Left[0] * (1.0f - AlongLine)), Right[1] * AlongLine + Left[1] * (1.0f - AlongLine)};
		Place[0] = BorneAt[0] - World.Around(Was[0]) + Place[0];
		if (!bStands) { return; }
		Place[1] = BorneAt[1] - Was[1] + Place[1];
		Stand();
	}

	void FClassicActor::FollowsBearer()
	{
		if (Bearer != nullptr) { BearersSide = World.Solids.EndsOf(*Bearer, BearersLine).value_or(BearersSide); }
	}

	FMatrix44 FClassicActor::PictureMatrix(FPoint At, bool bMirrored, float Turned) const
	{
		FMatrix44 Matrix = ScaleRotateZXY({bMirrored ? -Scale[0] : Scale[0], Scale[1]}, {0.0f, 0.0f, Tilt});
		if (Turned != 0.0f) { Matrix = Multiply(Matrix, ScaleRotateZXY({1.0f, 1.0f}, {0.0f, 0.0f, Turned})); }
		Matrix.Rows[3] = {At[0], At[1], 0.0f, 1.0f};
		return Matrix;
	}

	void FClassicActor::FCover::Step(bool bHeld)
	{
		if (0 < Steps)
		{
			Left += (Goal - Left) / static_cast<float>(Steps);
			if (!bHeld) { --Steps; }
		}
		else { Left = Goal; }
	}

	void FClassicActor::FCover::LayOver(Presentation::FSpriteLook& Look) const
	{
		Look.FogAmount = Cut(255.0f - Left);
		Look.FogColours[0] = Colour;
		Look.FogSwitch = 1;
	}

	void FClassicActor::Show(bool bHeld)
	{
		for (FClassicPicture* Held : Under()) { Held->bShown = false; }
		for (FClassicPicture* Held : Over()) { Held->bShown = false; }
		Picture.bShown = false;
		Shadow.reset();
		Prepare(bHeld);

		FSprite& Sprite = Picture.Sprite;
		if (0 < TintSteps)
		{
			for (std::size_t I = 0; I < 4; ++I) { TintNow[I] += (TintGoal[I] - TintNow[I]) / static_cast<float>(TintSteps); }
			if (!bHeld) { --TintSteps; }
		}
		else { TintNow = TintGoal; }
		Cover.Step(bHeld);
		SetColour(Sprite, 0, {1.0f, 1.0f, 1.0f, Fade});
		SetColour(Sprite, 2, TintNow);
		if (bBody)
		{
			Presentation::FSpriteLook& Look = Picture.Look;
			if (bUnlit) { SetColour(Sprite, 1, {1.0f, 1.0f, 1.0f, 1.0f}); }
			else
			{
				if (Cover.bOn) { Cover.LayOver(Look); }
				if (const std::optional<FClassicLight> Falls = World.Light ? World.Light(Place[0], LastPlace[0]) : std::nullopt)
				{
					if (FlashLeft == 0)
					{
						Look.FogBlend = Falls->Fog;
						Look.FogColours[1] = Falls->FogColour;
					}
					SetColour(Sprite, 1, Falls->Light);
				}
			}
			// The area's fog is left out again unless the cover is on; a flash shows only without it.
			if (0 < FlashLeft) { --FlashLeft; }
			Look.FogSwitch = FlashLeft != 0 || Cover.bOn ? 1 : 0;
			if (!Cover.bOn)
			{
				if (FlashLeft == 0) { Look.FogAmount = 0; }
				else
				{
					Look.FogBlend = static_cast<uint8>((static_cast<uint32>(FlashLeft) << 7) / FlashLength);
					Look.FogColours[1] = FlashColour;
				}
			}
		}
		if (Sprite.Set != nullptr)
		{
			Sprite.Matrix = PictureMatrix(Place, (Side < 0.0f) != bOtherWay, Turn);
			Sprite.DisplayList = LayerShown();
			bOutOfSight = LiesBesideView();
			if (!bHidden) { ShowUnder(bHeld); }
			Sprite.Pose();
			if (!bHidden)
			{
				Picture.bShown = !bBlinks || (World.Frame & 1) == 0;
				ShowOver(bHeld);
			}
		}
		if (0 < OpacitySteps)
		{
			OpacityNow += (OpacityGoal - OpacityNow) / static_cast<float>(OpacitySteps);
			--OpacitySteps;
		}
		else { OpacityNow = OpacityGoal; }
		if (Picture.bShown && bBody && !bNoShadow) { MeasureShadow(bHeld); }
		else if (bHidden || bNoShadow) { Steadied.reset(); }
		AfterShown();
	}

	void FClassicActor::MeasureShadow(bool bHeld)
	{
		FSprite& Sprite = Picture.Sprite;
		std::array<float, 4> Extent{};
		Sprite.MeasureBounds(Extent);
		float Left = Place[0] + Extent[0], Right = Place[0] + Extent[2];
		const float Quarter = (Extent[3] - Extent[1]) * 0.25f;
		for (std::size_t Index = 0; Index < Sprite.BoxesUsed && Index < Sprite.Boxes.size(); ++Index)
		{
			const FSpriteBoxResult& Box = Sprite.Boxes[Index];
			if ((Box.Box.Flags & ShadowBox) == 0 || Sprite.Tracks.size() <= Box.Track) { continue; }
			Left = Boundless;
			Right = -Boundless;
			for (const FSpritePoint& Corner : Box.Corners)
			{
				const float X = TransformPoint(Sprite.Tracks[Box.Track].World, Corner.X, Corner.Y)[0];
				Left = std::min(Left, X);
				Right = std::max(Right, X);
			}
			break;
		}
		FShadow Cast;
		Cast.Up = std::min(16.0f, Quarter);
		Cast.Down = std::clamp(Quarter, 32.0f, 48.0f);
		if (World.Mends.bSteadiesShadows)
		{
			const std::array<float, 4> Drawn{Left - Place[0], Right - Place[0], Cast.Up, Cast.Down};
			if (!Steadied) { Steadied = {Drawn, Side}; }
			auto& Reach = Steadied->Reach;
			// Turned about, it is so at once.
			if (std::exchange(Steadied->Side, Side) != Side) { Reach = {-Reach[1], -Reach[0], Reach[2], Reach[3]}; }
			for (std::size_t I = 0; !bHeld && I < Reach.size(); ++I) { Reach[I] += (Drawn[I] - Reach[I]) * ShadowFollows; }
			Left = Place[0] + Reach[0];
			Right = Place[0] + Reach[1];
			Cast.Up = Reach[2];
			Cast.Down = Reach[3];
		}
		const float Dark = std::clamp((Ground - Place[1]) / -ShadowReach + 1.0f, LeastShadow, 1.0f);
		Cast.Opacity = Cut(static_cast<float>(ShadowOf.Strength) * Dark * OpacityNow);
		Cast.Colour = ShadowOf.Colour;
		Cast.bAdds = ShadowOf.bAdds;
		Cast.Stretches = World.Floors.Between(Left, Right, [this](float X) { return World.Around(X); });
		if (!Cast.Stretches.empty()) { Shadow = std::move(Cast); }
	}

	void FClassicActor::Light(FClassicPicture& Held) const
	{
		FSprite& Sprite = Held.Sprite;
		Sprite.Colours[1] = Sprite.ColourTargets[1] = Picture.Sprite.Colours[1];
		Sprite.ColourFades[1] = 0;
		Held.Look = Picture.Look;
	}

	bool FClassicActor::IsStill() const { return bBody && World.IsHalted(); }

	void FClassicActor::PoseWith(FClassicPicture& Held, bool bHeld)
	{
		const bool bStill = IsStill(), bWasDue = Held.bDue;
		if (bStill) { Held.bDue = false; }
		Held.Pose(bHeld);
		if (bStill) { Held.bDue = bWasDue; }
	}

	void FClassicActor::ShowWith(FClassicPicture& Held, const std::optional<FPoint>& At, bool bHeld, bool bOwnLight)
	{
		FSprite& Sprite = Held.Sprite;
		SetColour(Sprite, 0, TintNow);
		if (!bOwnLight) { Light(Held); }
		Sprite.Matrix = PictureMatrix(At.value_or(Place), Side < 0.0f, 0.0f);
		Sprite.DisplayList = Layer;
		PoseWith(Held, bHeld);
	}

	void FClassicActor::ShowAlone(FClassicPicture& Held, const FPoint& At, bool bMirrored, bool bHeld, bool bOwnLight, float Turned)
	{
		if (!bOwnLight) { Light(Held); }
		Held.Sprite.Matrix = ScaleRotateZXY({bMirrored ? -1.0f : 1.0f, 1.0f}, {0.0f, 0.0f, Turned});
		Held.Sprite.Matrix.Rows[3] = {World.Around(At[0]), At[1], 0.0f, 1.0f};
		Held.Sprite.DisplayList = Layer;
		PoseWith(Held, bHeld);
	}

	void FClassicActor::Push(float Amount, float Most)
	{
		const bool bLeft = Side < 0.0f;
		float Goes = bLeft ? Speed[0] - Amount : Amount + Speed[0];
		if ((0.0f < Amount) == bLeft) { Goes = Goes < -Most ? -Most : Goes; }
		else { Goes = Most < Goes ? Most : Goes; }
		Speed[0] = Goes;
	}

	void FClassicActor::Lift(float Amount, float Most)
	{
		Speed[1] += Amount;
		if (Amount <= 0.0f) { Speed[1] = Speed[1] < -Most ? -Most : Speed[1]; }
		else { Speed[1] = Most < Speed[1] ? Most : Speed[1]; }
	}

	bool FClassicActor::Fall(float Amount, float Most)
	{
		if (!bStands)
		{
			if (0.0f < Speed[1]) { bMeetsFloors = true; }
			Speed[1] += Amount;
			if (Most < Speed[1]) { Speed[1] = Most; }
			return false;
		}
		if (Speed[1] < 0.0f) { return false; }
		if (!bStood) { Speed[1] = 0.0f; }
		return true;
	}

	bool FClassicActor::Slow(float Amount, float To) { return Ease(Speed[0], Amount, To); }
	bool FClassicActor::Hover(float Amount, float To) { return Ease(Speed[1], Amount, To); }

	void FClassicActor::Rest()
	{
		constexpr float NoSpeed = 1.1920929e-07f;
		const bool bGoes = NoSpeed <= std::sqrt(Speed[0] * Speed[0] + Speed[1] * Speed[1]);
		for (float& Each : Speed) { Each = bGoes ? Each * 0.0f : 0.0f; }
	}

	void FClassicActor::TurnToFlight() { Tilt = -(Atan2f(-Speed[1], Side * Speed[0]) * Side); }

	int32 FClassicActor::TrackKeyOf(const FSprite& Sprite, std::size_t Track)
	{
		if (Sprite.Set == nullptr || Sprite.Tracks.empty()) { return -1; }
		return Track < Sprite.Tracks.size() ? Sprite.Tracks[Track].Start + Sprite.Tracks[Track].Key : 0;
	}

	int32 FClassicActor::LeftOfKey(std::size_t Track) const
	{
		const FSprite& Sprite = Picture.Sprite;
		return Track < Sprite.Tracks.size() ? Sprite.Tracks[Track].Remaining / 1000 : 0;
	}

	bool FClassicActor::IsAtStartOfKey(std::size_t Track) const
	{
		const FSprite& Sprite = Picture.Sprite;
		return Track < Sprite.Tracks.size() && LeftOfKey(Track) == Sprite.Tracks[Track].Duration;
	}

	bool FClassicActor::KeyBegins(int32 Number, std::size_t Track) const
	{
		const FSprite& Sprite = Picture.Sprite;
		return TrackKey(Track) == Number && (Sprite.Flags & SpriteFlags::KeyEnded) != 0
			&& Sprite.Tracks[Track].Remaining / 1000 == Sprite.Tracks[Track].Duration;
	}

	void FClassicActor::Stride(std::span<const FClassicStride> Table, std::size_t Track)
	{
		const FSprite& Sprite = Picture.Sprite;
		if (Sprite.Set == nullptr || Sprite.Tracks.size() <= Track) { return; }
		const int32 Length = static_cast<int32>(Table.size());
		int32 Number = TrackKey(Track);
		float Gone = 0.0f;
		const int32 Passed = Sprite.Tracks[Track].Duration - Sprite.Tracks[Track].Remaining / 1000;
		if (Passed == 0)
		{
			if (Number < 1) { return; }
			if (AnimationOver()) { Number = Length; }
			if (Length < Number) { return; }
			const FClassicStride& Last = Table[static_cast<std::size_t>(Number - 1)];
			if (Last.Distance == 0) { return; }
			Gone = static_cast<float>(Last.Distance);
			if (Last.Steps != 0 && Last.Every != 0 && Last.Every < Last.Steps)
			{
				// What the key's last steps still had to go.
				const int32 Rest = Last.Steps % Last.Every;
				Gone = Gone / static_cast<float>(Last.Steps) * static_cast<float>(Rest != 0 ? Rest : Last.Every);
			}
		}
		else
		{
			if (Number < 0 || Length <= Number) { return; }
			const FClassicStride& Now = Table[static_cast<std::size_t>(Number)];
			if (Now.Steps == 0 || Now.Every == 0 || Passed % Now.Every != 0) { return; }
			Gone = static_cast<float>(Now.Distance) / static_cast<float>(Now.Steps) * static_cast<float>(Now.Every);
		}
		Place[0] += Gone * Side * (bOtherWay ? -1.0f : 1.0f);
	}

	FClassicActor::FPoint FClassicActor::Middle()
	{
		std::array<float, 4> Extent{};
		Picture.Sprite.MeasureBounds(Extent);
		return {(Extent[0] + Extent[2]) * 0.5f + Place[0], (Extent[1] + Extent[3]) * 0.5f + Place[1]};
	}

	bool FClassicActor::LiesBesideView() const
	{
		const FSprite& Sprite = Picture.Sprite;
		if (!World.IsOutOfSight || Sprite.Set == nullptr || Sprite.Set->Animations.size() <= static_cast<std::size_t>(Sprite.Animation)) { return false; }
		const std::array<float, 4>& Bounds = Sprite.Set->Animations[static_cast<std::size_t>(Sprite.Animation)].Bounds;
		std::array<float, 4> Box{Boundless, Boundless, -Boundless, -Boundless};
		for (std::size_t Corner = 0; Corner < 4; ++Corner)
		{
			const FPoint At = TransformPoint(Sprite.Matrix, Bounds[(Corner & 1) * 2], Bounds[(Corner >> 1) * 2 + 1]);
			for (std::size_t Axis = 0; Axis < 2; ++Axis)
			{
				Box[Axis] = std::min(Box[Axis], At[Axis]);
				Box[Axis + 2] = std::max(Box[Axis + 2], At[Axis]);
			}
		}
		return World.IsOutOfSight(Box);
	}

	bool FClassicActor::FadeAway(float By)
	{
		Fade = std::max(0.0f, Fade - By);
		return Fade <= 0.0f;
	}

	bool FClassicActor::PastGoal() const
	{
		const float Goal = World.Around(Key.Values[0]);
		return (0.0f < Side && Goal < Place[0]) || (Side < 0.0f && Place[0] < Goal);
	}
}
