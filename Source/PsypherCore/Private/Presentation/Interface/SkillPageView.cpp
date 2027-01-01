#include "Presentation/Interface/SkillPageView.h"

#include "Presentation/Interface/InterfaceLines.h"
#include "Presentation/ShapeDraw.h"
#include "Simulation/Player/RefinedPlayer.h"
#include "Simulation/Player/Skills.h"
#include "Text/GameTables.h"
#include "Text/TextDecoding.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Psypher::Presentation
{
	namespace
	{
		constexpr int32 PageView = FSkillScreen::PageView;

		/** The page's text styles, by the program's numbers: the font, the place, the scale, how it stands about its
		 * place across and down, and whether a shadow stands under it. */
		struct FWordsStyle
		{
			EGameFont Font;
			float X, Y, Scale;
			ETextAlignment Across, Down;
			bool bShadow;
		};
		constexpr ETextAlignment Centre = ETextAlignment::Centre, Below = ETextAlignment::Start;
		constexpr FWordsStyle Styles[] = {
			{EGameFont::C, 534.0f, -358.0f, 1.2f, Centre, Centre, false},
			{EGameFont::A, 534.0f, -294.0f, 1.2f, Centre, Centre, false},
			{EGameFont::C, 534.0f, -176.0f, 1.1f, Centre, Centre, true},
			{EGameFont::A, 534.0f, -67.0f, 1.3f, Centre, Centre, true},
			{EGameFont::A, 534.0f, -67.0f, 1.3f, Centre, Centre, true},
			{EGameFont::A, 534.0f, 40.0f, 1.2f, Centre, Centre, true},
			{EGameFont::A, 534.0f, 290.0f, 1.2f, Centre, Centre, true},
			{EGameFont::B, 534.0f, 80.0f, 1.2f, Centre, Below, true},
			{EGameFont::B, 534.0f, 326.0f, 1.2f, Centre, Below, true},
			{EGameFont::A, 534.0f, 290.0f, 1.2f, Centre, Centre, true},
			{EGameFont::B, 534.0f, 326.0f, 1.2f, Centre, Below, true},
			{EGameFont::B, 534.0f, 326.0f, 1.2f, Centre, Below, true},
			{EGameFont::B, 534.0f, 366.0f, 1.2f, Centre, Below, true},
			// The program's own stands at 50, over the kind and the description: as far as here from the line below them, more likely.
			{EGameFont::A, 534.0f, 280.0f, 1.2f, Centre, Below, true},
		};
		constexpr int32 PriceStyle = 2, PowStyle = 3, PpStyle = 4, KindStyle = 5, DescriptionStyle = 7, BonusTitleStyle = 9,
			NoteStyle = 0xA, BonusStyle = 0xB, NoteAfterBonusStyle = 0xC, FoundStyle = 0xD;

		/** The texts, by their place in the program's order. */
		constexpr std::size_t PriceText = 0, PpText = 1, KindText = 2, DescriptionText = 3, BonusTitleText = 4,
			BonusText = 5, NoteText = 6, PowText = 7, TextCount = 8;

		/** The interface's lines the page tells by. */
		constexpr std::size_t SecretLine = 0x1F5, SeekLine = 0x1FD, PhozonPriceLine = 0x1FE, PointPriceLine = 0x1FF,
			ActiveLine = 0x200, PassiveLine = 0x201, AbilityLine = 0x202, MasteryLine = 0x203, BonusTitleLine = 0x204,
			StockLine = 0x206, PointsLine = 0x207, MaxedLine = 0x208, MasteredLine = 0x209, PpLine = 0x20A, PowLine = 0x20B,
			AttackLine = 0x20C, MostPpLine = 0x20D, BothBonusesLine = 0x20E;

		/** The common sheet's animations: the frame's parts, the item's six, and the panel's icons. */
		constexpr int32 BackAnimation = 7, SkillSideAnimation = 0x26, AbilitySideAnimation = 0x27, SlideAnimation = 0x25;
		constexpr int32 DetailBackAnimation = 0xB, PointIcon = 0x14, PointMark = 0xE, PhozonIcon = 0x12, PhozonMark = 0xF,
			BlueCrystal = 0x16, RedCrystal = 0x17, LevelGauge = 0x6E, AbilityGauge = 0x22, FootAnimation = 0x23;
		constexpr int32 StockIcon = 0x13, PointsIcon = 0x15;
		constexpr int32 Nothing = -1;
		/** The level's gauge: the character's track shows the highest level, this one the level learned. */
		constexpr int32 LevelTrack = 5;

		constexpr float SlideReach = -398.0f, PpIconAcross = 188.0f;
		constexpr std::array<float, 2> FootPlace{532.0f, 230.0f}, NamePlace{532.0f, -358.0f}, NameBox{560.0f, 110.0f};
		/** The widths the price is held within at the scale of 1, and the item's texts within at theirs. */
		constexpr float PriceWidth = 400.0f, TextWidth = 680.0f;

		constexpr std::array<uint8, 3> White{0xFF, 0xFF, 0xFF}, Grey{0x80, 0x80, 0x80}, Red{0xFF, 0x30, 0x30};
		/** The skills that are each character's weapon's own. */
		constexpr std::array<int32, 5> WeaponSkills{0x00, 0x16, 0x2C, 0x42, 0x58};

		namespace Parameter
		{
			constexpr std::size_t GaugeMost = 315, CounterFrames = 1737, PanelX = 1738, PanelY = 1739, TextScale = 1740,
				IconScale = 1741, StockText = 1749, StockIconAt = 1751, PointsText = 1753, PointsIconAt = 1755;
		}

		/** A name's colours at its letters' tops and feet, each character's. */
		constexpr std::array<std::array<std::array<uint8, 3>, 2>, 5> NameColours{{
			{{{0x82, 0x93, 0xA3}, {0xD0, 0xDA, 0xEA}}},
			{{{0x84, 0x9D, 0xA4}, {0xAE, 0xDA, 0xE5}}},
			{{{0xBA, 0x92, 0x6E}, {0xEC, 0xCA, 0xA7}}},
			{{{0xC3, 0x2B, 0xBF}, {0xC1, 0xA6, 0xC0}}},
			{{{0xE8, 0x39, 0x2B}, {0xE6, 0xB6, 0x78}}},
		}};
		constexpr float ShadowOffset = 3.0f;

		/** A text's scale across held so that it stands within a width, as the game holds it: a scale above 1 counted
		 * in its width and then applied again, so that a text too wide ends that much narrower. */
		float FittedAcross(float Width, float Scale, float Most)
		{
			const float Wide = 1.0f < Scale ? Width * Scale : Width;
			return Wide != 0.0f && Most < Wide ? std::min(Scale, Most / Wide) : Scale;
		}

		/** The letters of a text in the name's font, as the game decodes them. */
		std::vector<const FGlyph*> NameLetters(const FGlyphTable& Table, const std::string& Text)
		{
			std::vector<const FGlyph*> Letters;
			for (int32 Position = 0; static_cast<std::size_t>(Position) < Text.size(); ++Position)
			{
				const uint16 Character = TextDecoding::DecodeCharacter(Text, Position, ETextDecoding::Utf8, nullptr);
				if (const FGlyph* Glyph = Table.Find(Character))
				{
					Letters.push_back(Glyph);
				}
			}
			return Letters;
		}
	}

	float FSkillNameWidget::Width() const
	{
		float Width = 0.0f;
		for (const FGlyph* Glyph : NameLetters(Letters.Names(), Shown))
		{
			Width += static_cast<float>(Glyph->Width);
		}
		return Width;
	}

	void FSkillNameWidget::DrawOwn(FDisplayList& List, const FPlaced& At)
	{
		const FGlyphTable& Table = Letters.Names();
		const std::vector<const FGlyph*> Name = NameLetters(Table, Shown);
		const float Wide = Width();
		if (Name.empty() || Wide == 0.0f)
		{
			return;
		}
		const float Cell = static_cast<float>(Table.CellHeight);
		const float Across = std::min(1.0f, Box[0] / Wide), Down = std::min(1.0f, Box[1] / Cell);
		const float HalfHigh = Cell * Down * 0.5f;
		const std::array<std::array<uint8, 3>, 2>& Colours =
			NameColours[static_cast<std::size_t>(std::clamp(Character, 0, static_cast<int32>(NameColours.size()) - 1))];
		const uint8 Alpha = At.Colour[3];
		const std::array<uint8, 4> TopColour{Colours[0][0], Colours[0][1], Colours[0][2], Alpha},
			FootColour{Colours[1][0], Colours[1][1], Colours[1][2], Alpha}, ShadowColour{0, 0, 0, Alpha};
		const int32 CellsInPage = Table.Columns * Table.Rows;
		// Centred across its place; each letter a cell high about it, raised by its own rise.
		float Pen = Wide * Across * -0.5f;
		for (const FGlyph* Glyph : Name)
		{
			const float HalfWide = static_cast<float>(Glyph->Width) * Across * 0.5f;
			const float Left = Pen, Right = Pen + 2.0f * HalfWide;
			const float Middle = static_cast<float>(Glyph->Rise) * Down;
			const float Top = Middle - HalfHigh, Foot = Middle + HalfHigh;
			const float U = static_cast<float>(Table.CellWidth * (Glyph->Cell % Table.Columns));
			const float V = static_cast<float>(Glyph->Cell / Table.Rows * Table.CellHeight);
			const float U1 = U + static_cast<float>(Glyph->Width), V1 = V + Cell;
			const int32 Page = CellsInPage <= Glyph->Cell ? 1 : 0;
			FShapeDrawItem Item;
			Item.World = At.World;
			Item.Kind = static_cast<uint32>(EShapeKind::TriangleFan);
			Item.Texture = FTextureReference{Picture, Page};
			const std::array<FShapeVertex, 4> Letter{
				FShapeVertex{{Left, Top, 0.0f}, TopColour, {U, V}}, FShapeVertex{{Right, Top, 0.0f}, TopColour, {U1, V}},
				FShapeVertex{{Right, Foot, 0.0f}, FootColour, {U1, V1}}, FShapeVertex{{Left, Foot, 0.0f}, FootColour, {U, V1}}};
			Item.Vertices = Letter;
			List.Queue(static_cast<uint32>(At.View), At.Layer + 1, 0, Item);
			std::array<FShapeVertex, 4> Shadow = Letter;
			for (FShapeVertex& Vertex : Shadow)
			{
				Vertex.Position[0] += ShadowOffset;
				Vertex.Position[1] += ShadowOffset;
				Vertex.Colour = ShadowColour;
			}
			Item.Vertices = Shadow;
			List.Queue(static_cast<uint32>(At.View), At.Layer, 0, Item);
			Pen = Right;
		}
	}

	FSkillPageView::FStyledWords::FStyledWords(const FInterfaceArtwork& Artwork)
	{
		for (std::size_t Face = 0; Face < Fonts.size(); ++Face)
		{
			Fonts[Face] = std::make_unique<FTextWidget>(Artwork, static_cast<EGameFont>(Face));
			Fonts[Face]->View = PageView;
		}
	}

	void FSkillPageView::FStyledWords::Set(int32 Style, std::string_view Words, const std::array<uint8, 3>& Colour)
	{
		const FWordsStyle& Taken = Styles[static_cast<std::size_t>(Style)];
		Font = static_cast<std::size_t>(Taken.Font);
		FTextWidget& Text = Shown();
		Text.Across = Taken.Across;
		Text.Down = Taken.Down;
		Text.Position = {Taken.X, Taken.Y};
		Text.SetScale(Taken.Scale);
		Text.bShadow = Taken.bShadow;
		Text.Colour.Now = {Colour[0], Colour[1], Colour[2], Text.Colour.Now[3]};
		Text.SetText(Words);
	}

	FSkillPageView::FSkillPageView(const FInterfaceArtwork& InArtwork, const FSpriteSheet& InCommon, uint32 NamePicture,
		const FSkillScreen& InScreen, const FRefinedParameters& Parameters, const FRefinedPlayer& Player)
		: Artwork(InArtwork), Common(InCommon), Screen(InScreen), Character(InScreen.TreeCharacter()),
		  SkillName(InArtwork.Letters, NamePicture, InScreen.TreeCharacter())
	{
		Back = &MakeSprite(BackAnimation);
		SkillSide = &MakeSprite(SkillSideAnimation);
		AbilitySide = &MakeSprite(AbilitySideAnimation);
		Slide = &MakeSprite(SlideAnimation);
		const std::array<int32, 6> Firsts{DetailBackAnimation, Nothing, Nothing,
			PlayerCharacter::BearsBlueCrystal(Character) ? BlueCrystal : RedCrystal, Nothing, Nothing};
		for (std::size_t Index = 0; Index < Detail.size(); ++Index)
		{
			Detail[Index] = &MakeSprite(Firsts[Index]);
		}
		Detail[3]->Position = {PpIconAcross, 0.0f};
		SkillName.Box = NameBox;
		SkillName.Position = NamePlace;
		SkillName.View = PageView;
		for (std::size_t Text = 0; Text < TextCount; ++Text)
		{
			Texts.push_back(std::make_unique<FStyledWords>(Artwork));
		}

		// Her figures: her phozon stock, then (with her abilities on the tree) her skill points.
		Pace = static_cast<float>(Parameters.Int(Parameter::CounterFrames));
		const std::array<float, 2> Base{Parameters.Float(Parameter::PanelX), Parameters.Float(Parameter::PanelY)};
		const struct
		{
			int32 Icon;
			std::size_t IconAt, TextAt;
			int32 Figure;
		} Kinds[] = {{StockIcon, Parameter::StockIconAt, Parameter::StockText, Player.Stock},
			{PointsIcon, Parameter::PointsIconAt, Parameter::PointsText, Player.SkillPoints}};
		const std::size_t RowCount = Screen.AbilitiesShown() ? 2 : 1;
		for (std::size_t Index = 0; Index < RowCount; ++Index)
		{
			FRow& Row = Rows.emplace_back();
			Row.Icon = std::make_unique<FSpriteWidget>(Common, Kinds[Index].Icon);
			Row.Icon->View = PageView;
			Row.Icon->Position = {Base[0] + Parameters.Float(Kinds[Index].IconAt),
				Base[1] + Parameters.Float(Kinds[Index].IconAt + 1)};
			Row.Icon->SetScale(Parameters.Float(Parameter::IconScale));
			Row.Words = std::make_unique<FTextWidget>(Artwork, EGameFont::C);
			Row.Words->View = PageView;
			Row.Words->Down = ETextAlignment::Centre;
			Row.Words->Position = {Base[0] + Parameters.Float(Kinds[Index].TextAt),
				Base[1] + Parameters.Float(Kinds[Index].TextAt + 1)};
			Row.Words->SetScale(Parameters.Float(Parameter::TextScale));
			Row.Shown = static_cast<float>(Kinds[Index].Figure);
			TellRow(Row, Index == 0 ? StockLine : PointsLine);
		}
		GaugeMost = Parameters.Float(Parameter::GaugeMost);
	}

	FSpriteWidget& FSkillPageView::MakeSprite(int32 Animation)
	{
		FSpriteWidget& Made = *Sprites.emplace_back(std::make_unique<FSpriteWidget>(Common, Nothing));
		Made.View = PageView;
		Change(Made, Animation);
		return Made;
	}

	void FSkillPageView::Change(FSpriteWidget& Sprite, int32 Animation) const
	{
		if (Sprite.Playing() == Animation)
		{
			return;
		}
		Sprite.Change(Animation);
		constexpr int32 CharacterTracks = 5;
		if (Sprite.TrackCount() == CharacterTracks)
		{
			Sprite.HideTracks();
			Sprite.PauseTracks();
			Sprite.ShowTrack(Character);
			Sprite.PauseTrack(Character, false);
		}
	}

	void FSkillPageView::TellRow(FRow& Row, std::size_t Line) const
	{
		const std::array<FLineFilling, 1> Figure{static_cast<int32>(Row.Shown + 0.5f)};
		Row.Words->SetText(FillLine(Artwork.Line(Line), Figure));
	}

	const std::string& FSkillPageView::Words(std::size_t Text) const { return Texts[Text]->Shown().Text(); }

	void FSkillPageView::Refresh(const FRefinedPlayer& Player)
	{
		const FSkillItem* Item = Screen.Chosen();
		if (Item == nullptr)
		{
			return;
		}
		const FSkillRecord* Record = 0 < Item->Level ? Skills::LevelRecord(Item->Skill, Item->Level) : Item->First;
		const FSkillRecord* Next = Skills::LevelRecord(Item->Skill, Item->Level + 1);
		if (Record == nullptr)
		{
			return;
		}
		const auto AbilityWords = [this](int32 Number)
		{
			return static_cast<std::size_t>(Number) < Artwork.AbilityLines.size()
				? std::string_view(Artwork.AbilityLines[static_cast<std::size_t>(Number)]) : std::string_view();
		};
		const auto Filled = [this](std::size_t Line, std::initializer_list<int32> Figures)
		{
			const std::vector<FLineFilling> Fillings(Figures.begin(), Figures.end());
			return FillLine(Artwork.Line(Line), Fillings);
		};
		bAbility = Record->Kind == 1;
		bPassive = Record->bPassive;

		// Its price (an ability's in her skill points), or what it has come to.
		FStyledWords& Price = *Texts[PriceText];
		switch (Item->Standing)
		{
		case ESkillStanding::Shut:
		case ESkillStanding::Learnable:
		{
			Change(*Detail[1], bAbility ? PointIcon : Nothing);
			Change(*Detail[2], bAbility ? PointMark : Nothing);
			const bool bAfforded = !bAbility
				|| static_cast<uint32>(Record->StockCost) <= static_cast<uint32>(Player.SkillPoints);
			const std::array<uint8, 3>& Colour = Item->Skill == 0 ? Grey : bAfforded ? White : Red;
			Price.Set(PriceStyle, bAbility ? Filled(PointPriceLine, {Record->StockCost}) : std::string(Artwork.Line(SeekLine)),
				Colour);
			Price.Shown().Scale[0] = FittedAcross(Price.Shown().Width(), 1.0f, PriceWidth);
			break;
		}
		case ESkillStanding::Raisable:
			Change(*Detail[1], PhozonIcon);
			Change(*Detail[2], PhozonMark);
			Detail[2]->Position = {};
			if (Next != nullptr)
			{
				Price.Set(PriceStyle, Filled(PhozonPriceLine, {Next->StockCost}),
					static_cast<uint32>(Next->StockCost) <= static_cast<uint32>(Player.Stock) ? White : Red);
			}
			break;
		case ESkillStanding::Highest:
			Change(*Detail[1], Nothing);
			Change(*Detail[2], Nothing);
			Price.Set(PriceStyle, Artwork.Line(bAbility ? MasteredLine : MaxedLine), White);
			break;
		}

		// Its level's gauge: the highest on the character's track, the level learned on its own, both held.
		if (bAbility)
		{
			Change(*Detail[4], AbilityGauge);
		}
		else
		{
			FSpriteWidget& Gauge = *Detail[4];
			Change(Gauge, LevelGauge);
			Gauge.HideTracks();
			for (const auto& [Track, Key] : {std::pair{Character, Record->MaxLevel}, std::pair{LevelTrack, Item->Level}})
			{
				Gauge.ShowTrack(Track);
				Gauge.SetTrackKey(Track, Key);
				Gauge.PauseTrack(Track);
			}
		}
		SkillName.SetText(AbilityWords(Record->Name));

		// What a use costs: of her POW gauge, else of her phozon points for an active skill.
		bPowCost = 0 < Record->PowCost;
		if (bPowCost)
		{
			const int32 Share = static_cast<int32>(static_cast<float>(Record->PowCost) / GaugeMost * 100.0f);
			Texts[PowText]->Set(PowStyle, Filled(PowLine, {Share}), White);
		}
		else if (!bPassive && !bAbility)
		{
			Texts[PpText]->Set(PpStyle, Filled(PpLine, {Record->PhozonCost}), White);
		}
		else
		{
			Texts[PowText]->Clear();
			Texts[PpText]->Clear();
		}

		// Its kind, and what it is.
		const bool bWeapon = std::ranges::find(WeaponSkills, Item->Skill) != WeaponSkills.end();
		const std::size_t KindLine = bAbility ? AbilityLine : bWeapon ? MasteryLine : bPassive ? PassiveLine : ActiveLine;
		Texts[KindText]->Set(KindStyle, Artwork.Line(KindLine), White);
		Texts[DescriptionText]->Set(DescriptionStyle, AbilityWords(Record->Description), White);

		// What its next level asks or brings.
		if (Next == nullptr)
		{
			return;
		}
		Detail[5]->Position = FootPlace;
		FStyledWords& BonusTitle = *Texts[BonusTitleText];
		FStyledWords& Bonus = *Texts[BonusText];
		FStyledWords& Note = *Texts[NoteText];
		if (bAbility)
		{
			BonusTitle.Clear();
			Bonus.Clear();
			Note.Clear();
		}
		else
		{
			switch (Item->Standing)
			{
			case ESkillStanding::Shut:
				BonusTitle.Clear();
				Note.Clear();
				Bonus.Set(FoundStyle, Artwork.Line(SecretLine), Grey);
				break;
			case ESkillStanding::Learnable:
				BonusTitle.Clear();
				Note.Clear();
				Bonus.Set(FoundStyle, AbilityWords(Next->FoundNote), White);
				break;
			case ESkillStanding::Raisable:
			{
				BonusTitle.Set(BonusTitleStyle, Artwork.Line(BonusTitleLine), White);
				const int32 Attack = Next->Bonuses[0], MostPp = Next->Bonuses[1];
				const bool bBonus = 0 < Attack || 0 < MostPp;
				if (0 < Attack && 0 < MostPp)
				{
					Bonus.Set(BonusStyle, Filled(BothBonusesLine, {Attack, MostPp}), White);
				}
				else if (0 < Attack)
				{
					Bonus.Set(BonusStyle, Filled(AttackLine, {Attack}), White);
				}
				else if (0 < MostPp)
				{
					Bonus.Set(BonusStyle, Filled(MostPpLine, {MostPp}), White);
				}
				else
				{
					Bonus.Clear();
				}
				const std::string_view Words = AbilityWords(Next->LevelNote);
				if (Words.starts_with('-'))
				{
					Note.Clear();
				}
				else
				{
					Note.Set(bBonus ? NoteAfterBonusStyle : NoteStyle, Words, White);
				}
				break;
			}
			case ESkillStanding::Highest:
				BonusTitle.Clear();
				Bonus.Clear();
				Note.Clear();
				break;
			}
		}
		Change(*Detail[5], FootAnimation);
	}

	void FSkillPageView::Step(const FRefinedPlayer& Player)
	{
		if (Refreshes != Screen.PageRefreshes())
		{
			Refreshes = Screen.PageRefreshes();
			Refresh(Player);
		}
		// The sliding part goes with the camera to the page and back.
		const float Progress = Screen.CameraProgress();
		Slide->Position[0] = SlideReach * (Screen.CameraPage() == 1 ? Progress : 1.0f - Progress);
		for (const std::unique_ptr<FSpriteWidget>& Sprite : Sprites)
		{
			Sprite->Step();
		}
		// Each count goes a share of the way to her figure, a little at least, and stops on it.
		const std::array<int32, 2> Figures{Player.Stock, Player.SkillPoints};
		for (std::size_t Index = 0; Index < Rows.size(); ++Index)
		{
			FRow& Row = Rows[Index];
			Row.Icon->Step();
			const float Figure = static_cast<float>(Figures[Index]);
			float Move = (Figure - Row.Shown) / Pace;
			if (std::fabs(Move) < std::numeric_limits<float>::epsilon())
			{
				Move = Row.Shown < Figure ? 0.05f : Figure < Row.Shown ? -0.05f : 0.0f;
			}
			Row.Shown += Move;
			if ((0.0f < Move && Figure < Row.Shown) || (Move < 0.0f && Row.Shown < Figure))
			{
				Row.Shown = Figure;
			}
			TellRow(Row, Index == 0 ? StockLine : PointsLine);
		}
	}

	void FSkillPageView::Draw(FDisplayList& List)
	{
		const auto DrawAt = [&List](FWidget& Widget, int32 Alpha)
		{
			Widget.Colour.Now[3] = static_cast<uint8>(Alpha);
			Widget.Draw(List);
		};
		const int32 SkillAlpha = Screen.SkillPanelAlpha();
		DrawAt(*Back, 0xFF);
		DrawAt(*SkillSide, SkillAlpha);
		DrawAt(*AbilitySide, 0xFF - SkillAlpha);
		const FScreenSprite& Frame = Screen.PageFrame();
		if (Frame.Posable())
		{
			// The shade behind it goes on to a wider screen's edge.
			FSpriteLook Look;
			Look.bRunsOn = true;
			QueueSpriteDraws(List, Frame.Picture(), Look, Common.Picture);
		}
		DrawAt(*Slide, 0xFF);
		const int32 Near = Screen.NearAlpha();
		// The PP cost's icon only for an active skill without a POW cost.
		const bool bPpIcon = !bPowCost && !bAbility && !bPassive;
		for (std::size_t Index = 0; Index < Detail.size(); ++Index)
		{
			if (Near != 0 && (Index != 3 || bPpIcon))
			{
				DrawAt(*Detail[Index], Near);
			}
		}
		if (Screen.PageWordsShown())
		{
			DrawAt(SkillName, Near);
			for (std::size_t Index = KindText; Index < TextCount; ++Index)
			{
				if (Index == PowText && !bPowCost)
				{
					continue;
				}
				FTextWidget& Text = Texts[Index]->Shown();
				Text.Scale[0] = FittedAcross(Text.Width(), Text.Scale[0], TextWidth);
				DrawAt(Text, Near);
			}
		}
		DrawAt(Texts[PriceText]->Shown(), Near);
		if (!bPowCost)
		{
			DrawAt(Texts[PpText]->Shown(), Near);
		}
		for (FRow& Row : Rows)
		{
			Row.Icon->Draw(List);
		}
		for (FRow& Row : Rows)
		{
			Row.Words->Draw(List);
		}
	}
}
