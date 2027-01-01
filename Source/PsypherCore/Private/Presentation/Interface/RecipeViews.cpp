#include "Presentation/Interface/RecipeViews.h"

#include "Presentation/Interface/TextPanels.h"
#include "Simulation/Interface/MagicMix.h"
#include "Simulation/Objects/RefinedObjects.h"
#include "Simulation/Player/RefinedPlayer.h"

namespace Psypher::Presentation
{
	using namespace Simulation;

	namespace
	{
		constexpr int32 ScreensView = 61, PanelView = 57, RowCursorView = 58;

		constexpr int32 AllowedMark = 949, BarredMark = 947, ItemCursor = 692, RowCursorPicture = 474;
		constexpr float CursorScale = 0.8f;
		/** The signs between a recipe's items, and before what they make. */
		constexpr int32 PlusSign = 213, EqualsSign = 215;
		/** Each recipe's items are drawn that much smaller than its base and its result. */
		constexpr float AddedSmaller = 0.05f;
		/** The row's cursor goes down by so much a row. */
		constexpr float RowCursorDown = 70.0f;

		/** What stands in the list for a potion whose text she has not found, and how much of it shows. */
		constexpr int32 NotFound = 845;
		constexpr uint8 NotFoundAlpha = 0x96;
		constexpr std::size_t NotFoundLine = 1055;
		constexpr int32 NotFoundWeight = 5;

		namespace Parameter
		{
			constexpr std::size_t ListX = 5960, ListY = 5961, ListAcross = 5962, ListDown = 5963, ListScale = 5964;
			constexpr std::size_t RecipeX = 5966, RecipeY = 5967, RecipeAcross = 5968, RecipeDown = 5969, RecipeScale = 5970;
			constexpr std::size_t NameY = 5978;
			constexpr std::size_t AllowedX = 6431, AllowedY = 6432, AllowedScale = 6433, BarredX = 6434, BarredY = 6435, BarredScale = 6436,
				BarredShade = 6437;
		}
	}

	FMarkedIcon::FMarkedIcon(const FInterfaceArtwork& Artwork)
		: Icon(Carry<FItemIcon>(Artwork)), Mark(Carry<FSpriteWidget>(Artwork, -1))
	{
	}

	void FMarkedIcon::Show(const FShownItem& Shown, EMark Marked, const FInterfaceFrame& Frame)
	{
		Icon.bHidden = Shown.Item == 0;
		Mark.bHidden = Icon.bHidden || Marked == EMark::None;
		if (Icon.bHidden)
		{
			return;
		}
		Icon.Show(Shown.Item, Shown.Grade, Frame.Objects.FrameCount());
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const bool bBarred = Marked == EMark::Barred;
		Mark.Change(bBarred ? BarredMark : AllowedMark);
		Mark.Position = {Parameters.Float(bBarred ? Parameter::BarredX : Parameter::AllowedX),
			Parameters.Float(bBarred ? Parameter::BarredY : Parameter::AllowedY)};
		Mark.SetScale(Parameters.Float(bBarred ? Parameter::BarredScale : Parameter::AllowedScale));
		const uint8 Shade = bBarred ? static_cast<uint8>(Parameters.Float(Parameter::BarredShade)) : uint8{0xFF};
		Icon.Colour.FadeTo({Shade, Shade, Shade, 0xFF}, 0);
	}

	FRecipeListView::FRecipeListView(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), Panel(Root.Carry<FSpriteWidget>(Artwork, -1)), Cursor(Root.Carry<FSpriteWidget>(Artwork, ItemCursor)),
		Rows(Root.Carry<FWidget>()), Name(Artwork)
	{
		Root.View = Name.View = ScreensView;
		Root.bHidden = true;
		Cursor.SetScale(CursorScale);
		for (int32 Potion = 0; Potion < Mixing::PotionCount; ++Potion)
		{
			Potions.push_back(&Rows.Carry<FMarkedIcon>(Artwork));
		}
	}

	void FRecipeListView::Follow(const FRecipeList& List, const std::array<float, 2>& At, const FInterfaceFrame& Frame, FFootHelp& Foot)
	{
		Root.bHidden = List.Step() < ScreenStep::Opening;
		Name.bHidden = true;
		if (Root.bHidden)
		{
			return;
		}
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		Root.Position = At;
		Panel.Change(List.PanelAnimation());
		Cursor.bHidden = !List.Running();
		Rows.bHidden = !List.Running();
		if (!List.Running())
		{
			return;
		}
		Rows.Position = {Parameters.Float(Parameter::ListX), Parameters.Float(Parameter::ListY)};
		for (std::size_t Index = 0; Index < Potions.size(); ++Index)
		{
			const int32 Number = static_cast<int32>(Index), Potion = Mixing::FirstPotion + Number;
			const bool bFound = Mixing::RecipeFound(Frame.Player, Potion);
			FMarkedIcon& Icon = *Potions[Index];
			Icon.Position = {static_cast<float>(Number % FRecipeList::RowLength) * Parameters.Float(Parameter::ListAcross),
				static_cast<float>(Number / FRecipeList::RowLength) * Parameters.Float(Parameter::ListDown)};
			Icon.SetScale(Parameters.Float(Parameter::ListScale));
			Icon.Colour.FadeAlphaTo(bFound ? uint8{0xFF} : NotFoundAlpha, 0);
			Icon.Show({bFound ? Potion : NotFound, 0}, bFound && !Mixing::MayMake(Frame.Player.Inventory, Potion)
				? FMarkedIcon::EMark::Barred : FMarkedIcon::EMark::None, Frame);
		}
		const FMarkedIcon& Chosen = *Potions[static_cast<std::size_t>(List.Chosen())];
		Cursor.Position = {Rows.Position[0] + Chosen.Position[0], Rows.Position[1] + Chosen.Position[1]};
		if (!Mixing::RecipeFound(Frame.Player, List.Potion()))
		{
			Foot.Tell(Artwork.Line(NotFoundLine), NotFoundWeight, Parameters);
			return;
		}
		Foot.TellItem(FInventoryItem{List.Potion()}, Parameters);
		Name.bHidden = false;
		Name.SetName(ItemLabel(List.Potion(), Artwork), false);
		Name.Position = {At[0] + Cursor.Position[0], At[1] + Cursor.Position[1] + Parameters.Float(Parameter::NameY)};
	}

	void FRecipeListView::Draw(FDisplayList& List)
	{
		Root.Draw(List);
		Name.Draw(List);
	}

	void FRecipeListView::Step()
	{
		Root.Step();
		Name.Step();
	}

	FRecipeChoiceView::FRecipeChoiceView(const FInterfaceArtwork& InArtwork)
		: Artwork(InArtwork), Panel(Root.Carry<FSpriteWidget>(Artwork, -1)),
		RowCursor(Root.Carry<FSpriteWidget>(Artwork, RowCursorPicture)), CellCursor(Root.Carry<FSpriteWidget>(Artwork, ItemCursor)),
		Recipes(Root.Carry<FWidget>()), Name(Artwork)
	{
		Root.View = PanelView;
		Root.bHidden = true;
		RowCursor.View = RowCursorView;
		RowCursor.bHidden = CellCursor.bHidden = true;
		CellCursor.SetScale(CursorScale);
		Recipes.View = Name.View = ScreensView;
		for (int32 Index = 0; Index < FRecipeChoice::MostRows; ++Index)
		{
			FRow& Row = Rows.emplace_back();
			Row.Group = &Recipes.Carry<FWidget>();
			for (int32 Cell = 0; Cell < FRecipeChoice::CellCount; ++Cell)
			{
				if (Cell != 0)
				{
					Row.Signs.push_back(&Row.Group->Carry<FSpriteWidget>(Artwork,
						Cell == FRecipeChoice::ResultCell ? EqualsSign : PlusSign));
				}
				Row.Cells.push_back(&Row.Group->Carry<FMarkedIcon>(Artwork));
			}
		}
	}

	void FRecipeChoiceView::FollowRows(const FRecipeChoice& Choice, const FInterfaceFrame& Frame)
	{
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		const float Across = Parameters.Float(Parameter::RecipeAcross), Scale = Parameters.Float(Parameter::RecipeScale);
		Recipes.Position = {Parameters.Float(Parameter::RecipeX), Parameters.Float(Parameter::RecipeY)};
		for (std::size_t Index = 0; Index < Rows.size(); ++Index)
		{
			FRow& Row = Rows[Index];
			const int32 Number = static_cast<int32>(Index);
			Row.Group->bHidden = Choice.RowCount() <= Number;
			if (Row.Group->bHidden)
			{
				continue;
			}
			Row.Group->Position = {0.0f, static_cast<float>(Number) * Parameters.Float(Parameter::RecipeDown)};
			const std::array<FRecipeChoice::FCell, 4> Found = Choice.Cells(Frame.Player.Inventory, Number);
			for (std::size_t Cell = 0; Cell < Row.Cells.size(); ++Cell)
			{
				const bool bResult = Cell == FRecipeChoice::ResultCell;
				const FShownItem Shown = bResult ? FShownItem{Choice.RecipeAt(Number).Result, Choice.ResultGrade(Number)}
					: FShownItem{Found[Cell].Item, Found[Cell].Grade};
				FMarkedIcon& Icon = *Row.Cells[Cell];
				Icon.Position = {static_cast<float>(2 * Cell) * Across, 0.0f};
				Icon.SetScale(bResult || Cell == 0 ? Scale : Scale - AddedSmaller);
				Icon.Show(Shown, bResult ? FMarkedIcon::EMark::None
					: Found[Cell].bThere ? FMarkedIcon::EMark::Allowed : FMarkedIcon::EMark::Barred, Frame);
				if (Cell != 0)
				{
					FSpriteWidget& Sign = *Row.Signs[Cell - 1];
					Sign.Position = {static_cast<float>(2 * Cell - 1) * Across, 0.0f};
					Sign.SetScale(Scale);
					Sign.bHidden = Shown.Item == 0;
				}
			}
		}
	}

	std::string FRecipeChoiceView::Words(const FRecipeChoice& Choice, const FInterfaceFrame& Frame) const
	{
		const Mixing::FRecipe& Recipe = Choice.RecipeAt(Choice.Row);
		const std::array<FRecipeChoice::FCell, 4> Found = Choice.Cells(Frame.Player.Inventory, Choice.Row);
		const auto NameOf = [this](int32 Item)
		{
			const std::size_t Number = static_cast<std::size_t>(Item);
			return Number < Artwork.ItemNames.size() ? Artwork.ItemNames[Number] : std::string();
		};
		std::string Text;
		for (std::size_t Cell = 0; Cell < Found.size(); ++Cell)
		{
			if (Recipe.Items[Cell] == 0)
			{
				continue;
			}
			Text += Cell == 0 ? "" : " + ";
			Text += Found[Cell].bThere ? NameOf(Recipe.Items[Cell]) : "@c(2)" + NameOf(Recipe.Items[Cell]) + "@/c";
		}
		return Text + " = " + NameOf(Recipe.Result);
	}

	void FRecipeChoiceView::Follow(const FRecipeChoice& Choice, const std::array<float, 2>& At, const FInterfaceFrame& Frame, FFootHelp& Foot)
	{
		Root.bHidden = Choice.Step() < ScreenStep::Opening || Choice.RowCount() == 0;
		Name.bHidden = true;
		if (Root.bHidden)
		{
			return;
		}
		const FRefinedParameters& Parameters = Frame.Objects.Parameters();
		Root.Position = At;
		Panel.Change(Choice.PanelAnimation());
		// A frame for each of the recipes there are.
		Panel.HideTracks();
		for (int32 Track = 0; Track <= Choice.RowCount(); ++Track)
		{
			Panel.ShowTrack(Track);
		}
		Recipes.bHidden = Choice.Step() == ScreenStep::Closing;
		if (Recipes.bHidden)
		{
			return;
		}
		FollowRows(Choice, Frame);
		const FRow& Row = Rows[static_cast<std::size_t>(Choice.Row)];
		const FMarkedIcon& Chosen = *Row.Cells[static_cast<std::size_t>(Choice.Cell())];
		RowCursor.Position = {0.0f, static_cast<float>(Choice.Row) * RowCursorDown};
		CellCursor.Position = {Recipes.Position[0] + Chosen.Position[0], Recipes.Position[1] + Row.Group->Position[1]};
		if (!Choice.Running())
		{
			return;
		}
		const bool bItems = Choice.LooksAtItems();
		RowCursor.bHidden = bItems;
		CellCursor.bHidden = !bItems;
		if (!bItems)
		{
			Foot.Tell(Words(Choice, Frame), 0, Parameters);
			return;
		}
		const bool bResult = Choice.Cell() == FRecipeChoice::ResultCell;
		const FRecipeChoice::FCell Cell = bResult
			? FRecipeChoice::FCell{Choice.RecipeAt(Choice.Row).Result, Choice.ResultGrade(Choice.Row)}
			: Choice.Cells(Frame.Player.Inventory, Choice.Row)[static_cast<std::size_t>(Choice.Cell())];
		if (Cell.Item == 0)
		{
			return;
		}
		Foot.TellItem(FInventoryItem{Cell.Item, static_cast<int8>(Cell.Grade)}, Parameters);
		Name.bHidden = false;
		Name.SetName(ItemLabel(Cell.Item, Artwork), false);
		Name.Position = {At[0] + CellCursor.Position[0], At[1] + CellCursor.Position[1] + Parameters.Float(Parameter::NameY)};
	}

	void FRecipeChoiceView::Draw(FDisplayList& List)
	{
		Root.Draw(List);
		Name.Draw(List);
	}

	void FRecipeChoiceView::Step()
	{
		Root.Step();
		Name.Step();
	}
}
