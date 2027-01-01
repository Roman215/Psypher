#include "Presentation/GwendolynsDress.h"

#include "Formats/BlockPixels.h"
#include "Simulation/Sprites/Sprite.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <tuple>
#include <vector>

namespace Psypher::Presentation
{
	namespace
	{
		using namespace Simulation;

		FSpritePoint operator+(FSpritePoint A, FSpritePoint B) { return {A.X + B.X, A.Y + B.Y}; }
		FSpritePoint operator-(FSpritePoint A, FSpritePoint B) { return {A.X - B.X, A.Y - B.Y}; }
		FSpritePoint operator*(FSpritePoint A, float By) { return {A.X * By, A.Y * By}; }
		float Dot(FSpritePoint A, FSpritePoint B) { return A.X * B.X + A.Y * B.Y; }
		float Length(FSpritePoint A) { return std::hypot(A.X, A.Y); }
		FSpritePoint Unit(FSpritePoint A) { return A * (1.0f / std::max(Length(A), 0.001f)); }
		FSpritePoint Turned(FSpritePoint A, float By)
		{
			const float Cosine = std::cos(By), Sine = std::sin(By);
			return {A.X * Cosine - A.Y * Sine, A.X * Sine + A.Y * Cosine};
		}

		enum class EPiece : uint8 { Kept, Gone, Head, HeadBehind, Eyes, UpperArm, Forearm, Hand, Shield, Spear, Wing, Bodice, Ornament, Skirt, Thigh, Shin, Foot };

		/** A piece of her armour's drawings by its number: the dress's in its place, and where that one's middle lies from its own, in the
		 * pictures' pixels. */
		struct FPiece
		{
			uint32 Id;
			EPiece Kind;
			uint32 Worn = 0;
			FSpritePoint From{};
		};
		constexpr FSpritePoint OnBodice{2, 9}, OnHair{-6, -4};
		constexpr uint32 Crest = 1, SmallOrnament = 11, ArmFromElbow = 51;
		constexpr FPiece Pieces[] = {
			{4, EPiece::Head, 4, {0, 7}}, {9, EPiece::Head, 34, {1, 5}}, {14, EPiece::Head, 14, {1, 8}}, {24, EPiece::Head, 24, {-5, 5}},
			{20, EPiece::Head, 14, {5, 6}}, {2006, EPiece::Head, 14, {1, 8}}, {2010, EPiece::Head, 34, {1, 5}}, {2011, EPiece::Head, 34, {1, 5}},
			{2040, EPiece::Head, 24, {0, 3}}, {2041, EPiece::Head, 24, {0, 3}}, {2000, EPiece::Head, 34, {1, 8}}, {28, EPiece::HeadBehind},
			{5, EPiece::Eyes, 7}, {6, EPiece::Eyes, 8}, {17, EPiece::Eyes, 19}, {15, EPiece::Eyes, 19}, {16, EPiece::Eyes, 9}, {7, EPiece::Eyes, 7},
			{55, EPiece::UpperArm, 54}, {53, EPiece::UpperArm, 52}, {56, EPiece::UpperArm, 55}, {54, EPiece::UpperArm, 53},
			{52, EPiece::UpperArm, 51}, {ArmFromElbow, EPiece::UpperArm, 54},
			{58, EPiece::Forearm, 57}, {57, EPiece::Forearm, 57}, {59, EPiece::Forearm, 56},
			{60, EPiece::Hand}, {61, EPiece::Hand}, {62, EPiece::Hand}, {63, EPiece::Hand}, {64, EPiece::Hand}, {65, EPiece::Hand},
			{66, EPiece::Hand}, {68, EPiece::Hand}, {69, EPiece::Hand}, {151, EPiece::Hand}, {155, EPiece::Hand}, {156, EPiece::Hand}, {157, EPiece::Hand},
			{121, EPiece::Shield}, {122, EPiece::Shield}, {123, EPiece::Shield},
			{130, EPiece::Spear}, {131, EPiece::Spear}, {132, EPiece::Spear}, {133, EPiece::Spear}, {134, EPiece::Spear}, {135, EPiece::Spear},
			{137, EPiece::Spear}, {138, EPiece::Spear}, {140, EPiece::Spear}, {141, EPiece::Spear},
			{1010, EPiece::Wing}, {1011, EPiece::Wing}, {1012, EPiece::Wing}, {1013, EPiece::Wing}, {1014, EPiece::Wing}, {1015, EPiece::Wing},
			{1016, EPiece::Wing}, {1017, EPiece::Wing}, {1018, EPiece::Wing}, {1030, EPiece::Wing}, {1031, EPiece::Wing}, {1032, EPiece::Wing},
			{1033, EPiece::Wing},
			{40, EPiece::Bodice, 42, OnBodice}, {41, EPiece::Bodice, 41, OnBodice}, {42, EPiece::Bodice, 41, OnBodice},
			{43, EPiece::Bodice, 42, OnBodice}, {44, EPiece::Bodice, 42, OnBodice}, {45, EPiece::Bodice, 42, OnBodice},
			{46, EPiece::Bodice, 42, OnBodice}, {47, EPiece::Bodice, 41, OnBodice}, {48, EPiece::Bodice, 42, OnBodice},
			{49, EPiece::Bodice, 42, OnBodice},
			{0, EPiece::Ornament, 5, OnHair}, {10, EPiece::Ornament, 35, OnHair}, {SmallOrnament, EPiece::Ornament, 15, OnHair},
			{26, EPiece::Ornament, 25, OnHair}, {23, EPiece::Ornament, 15, OnHair}, {22, EPiece::Ornament, 25, OnHair},
			{70, EPiece::Skirt}, {71, EPiece::Skirt}, {72, EPiece::Skirt}, {73, EPiece::Skirt}, {74, EPiece::Skirt}, {75, EPiece::Skirt},
			{76, EPiece::Skirt}, {77, EPiece::Skirt}, {78, EPiece::Skirt}, {79, EPiece::Skirt},
			{90, EPiece::Thigh}, {91, EPiece::Thigh}, {92, EPiece::Thigh}, {93, EPiece::Thigh}, {94, EPiece::Thigh}, {95, EPiece::Thigh},
			{96, EPiece::Thigh}, {97, EPiece::Thigh}, {1020, EPiece::Thigh}, {1021, EPiece::Thigh},
			{100, EPiece::Shin}, {101, EPiece::Shin}, {102, EPiece::Shin}, {103, EPiece::Shin}, {104, EPiece::Shin}, {105, EPiece::Shin},
			{106, EPiece::Shin}, {1022, EPiece::Shin},
			{110, EPiece::Foot}, {111, EPiece::Foot}, {112, EPiece::Foot}, {113, EPiece::Foot}, {114, EPiece::Foot}, {115, EPiece::Foot},
			{Crest, EPiece::Gone}, {27, EPiece::Gone}, {80, EPiece::Gone}, {81, EPiece::Gone}, {82, EPiece::Gone}, {83, EPiece::Gone},
			{84, EPiece::Gone}, {85, EPiece::Gone}, {86, EPiece::Gone}, {1000, EPiece::Gone}, {1001, EPiece::Gone}, {1002, EPiece::Gone},
			{1003, EPiece::Gone}, {1004, EPiece::Gone}, {1005, EPiece::Gone}, {1006, EPiece::Gone}, {1023, EPiece::Gone}, {1024, EPiece::Gone},
			{1025, EPiece::Gone}, {1026, EPiece::Gone}, {1027, EPiece::Gone}};
		constexpr FPiece Kept{0, EPiece::Kept};
		/** The pieces of her wings that they have half open; the others are of open ones. */
		constexpr uint32 HalfOpen[] = {1010, 1013, 1014};

		/** The hair a head of the dress's has: down her back, on the side turned away, and the strand before her ear. */
		struct FHair
		{
			uint32 Head, Back, Far, Strand;
		};
		constexpr FHair Hairs[] = {{4, 1, 0, 6}, {34, 31, 30, 36}, {14, 11, 20, 16}, {24, 21, 20, 26}};
		constexpr FSpritePoint BackHangs{-26, -24}, FarHangs{-18, 12}, StrandHangs{4, -36};

		/** Where a forearm's cuff begins and ends, from its picture's middle. */
		struct FCuff
		{
			uint32 Id;
			FSpritePoint Elbow, Wrist;
		};
		constexpr FCuff Cuffs[] = {{58, {-3, -23}, {9, 31}}, {57, {0, -22}, {2, 28}}, {59, {0, -5}, {1, 27}}};

		/** The hands her armour's drawings may leave without an arm, which the feathers at her hip hide: a shield held from within, or an
		 * open hand; and where its wrist is, from its picture's middle. */
		struct FReach
		{
			uint32 Id;
			FSpritePoint Wrist;
		};
		constexpr FReach LoneHands[] = {{121, {-11, -9}}, {122, {-7, -8}}, {123, {3, -1}}, {69, {-12, 0}}};
		/** The arm she has there: its pieces, how long they are, and where it begins, from the bodice's middle. */
		constexpr uint32 FarArm = 54, FarSleeve = 57;
		constexpr float UpperLong = 28.0f, ForeLong = 24.0f;
		constexpr FReach FarShoulders[] = {{40, {-2, -20}}, {41, {-1, -24}}, {42, {8, -26}}, {43, {2, -25}}, {44, {-5, -23}}, {45, {-8, -22}},
			{46, {-13, -24}}, {47, {17, -21}}, {48, {-1, -22}}, {49, {-13, -21}}};

		/** The gown's pieces: where each one's middle hangs from her waist as she stands. */
		struct FHung
		{
			uint32 Id;
			FSpritePoint From;
		};
		constexpr FHung Gown[] = {{1012, {-13, 79}}, {1022, {17, 25}}, {1032, {-25, 51}}};

		/** Her head from behind: her armour's below the crown, and the dress's hair over the rest of it, corner by corner. */
		constexpr FSpritePoint Neck{26, 60};
		constexpr FSpritePoint Hood[] = {{0, 0}, {2, 65}, {25, 50}, {82, 28}}, HoodLies[] = {{-4, 6}, {-4, 86}, {54, 72}, {90, 58}};
		constexpr float HeadMargin = 6;
		constexpr uint32 BehindFar = 10, BehindBack = 31, HoodOf = 4;
		constexpr FSpritePoint BehindFarHangs{-38, -12}, BehindBackHangs{-24, -22};
		constexpr float BehindBackWide = 1.35f;

		/** How large the pictures are drawn, and how wide the arms' are. */
		constexpr float Drawn = 0.5f, ArmWide = 0.5f, SleeveWide = 0.62f;
		/** How far a sleeve goes on past the elbow, and under the hand. */
		constexpr float PastElbow = 4.5f, UnderHand = 5.0f;
		/** Her hair hangs, and turns by so much of what her head does. */
		constexpr float HairTurns = 0.45f;

		constexpr std::size_t Corners = 4;

		struct FCut
		{
			FSpritePoint Least, Size;
			FSpritePoint Middle() const { return Least + Size * 0.5f; }
		};

		FCut CutOf(const FSpritePointFan& Fan)
		{
			const auto [Left, Right] = std::ranges::minmax(Fan, {}, &FSpritePoint::X);
			const auto [Top, Bottom] = std::ranges::minmax(Fan, {}, &FSpritePoint::Y);
			return {{Left.X, Top.Y}, {Right.X - Left.X, Bottom.Y - Top.Y}};
		}

		/** How a piece lies: where a pixel of its picture goes, from the picture's middle. */
		struct FLie
		{
			FSpritePoint Across, Down, Middle;
			FSpritePoint At(FSpritePoint Pixel) const { return Middle + Across * Pixel.X + Down * Pixel.Y; }
			float Area() const { return Across.X * Down.Y - Across.Y * Down.X; }
			/** The side it is turned to, and how far it is turned from upright. */
			float Side() const { return Area() < 0.0f ? -1.0f : 1.0f; }
			float Turn() const { return std::atan2(Across.Y * Side(), Across.X * Side()); }
		};

		FLie LieOf(const FSpritePointFan& Pixels, const FSpritePointFan& Points)
		{
			constexpr std::size_t Told = Corners + 1;
			const FSpritePoint Middle = CutOf(Pixels).Middle();
			FLie Lie;
			FSpritePoint Weight;
			for (std::size_t Index = 0; Index < Told; ++Index)
			{
				const FSpritePoint From = Pixels[Index] - Middle;
				Lie.Middle = Lie.Middle + Points[Index] * (1.0f / static_cast<float>(Told));
				Lie.Across = Lie.Across + Points[Index] * From.X;
				Lie.Down = Lie.Down + Points[Index] * From.Y;
				Weight = Weight + FSpritePoint{From.X * From.X, From.Y * From.Y};
			}
			Lie.Across = Lie.Across * (1.0f / std::max(Weight.X, 0.001f));
			Lie.Down = Lie.Down * (1.0f / std::max(Weight.Y, 0.001f));
			return Lie;
		}

		FSpritePoint CentreOf(const FSpritePointFan& Fan)
		{
			FSpritePoint Sum;
			for (std::size_t Index = 0; Index <= Corners; ++Index) { Sum = Sum + Fan[Index]; }
			return Sum * (1.0f / static_cast<float>(Corners + 1));
		}

		/** The frames an animation shows at once, each where its track has it. */
		struct FShown
		{
			std::size_t Frame = 0;
			FMatrix44 Place = FMatrix44::Identity();
			bool bWhole = false;
		};
		struct FPose
		{
			std::vector<FShown> Shown;
			std::size_t Own = 0;
			int32 Tells = 0;
		};

		/** A part as a pose has it. */
		struct FPlaced
		{
			const FSpritePart* Part = nullptr;
			const FPiece* Piece = &Kept;
			std::size_t Track = 0;
			bool bSeen = false;
			FSpritePointFan Points{};
			FLie Lie;
		};

		class FPixels
		{
		public:
			explicit FPixels(const FTexture& Texture) : Width(static_cast<int32>(Texture.Width)), Height(static_cast<int32>(Texture.Height)), Bytes(PlainPixels(Texture)) {}

			/** Red, green, blue and alpha at a place, of 255. */
			std::array<float, 4> At(FSpritePoint Place) const
			{
				const float X = Place.X - 0.5f, Y = Place.Y - 0.5f, Left = std::floor(X), Top = std::floor(Y);
				std::array<float, 4> Sum{};
				for (const auto& [Column, Row, Share] : {std::tuple{0, 0, (Left + 1 - X) * (Top + 1 - Y)}, std::tuple{1, 0, (X - Left) * (Top + 1 - Y)},
					std::tuple{0, 1, (Left + 1 - X) * (Y - Top)}, std::tuple{1, 1, (X - Left) * (Y - Top)}})
				{
					const int32 AtX = std::clamp(static_cast<int32>(Left) + Column, 0, Width - 1), AtY = std::clamp(static_cast<int32>(Top) + Row, 0, Height - 1);
					for (std::size_t Channel = 0; Channel < Sum.size(); ++Channel)
					{
						Sum[Channel] += Share * static_cast<float>(Bytes[(static_cast<std::size_t>(AtY) * static_cast<std::size_t>(Width) + static_cast<std::size_t>(AtX)) * 4 + Channel]);
					}
				}
				return Sum;
			}

		private:
			int32 Width, Height;
			std::vector<uint8> Bytes;
		};

		/** Where a place of the head seen from behind is in the picture of the dress's hair (none: beside it). */
		std::optional<FSpritePoint> InHood(FSpritePoint Place)
		{
			const auto Middle = [](const FSpritePoint (&Of)[Corners]) { return (Of[0] + Of[1] + Of[2] + Of[3]) * 0.25f; };
			for (std::size_t Corner = 0; Corner < Corners; ++Corner)
			{
				const std::size_t Next = (Corner + 1) % Corners;
				const FSpritePoint First = HoodLies[Corner] - Middle(HoodLies), Second = HoodLies[Next] - Middle(HoodLies), To = Place - Middle(HoodLies);
				const float Area = First.X * Second.Y - First.Y * Second.X;
				const float OfFirst = (To.X * Second.Y - To.Y * Second.X) / Area, OfSecond = (First.X * To.Y - First.Y * To.X) / Area;
				if (0.0f <= OfFirst && 0.0f <= OfSecond && OfFirst + OfSecond <= 1.0f)
				{
					return Middle(Hood) + (Hood[Corner] - Middle(Hood)) * OfFirst + (Hood[Next] - Middle(Hood)) * OfSecond;
				}
			}
			return std::nullopt;
		}

		FTexture MakeHeadBehind(const FTexture& Hers, const FCut& Head, const FTexture& Dresses, const FCut& Hair)
		{
			const FPixels Below(Hers), Over(Dresses);
			FTexture Made{.Name = "Gwendolyn's head from behind", .Format = ETextureFormat::Rgba8,
				.Width = static_cast<uint32>(Head.Size.X + 2 * HeadMargin), .Height = static_cast<uint32>(Head.Size.Y + 2 * HeadMargin)};
			std::vector<uint8>& Bytes = Made.Levels.emplace_back();
			Bytes.reserve(static_cast<std::size_t>(Made.Width) * Made.Height * 4);
			for (uint32 Row = 0; Row < Made.Height; ++Row)
			{
				for (uint32 Column = 0; Column < Made.Width; ++Column)
				{
					const FSpritePoint Place{static_cast<float>(Column) + 0.5f - HeadMargin, static_cast<float>(Row) + 0.5f - HeadMargin};
					const FSpritePoint Near{std::clamp(Place.X, Neck.X, Head.Size.X), std::clamp(Place.Y, Neck.Y, Head.Size.Y)};
					std::array<float, 4> Under = Below.At(Head.Least + Near), Cover{};
					if (Near.X != Place.X || Near.Y != Place.Y) { Under[3] = 0.0f; }
					if (const auto From = InHood(Place)) { Cover = Over.At(Hair.Least + *From); }
					const float Covers = Cover[3] / 255.0f, Shows = Under[3] / 255.0f * (1.0f - Covers), Whole = Covers + Shows;
					for (std::size_t Channel = 0; Channel < 3; ++Channel)
					{
						const float Mixed = 0.0f < Whole ? (Cover[Channel] * Covers + Under[Channel] * Shows) / Whole : Under[Channel];
						Bytes.push_back(static_cast<uint8>(std::lround(Mixed)));
					}
					Bytes.push_back(static_cast<uint8>(std::lround(Whole * 255.0f)));
				}
			}
			return Made;
		}

		class FDresser
		{
		public:
			FDresser(const FSpriteAnimationSet& InArmour, const FSpriteAnimationSet& Dress, FDressedSprites& InInto)
				: Armour(InArmour), Into(InInto), Sprites(InInto.Sprites), FirstCut(InArmour.TextureFans.size())
			{
				for (const FPiece& Piece : Pieces) { Known.emplace(Piece.Id, &Piece); }
				for (const FSpritePart& Part : Dress.Parts)
				{
					if ((Part.Flags & SpritePartFlags::Untextured) == 0) { Worn.emplace(Part.Id, Part.TextureCoordinates); }
				}
				for (const FSpritePart& Part : Armour.Parts)
				{
					if (PieceOf(Part).Kind == EPiece::HeadBehind) { Behind = &Part; }
				}
				Sprites = Armour;
				Sprites.TextureFans.insert(Sprites.TextureFans.end(), Dress.TextureFans.begin(), Dress.TextureFans.end());
			}

			/** All that is wanted of the two is there. */
			bool Knows() const
			{
				const auto Has = [this](uint32 Id) { return Worn.contains(Id); };
				return Behind != nullptr && std::ranges::all_of(Pieces, [&Has](const FPiece& Piece) { return Piece.Worn == 0 || Has(Piece.Worn); })
					&& std::ranges::all_of(Hairs, [&Has](const FHair& Hair) { return Has(Hair.Back) && Has(Hair.Far) && Has(Hair.Strand); })
					&& std::ranges::all_of(Gown, [&Has](const FHung& Hung) { return Has(Hung.Id); }) && Has(BehindFar) && Has(BehindBack);
			}

			const FSpritePart& HeadBehind() const { return *Behind; }
			FCut CutOfWorn(uint32 Id) const { return CutOf(Sprites.TextureFans[CutAt(Id)]); }

			/** False: her drawings come out at more than a set holds. */
			bool Run()
			{
				MadeCut = Sprites.TextureFans.size();
				const FCut Head = CutOf(Armour.TextureFans[Behind->TextureCoordinates]);
				const FSpritePoint Size = Head.Size + FSpritePoint{2 * HeadMargin, 2 * HeadMargin};
				Sprites.TextureFans.push_back({{Size * 0.5f, {0, 0}, {0, Size.Y}, Size, {Size.X, 0}, {0, 0}}});
				FindPoses();
				FindMoves();
				Sprites.Parts.clear();
				Sprites.Parts.reserve(Armour.Parts.size() * 2);
				for (std::size_t Frame = 0; Frame < Armour.Frames.size(); ++Frame) { Dress(Frame); }
				constexpr std::size_t Most = std::numeric_limits<uint16>::max();
				return Sprites.PositionFans.size() <= Most && Sprites.ColourFans.size() <= Most && Sprites.TextureFans.size() <= Most;
			}

		private:
			const FPiece& PieceOf(const FSpritePart& Part) const
			{
				const auto Found = (Part.Flags & SpritePartFlags::Untextured) == 0 ? Known.find(Part.Id) : Known.end();
				return Found != Known.end() ? *Found->second : Kept;
			}

			std::size_t CutAt(uint32 Id) const { return FirstCut + Worn.at(Id); }

			std::span<const FSpritePart> PartsOf(std::size_t Frame) const
			{
				return std::span(Armour.Parts).subspan(Armour.Frames[Frame].FirstPart, Armour.Frames[Frame].Parts);
			}

			/** What of her body a frame shows: a bit a kind. */
			uint32 Shows(std::size_t Frame) const
			{
				uint32 Kinds = 0;
				for (const FSpritePart& Part : PartsOf(Frame))
				{
					const EPiece Kind = PieceOf(Part).Kind;
					if ((Part.Flags & SpritePartFlags::Hidden) == 0 && Kind != EPiece::Kept && Kind != EPiece::Spear && Kind != EPiece::Gone)
					{
						Kinds |= 1u << static_cast<uint32>(Kind);
					}
				}
				return Kinds;
			}

			/** A frame that has all of her: another beside it is another picture of her. */
			static bool IsWhole(uint32 Kinds)
			{
				constexpr auto Bit = [](EPiece Kind) { return 1u << static_cast<uint32>(Kind); };
				return (Kinds & Bit(EPiece::Bodice)) != 0 && (Kinds & (Bit(EPiece::Skirt) | Bit(EPiece::Thigh) | Bit(EPiece::Shin) | Bit(EPiece::Foot))) != 0;
			}

			/** Her body may be drawn in several frames at once: each is dressed as it stands among the others where most of her is seen, and
			 * as it is turned there for the longest. */
			void FindPoses()
			{
				constexpr int32 LongestTold = 2000;
				constexpr float ATurn = 0.3926991f;
				struct FSeen
				{
					int32 Steps = 0;
					FPose Pose;
				};
				std::vector<std::map<int32, FSeen>> Seen(Armour.Frames.size());
				std::vector<uint32> Kinds(Armour.Frames.size());
				std::vector<uint8> HasOpen(Armour.Frames.size());
				Poses.resize(Armour.Frames.size());
				Opening.resize(Armour.Frames.size());
				for (std::size_t Frame = 0; Frame < Poses.size(); ++Frame)
				{
					Kinds[Frame] = Shows(Frame);
					Poses[Frame].Shown = {{Frame, FMatrix44::Identity()}};
					HasOpen[Frame] = std::ranges::any_of(PartsOf(Frame), [this](const FSpritePart& Part)
					{
						return (Part.Flags & SpritePartFlags::Hidden) == 0 && PieceOf(Part).Kind == EPiece::Wing && std::ranges::find(HalfOpen, Part.Id) == std::end(HalfOpen);
					});
				}
				FSprite Sprite;
				Sprite.Set = &Armour;
				Sprite.Flags = SpriteFlags::Playing | SpriteFlags::KeepBoxes | SpriteFlags::NoBounds;
				for (std::size_t Animation = 0; Animation < Armour.Animations.size(); ++Animation)
				{
					if (!Sprite.SetAnimation(static_cast<int32>(Animation), 0.0f, nullptr)) { continue; }
					int32 Steps = 0;
					for (const FSpriteTrack& Track : Sprite.Tracks)
					{
						const FSpriteSequence& Sequence = Armour.Sequences[Track.Sequence];
						int32 Length = 0;
						for (std::size_t Key = 0; Key < Sequence.Keys; ++Key) { Length += Armour.Keys[Sequence.FirstKey + Key].Duration; }
						Steps = std::max(Steps, Length);
					}
					std::vector<uint8> Used(Armour.Frames.size());
					bool bOpens = false;
					for (int32 Step = std::min(Steps, LongestTold); 0 <= Step; --Step)
					{
						Sprite.Pose();
						std::vector<FShown> Now;
						for (const FSpriteTrack& Track : Sprite.Tracks)
						{
							if ((Track.Flags & SpriteTrackFlags::Stopped) != 0 || Track.Frames[1] == nullptr || (Track.KeyFlags & SpriteKeyFlags::NoDisplayItem) != 0)
							{
								continue;
							}
							Now.push_back({static_cast<std::size_t>(Track.Frames[1] - Armour.Frames.data()), Track.World});
							Now.back().bWhole = IsWhole(Kinds[Now.back().Frame]);
							Used[Now.back().Frame] = 1;
							bOpens |= HasOpen[Now.back().Frame] != 0;
						}
						for (std::size_t Own = 0; Own < Now.size(); ++Own)
						{
							FPose Pose;
							uint32 All = 0;
							for (std::size_t Other = 0; Other < Now.size(); ++Other)
							{
								if (Other == Own) { Pose.Own = Pose.Shown.size(); }
								else if (Now[Own].bWhole && Now[Other].bWhole) { continue; }
								Pose.Shown.push_back(Now[Other]);
								All |= Kinds[Now[Other].Frame];
							}
							Pose.Tells = std::popcount(All);
							const auto& [Frame, Place, bWhole] = Now[Own];
							if (Kinds[Frame] == 0 || Pose.Tells < Poses[Frame].Tells || std::abs(AreaOf(Place)) < 0.0001f) { continue; }
							if (Poses[Frame].Tells < Pose.Tells)
							{
								Poses[Frame].Tells = Pose.Tells;
								Seen[Frame].clear();
							}
							const float Side = AreaOf(Place) < 0.0f ? -1.0f : 1.0f;
							FSeen& Turned = Seen[Frame][static_cast<int32>(std::lround(std::atan2(Place.Rows[0][1] * Side, Place.Rows[0][0] * Side) / ATurn))];
							if (Turned.Steps++ == 0) { Turned.Pose = std::move(Pose); }
						}
						Sprite.Step(nullptr);
					}
					if (bOpens) { std::ranges::transform(Opening, Used, Opening.begin(), std::bit_or<uint8>()); }
				}
				for (std::size_t Frame = 0; Frame < Poses.size(); ++Frame)
				{
					if (Seen[Frame].empty()) { continue; }
					Poses[Frame] = std::ranges::max_element(Seen[Frame], {}, [](const auto& Turned) { return Turned.second.Steps; })->second.Pose;
				}
			}

			static float AreaOf(const FMatrix44& Place) { return Place.Rows[0][0] * Place.Rows[1][1] - Place.Rows[0][1] * Place.Rows[1][0]; }

			/** A pose's parts, each where it is seen. */
			std::vector<FPlaced> Place(const FPose& Pose, float Large) const
			{
				std::vector<FPlaced> All;
				for (std::size_t Track = 0; Track < Pose.Shown.size(); ++Track)
				{
					for (const FSpritePart& Part : PartsOf(Pose.Shown[Track].Frame))
					{
						FPlaced& Placed = All.emplace_back();
						Placed.Part = &Part;
						Placed.Piece = &PieceOf(Part);
						Placed.Track = Track;
						Placed.bSeen = (Part.Flags & SpritePartFlags::Hidden) == 0;
						std::ranges::transform(Armour.PositionFans[Part.Positions], Placed.Points.begin(), [&](FSpritePoint Point)
						{
							const auto [X, Y] = TransformPoint(Pose.Shown[Track].Place, Point.X, Point.Y);
							return FSpritePoint{X, Y} * (1.0f / Large);
						});
						Placed.Lie = LieOf(Armour.TextureFans[Part.TextureCoordinates], Placed.Points);
					}
				}
				return All;
			}

			/** The hand a forearm ends in where that is drawn before it (none: it is drawn after it, or is not seen). */
			std::optional<std::size_t> HandUnder(const std::vector<FPlaced>& All, std::size_t Fore) const
			{
				constexpr float AtWrist = 16.0f;
				const FSpritePoint Wrist = EndsOf(All[Fore])[1];
				std::optional<std::size_t> Hand;
				float Nearest = AtWrist;
				for (std::size_t Index = 0; Index < All.size(); ++Index)
				{
					const float Far = Length(CentreOf(All[Index].Points) - Wrist);
					if (All[Index].bSeen && All[Index].Piece->Kind == EPiece::Hand && Far <= Nearest)
					{
						Hand = Index;
						Nearest = Far;
					}
				}
				return Hand && *Hand < Fore ? Hand : std::nullopt;
			}

			/** A forearm goes before the hand it was drawn over where nothing else lies between them: a sleeve hides what a cuff did not.
			 * It does so in every frame that blends into one where it does. */
			void FindMoves()
			{
				Kin.resize(Armour.Frames.size());
				for (std::size_t Frame = 0; Frame < Kin.size(); ++Frame) { Kin[Frame] = Frame; }
				const auto Alike = [this](std::size_t One, std::size_t Other)
				{
					const auto IsSame = [](const FSpritePart& A, const FSpritePart& B) { return A.TextureCoordinates == B.TextureCoordinates; };
					return std::ranges::equal(PartsOf(One), PartsOf(Other), IsSame);
				};
				for (const FSpriteSequence& Sequence : Armour.Sequences)
				{
					const std::span<const FSpriteKey> Keys = std::span(Armour.Keys).subspan(Sequence.FirstKey, Sequence.Keys);
					for (std::size_t Key = 0; Key < Keys.size(); ++Key)
					{
						if (Keys[Key].FrameInterpolation == 0) { continue; }
						// The one before it, the next one and the one after that.
						for (std::size_t Other = Key == 0 ? 0 : Key - 1; Other < std::min(Key + 3, Keys.size()); ++Other)
						{
							const std::size_t One = Keys[Key].Frame, Next = Keys[Other].Frame;
							if (One < Kin.size() && Next < Kin.size() && Alike(One, Next)) { Kin[KinOf(One)] = KinOf(Next); }
						}
					}
				}
				Moves.resize(Kin.size());
				for (std::size_t Frame = 0; Frame < Kin.size(); ++Frame)
				{
					const FPose& Pose = Poses[Frame];
					const std::vector<FPlaced> All = Place(Pose, std::sqrt(std::abs(AreaOf(Pose.Shown[Pose.Own].Place))));
					const std::size_t First = FirstOwn(All, Pose);
					for (std::size_t Fore = First; Fore < First + Armour.Frames[Frame].Parts; ++Fore)
					{
						if (!All[Fore].bSeen || All[Fore].Piece->Kind != EPiece::Forearm) { continue; }
						const auto Hand = HandUnder(All, Fore);
						if (Hand && First <= *Hand && std::all_of(All.begin() + static_cast<std::ptrdiff_t>(*Hand), All.begin() + static_cast<std::ptrdiff_t>(Fore), [](const FPlaced& Between)
						{
							const EPiece Kind = Between.Piece->Kind;
							return !Between.bSeen || Kind == EPiece::UpperArm || Kind == EPiece::Forearm || Kind == EPiece::Hand || Kind == EPiece::Spear;
						}))
						{
							Moves[KinOf(Frame)][Fore - First] = *Hand - First;
						}
					}
				}
			}

			static std::size_t FirstOwn(const std::vector<FPlaced>& All, const FPose& Pose)
			{
				return static_cast<std::size_t>(std::ranges::find(All, Pose.Own, &FPlaced::Track) - All.begin());
			}

			std::size_t KinOf(std::size_t Frame) const
			{
				while (Kin[Frame] != Frame) { Frame = Kin[Frame]; }
				return Frame;
			}

			/** Where an arm's piece begins and ends: the shoulder and the elbow, or the elbow and the wrist. */
			std::array<FSpritePoint, 2> EndsOf(const FPlaced& Placed) const
			{
				if (const auto Cuff = std::ranges::find(Cuffs, Placed.Piece->Id, &FCuff::Id); Cuff != std::end(Cuffs))
				{
					return {Placed.Lie.At(Cuff->Elbow), Placed.Lie.At(Cuff->Wrist)};
				}
				const float Half = CutOf(Armour.TextureFans[Placed.Part->TextureCoordinates]).Size.Y * 0.5f;
				const FSpritePoint Upper = Placed.Lie.At({0, -Half}), Lower = Placed.Lie.At({0, Half});
				return Placed.Piece->Id == ArmFromElbow ? std::array{Lower, Upper} : std::array{Upper, Lower};
			}

			/** A piece is of the picture of her that a pose is of. */
			static bool IsOfHer(const FPlaced& Placed, const FPose& Pose)
			{
				return Placed.bSeen && (Placed.Track == Pose.Own || !Pose.Shown[Placed.Track].bWhole);
			}

			/** The hands with no arm of their own among those that may be so. */
			std::vector<std::size_t> Armless(const std::vector<FPlaced>& All) const
			{
				constexpr float AtHand = 40.0f, Same = 8.0f;
				std::vector<std::tuple<float, std::size_t, std::size_t>> Pairs;
				std::vector<std::size_t> Out;
				const auto IsHand = [&All](std::size_t Index) { return All[Index].bSeen && (All[Index].Piece->Kind == EPiece::Hand || All[Index].Piece->Kind == EPiece::Shield); };
				for (std::size_t Fore = 0; Fore < All.size(); ++Fore)
				{
					if (!All[Fore].bSeen || All[Fore].Piece->Kind != EPiece::Forearm) { continue; }
					for (std::size_t Hand = 0; Hand < All.size(); ++Hand)
					{
						if (const float Far = Length(CentreOf(All[Hand].Points) - EndsOf(All[Fore])[1]); IsHand(Hand) && Far < AtHand) { Pairs.emplace_back(Far, Fore, Hand); }
					}
				}
				std::ranges::sort(Pairs);
				std::vector<uint8> Taken(All.size());
				for (const auto& [Far, Fore, Hand] : Pairs)
				{
					if (Taken[Fore] == 0 && Taken[Hand] == 0) { Taken[Fore] = Taken[Hand] = 1; }
				}
				for (std::size_t Hand = 0; Hand < All.size(); ++Hand)
				{
					if (!IsHand(Hand) || Taken[Hand] != 0 || std::ranges::find(LoneHands, All[Hand].Piece->Id, &FReach::Id) == std::end(LoneHands)) { continue; }
					bool bAnother = false;
					for (std::size_t Other = 0; Other < All.size(); ++Other)
					{
						bAnother |= Other != Hand && IsHand(Other) && Length(CentreOf(All[Other].Points) - CentreOf(All[Hand].Points)) < Same;
					}
					if (!bAnother) { Out.push_back(Hand); }
				}
				return Out;
			}

			/** Where the elbow is between a shoulder and a wrist: behind her and below. */
			static FSpritePoint ElbowOf(FSpritePoint Shoulder, FSpritePoint Wrist, const FLie& Body)
			{
				constexpr float Back = 0.5f, Closest = 8.0f;
				const FSpritePoint Way = Unit(Wrist - Shoulder);
				const float Far = std::max(Length(Wrist - Shoulder), Closest);
				if (UpperLong + ForeLong <= Far) { return Shoulder + (Wrist - Shoulder) * (UpperLong / (UpperLong + ForeLong)); }
				const float Along = (UpperLong * UpperLong - ForeLong * ForeLong + Far * Far) / (2.0f * Far);
				const FSpritePoint Aside{-Way.Y, Way.X};
				const float Side = Dot(Aside, Unit(Body.Down) - Unit(Body.Across) * Back) < 0.0f ? -1.0f : 1.0f;
				return Shoulder + Way * Along + Aside * (Side * std::sqrt(std::max(UpperLong * UpperLong - Along * Along, 0.0f)));
			}

			/** The gown as it falls from her waist: what lies as far down as the pictures have it goes toward her feet. */
			struct FGown
			{
				FSpritePoint Waist;
				float TopTurn = 0.0f, FootTurn = 0.0f, Long = 1.0f, Wide = 1.0f, Side = 1.0f, Ground = 0.0f;
				/** The part it is drawn after. */
				std::size_t After = 0;

				FSpritePoint At(FSpritePoint From) const
				{
					constexpr float Reaches = 100.0f;
					const float Along = std::clamp(From.Y / Reaches, 0.0f, 1.0f);
					FSpritePoint Point = Waist + Turned({Side * From.X * (1.0f + (Wide - 1.0f) * Along), From.Y * Long}, std::lerp(TopTurn, FootTurn, Along));
					Point.Y = std::min(Point.Y, Ground);
					return Point;
				}
			};

			std::optional<FGown> GownOf(const std::vector<FPlaced>& All, const FPose& Pose) const
			{
				constexpr FSpritePoint AtWaist{0, 30};
				constexpr float Below = 13.0f, NoLegs = 80.0f, Hem = 16.0f, Reaches = 100.0f, Shortest = 0.35f, Longest = 1.12f;
				constexpr float Together = 30.0f, Apart = 120.0f, Widest = 0.35f, ByLegs = 0.8f, TopByLegs = 0.4f, Half = 3.1415927f;
				constexpr float Opposed = 0.6f, Stands = 70.0f, Leans = Half * 0.25f, LeansOver = Half * 0.5f;
				const auto OfKind = [&](std::size_t Index, auto... Kinds) { return IsOfHer(All[Index], Pose) && ((All[Index].Piece->Kind == Kinds) || ...); };
				std::optional<std::size_t> Body, Skirt, Leg;
				std::vector<FSpritePoint> Feet, Legs;
				FGown Out;
				Out.Ground = -std::numeric_limits<float>::max();
				for (std::size_t Index = 0; Index < All.size(); ++Index)
				{
					const bool bLeg = OfKind(Index, EPiece::Thigh, EPiece::Shin, EPiece::Foot);
					if (OfKind(Index, EPiece::Bodice) && !Body) { Body = Index; }
					if (OfKind(Index, EPiece::Skirt) && !Skirt) { Skirt = Index; }
					if (bLeg) { Leg = Index; }
					if (OfKind(Index, EPiece::Foot)) { Feet.push_back(CentreOf(All[Index].Points)); }
					if (OfKind(Index, EPiece::Shin, EPiece::Foot)) { Legs.push_back(CentreOf(All[Index].Points)); }
					if (bLeg || OfKind(Index, EPiece::Bodice))
					{
						for (const FSpritePoint Point : All[Index].Points) { Out.Ground = std::max(Out.Ground, Point.Y + Below); }
					}
				}
				if (!Body) { return std::nullopt; }
				Out.After = Skirt || Leg ? std::max(Skirt.value_or(0), Leg.value_or(0)) : *Body;
				if (!Skirt) { Out.After = std::max(Out.After, *Body); }
				const FLie& Lie = All[*Body].Lie;
				Out.Waist = Lie.At(AtWaist);
				Out.Side = Lie.Across.X < 0.0f ? -1.0f : 1.0f;
				const FSpritePoint Down = Unit(Lie.Down);
				FSpritePoint ToFeet = Down;
				float Reach = NoLegs;
				if (!Legs.empty())
				{
					FSpritePoint Sum;
					float Far = 0.0f, Lowest = 0.0f;
					for (const FSpritePoint Point : Legs)
					{
						Sum = Sum + (Point - Out.Waist);
						Far += Length(Point - Out.Waist);
						Lowest = std::max(Lowest, Point.Y - Out.Waist.Y);
					}
					if (Length(Sum) < Far * Opposed && Stands < Lowest)
					{
						// She stands on one leg and throws up the other: it falls along the lower one.
						Sum = {};
						for (const FSpritePoint Point : Legs)
						{
							const float Falls = (1.0f + Unit(Point - Out.Waist).Y) * 0.5f;
							Sum = Sum + (Point - Out.Waist) * (Falls * Falls);
						}
					}
					ToFeet = Unit(Sum);
					Reach = -std::numeric_limits<float>::max();
					for (const FSpritePoint Point : Legs) { Reach = std::max(Reach, Dot(Point - Out.Waist, ToFeet)); }
				}
				const FSpritePoint Fall = Unit(ToFeet * ByLegs + Down * (1.0f - ByLegs));
				const auto TurnOf = [](FSpritePoint Way) { return std::atan2(-Way.X, Way.Y); };
				Out.FootTurn = TurnOf(Fall);
				// The farther she leans over her legs, the more of it hangs as they do.
				const float Bent = std::abs(TurnOf(Down) - Out.FootTurn);
				Out.TopTurn = Bent < Half ? std::lerp(TurnOf(Down), Out.FootTurn, std::lerp(TopByLegs, 1.0f, std::clamp((Bent - Leans) / LeansOver, 0.0f, 1.0f))) : Out.FootTurn;
				Out.Long = std::clamp((Reach + Hem) / Reaches, Shortest, Longest);
				if (1 < Feet.size())
				{
					const float Between = std::abs(Dot(Feet[0] - Feet[1], {-Fall.Y, Fall.X}));
					Out.Wide = 1.0f + std::min(std::max(Between - Together, 0.0f) / Apart, Widest);
				}
				return Out;
			}

			uint16 Add(const FSpritePointFan& Fan)
			{
				std::array<float, 2 * SpriteFanVertices> Key{};
				for (std::size_t Index = 0; Index < Fan.size(); ++Index)
				{
					Key[2 * Index] = Fan[Index].X;
					Key[2 * Index + 1] = Fan[Index].Y;
				}
				const auto [Found, bNew] = Added.emplace(Key, static_cast<uint16>(Sprites.PositionFans.size()));
				if (bNew) { Sprites.PositionFans.push_back(Fan); }
				return Found->second;
			}

			/** White, as clear as the part whose place it takes. */
			uint16 White(uint16 Colours)
			{
				const auto [Found, bNew] = Whites.emplace(Colours, static_cast<uint16>(Sprites.ColourFans.size()));
				if (bNew)
				{
					FSpriteColourFan Fan = Armour.ColourFans[Colours];
					for (FSpriteColour& Colour : Fan) { Colour = {255, 255, 255, Colour.A}; }
					Sprites.ColourFans.push_back(Fan);
				}
				return Found->second;
			}

			void Dress(std::size_t Frame)
			{
				FSpriteFrame& Made = Sprites.Frames[Frame];
				Made.FirstPart = static_cast<uint32>(Sprites.Parts.size());
				const FPose& Pose = Poses[Frame];
				const FMatrix44& Own = Pose.Shown[Pose.Own].Place;
				const float Large = std::sqrt(std::abs(AreaOf(Own)));
				const std::vector<FPlaced> All = Place(Pose, Large);
				const std::optional<FGown> Hangs = GownOf(All, Pose);
				const std::size_t First = FirstOwn(All, Pose);
				std::vector<std::size_t> Order(Made.Parts);
				for (std::size_t Part = 0; Part < Order.size(); ++Part) { Order[Part] = First + Part; }
				const std::map<std::size_t, std::size_t>& Moved = Moves[KinOf(Frame)];
				for (const auto& [Fore, Hand] : Moved)
				{
					const auto From = std::ranges::find(Order, First + Fore), To = std::ranges::find(Order, First + Hand);
					if (To < From) { std::rotate(To, From, From + 1); }
				}

				// The sleeves keep the way their cuffs go, and the upper arms come to meet them.
				constexpr float Joined = 26.0f, Before = -14.0f, Beyond = 0.5f;
				std::map<std::size_t, FSpritePoint> Elbows, Begins;
				std::vector<std::tuple<float, std::size_t, std::size_t>> Joints;
				for (std::size_t Fore = 0; Fore < All.size(); ++Fore)
				{
					for (std::size_t Upper = 0; Upper < All.size(); ++Upper)
					{
						if (All[Fore].bSeen && All[Fore].Piece->Kind == EPiece::Forearm && All[Upper].bSeen && All[Upper].Piece->Kind == EPiece::UpperArm)
						{
							Joints.emplace_back(Length(EndsOf(All[Upper])[1] - EndsOf(All[Fore])[0]), Fore, Upper);
						}
					}
				}
				std::ranges::sort(Joints);
				for (const auto& [Far, Fore, Upper] : Joints)
				{
					if (Joined <= Far || Begins.contains(Fore) || Elbows.contains(Upper)) { continue; }
					const auto [Elbow, Wrist] = EndsOf(All[Fore]);
					const FSpritePoint Way = Unit(Wrist - Elbow);
					Elbows[Upper] = Begins[Fore] = Elbow + Way * std::clamp(Dot(EndsOf(All[Upper])[1] - Elbow, Way), Before, Length(Wrist - Elbow) * Beyond);
				}

				const auto ToOwn = [&Own, Large](FSpritePoint Point)
				{
					const FSpritePoint From = Point * Large - FSpritePoint{Own.Rows[3][0], Own.Rows[3][1]};
					return FSpritePoint{From.X * Own.Rows[1][1] - From.Y * Own.Rows[1][0], From.Y * Own.Rows[0][0] - From.X * Own.Rows[0][1]} * (1.0f / AreaOf(Own));
				};
				// A piece of the dress's in a part's place, each of its picture's points where it is said to go.
				const auto Put = [&](const FPlaced& For, std::size_t Cut, uint8 Texture, bool bWhite, auto&& Where) -> FSpritePart&
				{
					FSpritePointFan Points;
					std::ranges::transform(Sprites.TextureFans[Cut], Points.begin(), [&](FSpritePoint Pixel) { return ToOwn(Where(Pixel)); });
					FSpritePart& Part = Sprites.Parts.emplace_back(*For.Part);
					Part.Texture = Texture;
					Part.TextureCoordinates = static_cast<uint16>(Cut);
					if (bWhite) { Part.Colours = White(Part.Colours); }
					Part.Positions = Add(Points);
					for (const FSpritePoint Point : Points)
					{
						Made.Bounds = {std::min(Made.Bounds[0], Point.X), std::min(Made.Bounds[1], Point.Y), std::max(Made.Bounds[2], Point.X), std::max(Made.Bounds[3], Point.Y)};
					}
					return Part;
				};
				const auto PutWorn = [&](const FPlaced& For, uint32 Id, bool bWhite, auto&& Where) -> FSpritePart&
				{
					const FCut Cut = CutOfWorn(Id);
					return Put(For, CutAt(Id), Into.DressTexture, bWhite, [&](FSpritePoint Pixel) { return Where(Pixel, Cut); });
				};
				const auto PutOn = [&](const FPlaced& For) -> FSpritePart&
				{
					return PutWorn(For, For.Piece->Worn, false, [&For](FSpritePoint Pixel, const FCut& Cut) { return For.Lie.At(Pixel - Cut.Middle() + For.Piece->From); });
				};
				const auto PutHair = [&](const FPlaced& For, const FPlaced& Head, uint32 Id, FSpritePoint Hung, float Wide = 1.0f) -> FSpritePart&
				{
					return PutWorn(For, Id, true, [&](FSpritePoint Pixel, const FCut& Cut)
					{
						const FSpritePoint From = Pixel - FSpritePoint{Cut.Middle().X, Cut.Least.Y};
						return Head.Lie.At(Hung) + Turned(FSpritePoint{From.X * Head.Lie.Side() * Wide, From.Y} * Drawn, Head.Lie.Turn() * HairTurns);
					});
				};
				const auto PutLimb = [&](const FPlaced& For, uint32 Id, float Side, FSpritePoint From, FSpritePoint To, float Wide) -> FSpritePart&
				{
					const FSpritePoint Way = Unit(To - From), Aside = FSpritePoint{Way.Y, -Way.X} * Side;
					return PutWorn(For, Id, false, [&](FSpritePoint Pixel, const FCut& Cut)
					{
						return From + (To - From) * ((Pixel.Y - Cut.Least.Y) / Cut.Size.Y) + Aside * ((Pixel.X - Cut.Middle().X) * Wide);
					});
				};
				const auto Hide = [&](const FPlaced& For) { Sprites.Parts.emplace_back(*For.Part).Flags |= SpritePartFlags::Hidden; };

				const std::vector<std::size_t> Lacking = Armless(All);
				const auto PutArm = [&](std::size_t Index)
				{
					const FPlaced& Placed = All[Index];
					// A shield may be drawn apart from her: it is the nearest body's.
					const FPlaced* Body = nullptr;
					const auto FarFrom = [&Placed](const FPlaced& Other) { return Length(CentreOf(Other.Points) - CentreOf(Placed.Points)); };
					for (const FPlaced& Other : All)
					{
						if (Other.bSeen && Other.Piece->Kind == EPiece::Bodice && (Body == nullptr || FarFrom(Other) < FarFrom(*Body))) { Body = &Other; }
					}
					if (Body == nullptr)
					{
						Hide(Placed);
						Hide(Placed);
						return;
					}
					const FSpritePoint Shoulder = Body->Lie.At(std::ranges::find(FarShoulders, Body->Piece->Id, &FReach::Id)->Wrist);
					const FSpritePoint Wrist = Placed.Lie.At(std::ranges::find(LoneHands, Placed.Piece->Id, &FReach::Id)->Wrist), Elbow = ElbowOf(Shoulder, Wrist, Body->Lie);
					const FSpritePoint Way = Unit(Wrist - Elbow);
					const uint8 Unseen = std::ranges::find(Lacking, Index) == Lacking.end() ? SpritePartFlags::Hidden : uint8{0};
					PutLimb(Placed, FarArm, Body->Lie.Side(), Shoulder, Elbow, ArmWide).Flags |= Unseen;
					PutLimb(Placed, FarSleeve, Body->Lie.Side(), Elbow - Way * PastElbow, Wrist + Way * UnderHand, SleeveWide).Flags |= Unseen;
				};

				// Her wings are three pieces where they are spread; folded, or in a movement that never opens them, they are more feathers
				// at her hip.
				constexpr std::ptrdiff_t Spread = 3;
				const bool bFolded = Opening[Frame] == 0 || std::ranges::count_if(All, [&Pose](const FPlaced& Placed) { return IsOfHer(Placed, Pose) && Placed.Piece->Kind == EPiece::Wing; }) < Spread;

				// Frames that blend into each other do so part by part: what stands for a piece is as many parts whatever becomes of it.
				const FPlaced* Head = nullptr;
				for (const std::size_t Index : Order)
				{
					const FPlaced& Placed = All[Index];
					switch (Placed.Piece->Kind)
					{
					case EPiece::Head:
					{
						const FHair& Hair = *std::ranges::find(Hairs, Placed.Piece->Worn, &FHair::Head);
						PutHair(Placed, Placed, Hair.Far, FarHangs);
						PutHair(Placed, Placed, Hair.Back, BackHangs);
						PutOn(Placed);
						Head = &Placed;
						break;
					}
					case EPiece::HeadBehind:
						PutHair(Placed, Placed, BehindFar, BehindFarHangs);
						PutHair(Placed, Placed, BehindBack, BehindBackHangs, BehindBackWide);
						Put(Placed, MadeCut, Into.HeadTexture, false, [&](FSpritePoint Pixel) { return Placed.Lie.At(Pixel - CutOf(Sprites.TextureFans[MadeCut]).Middle()); });
						Head = nullptr;
						break;
					case EPiece::Ornament:
					{
						const bool bAnother = Placed.Piece->Id == SmallOrnament && std::ranges::any_of(All, [&](const FPlaced& Other)
						{
							return &Other != &Placed && Other.bSeen && Other.Piece->Kind == EPiece::Ornament;
						});
						FSpritePart& Ornament = PutOn(Placed);
						if (bAnother) { Ornament.Flags |= SpritePartFlags::Hidden; }
						if (bAnother || Head == nullptr) { Hide(Placed); }
						else { PutHair(Placed, *Head, std::ranges::find(Hairs, Head->Piece->Worn, &FHair::Head)->Strand, StrandHangs); }
						break;
					}
					case EPiece::Eyes:
					case EPiece::Bodice: PutOn(Placed); break;
					case EPiece::UpperArm:
					{
						const auto [Shoulder, Elbow] = EndsOf(Placed);
						const auto Meets = Elbows.find(Index);
						PutLimb(Placed, Placed.Piece->Worn, Placed.Lie.Side(), Shoulder, Meets != Elbows.end() ? Meets->second : Elbow, ArmWide);
						break;
					}
					case EPiece::Forearm:
					{
						const auto [Elbow, Wrist] = EndsOf(Placed);
						const auto Begin = Begins.find(Index);
						const FSpritePoint From = Begin != Begins.end() ? Begin->second : Elbow, Way = Unit(Wrist - From);
						const bool bOver = HandUnder(All, Index) && !Moved.contains(Index - First);
						PutLimb(Placed, Placed.Piece->Worn, Placed.Lie.Side(), From - Way * PastElbow, bOver ? Wrist : Wrist + Way * UnderHand, SleeveWide);
						break;
					}
					case EPiece::Shield:
						Sprites.Parts.push_back(*Placed.Part);
						PutArm(Index);
						break;
					case EPiece::Hand:
						if (std::ranges::find(LoneHands, Placed.Piece->Id, &FReach::Id) != std::end(LoneHands)) { PutArm(Index); }
						Sprites.Parts.push_back(*Placed.Part);
						break;
					case EPiece::Wing:
						if (bFolded) { Hide(Placed); }
						else { Sprites.Parts.push_back(*Placed.Part); }
						break;
					case EPiece::Skirt: Hide(Placed); break;
					case EPiece::Gone:
						Hide(Placed);
						// One frame has it where the next has an ornament.
						if (Placed.Piece->Id == Crest) { Hide(Placed); }
						break;
					default: Sprites.Parts.push_back(*Placed.Part); break;
					}
					if (Hangs && Hangs->After == Index)
					{
						for (const FHung& Hung : Gown)
						{
							FSpritePart& Part = PutWorn(Placed, Hung.Id, true, [&](FSpritePoint Pixel, const FCut& Cut) { return Hangs->At((Pixel - Cut.Middle()) * Drawn + Hung.From); });
							FSpritePointFan& Points = Sprites.PositionFans[Part.Positions];
							Points[0] = (Points[1] + Points[2] + Points[3] + Points[4]) * 0.25f;
						}
					}
				}
				Made.Parts = static_cast<uint16>(Sprites.Parts.size() - Made.FirstPart);
			}

			const FSpriteAnimationSet& Armour;
			FDressedSprites& Into;
			FSpriteAnimationSet& Sprites;
			std::size_t FirstCut, MadeCut = 0;
			std::map<uint32, const FPiece*> Known;
			std::map<uint32, std::size_t> Worn;
			const FSpritePart* Behind = nullptr;
			std::vector<FPose> Poses;
			/** The frames of the movements that open her wings. */
			std::vector<uint8> Opening;
			/** The frame that stands for those which blend into each other, and by it the parts that go before others. */
			std::vector<std::size_t> Kin;
			std::vector<std::map<std::size_t, std::size_t>> Moves;
			std::map<std::array<float, 2 * SpriteFanVertices>, uint16> Added;
			std::map<uint16, uint16> Whites;
		};
	}

	std::optional<FDressedSprites> DressGwendolyn(const FSpriteAnimationSet& Armour, std::span<const FTexture> ArmourTextures,
		const FSpriteAnimationSet& Dress, std::span<const FTexture> DressTextures)
	{
		std::optional<FDressedSprites> Made(std::in_place);
		Made->DressTexture = static_cast<uint8>(ArmourTextures.size());
		Made->HeadTexture = static_cast<uint8>(Made->DressTexture + DressTextures.size());
		FDresser Dresser(Armour, Dress, *Made);
		if (DressTextures.empty() || !Dresser.Knows() || ArmourTextures.size() <= Dresser.HeadBehind().Texture || !Dresser.Run())
		{
			return std::nullopt;
		}
		const FSpritePart& Head = Dresser.HeadBehind();
		Made->HeadBehind = MakeHeadBehind(ArmourTextures[Head.Texture], CutOf(Armour.TextureFans[Head.TextureCoordinates]), DressTextures[0],
			Dresser.CutOfWorn(HoodOf));
		return Made;
	}
}
