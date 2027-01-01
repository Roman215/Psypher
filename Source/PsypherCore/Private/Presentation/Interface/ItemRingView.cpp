#include "ItemRingParts.h"

#include "Presentation/RefinedViews.h"
#include "Simulation/Interface/StageScreens.h"
#include "Simulation/Math/TableSine.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr int32 RingView = 61, ItemsView = 57;
		constexpr int32 FadeInFrames = 20, FadeOutFrames = 10;
		/** The ring's own steps while it opens and runs: waiting for her pose; standing still. */
		constexpr uint16 Waiting = 0, Still = 0, Changing = 3;
		/** The box of her hand, which the ring stands about; Mercedes's is another but as a frog. */
		constexpr uint32 HandBox = 16, MercedesHandBox = 15;
		constexpr int32 Cornelius = 1, Mercedes = 2;

		constexpr float ToRadians = 0.017453292f;
		constexpr float CorneliusTurn = 18.0f, ZoomAdded = 0.2f;
		constexpr float LeastScale = 0.4f, MostScale = 0.8f, FrontScale = 0.2f;
		/** The rings of the other things are drawn smaller. */
		constexpr float OthersScale = 0.9f;
		constexpr float WholeSpread = 100.0f;
		/** How far a thing at its largest and the name of the front one reach about their places, and how near the
		 * screen's edges any of it comes. */
		constexpr float ItemReach = 20.0f, NameAcross = 110.0f, NameUp = 20.0f, EdgeGap = 6.0f;

		namespace Parameter
		{
			constexpr std::size_t CorneliusHandX = 825, CorneliusHandY = 826;
			constexpr std::size_t FirstAngle = 5703, Width = 5704, Height = 5705, Slant = 5707, HandX = 5708, HandY = 5709,
				ScaleAdded = 5710, CountX = 5735, CountY = 5736, CountScale = 5739, HelpX = 5740, HelpY = 5741,
				WhiteFrames = 5790, WhiteBase = 5791, WhiteDepth = 5792, NameY = 5793;
		}

		/** The ring its things stand on. */
		struct FRingShape
		{
			float Facing, Radius, Across, Down, Slant, First;
			std::array<float, 2> FrontWay;

			FRingShape(const FInterfaceFrame& Frame, float Spread)
			{
				const FRefinedParameters& Parameters = Frame.Objects.Parameters();
				Facing = Frame.Player.Facing();
				Radius = (Frame.Objects.Camera().Pose().Zoom + ZoomAdded) * Spread;
				Across = Parameters.Float(Parameter::Width);
				Down = Parameters.Float(Parameter::Height);
				Slant = Parameters.Float(Parameter::Slant);
				First = Parameters.Float(Parameter::FirstAngle) + (Frame.Player.Character == Cornelius ? CorneliusTurn : 0.0f);
				FrontWay = TableWay(GameQuarterSine(), First * ToRadians);
			}

			/** Its middle, which stands so that the front item comes to her hand. */
			std::array<float, 2> Middle(const FInterfaceFrame& Frame, std::array<float, 2> Hand) const
			{
				return Frame.Views.Carry({Hand[0] - FrontWay[0] * Radius * Across * Facing, Hand[1] - FrontWay[1] * Radius * Down},
					Frame.PlayerView, RingView);
			}
			/** Where a thing stands from its middle. */
			std::array<float, 2> At(std::array<float, 2> Way) const
			{
				return {Radius * Way[0] * Across * Facing, Radius * Way[1] * Down + Way[0] * Down * Radius * Slant};
			}
		};

		/** The whole part of a share of 255 as the game keeps it in a byte. */
		uint8 WhiteAt(uint32 Age, const FRefinedParameters& Parameters)
		{
			const float Wave = TableWay(GameQuarterSine(),
				static_cast<float>(Age) / Parameters.Float(Parameter::WhiteFrames))[1];
			return static_cast<uint8>(static_cast<int32>(Parameters.Float(Parameter::WhiteBase)
				- Parameters.Float(Parameter::WhiteDepth) * std::fabs(Wave)));
		}
	}

	void FInterfaceViews::Take(const FDisplayList& List)
	{
		Pixels.clear();
		for (const FViewSettings& View : List.Settings)
		{
			Pixels.push_back(View.Pixels);
		}
		Screen = List.Screen;
	}

	float FInterfaceViews::Beside(EHudArea Area) const
	{
		return GaugesBeside(Screen.Shown, Area);
	}

	float FInterfaceViews::PastEdge(uint32 View) const
	{
		if (Pixels.size() <= View)
		{
			return 0.0f;
		}
		const FMatrix44& Of = Pixels[View];
		const float Unit = TransformPoint(Of, 1.0f, 0.0f)[0] - TransformPoint(Of, 0.0f, 0.0f)[0];
		return Unit == 0.0f ? 0.0f : std::max(0.0f, Screen.Shown - FScreenSpan::Usual) * 0.5f / Unit;
	}

	std::array<std::array<float, 2>, 2> FInterfaceViews::Corners(uint32 View) const
	{
		if (Pixels.size() <= View)
		{
			constexpr float Endless = std::numeric_limits<float>::infinity();
			return {{{-Endless, -Endless}, {Endless, Endless}}};
		}
		const FMatrix44 OfView = Invert(Pixels[View]);
		const auto At = [&OfView](float X, float Y)
		{
			return ConvertViewPoint({X, Y}, FMatrix44::Identity(), OfView, EMultiplyAdd::Rounded);
		};
		return {At((Screen.Width - Screen.Shown) * 0.5f, 0.0f), At((Screen.Width + Screen.Shown) * 0.5f, RefinedScreenHeight)};
	}

	std::array<float, 2> FInterfaceViews::Carry(std::array<float, 2> Place, uint32 From, uint32 To) const
	{
		if (Pixels.size() <= From || Pixels.size() <= To)
		{
			return Place;
		}
		return ConvertViewPoint(Place, Pixels[From], Invert(Pixels[To]), EMultiplyAdd::Rounded);
	}

	FItemRingView::FItemRingView(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), Items([this]
		{
			std::array<FItemWidget*, MostItems> Made{};
			for (FItemWidget*& Item : Made)
			{
				Item = &Root.Carry<FItemWidget>(Artwork);
				Item->View = ItemsView;
				Item->bHidden = true;
			}
			return Made;
		}()), Help(Root.Carry<FButtonHelpList>(Artwork)), Panel(std::make_unique<FCategoryPanel>(Artwork)), Name(Artwork)
	{
		Root.View = RingView;
		Root.Colour.FadeAlphaTo(0, 0);
		Help.bHidden = true;
		Name.bHidden = true;
	}

	FItemRingView::~FItemRingView() = default;

	void FItemRingView::FollowFades(const FItemRing& Ring)
	{
		const bool bOpen = Ring.Running() || (Ring.Step() == ScreenStep::Opening && Ring.Sequence.Steps()[1] != Waiting);
		if (bOpen != bShown)
		{
			bShown = bOpen;
			Root.Colour.FadeAlphaTo(bOpen ? 0xFF : 0, bOpen ? FadeInFrames : FadeOutFrames);
		}
		bSettled = Ring.Running() && (bSettled || Ring.Sequence.Steps()[1] == Still);
	}

	std::array<float, 2> FItemRingView::Inward(const FItemRing& Ring, const FInterfaceFrame& Frame, std::array<float, 2> Hand) const
	{
		if (!Frame.Objects.Settings.Options.Port.Mends(EPortFix::RingAtEdges))
		{
			return {};
		}
		// All it may take up counts, so that it stands still whatever is on it.
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const FRingShape Shape(Frame, WholeSpread);
		const std::array<float, 2> Middle = Shape.Middle(Frame, Hand), OfFront = Shape.At(Shape.FrontWay);
		const float Across = Shape.Radius * Shape.Across + ItemReach;
		const float Down = Shape.Radius * Shape.Down * std::hypot(1.0f, Shape.Slant) + ItemReach;
		std::array<float, 2> From{Middle[0] - Across, Middle[1] - Down}, To{Middle[0] + Across, Middle[1] + Down};
		const auto Take = [&From, &To](std::array<float, 2> Place, float Left, float Up, float Right, float Under)
		{
			From = {std::min(From[0], Place[0] - Left), std::min(From[1], Place[1] - Up)};
			To = {std::max(To[0], Place[0] + Right), std::max(To[1], Place[1] + Under)};
		};
		const std::array<float, 2> Front{Middle[0] + OfFront[0], Middle[1] + OfFront[1]};
		Take({Front[0], Front[1] + Parameters.Float(Parameter::NameY)}, NameAcross, NameUp, NameAcross, 0.0f);
		Take({Front[0] + Parameters.Float(Parameter::HelpX) * Shape.Facing, Front[1]}, FButtonHelpList::Left, 0.0f, FButtonHelpList::Right, 0.0f);
		if (FCategoryPanel::GoesWith(Ring))
		{
			const float Half = FCategoryPanel::Across(Ring, Parameters);
			Take(FCategoryPanel::PlaceOver(Frame.Views.Carry(Hand, Frame.PlayerView, RingView), Frame), Half, FCategoryPanel::Up, Half, 0.0f);
		}
		const auto [First, Last] = Frame.Views.Corners(RingView);
		// It comes out of her hand as it opens, and goes back there.
		const float Share = Ring.Running() ? 1.0f : Ring.Spread / WholeSpread;
		std::array<float, 2> In{};
		for (std::size_t Axis = 0; Axis < In.size(); ++Axis)
		{
			In[Axis] = (std::max(First[Axis] + EdgeGap - From[Axis], 0.0f) + std::min(Last[Axis] - EdgeGap - To[Axis], 0.0f)) * Share;
		}
		return In;
	}

	void FItemRingView::FollowItems(const FItemMenu& Menu, const FInterfaceFrame& Frame, std::array<float, 2> Hand,
		std::array<float, 2> In)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const FItemRing& Ring = Menu.Ring;
		const FRefinedPlayer& Player = Frame.Player;
		const FRingShape Shape(Frame, Ring.Spread);
		const FItemRingCategory* Shown = Ring.Shown();
		const int32 Count = Shown != nullptr ? static_cast<int32>(Shown->Places.size()) : 0;
		const float Part = 0 < Count ? 360.0f / static_cast<float>(Count) : 360.0f;
		const std::array<float, 2> Middle = Shape.Middle(Frame, Hand);
		Root.Position = {Middle[0] + In[0], Middle[1] + In[1]};

		const float Scale = std::clamp(Parameters.Float(Parameter::ScaleAdded) + Frame.Objects.Camera().Pose().Zoom, LeastScale, MostScale);
		const float KindScale = Shown != nullptr && Shown->Kind == ItemRingKind::Other ? OthersScale : 1.0f;
		const int32 Front = std::min(Ring.Place, Count - 1);
		for (int32 Index = 0; Index < static_cast<int32>(MostItems); ++Index)
		{
			FItemWidget& Item = *Items[static_cast<std::size_t>(Index)];
			Item.bHidden = Count <= Index;
			if (Item.bHidden)
			{
				continue;
			}
			const float Angle = Shape.First - Part * static_cast<float>(Index) + (Part * static_cast<float>(Ring.Place) - Ring.Turns);
			Item.Position = Shape.At(TableWay(GameQuarterSine(), Angle * ToRadians));
			Item.SetScale((Scale + (Index == Front ? FrontScale : 0.0f)) * KindScale);
			Item.Whiten(Index == Front ? WhiteAt(Ring.Sequence.Ages()[0], Parameters) : uint8{0});
			Item.Count.Position = {std::trunc(Parameters.Float(Parameter::CountX)), std::trunc(Parameters.Float(Parameter::CountY))};
			Item.Count.SetScale(Parameters.Float(Parameter::CountScale));
			const FInventoryItem* Record = Player.Inventory.RecordAt(Shown->Places[static_cast<std::size_t>(Index)]);
			Item.Show(Record, Record != nullptr && Player.Inventory.IsWorn(*Record), Frame.Objects.FrameCount(),
				Record != nullptr && Player.Inventory.IsFull(*Record));
			if (Index == Front)
			{
				FrontPlace = {{Root.Position[0] + Item.Position[0], Root.Position[1] + Item.Position[1]}, Item.Scale[0]};
				Help.Position = {Parameters.Float(Parameter::HelpX) * Shape.Facing + Item.Position[0],
					Parameters.Float(Parameter::HelpY) + Item.Position[1]};
				Name.Position = {Root.Position[0] + Item.Position[0],
					Root.Position[1] + Item.Position[1] + Parameters.Float(Parameter::NameY)};
			}
		}
	}

	void FItemRingView::FollowName(const FItemMenu& Menu, const FInterfaceFrame& Frame)
	{
		const FItemRing& Ring = Menu.Ring;
		const uint16 Motion = Ring.Sequence.Steps()[1];
		const FInventoryItem* Record = Frame.Player.Inventory.RecordAt(Ring.FrontPlace());
		const bool bOnPallet = Record != nullptr && FPlayerInventory::OnPallet(*Record);
		// What its front takes is told while it stands still; what it is, while it turns too.
		Help.bHidden = !Ring.Running() || Motion != Still || bOnPallet || Menu.State == FItemMenu::EState::Discarded;
		Name.bHidden = !bSettled || Motion == Changing || Record == nullptr || Record->Item == 0 || bOnPallet
			|| FPlayerInventory::Exhausted(*Record);
		if (!Help.bHidden)
		{
			Help.Show(Menu.Help(Frame.Screens, Frame.Objects, Frame.Player), Frame.Objects.Parameters());
		}
		if (!Name.bHidden && Motion == Still)
		{
			// While it turns the name stays the one it turned from.
			Name.SetName(ItemLabel(Record->Item, Artwork), Frame.Player.Facing() < 0.0f);
		}
	}

	void FItemRingView::Follow(const FItemMenu& Menu, const FInterfaceFrame& Frame)
	{
		const FItemRing& Ring = Menu.Ring;
		bHeld = Ring.bPaused;
		if (bHeld)
		{
			return;
		}
		FollowFades(Ring);
		if (Ring.Closed())
		{
			Root.bHidden = Name.bHidden = true;
			Panel->Follow(Ring, Frame, Root.Position);
			return;
		}
		Root.bHidden = false;
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const FRefinedPlayer& Player = Frame.Player;
		const uint32 Box = Player.Character == Mercedes && !Player.InFrogForm() ? MercedesHandBox : HandBox;
		std::array<float, 2> OnPicture = Root.Position;
		if (const std::optional<std::array<float, 2>> Corner = Player.BoxCorner(Box, 0))
		{
			std::array<float, 2> Hand{(*Corner)[0] + Parameters.Float(Parameter::HandX) * Player.Facing(),
				(*Corner)[1] + Parameters.Float(Parameter::HandY)};
			if (Player.Character == Cornelius)
			{
				Hand[0] += Parameters.Float(Parameter::CorneliusHandX) * Player.Facing();
				Hand[1] += Parameters.Float(Parameter::CorneliusHandY);
			}
			const std::array<float, 2> In = Inward(Ring, Frame, Hand), Above = Frame.Views.Carry(Hand, Frame.PlayerView, RingView);
			FollowItems(Menu, Frame, Hand, In);
			OnPicture = {Above[0] + In[0], Above[1] + In[1]};
		}
		FollowName(Menu, Frame);
		Panel->Follow(Ring, Frame, OnPicture);
	}

	void FItemRingView::Draw(FDisplayList& List)
	{
		if (bHeld)
		{
			return;
		}
		Root.Draw(List);
		Panel->Draw(List);
		Name.Draw(List);
	}

	void FItemRingView::Step()
	{
		if (bHeld)
		{
			return;
		}
		Root.Step();
		Panel->Step();
		Name.Step();
	}
}
