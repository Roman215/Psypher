#include "Presentation/Classic/ClassicStage.h"

#include "Presentation/DisplayList.h"
#include "Simulation/Classic/ClassicWorld.h"
#include "Simulation/Math/Matrix44.h"
#include "Simulation/Math/SingleFloat.h"
#include "Simulation/StageCamera.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr float ByteUnit = 0.003921569f;
		/** Half of what is seen at the view's own scale. */
		constexpr float HalfWidth = 400.0f;
		constexpr float HalfHeight = 224.0f;
		/** A drawing begun by how far it is: the distance its animation lasts for, and that of one step. */
		constexpr int32 DistanceSpan = 1500;
		constexpr int32 DistanceStep = 15;
		/** The stretch of the ground about the area's seam. */
		constexpr float SeamStretch = 6000.0f;

		uint8 Cut(float Value) { return static_cast<uint8>(TruncateToInt32(Value)); }

		uint8 CutUnit(float Value)
		{
			return Value <= 1.0f ? (Value < 0.0f ? uint8{0} : Cut(Value * 255.0f)) : uint8{255};
		}

		/** One end of a span brought within half a width of the view. */
		float SpanEnd(float End, float View, float Width)
		{
			const float Half = Width * 0.5f;
			if (Half <= 0.0f) { return End; }
			if (End - View <= Half)
			{
				while (End - View < -Half) { End = Width + End; }
			}
			else
			{
				do { End -= Width; } while (Half < End - View);
			}
			return End;
		}

		std::array<float, 4> LightOf(const std::array<uint8, 4>& Bytes)
		{
			std::array<float, 4> Light{};
			for (std::size_t I = 0; I < 4; ++I) { Light[I] = static_cast<float>(Bytes[I]) * ByteUnit; }
			return Light;
		}
	}

	void SetSpriteColour(FSprite& Sprite, std::size_t Which, const std::array<float, 4>& Colour)
	{
		const FSpriteColour Bytes{Cut(Colour[0] * 255.0f), Cut(Colour[1] * 255.0f), Cut(Colour[2] * 255.0f), Cut(Colour[3] * 255.0f)};
		Sprite.Colours[Which] = Sprite.ColourTargets[Which] = Bytes;
		Sprite.ColourFades[Which] = 0;
	}

	void FClassicShade::Put(FSprite& Sprite, FSpriteLook& Look) const
	{
		Look.FogSwitch = 1;
		Look.FogBlend = Cut(255.0f - Clear);
		Look.FogColours[1] = Colour;
		SetSpriteColour(Sprite, 1, Light);
		Sprite.Flags = Light[3] < 1.0f ? Sprite.Flags | SpriteFlags::StraightParts : Sprite.Flags & ~SpriteFlags::StraightParts;
	}

	FClassicAreaName FClassicAreaName::Of(std::string_view File)
	{
		const auto Digit = [File](std::size_t At) { return At < File.size() && '0' <= File[At] && File[At] <= '9' ? File[At] - '0' : -1; };
		FClassicAreaName Name;
		if (Digit(4) < 0 || Digit(5) < 0) { return Name; }
		Name.Number = Digit(4) * 10 + Digit(5);
		if (7 < File.size() && File[6] == '_')
		{
			const int32 Letter = (File[7] | 0x20) - 'a';
			Name.Letter = 0 <= Letter && Letter < 26 ? Letter : -1;
		}
		Name.Figure = Digit(8);
		return Name;
	}

	FClassicStage::FPart FClassicStage::MakePart(const FAreaLane& Lane, const FAreaPart& Record, uint32 View, const FClassicAreaArt& Art)
	{
		FPart Part;
		Part.Record = &Record;
		Part.Picture = Art.Pictures[Record.Picture];
		Part.Sprite.Set = Art.Animations[Record.AnimationFile];
		Part.Sprite.Flags |= SpriteFlags::Playing;
		Part.Sprite.DisplayList = static_cast<int16>(View);
		Part.Sprite.SetAnimation(Record.Animation, 0.0f, nullptr);
		Part.X = Lane.FactorX * Record.X;
		Part.Y = Lane.FactorY * Record.Y;
		FSpriteColour Colour;
		Colour.R = CutUnit(static_cast<float>(Record.Colour[0]) * ByteUnit);
		Colour.G = CutUnit(static_cast<float>(Record.Colour[1]) * ByteUnit);
		Colour.B = CutUnit(static_cast<float>(Record.Colour[2]) * ByteUnit);
		Colour.A = CutUnit(static_cast<float>(Record.Colour[3]) * ByteUnit);
		Part.Sprite.Colours[0] = Part.Sprite.ColourTargets[0] = Colour;
		Part.Look.FogSwitch = 1;
		Part.Look.FogAmount = Cut(255.0f - Record.Clear);
		Part.Look.FogColours[0] = {Record.FogColour[0], Record.FogColour[1], Record.FogColour[2], 255};
		const float ScaleX = ((Record.Flags & AreaPartFlags::FlipX) != 0 ? -1.0f : 1.0f) * Record.ScaleX;
		const float ScaleY = ((Record.Flags & AreaPartFlags::FlipY) != 0 ? -1.0f : 1.0f) * Record.ScaleY;
		FMatrix44& Matrix = Part.Sprite.Matrix;
		Matrix = ScaleRotateZXY({ScaleX, ScaleY}, {0.0f, 0.0f, Record.Turn});
		if (Part.Sprite.Set != nullptr && Record.Animation < Part.Sprite.Set->Animations.size())
		{
			const std::array<float, 4>& Box = Part.Sprite.Set->Animations[Record.Animation].Bounds;
			std::array<float, 4>& Extent = Part.Extent;
			const std::array Corners{TransformPoint(Matrix, Box[0], Box[1]), TransformPoint(Matrix, Box[0], Box[3]),
				TransformPoint(Matrix, Box[2], Box[1]), TransformPoint(Matrix, Box[2], Box[3])};
			Extent = {Corners[0][0], Corners[0][1], Corners[0][0], Corners[0][1]};
			for (const std::array<float, 2>& Corner : Corners)
			{
				Extent = {MinimumOf(Extent[0], Corner[0]), MinimumOf(Extent[1], Corner[1]), MaximumOf(Extent[2], Corner[0]),
					MaximumOf(Extent[3], Corner[1])};
			}
		}
		Matrix.Rows[3] = {Part.X, Part.Y, 0.0f, 1.0f};
		Part.Wait = Record.Delay;
		return Part;
	}

	FClassicStage::FClassicStage(const FClassicArea& Area, FClassicAreaName InName, const FClassicAreaArt& Art)
		: Record(&Area), Name(InName), Shades(static_cast<std::size_t>(std::max(Area.Shades, 0)))
	{
		for (FClassicShade& Shade : Shades) { Shade.Colour = {255, 255, 255, 255}; }
		uint32 View = 0;
		for (const FAreaLane& Given : Area.Lanes)
		{
			FLane Lane;
			Lane.Record = &Given;
			Lane.View = View;
			Lane.Width = Given.FactorX * Area.Width;
			for (const FAreaPart& Part : Given.Parts) { Lane.Parts.push_back(MakePart(Given, Part, View, Art)); }
			const bool bGround = (Given.Flags & AreaLaneFlags::Ground) != 0;
			if (bGround) { GroundLane = Lanes.size(); }
			View += bGround ? GroundViews : 1;
			Lanes.push_back(std::move(Lane));
		}
	}

	void FClassicStage::SetScale(float Scale)
	{
		// The least and the greatest the view is ever shown at while a scene plays.
		constexpr float Least = 0.1f, Greatest = 1000000.0f;
		ViewScale = Least <= Scale ? (Greatest < Scale ? Greatest : Scale) : Least;
		Inverse = 1.0f / ViewScale;
	}

	void FClassicStage::Step(bool bStill)
	{
		if (0.0f < Near.Steps || 0.0f < Far.Steps)
		{
			const auto NearTint = Near.Step(bStill), FarTint = Far.Step(bStill);
			const auto NearDepth = NearHaze.Step(bStill), FarDepth = FarHaze.Step(bStill);
			bool bFar = true;
			for (std::size_t Index = 0; Index < Lanes.size(); ++Index)
			{
				if ((Lanes[Index].Record->Flags & AreaLaneFlags::Ground) != 0)
				{
					bFar = false;
					continue;
				}
				if (const auto& Tint = bFar ? FarTint : NearTint)
				{
					for (std::size_t I = 0; I < 4; ++I) { Lanes[Index].Tint[I] = static_cast<float>(TruncateToInt32((*Tint)[I])) / 255.0f; }
				}
				if (const auto& Depth = bFar ? FarDepth : NearDepth) { Lanes[Index].Haze = (*Depth)[0]; }
			}
		}
		for (const FAreaShadeSpan& Span : Record->LaneShades)
		{
			if (0 <= Span.Shade && static_cast<std::size_t>(Span.Shade) < Shades.size())
			{
				BlendShade(ViewX, LastViewX, Span, Shades[static_cast<std::size_t>(Span.Shade)]);
			}
		}
		LastViewX = ViewX;
	}

	void FClassicStage::PlaceViews(FDisplayList& List)
	{
		for (FLane& Lane : Lanes)
		{
			const FAreaLane& Given = *Lane.Record;
			Lane.X = ViewX * Given.FactorX;
			Lane.Y = ViewY * Given.FactorY;
			if ((Given.Flags & AreaLaneFlags::HeldToActor) != 0)
			{
				Lane.X = Held ? ViewX - (*Held)[0] : 0.0f;
				Lane.Y = Held ? ViewY - (*Held)[1] : 0.0f;
			}
			Lane.PictureX = !Picture ? Lane.X : (Given.Flags & AreaLaneFlags::HeldToActor) == 0 ? Picture->X * Given.FactorX : Held ? Picture->X - (*Held)[0] : 0.0f;
			FMatrix44 Matrix = FMatrix44::Identity();
			for (std::size_t Axis = 0; Axis < 3; ++Axis) { Matrix.Rows[Axis][Axis] = ViewScale; }
			Matrix.Rows[3] = {-(ViewScale * Lane.PictureX), -(ViewScale * Lane.Y), 0.0f, 1.0f};
			const bool bGround = (Given.Flags & AreaLaneFlags::Ground) != 0;
			for (uint32 I = 0; I < (bGround ? GroundViews : 1); ++I) { SetView(List.Settings[Lane.View + I], Matrix); }
			if (bGround)
			{
				for (const uint32 View : CopiedViews) { SetView(List.Settings[View], Matrix); }
			}
		}
	}

	bool FClassicStage::Sees(const FLane& Lane, const FPart& Part, float X) const
	{
		const float Across = Inverse * HalfWidth, Down = Inverse * HalfHeight;
		const std::array<float, 4>& E = Part.Extent;
		return Part.Y + E[1] <= Lane.Y + Down && Lane.Y - Down <= Part.Y + E[3] && X + E[0] <= Lane.X + Across
			&& Lane.X - Across <= X + E[2];
	}

	bool FClassicStage::IsTripled(const FLane& Lane) const
	{
		switch (Name.Number)
		{
		case 2: return Lane.View == 2;
		case 3: return Lane.View == 1 || Lane.View == 2;
		case 4: return Lane.View == 1;
		case 18: return Lane.View < 4;
		case 19: return Lane.View < 1;
		case 20: return true;
		default: return false;
		}
	}

	std::size_t FClassicStage::SeamParts(const FLane& Lane) const
	{
		if (Name.Number != 6 || !GroundLane || Lane.View + 1 != GroundView()) { return 0; }
		std::size_t Parts = 0;
		if (Name.Letter == -1 && Name.Figure == -1) { Parts = 11; }
		else if (Name.Letter == 0 && 1 <= Name.Figure && Name.Figure <= 3) { Parts = 9; }
		const int32 Stretches = TruncateToInt32(Lane.Width / SeamStretch) + 1;
		const int32 Here = TruncateToInt32(Lane.X / SeamStretch);
		return 2 <= Stretches && (Here == 0 || Here == Stretches - 2) ? Parts : 0;
	}

	void FClassicStage::Light(const FLane& Lane, const FPart& Part, FSprite& Sprite, FSpriteLook& Look) const
	{
		const int16 Own = Part.Record->Shade;
		if (Own < 0) { Lane.Shade.Put(Sprite, Look); }
		else if (static_cast<std::size_t>(Own) < Shades.size()) { Shades[static_cast<std::size_t>(Own)].Put(Sprite, Look); }
		SetSpriteColour(Sprite, 2, Lane.Tint);
		Look.FogScale = Lane.Haze;
	}

	void FClassicStage::DrawPart(FDisplayList& List, const FLane& Lane, FPart& Part) const
	{
		Part.Sprite.Matrix.Rows[3] = {GoRound(Part.X, Lane.X, Lane.Width), Part.Y, 0.0f, 1.0f};
		Light(Lane, Part, Part.Sprite, Part.Look);
		Part.Sprite.Pose();
		QueueSpriteDraws(List, Part.Sprite, Part.Look, Part.Picture);
	}

	void FClassicStage::DrawTripled(FDisplayList& List, const FLane& Lane, FPart& Part) const
	{
		const float X = Name.Number == 3 ? GoRound(Part.X, Lane.X, Lane.Width) : Part.X;
		Light(Lane, Part, Part.Sprite, Part.Look);
		const FMatrix44 Own = Part.Sprite.Matrix;
		const bool bRightOver = IsRightOver();
		const auto DrawAt = [&](float Place, int32 Layer)
		{
			Part.Sprite.Matrix.Rows[3] = {Place, Part.Y, 0.0f, 1.0f};
			Part.Sprite.Priority = Layer;
			Part.Sprite.Pose();
			QueueSpriteDraws(List, Part.Sprite, Part.Look, Part.Picture);
		};
		DrawAt(X, 1);
		if (Sees(Lane, Part, X + Lane.Width)) { DrawAt(X + Lane.Width, bRightOver ? 2 : 0); }
		if (Sees(Lane, Part, X - Lane.Width)) { DrawAt(X - Lane.Width, bRightOver ? 0 : 2); }
		Part.Sprite.Matrix = Own;
	}

	bool FClassicStage::DrawRepeated(FDisplayList& List, const FLane& Lane, FPart& Part) const
	{
		const float Across = Inverse * Picture->Across * 0.5f, Down = Inverse * HalfHeight;
		const std::array<float, 4>& E = Part.Extent;
		const bool bTripled = IsTripled(Lane);
		if (Lane.Y + Down < Part.Y + E[1] || Part.Y + E[3] < Lane.Y - Down) { return false; }
		const float X = bTripled && Name.Number != 3 ? Part.X : GoRound(Part.X, Lane.X, Lane.Width);
		const float Before = Lane.PictureX - Across - E[2] - X, Behind = Lane.PictureX + Across - E[0] - X;
		const bool bRound = 0.0f < Lane.Width;
		if (!bRound && (0.0f < Before || Behind < 0.0f)) { return false; }
		const int32 First = bRound ? TruncateToInt32(std::ceil(Before / Lane.Width)) : 0, Last = bRound ? TruncateToInt32(std::floor(Behind / Lane.Width)) : 0;
		if (Last < First) { return false; }
		FSprite& Shown = Part.Wider ? *Part.Wider : Part.Sprite;
		Light(Lane, Part, Shown, Part.Look);
		const int32 Priority = Part.Sprite.Priority;
		const auto DrawAt = [&](int32 Lap)
		{
			Shown.Matrix.Rows[3] = {X + static_cast<float>(Lap) * Lane.Width, Part.Y, 0.0f, 1.0f};
			Shown.Priority = bTripled ? 1 + (IsRightOver() ? Lap : -Lap) : Priority;
			Shown.Pose();
			QueueSpriteDraws(List, Shown, Part.Look, Part.Picture);
		};
		// The one the original shows lies over the others.
		for (int32 Lap = First; Lap <= Last; ++Lap)
		{
			if (Lap != 0) { DrawAt(Lap); }
		}
		if (First <= 0 && 0 <= Last) { DrawAt(0); }
		return true;
	}

	std::vector<FPaintedSpan> FClassicStage::EndsOfLanes() const
	{
		// Painted for the farthest the view goes off while it is played: in some it goes back as far as the bosses are large.
		constexpr int32 FirstOfBosses = 10, LastOfBosses = 19;
		constexpr float FarOff = 0.66f, Above = 368.0f, Below = 224.0f;
		/** The view is held so far within a stage's bounds, and right at an area's. */
		constexpr float Inside = 16.0f;
		/** What goes with an actor fades wider at its edges. */
		constexpr float HeldFades = 12.0f;
		const std::array<float, 4>& Seen = Record->ViewBounds;
		FStageCameraLayout Layout;
		Layout.MinimumZoom = FirstOfBosses <= Name.Number && Name.Number <= LastOfBosses ? FarOff : 1.0f;
		Layout.Bounds = {Seen[0] - Inside, std::max(Seen[1], Above - Record->Height), Seen[2] + Inside, std::min(Seen[3], Below)};
		Layout.Loop = Record->Width <= Seen[2] - Seen[0];
		std::vector<FPaintedSpan> Made;
		for (const FLane& Lane : Lanes)
		{
			// What passes no slower than the ground is never seen farther than in the original's picture.
			if (!Stands(Lane) && (Layout.Loop || 1.0f <= Lane.Record->FactorX))
			{
				Made.emplace_back();
				continue;
			}
			std::vector<FPaintedPicture> Pictures;
			for (const FPart& Part : Lane.Parts)
			{
				// One that passes comes round again.
				for (const float Lap : Stands(Lane) ? std::vector{0.0f} : std::vector{-Lane.Width, 0.0f, Lane.Width})
				{
					FMatrix44 World = Part.Sprite.Matrix;
					World.Rows[3] = {Part.X + Lap, Part.Y, 0.0f, 1.0f};
					Pictures.push_back({&Part.Sprite, World});
				}
			}
			FLaneFields Fields;
			Fields.ScrollX = Lane.Record->FactorX;
			Fields.ScrollY = Lane.Record->FactorY;
			FPaintedSpan& Span = Made.emplace_back(PaintedSpan(Layout, Fields, Pictures, GroundLane && Lanes[*GroundLane].View < Lane.View));
			if ((Lane.Record->Flags & AreaLaneFlags::HeldToActor) != 0)
			{
				Span.Left += HeldFades;
				Span.Right -= HeldFades;
			}
		}
		return Made;
	}

	void FClassicStage::Extend(FDisplayFrame& Frame)
	{
		if (Ends.empty()) { Ends = EndsOfLanes(); }
		for (std::size_t Index = 0; Index < Lanes.size(); ++Index)
		{
			if (Ends[Index].bAtSides) { Frame.MoveToSides(Lanes[Index].View); }
			else { Frame.MirrorBeyond(Lanes[Index].View, Ends[Index].Left, Ends[Index].Right); }
		}
	}

	void FClassicStage::Draw(FDisplayList& List, bool bStill, ISpriteEvents* Events)
	{
		for (FLane& Lane : Lanes)
		{
			const int16 Shade = Lane.Record->Shade;
			if (0 <= Shade && static_cast<std::size_t>(Shade) < Shades.size()) { Lane.Shade = Shades[static_cast<std::size_t>(Shade)]; }
			const bool bTripled = IsTripled(Lane);
			const std::size_t Over = SeamParts(Lane);
			for (std::size_t I = 0; I < Lane.Parts.size(); ++I)
			{
				FPart& Part = Lane.Parts[I];
				const uint16 Flags = Part.Record->Flags;
				bool bMoves = true;
				if ((Flags & AreaPartFlags::StartsByDistance) != 0)
				{
					bMoves = false;
					if (0 < TruncateToInt32(GroundWidth()))
					{
						const int32 Left = DistanceSpan - TruncateToInt32(ViewX) % DistanceSpan;
						Part.Sprite.SetAnimation(Part.Sprite.Animation, 0.0f, nullptr);
						for (int32 Step = 0; Step < Left / DistanceStep; ++Step) { Part.Sprite.Step(Events); }
					}
				}
				Part.Sprite.Priority = I < Over ? 1 : 0;
				const bool bRepeats = Picture && (!bTripled || 0.0f < Lane.Width);
				if (!Picture) { Part.Wider.reset(); }
				if (bRepeats)
				{
					constexpr uint16 MovesOnItsOwn = AreaPartFlags::StartsByDistance | AreaPartFlags::MovesUnseen | AreaPartFlags::RestartsUnseen;
					if (!Part.Wider && !bTripled && (Flags & MovesOnItsOwn) == 0) { Part.Wider = Part.Sprite; }
					if (DrawRepeated(List, Lane, Part) && Part.Wider && !bStill && Part.Wait <= 0) { Part.Wider->Step(nullptr); }
				}
				else if (bTripled) { DrawTripled(List, Lane, Part); }
				if (!bTripled && Sees(Lane, Part, GoRound(Part.X, Lane.X, Lane.Width)))
				{
					if (!bRepeats) { DrawPart(List, Lane, Part); }
				}
				else if (!bTripled)
				{
					if (!bStill && (Flags & AreaPartFlags::RestartsUnseen) != 0)
					{
						Part.Sprite.SetAnimation(Part.Sprite.Animation, 0.0f, nullptr);
					}
					bMoves = bMoves && (Flags & AreaPartFlags::MovesUnseen) != 0;
				}
				if (bStill) { continue; }
				if (0 < Part.Wait) { --Part.Wait; }
				else if (bMoves) { Part.Sprite.Step(Events); }
			}
		}
	}

	void FClassicStage::Restart()
	{
		for (FLane& Lane : Lanes)
		{
			for (FPart& Part : Lane.Parts)
			{
				Part.Sprite.SetAnimation(Part.Record->Animation, 0.0f, nullptr);
				Part.Wider.reset();
				Part.Wait = Part.Record->Delay;
			}
		}
	}

	std::optional<std::array<float, 4>> FClassicStage::FFade::Step(bool bStill)
	{
		if (Steps <= 0.0f) { return {}; }
		const float Part = Gone / Steps;
		std::array<float, 4> Now{};
		for (std::size_t I = 0; I < 4; ++I) { Now[I] = From[I] + (To[I] - From[I]) * Part; }
		if (!bStill) { Gone += 1.0f; }
		if (Steps < Gone) { Steps = Gone = 0.0f; }
		return Now;
	}

	FClassicStage::FFade FClassicStage::TintFade(const std::array<uint8, 4>& From, const std::array<uint8, 4>& To, float Steps)
	{
		FFade Fade;
		std::copy(From.begin(), From.end(), Fade.From.begin());
		std::copy(To.begin(), To.end(), Fade.To.begin());
		Fade.Steps = Steps;
		return Fade;
	}

	void FClassicStage::FadeNear(const std::array<uint8, 4>& From, const std::array<uint8, 4>& To, float Steps)
	{
		Near = TintFade(From, To, Steps);
	}

	void FClassicStage::FadeFar(const std::array<uint8, 4>& From, const std::array<uint8, 4>& To, float Steps)
	{
		Far = TintFade(From, To, Steps);
	}

	void FClassicStage::FadeNearHaze(float From, float To, float Steps) { NearHaze = {{From}, {To}, Steps, 0.0f}; }

	void FClassicStage::FadeFarHaze(float From, float To, float Steps) { FarHaze = {{From}, {To}, Steps, 0.0f}; }

	float FClassicStage::Around(float X) const
	{
		if (!GroundLane) { return X; }
		const FLane& Ground = Lanes[*GroundLane];
		return GoRound(X, Ground.X, Ground.Width);
	}

	bool FClassicStage::BlendShade(float X, float LastX, const FAreaShadeSpan& Span, FClassicShade& Into) const
	{
		// The span's ends are taken as the view sees them, about the middle of the screen.
		constexpr float Middle = 960.0f;
		const float From = SpanEnd(Span.From, ViewX, Record->Width), To = SpanEnd(Span.To, ViewX, Record->Width);
		const float Now = Middle - X, Before = Middle - LastX;
		const float Start = From + Now, End = To + Now;
		if (Start <= Middle && Middle < End)
		{
			const float Length = End - Start;
			const float Part = Length != 0.0f ? (Middle - Start) / Length : 0.0f;
			Into.Clear = (1.0f - ((1.0f - Part) * Span.Darkness[0] + Part * Span.Darkness[1])) * 255.0f;
			for (std::size_t I = 0; I < 3; ++I)
			{
				const float A = Span.Colours[0][I], B = Span.Colours[1][I];
				Into.Colour[I] = Cut(A + Part * (B - A));
			}
			for (std::size_t I = 0; I < 4; ++I)
			{
				const float A = Span.Lights[0][I], B = Span.Lights[1][I];
				Into.Light[I] = (A + (B - A) * Part) * ByteUnit;
			}
			return true;
		}
		// Left in this step: the light of the end it was left by stays.
		if (Middle < From + Before || To + Before <= Middle) { return false; }
		const std::size_t By = Start <= Middle ? 1 : 0;
		Into.Clear = (1.0f - Span.Darkness[By]) * 255.0f;
		for (std::size_t I = 0; I < 3; ++I) { Into.Colour[I] = Span.Colours[By][I]; }
		Into.Light = LightOf(Span.Lights[By]);
		return true;
	}

	bool FClassicStage::ActorShade(float X, float LastX, FClassicShade& Into) const
	{
		for (const FAreaShadeSpan& Span : Record->ActorShades)
		{
			if (BlendShade(X, LastX, Span, Into)) { return true; }
		}
		return false;
	}
}
