#include "Presentation/Interface/TextPanels.h"

#include "Formats/RefinedParameters.h"
#include "Presentation/Data/ItemIconAnimations.h"
#include "Presentation/Interface/ShapeWidget.h"
#include "Simulation/Interface/MessageDialog.h"
#include "Simulation/Items/WorldItem.h"
#include "Simulation/PlayerInventory.h"

#include <algorithm>
#include <array>
#include <iterator>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 PanelView = 62, OverView = 67;
		/** A panel's animations: as it opens, stands and closes. */
		constexpr int32 Opening = 0, Standing = 1, Closing = 2, Motions = 3;
		/** The most lines a panel is made for. */
		constexpr int32 MostLines = 7;
		constexpr float TextDown = 4.0f, MostTextWidth = 760.0f;
		constexpr float FadeInShare = 1.5f, FadeOutShare = 0.33f;

		constexpr int32 HelpFrames = 10, ItemHelpWeight = 5;
		constexpr int32 MessagePanel = 879, TitlePanel = 310, HintPanel = 855, ItemPanel = 852, KeyPanel = 932;
		constexpr float FootPlace = 208.0f;
		/** The grade's signs with their progress, and an accessory's plate. */
		constexpr int32 GradeGauge = 480, ResistancePlate = 697, GradeTrack = 1;

		constexpr float KeyLineAcross = 400.0f, KeyLineDown = 2.0f;
		constexpr int32 KeyLineFadeIn = 30, KeyLineFadeOut = 5;

		constexpr float QuestionUp = -50.0f, ChoiceDown = 50.0f;
		/** The step of a question that lets its panel go before its answers. */
		constexpr uint16 QuestionLeaves = 5;
		/** A find's own messages, which stand higher and, but for a grown bag's, beside the thing found. */
		constexpr int32 FirstFind = 117, LastFind = 120, TreasureFound = 117;
		constexpr float FindUp = -80.0f, ThingAcross = -60.0f, ThingDown = -2.0f;
		/** A phozon's light, as it is drawn on the stage, and where it stands before the words. */
		constexpr std::array<float, 2> GlowSize{48.0f, 64.0f}, GlowTexels{96.0f, 128.0f};
		constexpr float GlowAcross = -40.0f;
		constexpr int32 GlowLayer = 6;
		constexpr int32 TreasureKind = 8;
		constexpr float TreasureScale = 0.45f, KeepsakeScale = 0.55f, TextScale = 0.5f;
		/** An aside's words are set from a place left of the panel's middle; a title's stand lower. */
		constexpr float AsideAcross = -260.0f, TitleTextDown = 24.0f;

		namespace Parameter
		{
			constexpr std::size_t FontSize = 5885, HintFontSize = 5886, ItemFontSize = 5887, ItemTextDown = 5891;
			constexpr std::size_t GradeX = 5892, GradeY = 5893, GradeScale = 5894, PlateX = 5895, PlateY = 5896,
				PlateScale = 5897, ResistanceX = 5898, ResistanceY = 5899, ResistanceScale = 5900, ItemTextWidth = 5901;
			constexpr std::size_t KeyLineX = 5903, KeyLineY = 5904, KeyLineScale = 5905;
		}
	}

	FTextPanel::FTextPanel(const FInterfaceArtwork& Artwork, EGameFont Font, int32 InFirst)
		: First(InFirst), Back(Carry<FSpriteWidget>(Artwork, InFirst)), Text(Carry<FTextWidget>(Artwork, Font))
	{
		View = PanelView;
		Text.Across = Text.Down = ETextAlignment::Centre;
		Text.Position = {0.0f, TextDown};
		Text.MostWidth = MostTextWidth;
	}

	int32 FTextPanel::Picture(int32 Motion) const
	{
		const int32 Told = std::clamp(Lines != 0 ? Lines : Text.LineCount(), 1, MostLines);
		return First + (Told - 1) * Motions + Motion;
	}

	void FTextPanel::Open()
	{
		Back.Restart(Picture(Opening));
		Text.Colour.FadeAlphaTo(0, 0);
		Text.Colour.FadeAlphaTo(0xFF, static_cast<int32>(static_cast<float>(Back.Length()) * FadeInShare));
	}

	void FTextPanel::Stand() { Back.Change(Picture(Standing)); }

	void FTextPanel::Close()
	{
		Back.Change(Picture(Closing));
		Text.Colour.FadeAlphaTo(0, static_cast<int32>(static_cast<float>(Back.Length()) * FadeOutShare));
	}

	bool FHelpPanel::Ask(int32 Weight)
	{
		if (State == EState::Closing || (State != EState::Closed && Weight < Matters))
		{
			return false;
		}
		Matters = Weight;
		Left = HelpFrames;
		State = State == EState::Closed ? EState::Asked : State;
		return true;
	}

	void FHelpPanel::Follow()
	{
		switch (State)
		{
		case EState::Asked:
			Open();
			State = EState::Opening;
			break;
		case EState::Opening:
			if (Opened())
			{
				State = EState::Open;
				Stand();
			}
			break;
		case EState::Open:
			if (Left <= 0)
			{
				Close();
				State = EState::Closing;
				break;
			}
			Stand();
			--Left;
			break;
		case EState::Closing:
			if (Gone())
			{
				State = EState::Closed;
			}
			break;
		default:
			break;
		}
	}

	void FHelpPanel::Draw(FDisplayList& List, const FWidget* Carrier)
	{
		if (State != EState::Closed)
		{
			Root().Draw(List, Carrier);
		}
	}

	void FHelpPanel::Step()
	{
		if (State != EState::Closed)
		{
			Root().Step();
		}
	}

	FFootHelp::FFootHelp(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), Panel(Artwork, EGameFont::B, HintPanel), Grade(Panel.Carry<FSpriteWidget>(Artwork, GradeGauge)),
		Resistance(Panel.Carry<FTextWidget>(Artwork, EGameFont::A))
	{
		Grade.Layer = 1;
		Resistance.Layer = 2;
		Resistance.Down = ETextAlignment::Centre;
		Grade.bHidden = Resistance.bHidden = true;
	}

	void FFootHelp::Tell(std::string_view Line, int32 Weight, const FRefinedParameters& Parameters, float Reveal)
	{
		if (!Ask(Weight))
		{
			return;
		}
		Panel.First = HintPanel;
		Panel.Lines = 0;
		Panel.Text.Down = ETextAlignment::End;
		Panel.Text.Position[1] = FootPlace + TextDown;
		Panel.Text.MostWidth = MostTextWidth;
		Panel.Text.SetSize(Parameters.Float(Parameter::HintFontSize));
		Panel.Text.SetText(Line);
		Panel.Text.Reveal(Reveal);
		Grade.bHidden = Resistance.bHidden = true;
	}

	void FFootHelp::TellItem(const FInventoryItem& Record, const FRefinedParameters& Parameters)
	{
		if (!Ask(ItemHelpWeight))
		{
			return;
		}
		const FItemDescription Told = DescribeItem(Record, Artwork);
		Panel.First = ItemPanel;
		Panel.Lines = 1;
		Panel.Text.Down = ETextAlignment::Centre;
		Panel.Text.Position[1] = FootPlace + Parameters.Float(Parameter::ItemTextDown);
		Panel.Text.MostWidth = Parameters.Float(Parameter::ItemTextWidth);
		Panel.Text.SetSize(Parameters.Float(Parameter::ItemFontSize));
		Panel.Text.SetText(Told.Text);

		Grade.bHidden = !Told.Grade && !Told.Resistance;
		Resistance.bHidden = !Told.Resistance;
		if (Told.Grade)
		{
			Grade.Position = {Parameters.Float(Parameter::GradeX), Parameters.Float(Parameter::GradeY)};
			Grade.SetScale(Parameters.Float(Parameter::GradeScale));
			Grade.Restart(GradeGauge);
			Grade.StandAt(Told.Progress);
			Grade.PauseTrack(GradeTrack);
			Grade.SetTrackKey(GradeTrack, *Told.Grade + 1);
		}
		else if (Told.Resistance)
		{
			Grade.Position = {Parameters.Float(Parameter::PlateX), Parameters.Float(Parameter::PlateY)};
			Grade.SetScale(Parameters.Float(Parameter::PlateScale));
			Grade.Change(ResistancePlate);
			Resistance.Position = {Parameters.Float(Parameter::ResistanceX), Parameters.Float(Parameter::ResistanceY)};
			Resistance.SetScale(Parameters.Float(Parameter::ResistanceScale));
			const FLineFilling Number = *Told.Resistance;
			Resistance.SetText(FillLine("%g", {&Number, 1}));
		}
	}

	FKeyLine::FKeyLine(const FInterfaceArtwork& InArtwork) : Artwork(InArtwork), Panel(Artwork, EGameFont::A, KeyPanel)
	{
		Panel.View = OverView;
		Panel.Lines = 1;
		Panel.Back.RunOn();
		Panel.Text.Across = ETextAlignment::End;
		Panel.Text.Position = {KeyLineAcross, KeyLineDown};
	}

	void FKeyLine::Tell(int32 Line, const FRefinedParameters& Parameters)
	{
		if (Shown != Line)
		{
			Dismiss();
		}
		if (!Ask(ItemHelpWeight))
		{
			return;
		}
		Shown = Line;
		Panel.Position = {Parameters.Float(Parameter::KeyLineX), Parameters.Float(Parameter::KeyLineY)};
		Panel.Text.SetScale(Parameters.Float(Parameter::KeyLineScale));
		Panel.Text.SetText(Artwork.Line(static_cast<std::size_t>(Line)));
	}

	void FKeyLine::Dismiss()
	{
		State = EState::Closed;
		Shown = -1;
	}

	void FKeyLine::Open()
	{
		Panel.Colour.FadeAlphaTo(0xFF, 0);
		Panel.Back.Restart(KeyPanel);
		Panel.Text.Colour.FadeAlphaTo(0, 0);
		Panel.Text.Colour.FadeAlphaTo(0xFF, KeyLineFadeIn);
	}

	void FKeyLine::Close()
	{
		Panel.Colour.FadeAlphaTo(0, KeyLineFadeOut);
		Panel.Text.Colour.FadeAlphaTo(0, KeyLineFadeOut);
	}

	FDialogView::FDialogView(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), Choice(Root.Carry<FSpriteWidget>(Artwork, -1)),
		Panel(Root.Carry<FTextPanel>(Artwork, EGameFont::A, MessagePanel)), Thing(Panel.Text.Carry<FSpriteWidget>(Artwork.Items, -1)),
		Glow(Panel.Text.Carry<FPictureWidget>(GlowSize))
	{
		Glow.Texels = GlowTexels;
		Glow.Blend = 1;
		Glow.Layer = GlowLayer;
		Glow.bHidden = true;
		Root.View = PanelView;
		Choice.Position[1] = ChoiceDown;
		Choice.bHidden = Thing.bHidden = true;
		// In the order of the sheets a picture names.
		const std::array<const FSpriteSheet*, 4> Sheets{&Artwork.Sprites, &Artwork.Items, &Artwork.Effects, &Artwork.ItemBox};
		for (std::size_t Sheet = 0; Sheet < Sheets.size(); ++Sheet)
		{
			Pictures[Sheet] = &Panel.Carry<FSpriteWidget>(*Sheets[Sheet], -1);
			Pictures[Sheet]->bHidden = true;
		}
	}

	bool FDialogView::FollowScreen(const FInterfaceScreen& Screen, bool bStands, bool bLeaves)
	{
		const uint16 Step = Screen.Step();
		const uint32 Age = Screen.Sequence.Ages()[0];
		const bool bBegins = Step == ScreenStep::Opening && (LastStep != Step || Age < LastAge);
		LastStep = Step;
		LastAge = Age;
		bShown = ScreenStep::Closed < Step;
		if (bBegins)
		{
			bLeaving = false;
		}
		else if (bLeaves && !bLeaving)
		{
			bLeaving = true;
			Panel.Close();
		}
		else if (bStands)
		{
			Panel.Stand();
		}
		return bBegins;
	}

	void FDialogView::Follow(const FMessageDialog& Message, const FRefinedParameters& Parameters)
	{
		// An aside's letters appear as its clock comes to them.
		Panel.Text.Reveal(Message.Aside() ? Message.RevealClock() : -1.0f);
		Panel.First = Message.Titled() ? TitlePanel : MessagePanel;
		if (!FollowScreen(Message, Message.Running(), Message.Step() == ScreenStep::Closing))
		{
			return;
		}
		// What its line leaves open is the skill's or the thing's name, or a line's words, then its numbers.
		const std::size_t Item = static_cast<std::size_t>(Message.Item());
		const std::array<FLineFilling, 3> Fillings{0 <= Message.NamedLine()
			? Artwork.Line(static_cast<std::size_t>(Message.NamedLine())) : NameOf(Message.SkillName(), Message.Item()), Message.Figures()[0],
			Message.Figures()[1]};
		Panel.Text.SetSize(Parameters.Float(Parameter::FontSize));
		Panel.Text.SetText(FillLine(Artwork.Line(static_cast<std::size_t>(Message.Message())),
			std::span(Fillings).subspan(Message.NamesNothing() ? 1 : 0)));
		const bool bFind = FirstFind <= Message.Message() && Message.Message() <= LastFind;
		Panel.Position = {0.0f, (Message.Aside() ? Message.AsideUp() : bFind ? FindUp : 0.0f) + Message.Lowered()};
		Panel.Text.Across = Message.Aside() ? ETextAlignment::Start : ETextAlignment::Centre;
		Panel.Text.Position = {Message.Aside() ? AsideAcross : 0.0f, Message.Titled() ? TitleTextDown : TextDown};
		Thing.bHidden = !bFind || Message.Message() == LastFind || std::size(ItemIconAnimations) <= Item;
		if (!Thing.bHidden)
		{
			Thing.Restart(ItemIconAnimations[Item]);
			const float Scale = Message.Message() != TreasureFound ? TextScale
				: ItemKind(Message.Item()) == TreasureKind ? TreasureScale : KeepsakeScale;
			// Carried by the text for its fade, it keeps its own size.
			const float Own = Panel.Text.Scale[0];
			Thing.SetScale(Scale / Own);
			Thing.Position = {-0.5f * Panel.Text.Width() + ThingAcross * Scale / Own, ThingDown / Own};
		}
		Glow.bHidden = !Message.Glows();
		if (!Glow.bHidden)
		{
			const float Own = Panel.Text.Scale[0];
			Glow.Picture = Artwork.Edges;
			Glow.SetScale(1.0f / Own);
			Glow.Position = {-0.5f * Panel.Text.Width() + GlowAcross / Own, ThingDown / Own};
		}
		ShowPicture(Message.Picture(), Message.Item());
		Panel.Open();
	}

	std::string_view FDialogView::NameOf(int32 Skill, int32 Item) const
	{
		const std::span<const std::string> Names = 0 <= Skill ? Artwork.AbilityLines : Artwork.ItemNames;
		const std::size_t Named = static_cast<std::size_t>(0 <= Skill ? Skill : Item);
		return Named < Names.size() ? std::string_view(Names[Named]) : std::string_view();
	}

	void FDialogView::ShowPicture(const std::optional<FDialogPicture>& Picture, int32 Item)
	{
		for (FSpriteWidget* Each : Pictures)
		{
			Each->bHidden = true;
		}
		if (!Picture)
		{
			return;
		}
		FSpriteWidget& Shown = *Pictures[static_cast<std::size_t>(Picture->Sheet)];
		Shown.bHidden = false;
		const std::size_t Icon = static_cast<std::size_t>(Item);
		Shown.Restart(!Picture->bItemIcon ? Picture->Animation
			: Icon < std::size(ItemIconAnimations) ? ItemIconAnimations[Icon] : -1);
		Shown.SetScale(Picture->Scale);
		// Before the words as a find's thing stands, then moved.
		const float Own = Panel.Text.Scale[0];
		Shown.Position = {Panel.Text.Position[0] - 0.5f * Panel.Text.Width() * Own + ThingAcross * Picture->Scale + Picture->Offset[0],
			Panel.Text.Position[1] + ThingDown + Picture->Offset[1]};
		bPictureFades = !Picture->bKeepsOpacity;
	}

	void FDialogView::Follow(const FQuestionDialog& Question, const FRefinedParameters& Parameters)
	{
		const bool bLeaves = Question.Step() == ScreenStep::Closing
			|| (Question.Running() && Question.Sequence.Steps()[1] == QuestionLeaves);
		const bool bBegins = FollowScreen(Question, false, bLeaves);
		Choice.Change(Question.ChoicePicture());
		if (bBegins)
		{
			Root.View = Panel.View = OverView;
			Panel.Position = {0.0f, QuestionUp};
			Choice.bHidden = false;
			Thing.bHidden = Glow.bHidden = true;
			Panel.Text.SetSize(Parameters.Float(Parameter::FontSize));
			const std::array<FLineFilling, 2> Fillings{0 <= Question.NamedLine()
				? Artwork.Line(static_cast<std::size_t>(Question.NamedLine())) : NameOf(Question.SkillName(), -1), Question.Figure()};
			Panel.Text.SetText(FillLine(Artwork.Line(static_cast<std::size_t>(Question.Message())),
				std::span(Fillings).subspan(Question.NamesNothing() ? 1 : 0)));
			Panel.Open();
		}
	}

	void FDialogView::Draw(FDisplayList& List)
	{
		if (bShown)
		{
			Root.Draw(List);
		}
	}

	void FDialogView::Step()
	{
		if (bShown)
		{
			Root.Step();
			for (FSpriteWidget* Each : Pictures)
			{
				Each->Colour.Now[3] = bPictureFades ? Panel.Text.Colour.Now[3] : 0xFF;
			}
		}
	}
}
