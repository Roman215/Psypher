#include "Presentation/Classic/ClassicPanels.h"

#include "Presentation/SpriteSubmission.h"
#include "Simulation/Classic/ClassicPad.h"
#include "Simulation/Player/LogicalInputs.h"
#include "Text/PortLines.h"

#include <algorithm>
#include <utility>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr int32 FirstRepeat = 15, NextRepeat = 4;

		/** The boxes' names up to the number of their phase, and where their words stand. By name: the later releases' interface
		 * numbers them otherwise. The last letters are a wide screen's. */
		struct FBox
		{
			std::string_view Name;
			float X, Y;
		};
		constexpr float LinesX = -270.0f;
		constexpr std::array Boxes{FBox{"MULTI_HELP_", LinesX, 180.0f}, FBox{"MULTI_HELP_2_", LinesX, 150.0f}, FBox{"MULTI_HELP_3_", LinesX, 120.0f},
			FBox{"MULTI_HELP_S", 161.0f, 168.0f}, FBox{"MULTI_HELP_U", 0.0f, 0.0f}, FBox{"MULTI_F_1_", LinesX, -12.0f}, FBox{"MULTI_F_2_", LinesX, -27.0f},
			FBox{"MULTI_F_3_", LinesX, -42.0f}, FBox{"MULTI_F_4_", LinesX, -57.0f}, FBox{"MULTI_F_5_", LinesX, -72.0f}, FBox{"MULTI_F_6_", LinesX, -87.0f},
			FBox{"MULTI_F_7_", 0.0f, 0.0f}};
		constexpr std::string_view Wide = "_00";

		std::string BoxName(int32 Kind, FClassicPanel::EPhase Phase)
		{
			std::string Name(Boxes[static_cast<std::size_t>(Kind)].Name);
			Name += static_cast<char>('1' + static_cast<int32>(Phase));
			return Name += Wide;
		}

		/** A row's box, and the shorter one of a row that has more beside its words: as it opens, rests, is the chosen one, closes. */
		constexpr std::array<std::string_view, 4> RowBoxes{"MULTI_B_2_1", "MULTI_B_2_2", "MULTI_B_2_3", "MULTI_B_2_4"};
		constexpr std::array<std::string_view, 4> ShortRowBoxes{"MULTI_B_1_1", "MULTI_B_1_2", "MULTI_B_1_3", "MULTI_B_1_4"};
		constexpr std::size_t RowOpens = 0, RowRests = 1, RowChosen = 2, RowCloses = 3;
		constexpr std::string_view TickBox = "CHEAKBOX_A", Arrow = "ARROW_A", SliderBox = "VOLUME_A", LoudSliderBox = "VOLUME_B", ScrollBar = FClassicPen::ScrollBar;
		constexpr float ShortRowX = -120.0f, WordX = 90.0f, TickX = -180.0f, BarX = 200.0f, WidestShort = 120.0f;
		constexpr std::array<float, 2> ArrowsX{20.0f, 160.0f};
		constexpr std::string_view TitleBox = "MULTI_F_1_1_00";
		/** The steps before a row shows whether it is the chosen one. */
		constexpr int32 RowsSettle = 0x15;
		constexpr float RowHeight = 30.0f, RowsDown = 3.0f, SpriteDown = 12.0f, WordsDown = 4.0f, WidestLabel = 280.0f;
		constexpr float TitleUp = 61.0f, TitleSpriteDown = 8.0f;

		constexpr std::string_view YesNoOpens = "SELECT_1", YesNoRests = "SELECT_2", YesNoCloses = "SELECT_3";
		constexpr std::string_view YesChosen = "SELECT_YES_1", YesTaken = "SELECT_YES_2", NoChosen = "SELECT_NO_1", NoTaken = "SELECT_NO_2";
		constexpr float YesNoLineY = -108.0f;

		constexpr float LineHeight = 24.0f;
		constexpr uint32 HintTurn = 120;
		/** The widest line of the port's at the foot, and the most lines the usual box has room for. */
		constexpr float WidestHint = 640.0f;
		constexpr std::ptrdiff_t HintLines = 2;

		/** The boxes of names, each so much wider than the one before. */
		constexpr std::array<std::string_view, 8> NameBoxes{"ITEM_NAME_1", "ITEM_NAME_2", "ITEM_NAME_3", "ITEM_NAME_4", "ITEM_NAME_5", "ITEM_NAME_6",
			"ITEM_NAME_7", "ITEM_NAME_8"};
		constexpr int32 NameBoxWider = 36;
		/** How far under its thing a name stands; so far down the screen it stands over it, higher by so much. */
		constexpr float NameUnder = 48.0f, NamesTurn = 164.0f, NameOver = 96.0f;

		constexpr int16 LetterFade = 18;

		bool IsMarked(const FSprite& Sprite) { return (Sprite.Flags & SpriteFlags::Marked) != 0; }
	}

	FClassicAsks FClassicAsks::Of(const FLogicalInputs& Inputs)
	{
		const auto Goes = [&Inputs](ELogicalInput Input)
		{
			if (Inputs.Pressed(Input)) { return true; }
			const int32 Held = Inputs.Held(Input) ? Inputs.HeldTicks(Input) - 1 : 0;
			return FirstRepeat <= Held && (Held - FirstRepeat) % NextRepeat == 0;
		};
		return {Goes(ELogicalInput::MenuUp), Goes(ELogicalInput::MenuDown), Inputs.Pressed(ELogicalInput::MenuConfirm),
			Inputs.Pressed(ELogicalInput::MenuCancel), Inputs.Pressed(ELogicalInput::Pause)};
	}

	FClassicAsks FClassicAsks::Of(const FClassicPad& Pad)
	{
		return {Pad.Repeats(EClassicButton::Up, FirstRepeat, NextRepeat), Pad.Repeats(EClassicButton::Down, FirstRepeat, NextRepeat),
			Pad.Pressed(EClassicButton::Take), Pad.Pressed(EClassicButton::Cancel), Pad.Pressed(EClassicButton::Options)};
	}

	FClassicDevice::FClassicDevice(const FLettering& InLetters, const FSpriteSheet& Interface)
		: Buttons(Interface), Letters(InLetters), Own(Letters.Classic().Icons), Icons(Own.begin(), Own.end()), Keys(KeyCount + FPadButtons::Count)
		, Lettering(Letters.Classic())
	{
		for (std::size_t Key = 0; Key < Keys.size(); ++Key) { Keys[Key].Animation = static_cast<uint16>(FirstKey + static_cast<int32>(Key)); }
		Lettering.Icons = Icons;
		Lettering.Own = Keys;
	}

	FClassicDevice::FShown FClassicDevice::Shows(int32 Animation) const
	{
		if (FirstKey <= Animation)
		{
			const std::size_t Key = static_cast<std::size_t>(Animation - FirstKey);
			if (Pictures.Keys.Buttons == nullptr || Keys.size() <= Key) { return {}; }
			return Key < KeyCount ? FShown{&Pictures.Keys, Pictures.Keys.Buttons->ByControl[Key / FKeyBindings::Each][Key % FKeyBindings::Each]}
				: Button(Pictures.Pad, ButtonNumber::Of(static_cast<EPadButton>(Key - KeyCount)), -1);
		}
		const int32 Number = ButtonShownBy(Animation);
		return 0 <= Number ? Button(Pictures.Device, Number, Animation) : FShown();
	}

	FClassicDevice::FShown FClassicDevice::Button(const FButtonSheets::FSheet& Sheet, int32 Number, int32 Like) const
	{
		const int32 Stands = Pictures.StandsFor(Sheet, Number);
		const int32 Shown = Sheet.Buttons != nullptr ? Sheet.Buttons->ByNumber[static_cast<std::size_t>(Stands)] : -1;
		if (0 <= Shown) { return {&Sheet, Shown}; }
		return Stands == Number && 0 <= Like ? FShown() : FShown{nullptr, ButtonAnimation(Stands, Like)};
	}

	void FClassicDevice::Follow(const FButtonSheets& InSheets)
	{
		Pictures = InSheets;
		const auto WidthOf = [this](int32 Animation)
		{
			/** So much of a picture's width is its edge, which the letters about it may touch. */
			constexpr float Edge = 2.0f;
			const FShown Shown = Shows(Animation);
			if (Shown.Animation < 0) { return 0.0f; }
			if (Shown.Sheet == nullptr)
			{
				const auto Like = std::ranges::find(Own, Shown.Animation, &FClassicIcon::Animation);
				return Like != Own.end() ? Like->Width : 0.0f;
			}
			const std::array<float, 4>& Bounds = Shown.Sheet->Buttons->Sprites.Animations[static_cast<std::size_t>(Shown.Animation)].Bounds;
			return Bounds[2] - Bounds[0] - Edge;
		};
		for (std::size_t Index = 0; Index < Icons.size(); ++Index)
		{
			Icons[Index] = Own[Index];
			// A long one of the art's leaves no gap about a round one; none stands closer than the art's round ones do.
			const float Shown = WidthOf(Own[Index].Animation);
			if (0.0f < Shown) { Icons[Index].Width = std::max(std::min(Own[Index].Width, Own.front().Width), Shown); }
		}
		for (FClassicIcon& Key : Keys) { Key.Width = WidthOf(Key.Animation); }
	}

	FClassicPen::FClassicPen(const FLettering& InLetters, const FSpriteSheet& Art, uint32 FontPicture, std::span<const std::string> InMessages)
		: Sheet(Art), Letters(InLetters), Font(FontPicture), Messages(InMessages)
	{
		Settings.Font = &Letters.Font(EGameFont::B).Drawing;
		Settings.Tables = &Letters.Classic();
		Settings.WidthFactor = Letters.Width();
		Settings.Lower = Letters.Lower();
		Icon.Set = Sheet.Sprites;
	}

	std::string FClassicPen::Message(int32 Number) const
	{
		if (ButtonLine::First <= Number && Number < ButtonLine::End)
		{
			return "@#(" + std::to_string(FClassicDevice::PadIcon(static_cast<EPadButton>(Number - ButtonLine::First))) + ")";
		}
		if (KeyLine::First <= Number && Number < KeyLine::End)
		{
			const auto Picture = [Number](std::size_t Each)
			{ return "@#(" + std::to_string(FClassicDevice::KeyIcon(static_cast<std::size_t>(Number - KeyLine::First) / 2, Each)) + ")"; };
			const bool bBoth = (Number - KeyLine::First) % 2 != 0;
			return bBoth ? Picture(0) + " " + Picture(1) : Picture(0);
		}
		if (PortLine::First <= Number) { return std::string(Letters.PortLine(Language, Number)); }
		return 0 <= Number && static_cast<std::size_t>(Number) < Messages.size() ? Messages[static_cast<std::size_t>(Number)] : std::string();
	}

	bool FClassicPen::Change(FSprite& Sprite, std::string_view Name)
	{
		const int32 Animation = Sprite.FindAnimation(Name);
		if (Sprite.Animation == Animation) { return true; }
		Sprite.SetAnimation(Animation, 0.0f, nullptr);
		return false;
	}

	void FClassicPen::PoseShare(FSprite& Sprite, float Share)
	{
		if (Sprite.Animation < 0) { return; }
		const FSpriteAnimation& Plays = Sprite.Set->Animations[static_cast<std::size_t>(Sprite.Animation)];
		const int32 Length = Sprite.Set->Sequences[static_cast<std::size_t>(Plays.FirstSequence) + Plays.MainTrack].Duration;
		Sprite.SetAnimation(Sprite.Animation, Share * static_cast<float>(Length), nullptr);
	}

	std::string FClassicPen::Caption(int32 Number, bool bNamesPage) const
	{
		constexpr std::string_view Smaller = "@s(1)";
		std::string Words = Message(Number);
		if (Number < PortLine::First) { return Words; }
		if (bNamesPage)
		{
			// The letters with an accent, the second byte of two, stand as far from their capitals as the others do.
			constexpr char Accented = '\xC3', First = '\xA0', Last = '\xBE';
			bool bAccented = false;
			for (char& Of : Words)
			{
				if (bAccented ? First <= Of && Of <= Last : 'a' <= Of && Of <= 'z') { Of = static_cast<char>(Of - 'a' + 'A'); }
				bAccented = Of == Accented;
			}
		}
		return Words.insert(0, Smaller);
	}

	std::string FClassicPen::Broken(const std::string& Message, float MostWidth) const
	{
		FClassicTextStyle Whole;
		Whole.Step = 0;
		std::string Made, Line;
		std::size_t At = 0;
		while (At <= Message.size())
		{
			const std::size_t End = std::min(Message.find_first_of(" \n", At), Message.size());
			const std::string Longer = Line + Message.substr(At, End - At);
			if (!Line.empty() && MostWidth < LayOutClassicText(Longer, Whole, Now()).Width)
			{
				Made.append(Line, 0, Line.find_last_not_of(' ') + 1).append("\n");
				Line = Message.substr(At, End - At);
			}
			else { Line = Longer; }
			if (End == Message.size() || Message[End] == '\n')
			{
				Made.append(Line).append(End == Message.size() ? "" : "\n");
				Line.clear();
			}
			else { Line += ' '; }
			At = End + 1;
		}
		return Made;
	}

	FSprite FClassicPen::Sprite(std::string_view Animation, uint32 View) const
	{
		FSprite Made;
		Made.Set = Sheet.Sprites;
		Made.Flags |= SpriteFlags::Playing;
		Made.DisplayList = static_cast<uint16>(View);
		Change(Made, Animation);
		return Made;
	}

	FSprite FClassicPen::Button(int32 Of, uint32 View) const
	{
		FSprite Made = Icon;
		Made.Flags |= SpriteFlags::Playing;
		Made.DisplayList = static_cast<uint16>(View);
		const FClassicIcon* const Shown = FindClassicIcon(Of, Now());
		Made.SetAnimation(Shown != nullptr ? Shown->Animation : -1, 0.0f, nullptr);
		return Made;
	}

	FClassicPen::FWords FClassicPen::Letter(const std::string& Message, uint32 View, bool bWhole) const
	{
		FClassicTextStyle Style;
		Style.Step = bWhole ? 0 : 1;
		Style.Fade = bWhole ? int16{0} : LetterFade;
		FWords Made;
		Made.Text = LayOutClassicText(Message, Style, Now());
		Made.Box.Layer = static_cast<int16>(View);
		return Made;
	}

	FClassicTextSettings FClassicPen::Now() const
	{
		FClassicTextSettings Made = Settings;
		if (Device != nullptr) { Made.bSwapConfirm = Device->CrossTakes(); }
		return Made;
	}

	void FClassicPen::Queue(FDisplayList& List, FSprite& Sprite, const FSpriteLook& Look, int32 Animation) const
	{
		// The art of a pen that is not the interface's has its animations numbered its own way: none of them is a button.
		const bool bOfInterface = Device != nullptr && Sprite.Set == Device->Art().Sprites;
		const uint32 OwnPicture = bOfInterface ? Device->Art().Picture : Sheet.Picture;
		const FClassicDevice::FShown Shown = bOfInterface ? Device->Shows(Animation) : FClassicDevice::FShown();
		if (Shown.Sheet == nullptr && Shown.Animation < 0)
		{
			Sprite.Pose();
			QueueSpriteDraws(List, Sprite, Look, OwnPicture);
			return;
		}
		FSprite Worn = Sprite;
		if (Shown.Sheet != nullptr) { Worn.Set = &Shown.Sheet->Buttons->Sprites; }
		Worn.SetAnimation(Shown.Animation, Sprite.Time, nullptr);
		Worn.Pose();
		QueueSpriteDraws(List, Worn, Look, Shown.Sheet != nullptr ? Shown.Sheet->Picture : OwnPicture);
	}

	void FClassicPen::Draw(FDisplayList& List, FSprite& Sprite) const { Draw(List, Sprite, {}); }

	void FClassicPen::Draw(FDisplayList& List, FSprite& Sprite, const FSpriteLook& Look) const
	{
		if (Placing != nullptr)
		{
			FSprite Placed = Sprite;
			if (Placing->View) { Placed.DisplayList = static_cast<uint16>(*Placing->View); }
			for (std::size_t Axis = 0; Axis < Placing->Off.size(); ++Axis) { Placed.Matrix.Rows[3][Axis] += Placing->Off[Axis]; }
			Placed.Colours[0].A = static_cast<uint8>(Placed.Colours[0].A * Placing->Opacity / 255);
			if (Placing->Opacity != 0) { Queue(List, Placed, Look, Placed.Animation); }
		}
		else { Queue(List, Sprite, Look, Sprite.Animation); }
		Sprite.Step(nullptr);
	}

	void FClassicPen::Draw(FDisplayList& List, FWords& Words, float X, float Y, float MostWidth) const
	{
		FClassicTextPlacement Placement;
		Placement.MaxWidth = MostWidth;
		FClassicTextDrawing Drawing;
		Drawing.X = X;
		Drawing.Y = Y;
		const FClassicTextFrame Frame = DrawClassicText(Words.Text, Placement, &Words.Box, Drawing, Now());
		const uint32 View = static_cast<uint32>(Words.Box.Layer);
		QueueClassicLetters(List, View, 0, Frame, Font);
		for (const FClassicIconFrame& Shown : Frame.Icons)
		{
			if (!Shown.bPlaced) { continue; }
			FSprite Drawn = Icon;
			Drawn.DisplayList = static_cast<uint16>(View);
			Drawn.SetAnimation(Shown.Animation, Shown.Time, nullptr);
			Drawn.Colours[0].A = Shown.Alpha;
			Drawn.Matrix = ScaleRotateZXY({Shown.Scale, Shown.Scale}, {});
			Drawn.Matrix.Rows[3] = {Shown.X, Shown.Y, 0.0f, 1.0f};
			Queue(List, Drawn, {}, Shown.Animation);
		}
	}

	void FClassicPen::DrawMiddle(FDisplayList& List, FWords& Words, float X, float Y, float MostWidth) const
	{
		Draw(List, Words, X - std::min(Words.Text.Width, MostWidth) * 0.5f, Y, MostWidth);
	}

	FClassicPanel::FClassicPanel(const FClassicPen& Pen, int32 InKind, uint32 View)
		: Sprite(Pen.Sprite(BoxName(InKind, EPhase::Opening), View)), Kind(InKind)
	{
	}

	std::array<float, 2> FClassicPanel::WordsAt() const
	{
		const FBox& Box = Boxes[static_cast<std::size_t>(Kind)];
		return {Box.X, Box.Y};
	}

	void FClassicPanel::Step(bool bStays)
	{
		if (Phase == EPhase::Gone) { return; }
		const auto Enter = [this](EPhase Next)
		{
			Phase = Next;
			Steps = 0;
		};
		++Steps;
		const bool bMarked = IsMarked(Sprite);
		const bool bPlays = FClassicPen::Change(Sprite, BoxName(Kind, Phase));
		switch (Phase)
		{
		case EPhase::Opening:
			if (bPlays && bMarked) { Enter(EPhase::Open); }
			break;
		case EPhase::Open:
			if (!bStays) { Enter(EPhase::Closing); }
			break;
		default:
			if (bPlays && bMarked) { Enter(EPhase::Gone); }
			break;
		}
	}

	FClassicHint::FClassicHint(const FClassicPen& InPen, uint32 InView, int32 Kind)
		: Pen(InPen), Panel(InPen, Kind, InView), View(InView)
	{
	}

	void FClassicHint::Ask(int32 Message)
	{
		bAsked = true;
		if (Asked.size() < Most && std::ranges::find(Asked, Message) == Asked.end()) { Asked.push_back(Message); }
	}

	std::string FClassicHint::MessageNow(int32 Number)
	{
		std::string Message = Pen.Message(Number);
		if (!bOfChoice) { return Message; }
		if (PortLine::First <= Number) { Message = Pen.Broken(Message, WidestHint); }
		Panel.SetKind(HintLines <= std::ranges::count(Message, '\n') ? FClassicPanel::TallFoot : FClassicPanel::FootOfChoice);
		return Message;
	}

	void FClassicHint::Step()
	{
		const bool bOpen = Panel.Phase == FClassicPanel::EPhase::Open;
		Panel.Step(bStays);
		if (bOpen && Panel.Phase == FClassicPanel::EPhase::Open)
		{
			if (!Asked.empty())
			{
				const int32 Now = Asked[Turns / HintTurn % Asked.size()];
				if (Told != Now)
				{
					Told = Now;
					Words = Pen.Letter(MessageNow(Now), View);
				}
			}
			++Turns;
			Asked.clear();
		}
	}

	void FClassicHint::Draw(FDisplayList& List)
	{
		if (IsGone()) { return; }
		Pen.Draw(List, Panel.Sprite);
		if (Panel.Phase == FClassicPanel::EPhase::Open && Told != 0) { Pen.Draw(List, Words, Panel.WordsAt()[0], Panel.WordsAt()[1]); }
		bStays = bStays && (bAsked || bStands);
		bAsked = false;
	}

	FClassicLine::FClassicLine(const FClassicPen& InPen, int32 Message, bool bInWhileAsked, float InY, uint32 InView)
		: Pen(InPen), Y(InY), View(InView), bWhileAsked(bInWhileAsked)
		, Panel(InPen, FClassicPanel::Foot, InView)
	{
		Panel.Sprite.Matrix.Rows[3][1] = Y;
		Tell(Message);
	}

	void FClassicLine::Tell(int32 Message)
	{
		Told = Message;
		Words = Pen.Letter(Pen.Message(Message), View);
		const int32 Rows = std::clamp(static_cast<int32>(Words.Text.Height / LineHeight), 1, FClassicPanel::MostRows);
		Panel.SetKind(FClassicPanel::OfRows + Rows);
	}

	void FClassicLine::Ask(int32 Message)
	{
		if (Told != Message)
		{
			if (bKeeps) { return; }
			Tell(Message);
		}
		bAsked = true;
	}

	void FClassicLine::Step() { Panel.Step(bStays && (StaysFor == 0 || Stood < StaysFor)); }

	void FClassicLine::Draw(FDisplayList& List)
	{
		if (IsGone()) { return; }
		Pen.Draw(List, Panel.Sprite);
		if (Panel.Phase == FClassicPanel::EPhase::Open)
		{
			Pen.Draw(List, Words, Panel.WordsAt()[0], Panel.WordsAt()[1] + Y);
			++Stood;
		}
		bStays = bStays && (bAsked || !bWhileAsked);
		bAsked = false;
	}

	FClassicYesNo::FClassicYesNo(const FClassicPen& InPen, int32 Message, EChoice InStandsOn, bool bInMayLeave)
		: Pen(InPen), Line(InPen, Message, false, YesNoLineY, ClassicViews::Questions)
		, Sprite(InPen.Sprite(YesNoOpens, ClassicViews::Questions)), StandsOn(InStandsOn), bMayLeave(bInMayLeave)
	{
	}

	int32 FClassicYesNo::Step(const FClassicAsks& Asks)
	{
		Line.Step();
		const bool bMarked = IsMarked(Sprite);
		const auto Stand = [this](EChoice On)
		{
			Choice = On;
			return ClassicSounds::Move;
		};
		switch (Phase)
		{
		case EPhase::Opening:
			if (bMarked) { Phase = EPhase::Open; }
			return 0;
		case EPhase::Open:
			if (bTaken)
			{
				if (FClassicPen::Change(Sprite, Choice == EChoice::Yes ? YesTaken : NoTaken) && bMarked)
				{
					Given = Choice == EChoice::Yes ? EAnswer::Yes : EAnswer::No;
					Phase = EPhase::Closing;
				}
				return 0;
			}
			if (Choice == EChoice::Neither)
			{
				FClassicPen::Change(Sprite, YesNoRests);
				if (Asks.bUp || StandsOn == EChoice::Yes) { return Stand(EChoice::Yes); }
				if (Asks.bDown || StandsOn == EChoice::No) { return Stand(EChoice::No); }
				return 0;
			}
			FClassicPen::Change(Sprite, Choice == EChoice::Yes ? YesChosen : NoChosen);
			if (bMayLeave && Asks.bLeaves)
			{
				Given = EAnswer::Left;
				Phase = EPhase::Closing;
				return ClassicSounds::Cancel;
			}
			if (Asks.bTakes)
			{
				bTaken = true;
				return ClassicSounds::Take;
			}
			if (Choice == EChoice::Yes ? Asks.bDown : Asks.bUp) { return Stand(Choice == EChoice::Yes ? EChoice::No : EChoice::Yes); }
			return 0;
		case EPhase::Closing:
			if (FClassicPen::Change(Sprite, YesNoCloses) && bMarked)
			{
				Line.Close();
				Phase = EPhase::Done;
			}
			return 0;
		default: return 0;
		}
	}

	void FClassicYesNo::Draw(FDisplayList& List)
	{
		Line.Draw(List);
		if (Phase != EPhase::Done) { Pen.Draw(List, Sprite); }
	}

	FClassicChoice::FClassicChoice(const FClassicPen& InPen, const FAsked& InAsked)
		: Pen(InPen), Asked(InAsked)
		, Panel(InPen, FClassicPanel::OfRows + std::min(InAsked.Shown, static_cast<int32>(InAsked.Rows.size())))
		, Besides(InAsked.Rows.size()), Places(static_cast<std::size_t>(std::min(InAsked.Shown, static_cast<int32>(InAsked.Rows.size()))))
		, Row(std::clamp(InAsked.StandsOn, 0, static_cast<int32>(InAsked.Rows.size()) - 1))
	{
		First = std::max(0, Row + 1 - static_cast<int32>(Places.size()));
		const bool bBesides = std::ranges::any_of(Asked.Rows, [](const FRow& Of) { return Of.Beside != EBeside::Nothing; });
		for (std::size_t Index = 0; Index < Places.size(); ++Index)
		{
			FPlace& Place = Places[Index];
			const float Y = PlaceAt(Index) + SpriteDown;
			const auto Made = [&](std::string_view Animation, float X)
			{
				FSprite Sprite = Pen.Sprite(Animation);
				Sprite.Matrix.Rows[3] = {X, Y, 0.0f, 1.0f};
				return Sprite;
			};
			const bool bWide = IsWide(Asked.Rows[static_cast<std::size_t>(First) + Index]);
			Place.Sprite = Made((bWide ? RowBoxes : ShortRowBoxes)[RowOpens], bWide ? 0.0f : ShortRowX);
			if (!bBesides) { continue; }
			Place.Tick = Made(TickBox, TickX);
			Place.Slider = Made(SliderBox, WordX);
			Place.LoudSlider = Made(LoudSliderBox, WordX);
			for (std::size_t Side = 0; Side < Place.Arrows.size(); ++Side) { Place.Arrows[Side] = Made(Arrow, ArrowsX[Side]); }
			Place.Arrows[0].Matrix.Rows[0][0] = -1.0f;
		}
		if (Places.size() < Asked.Rows.size())
		{
			Bar = Pen.Sprite(ScrollBar);
			Bar->Matrix.Rows[3][0] = BarX;
		}
		if (Asked.Title != 0)
		{
			Title.emplace();
			Title->Sprite = Pen.Sprite(TitleBox);
			Title->Sprite.Matrix.Rows[3][1] = PlaceAt(0) - RowsDown - TitleUp + TitleSpriteDown;
			Title->Label = Pen.Letter(Pen.Caption(Asked.Title, true));
		}
	}

	void FClassicChoice::Relist(std::vector<FRow> To, int32 StandsOn)
	{
		Asked.Rows = std::move(To);
		Besides.resize(Asked.Rows.size());
		const int32 Count = static_cast<int32>(Asked.Rows.size()), Shown = static_cast<int32>(Places.size());
		Row = std::clamp(StandsOn, 0, Count - 1);
		First = std::clamp(std::clamp(First, Row + 1 - Shown, Row), 0, Count - Shown);
	}

	float FClassicChoice::PlaceAt(std::size_t Index) const
	{
		return RowsDown + RowHeight * (static_cast<float>(Index) - static_cast<float>(Places.size()) / 2.0f);
	}

	int32 FClassicChoice::Step(const FClassicAsks& Asks)
	{
		int32 Sound = 0;
		const FClassicPanel::EPhase Was = Panel.Phase;
		Panel.Step(!bAnswered);
		if (Was != FClassicPanel::EPhase::Open || !IsOpen()) { return Sound; }
		const int32 Count = static_cast<int32>(Asked.Rows.size());
		if (Asks.bUp)
		{
			Row = (Row + Count - 1) % Count;
			Sound = ClassicSounds::Move;
		}
		if (Asks.bDown)
		{
			Row = (Row + 1) % Count;
			Sound = ClassicSounds::Move;
		}
		First = std::clamp(First, Row + 1 - static_cast<int32>(Places.size()), Row);
		if (Asks.bTakes && !Asked.bTakesNone)
		{
			if (Asked.Rows[static_cast<std::size_t>(Row)].Beside != EBeside::Tick) { Answer(Row); }
			Sound = ClassicSounds::Take;
		}
		if (Asked.bMayLeave && (Asks.bLeaves || (Asked.bPauseLeaves && Asks.bPauses)))
		{
			Answer(LeftIt);
			Sound = ClassicSounds::Cancel;
		}
		return Sound;
	}

	void FClassicChoice::DrawBeside(FDisplayList& List, FPlace& Place, const FRow& Of, const FBeside& Is)
	{
		switch (Of.Beside)
		{
		case EBeside::Tick:
			FClassicPen::PoseShare(Place.Tick, Is.Share);
			Pen.Draw(List, Place.Tick);
			break;
		case EBeside::Word:
			for (FSprite& Each : Place.Arrows) { Pen.Draw(List, Each); }
			break;
		case EBeside::Slider:
		case EBeside::LoudSlider:
		{
			FSprite& Sprite = Of.Beside == EBeside::Slider ? Place.Slider : Place.LoudSlider;
			FClassicPen::PoseShare(Sprite, Is.Share);
			Pen.Draw(List, Sprite);
			break;
		}
		default: break;
		}
	}

	void FClassicChoice::Draw(FDisplayList& List)
	{
		if (IsOver()) { return; }
		Pen.Draw(List, Panel.Sprite);
		const bool bOpen = IsOpen();
		const bool bSettled = bOpen && RowsSettle <= Panel.Steps;
		for (std::size_t Index = 0; Index < Places.size(); ++Index)
		{
			const std::size_t Number = static_cast<std::size_t>(First) + Index;
			const FRow& Of = Asked.Rows[Number];
			FPlace& Place = Places[Index];
			const auto& Looks = IsWide(Of) ? RowBoxes : ShortRowBoxes;
			Place.Sprite.Matrix.Rows[3][0] = IsWide(Of) ? 0.0f : ShortRowX;
			if (Panel.Phase == FClassicPanel::EPhase::Closing) { FClassicPen::Change(Place.Sprite, Looks[RowCloses]); }
			else if (bSettled) { FClassicPen::Change(Place.Sprite, Looks[static_cast<int32>(Number) == Row ? RowChosen : RowRests]); }
			Pen.Draw(List, Place.Sprite);
			if (bOpen) { DrawBeside(List, Place, Of, Besides[Number]); }
		}
		if (bOpen && Bar)
		{
			FClassicPen::PoseShare(*Bar, static_cast<float>(Row) / static_cast<float>(Asked.Rows.size() - 1));
			Pen.Draw(List, *Bar);
		}
		if (Title) { Pen.Draw(List, Title->Sprite); }
		if (!bOpen) { return; }
		if (Title) { Pen.DrawMiddle(List, Title->Label, 0.0f, PlaceAt(0) - RowsDown - TitleUp); }
		for (std::size_t Index = 0; Index < Places.size(); ++Index)
		{
			const std::size_t Number = static_cast<std::size_t>(First) + Index;
			const FRow& Of = Asked.Rows[Number];
			FPlace& Place = Places[Index];
			const float Y = PlaceAt(Index) + WordsDown;
			// Words that come into view once the rows stand are there whole.
			const auto Tell = [&](FClassicPen::FWords& Words, int32& Told, int32 Message, bool bNamesPage)
			{
				if (Told != Message) { Words = Pen.Letter(Pen.Caption(Message, bNamesPage), ClassicViews::Interface, bSettled); }
				Told = Message;
				Words.Box.Colour = Besides[Number].Ink;
			};
			Tell(Place.Label, Place.LabelTold, Of.Label, Of.bNamesPage);
			const float Widest = IsWide(Of) ? WidestLabel : WidestShort;
			if (Asked.WordsFrom) { Pen.Draw(List, Place.Label, *Asked.WordsFrom, Y, Widest); }
			else { Pen.DrawMiddle(List, Place.Label, IsWide(Of) ? 0.0f : ShortRowX, Y, Widest); }
			if ((Of.Beside != EBeside::Word && Of.Beside != EBeside::Told) || Besides[Number].Word == 0) { continue; }
			Tell(Place.Word, Place.WordTold, Besides[Number].Word, false);
			Pen.DrawMiddle(List, Place.Word, WordX, Y, WidestShort);
		}
	}

	int32 FClassicToldChoice::Step(const FClassicAsks& Asks)
	{
		const int32 Sound = Choice.Step(Asks);
		Hint.Step();
		return Sound;
	}

	void FClassicToldChoice::Draw(FDisplayList& List)
	{
		Choice.Draw(List);
		if (!IsOver() && Choice.Does() != 0) { Hint.Ask(Choice.Does()); }
		Hint.Draw(List);
	}

	void FClassicChoiceHint::Ask(int32 Message)
	{
		if (IsGone())
		{
			Hint.emplace(Pen);
			Hint->BeOfChoice();
		}
		Hint->Ask(Message);
	}

	int32 FClassicNameTag::Ask(int32 Message, const std::array<float, 2>& At, bool bOver)
	{
		bAlwaysOver = bOver;
		const bool bComes = !Sprite.has_value();
		if (bComes || Told != Message)
		{
			Told = Message;
			Words = Pen.Letter(Pen.Message(Message), ClassicViews::Names);
		}
		if (bComes) { Sprite = Pen.Sprite(NameBoxes[0], ClassicViews::Names); }
		Place = At;
		bAsked = true;
		return bComes ? ClassicSounds::Name : 0;
	}

	void FClassicNameTag::Draw(FDisplayList& List)
	{
		if (!Sprite) { return; }
		if (!std::exchange(bAsked, false))
		{
			Sprite.reset();
			return;
		}
		const std::size_t Size = std::min(static_cast<std::size_t>(Words.Text.Width) / NameBoxWider, NameBoxes.size() - 1);
		float Y = Place[1] + NameUnder;
		const bool bOver = bAlwaysOver || NamesTurn < Y;
		if (bOver) { Y -= NameOver; }
		FClassicPen::Change(*Sprite, std::string(NameBoxes[Size]) + (bOver ? "B" : "A"));
		Sprite->Matrix.Rows[3] = {Place[0], Y, 0.0f, 1.0f};
		Pen.Draw(List, *Sprite);
		Pen.DrawMiddle(List, Words, Place[0], Y - Words.Text.Height * 0.5f);
	}
}
