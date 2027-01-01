#include "Presentation/RoundMapArtwork.h"

#include "Games/GameFiles.h"
#include "Presentation/DisplayList.h"
#include "Simulation/Math/SineCosine.h"
#include "Simulation/Math/TableSine.h"
#include "Text/GameTables.h"

namespace Psypher::Presentation
{
	TResult<FRoundMapArtwork> FRoundMapArtwork::Load(const FGameFiles& Files)
	{
		const auto Table = Files.Read("GUI/HD_Maps.mpd");
		if (!Table) { return Table.Error(); }
		auto Areas = ReadMapAreas(*Table,Files.Platform());
		if (!Areas) { return Areas.Error(); }
		return FRoundMapArtwork{std::move(*Areas)};
	}

	TResult<std::string> FRoundMapArtwork::PicturePath(uint16 TexIndex)
	{
		if (TexIndex >= 8) { return MakeError("round map: invalid texture set"); }
		return "GUI/HD_Maps0"+std::to_string(TexIndex)+".ftx";
	}

	bool FRoundMapArtwork::Queue(FDisplayList& List, const FRoundStageIcon& Icon, const FRoundIconStyle& Style,
		Simulation::EMultiplyAdd Arithmetic) const
	{
		if (Icon.Animation < 0 || static_cast<std::size_t>(Icon.Animation) >= Areas.size()) { return false; }
		const auto& Area = Areas[Icon.Animation];
		const auto [L,T,R,B] = Area.Corners;
		const auto [U0,V0,U1,V1] = Area.Picture;
		const auto Scale = Style.Scale;
		const bool Transform = std::abs(Icon.Rotation) >= std::numeric_limits<float>::epsilon() || Scale != std::array{1.f,1.f};
		float Cos = 1, Sin = 0;
		if (Transform && Icon.Rotation != 0.f)
		{
			if (Arithmetic == Simulation::EMultiplyAdd::Fused)
			{
				const auto Angle = Simulation::TableAngle(Icon.Rotation,Arithmetic);
				const auto Table = GameQuarterSine();
				Cos = Simulation::TableSine(Table,static_cast<uint16>(Angle+0x4000));
				Sin = Simulation::TableSine(Table,Angle);
			}
			else
			{
				const auto Rotation = Simulation::SineCosine(Icon.Rotation);
				Cos = Rotation.Cosine;
				Sin = Rotation.Sine;
			}
		}
		const auto Vertex = [&](float X,float Y,uint16 U,uint16 V) {
			if (Transform)
			{
				const float OldX = X;
				if (Arithmetic == Simulation::EMultiplyAdd::Fused)
				{
					X = std::fma(OldX,Cos*Scale[0],Y*(-Sin*Scale[0]));
					Y = std::fma(OldX,Sin*Scale[1],Y*(Cos*Scale[1]));
				}
				else
				{
					X = Scale[0]*0.f + OldX*(Cos*Scale[0]) + Y*(-Sin*Scale[0]);
					Y = Scale[1]*0.f + OldX*(Sin*Scale[1]) + Y*(Cos*Scale[1]);
				}
			}
			const auto C = Style.Tint;
			return FShapeVertex{{Icon.Position[0]+X,Icon.Position[1]+Y,0},{C.Red,C.Green,C.Blue,C.Alpha},
				{static_cast<float>(U),static_cast<float>(V)}};
		};
		const bool Rotated = Area.Orientation != 0;
		const std::array Corners{Vertex(L,T,U0,Rotated ? V1 : V0),Vertex(R,T,Rotated ? U0 : U1,V0),
			Vertex(R,B,U1,Rotated ? V0 : V1),Vertex(L,B,Rotated ? U1 : U0,V1)};
		FShapeDrawItem Item;
		Item.Kind = static_cast<uint32>(EShapeKind::TriangleFan);
		Item.Flags = ShapeDrawFlags::Bilinear;
		Item.Texture = FTextureReference{Style.TextureSet,Area.TextureIndex};
		Item.Mask = Style.Mask;
		Item.Vertices = Corners;
		return List.Queue(Style.View,Style.Layer,0,Item);
	}
}
