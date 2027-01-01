#include "ItemRingParts.h"

#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr int32 PanelView = 61, BackingView = 57, WordsView = 58;
		constexpr int32 FadeFrames = 10;
		/** The backing's pictures in the first character's colours, and the mark behind the ring shown. */
		constexpr int32 OpeningPicture = 499, OpenPicture = 500, ClosingPicture = 501, CursorPicture = 462;
		/** Each kind's sign and name, by the ring's numbers of them. */
		constexpr int32 KindPictures[] = {465, 467, 466, 469, 468, 464, 463};
		constexpr std::size_t KindNames[] = {712, 713, 714, 716, 715, 717, 718};
		/** The backing is made for as many rings as this; each more has a wider one, up to a fourth. */
		constexpr int32 NarrowRings = 4, MostBackings = 3;
		constexpr float BeatFrames = 30.0f, BeatDepth = 0.25f;

		namespace Parameter
		{
			constexpr std::size_t OffsetX = 5712, OffsetY = 5713, CorneliusY = 5714, OswaldY = 5715, VelvetY = 5716;
			constexpr std::size_t NameScale = 5717, NameWidth = 5718, WordsScale = 5721, WordsX = 5722, WordsY = 5723,
				BeforeX = 5724, BeforeY = 5725, AfterX = 5726, AfterY = 5727, SignScale = 5728, SignGrey = 5729, SignX = 5730,
				SignY = 5731;
			/** The buttons' help: a form's values, in the order of FHelpForm's names; each form has its own. */
			constexpr std::size_t NarrowHelp = 5742, WideHelp = 5753, WiderHelp = 5764;
			constexpr std::size_t BarredColour = 5794;
		}

		/** Where a form of the buttons' help keeps its values, from its first. The first form keeps its button's place
		 * before its words', the others after their bar's. */
		struct FHelpForm
		{
			std::size_t Height, ButtonX, ButtonY, ActionX, ActionY, ActionWidth, PlateX, PlateY, PlateScale;
		};
		constexpr std::size_t N = Parameter::NarrowHelp, W = Parameter::WideHelp, R = Parameter::WiderHelp;
		constexpr FHelpForm HelpForms[] = {
			{N, N + 1, N + 2, N + 3, N + 4, N + 5, N + 8, N + 9, N + 10},
			{W, W + 6, W + 7, W + 1, W + 2, W + 3, W + 8, W + 9, W + 10},
			{R, R + 6, R + 7, R + 1, R + 2, R + 3, R + 8, R + 9, R + 10},
		};
		constexpr int32 HelpPlate = 688;
		/** How far the buttons beside the panel's name reach out, and a sign from its middle. */
		constexpr float ButtonsReach = 85.0f, SignReach = 15.0f;
		constexpr float ButtonScale = 0.6f, ActionScale = 0.5f;

		std::size_t PanelHeight(const FRefinedPlayer& Player)
		{
			switch (Player.Character)
			{
			case 1: return Parameter::CorneliusY;
			case 3: return Parameter::OswaldY;
			case 4: return Parameter::VelvetY;
			default: return Parameter::OffsetY;
			}
		}

		/** From the middle of the row of signs to its last one's. */
		float HalfRow(const FItemRing& Ring, const FRefinedParameters& Parameters)
		{
			return static_cast<float>(static_cast<int32>(Ring.Categories().size()) - 1) * Parameters.Float(Parameter::SignX) * 0.5f;
		}

		FTextWidget& CentredText(FWidget& Group, const FInterfaceArtwork& Artwork)
		{
			FTextWidget& Made = Group.Carry<FTextWidget>(Artwork, EGameFont::A);
			Made.Across = Made.Down = ETextAlignment::Centre;
			return Made;
		}
	}

	FCategoryPanel::FCategoryPanel(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), Backing(Root.Carry<FSpriteWidget>(Artwork, -1)), Words(Root.Carry<FWidget>()),
		Name(CentredText(Words, Artwork)), Before(CentredText(Words, Artwork)), After(CentredText(Words, Artwork)),
		Signs(Root.Carry<FWidget>()), Row(Signs.Carry<FWidget>()), Cursor(Signs.Carry<FSpriteWidget>(Artwork, CursorPicture))
	{
		Root.View = PanelView;
		Root.Colour.FadeAlphaTo(0, 0);
		Backing.View = Cursor.View = BackingView;
		Words.View = WordsView;
		Before.SetText("@#(4)");
		After.SetText("@#(5)");
	}

	void FCategoryPanel::Begin(EState Next, int32 Animation, const FRefinedPlayer& Player)
	{
		State = Next;
		Age = 0;
		Backing.Change(CharacterAnimation(Animation, Player));
	}

	void FCategoryPanel::FollowSigns(const FItemRing& Ring, const FRefinedParameters& Parameters)
	{
		const std::vector<FItemRingCategory>& Rings = Ring.Categories();
		while (Kinds.size() < Rings.size())
		{
			Kinds.push_back(&Row.Carry<FSpriteWidget>(Artwork, -1));
		}
		const float Apart = Parameters.Float(Parameter::SignX), Height = Parameters.Float(Parameter::SignY);
		const float Middle = HalfRow(Ring, Parameters);
		const uint8 Grey = static_cast<uint8>(Parameters.Float(Parameter::SignGrey));
		for (std::size_t Index = 0; Index < Kinds.size(); ++Index)
		{
			FSpriteWidget& Sign = *Kinds[Index];
			Sign.bHidden = Rings.size() <= Index;
			if (Sign.bHidden)
			{
				continue;
			}
			const std::size_t Kind = static_cast<std::size_t>(Rings[Index].Kind);
			Sign.Change(KindPictures[Kind]);
			Sign.Position = {static_cast<float>(Index) * Apart - Middle, Height};
			if (static_cast<int32>(Index) == Ring.Category)
			{
				const float Beat = std::fabs(TableWay(GameQuarterSine(), static_cast<float>(Age) / BeatFrames)[1]);
				Sign.SetScale(Beat * BeatDepth + Parameters.Float(Parameter::SignScale));
				Sign.Colour.FadeTo({0xFF, 0xFF, 0xFF, 0xFF}, 0);
				Cursor.Position = Sign.Position;
			}
			else
			{
				Sign.SetScale(1.0f);
				Sign.Colour.FadeTo({Grey, Grey, Grey, 0xFF}, 0);
			}
		}
		const FItemRingCategory* Shown = Ring.Shown();
		if (Shown != nullptr && static_cast<std::size_t>(Shown->Kind) < std::size(KindNames))
		{
			Name.SetText(Artwork.Line(KindNames[Shown->Kind]));
		}
		const int32 More = static_cast<int32>(Rings.size()) - NarrowRings;
		Backing.HideTracks();
		Backing.ShowTrack(std::clamp(More - 1, 0, MostBackings));
	}

	float FCategoryPanel::Across(const FItemRing& Ring, const FRefinedParameters& Parameters)
	{
		return std::max(ButtonsReach, HalfRow(Ring, Parameters) + SignReach);
	}

	std::array<float, 2> FCategoryPanel::PlaceOver(std::array<float, 2> Hand, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		return {Parameters.Float(Parameter::OffsetX) * Frame.Player.Facing() + Hand[0],
			Parameters.Float(PanelHeight(Frame.Player)) / Frame.Objects.Camera().Pose().Zoom + Hand[1]};
	}

	void FCategoryPanel::Follow(const FItemRing& Ring, const FInterfaceFrame& Frame, std::array<float, 2> Hand)
	{
		const FRefinedPlayer& Player = Frame.Player;
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		++Age;
		switch (State)
		{
		case EState::Closed:
			if (Ring.Running() && GoesWith(Ring))
			{
				Begin(EState::Opening, OpeningPicture, Player);
				Root.Colour.FadeAlphaTo(0xFF, FadeFrames);
			}
			break;
		case EState::Opening:
			if (Backing.Over())
			{
				Begin(EState::Open, OpenPicture, Player);
			}
			break;
		case EState::Closing:
			if (Backing.Over())
			{
				State = EState::Closed;
			}
			break;
		default:
			break;
		}
		if ((State == EState::Opening || State == EState::Open) && !Ring.Running())
		{
			Begin(EState::Closing, ClosingPicture, Player);
			Root.Colour.FadeAlphaTo(0, FadeFrames);
		}
		if (State == EState::Closed)
		{
			return;
		}
		// It stands where the ring last stood still.
		if (Ring.Running() && Ring.Sequence.Steps()[1] == 0)
		{
			Root.Position = PlaceOver(Hand, Frame);
		}
		Words.SetScale(Parameters.Float(Parameter::WordsScale));
		Words.Position = {Parameters.Float(Parameter::WordsX), Parameters.Float(Parameter::WordsY)};
		Name.SetScale(Parameters.Float(Parameter::NameScale));
		Name.MostWidth = Parameters.Float(Parameter::NameWidth);
		Before.Position = {Parameters.Float(Parameter::BeforeX), Parameters.Float(Parameter::BeforeY)};
		After.Position = {Parameters.Float(Parameter::AfterX), Parameters.Float(Parameter::AfterY)};
		FollowSigns(Ring, Parameters);
	}


	FButtonHelpList::FButtonHelpList(const FInterfaceArtwork& InArtwork) : Artwork(InArtwork) {}

	void FButtonHelpList::Show(const std::vector<FItemMenu::FButtonHelp>& Lines, const FRefinedParameters& Parameters)
	{
		while (Made.size() < Lines.size())
		{
			FWidget& Group = Carry<FWidget>();
			FLine Line{&Group, &Group.Carry<FSpriteWidget>(Artwork, HelpPlate), &CentredText(Group, Artwork),
				&CentredText(Group, Artwork)};
			Line.Plate->StandAt(1.0f);
			Line.Button->SetScale(ButtonScale);
			Line.Action->SetScale(ActionScale);
			Made.push_back(Line);
		}
		float Height = 0.0f;
		for (std::size_t Index = 0; Index < Made.size(); ++Index)
		{
			const FLine& Line = Made[Index];
			Line.Group->bHidden = Lines.size() <= Index;
			if (Line.Group->bHidden)
			{
				continue;
			}
			const FItemMenu::FButtonHelp& Told = Lines[Index];
			const FHelpForm& Form = HelpForms[static_cast<std::size_t>(Told.Form)];
			const auto Value = [&Parameters](std::size_t Number) { return Parameters.Float(Number); };
			Line.Group->Position[1] = Height;
			Height += Value(Form.Height);
			Line.Plate->Position = {Value(Form.PlateX), Value(Form.PlateY)};
			Line.Plate->Scale[0] = Value(Form.PlateScale);
			Line.Button->Position = {Value(Form.ButtonX), Value(Form.ButtonY)};
			Line.Button->SetText(Artwork.Line(static_cast<std::size_t>(Told.Button)));
			Line.Action->Position = {Value(Form.ActionX), Value(Form.ActionY)};
			Line.Action->MostWidth = Value(Form.ActionWidth);
			Line.Action->SetText(Artwork.Line(static_cast<std::size_t>(Told.Action)));
			std::array<uint8, 4> Shade{0xFF, 0xFF, 0xFF, 0xFF};
			for (std::size_t Byte = 0; Told.bBarred && Byte < Shade.size(); ++Byte)
			{
				Shade[Byte] = static_cast<uint8>(Value(Parameter::BarredColour + Byte));
			}
			Line.Action->Colour.FadeTo(Shade, 0);
		}
	}
}
