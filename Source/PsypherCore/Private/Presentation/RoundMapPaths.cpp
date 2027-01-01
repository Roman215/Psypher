#include "Presentation/RoundMapPaths.h"
#include "Presentation/DisplayList.h"

#include <algorithm>
#include <cmath>

namespace Psypher::Presentation
{
	namespace
	{
		using FPoint = std::array<float,2>;
		using FColour = std::array<uint8,4>;
		using Simulation::EMultiplyAdd;
		using Simulation::MultiplyAdd;

		constexpr FColour Themes[] = {
			{192,128,255,80},{128,192,255,80},{150,128,128,80},{255,192,128,80},
			{255,234,128,80},{234,255,128,80},{128,255,192,80},{255,128,148,80}
		};

		float Dot(FPoint A, FPoint B, EMultiplyAdd Rule)
		{
			return MultiplyAdd(A[0],B[0],A[1]*B[1],Rule);
		}

		FPoint Unit(FPoint V, EMultiplyAdd Rule)
		{
			const float Length = std::sqrt(Dot(V,V,Rule));
			if (!(Length >= std::numeric_limits<float>::epsilon())) { return {}; }
			const float Scale = 1.f/Length;
			return {V[0]*Scale,V[1]*Scale};
		}

		FPoint Join(FPoint Normal, FPoint Neighbour, EMultiplyAdd Rule)
		{
			const auto Other = Unit({-Neighbour[1],Neighbour[0]},Rule);
			const auto Bisector = Unit({Normal[0]+Other[0],Normal[1]+Other[1]},Rule);
			const float Projection = Dot(Bisector,Normal,Rule);
			if (!(std::abs(Projection) >= std::numeric_limits<float>::epsilon())) { return Bisector; }
			const float Scale = 1.f/Projection;
			return {Bisector[0]*Scale,Bisector[1]*Scale};
		}

		FPoint Offset(FPoint P, FPoint Normal, float Width, EMultiplyAdd Rule)
		{
			return {MultiplyAdd(Normal[0],Width,P[0],Rule),MultiplyAdd(Normal[1],Width,P[1],Rule)};
		}

		FColour Mix(const FRoundMapConnection& Path, float A, float B)
		{
			const auto& C = Path.Colours[0];
			const auto& D = Path.Colours[1];
			const auto Channel = [A,B](uint8 X, uint8 Y) {
				const auto Part = [](uint8 V,float Weight) {
					return std::clamp(Simulation::TruncateToInt32((V*(1.f/255.f))*Weight*255.f),0,255);
				};
				return static_cast<uint8>(std::min(255,Part(X,A)+Part(Y,B)));
			};
			return {Channel(C.Red,D.Red),Channel(C.Green,D.Green),Channel(C.Blue,D.Blue),Channel(C.Alpha,D.Alpha)};
		}

		FColour Tint(FColour Colour, FColour Theme)
		{
			for (std::size_t I = 0; I < 4; ++I) { Colour[I] = static_cast<uint8>(Colour[I]*Theme[I]/255); }
			return Colour;
		}
	}

	void AppendRoundMapPath(std::vector<FShapeVertex>& Vertices, const FRoundMapConnection& Path,
		uint16 TexIndex, EMultiplyAdd Rule)
	{
		if (TexIndex >= std::size(Themes)) { return; }
		const auto Segments = Path.Bends.size()+1;
		const auto Point = [&](std::size_t I) {
			if (I == 0) { return Path.Ends[0]; }
			return I == Segments ? Path.Ends[1] : Path.Bends[I-1];
		};
		const auto Delta = [&](std::size_t I) -> FPoint {
			const auto A = Point(I), B = Point(I+1);
			return {B[0]-A[0],B[1]-A[1]};
		};
		const auto Accumulate = [&](float Sum,FPoint V) {
			if (Rule == EMultiplyAdd::Fused) { return Sum + Dot(V,V,Rule); }
			return Sum + V[0]*V[0] + V[1]*V[1];
		};
		float Total = 0, Along = 0;
		for (std::size_t I = 0; I < Segments; ++I) { Total = Accumulate(Total,Delta(I)); }
		for (std::size_t I = 0; I < Segments; ++I)
		{
			const auto A = Point(I), B = Point(I+1), V = Delta(I);
			const auto Direction = Unit(V,Rule);
			const FPoint Normal{-Direction[1],Direction[0]};
			const auto Start = I ? Join(Normal,Delta(I-1),Rule) : Normal;
			const auto End = I+1 < Segments ? Join(Normal,Delta(I+1),Rule) : Normal;
			const float StartWeight = 1.f - (Along == 0.f ? 0.f : Along/Total);
			Along = Accumulate(Along,V);
			const float EndWeight = Along == 0.f ? 0.f : Along/Total;
			const auto StartColour = Mix(Path,StartWeight,1.f-StartWeight);
			const auto EndColour = Mix(Path,1.f-EndWeight,EndWeight);
			const FColour StartBlack{0,0,0,StartColour[3]}, EndBlack{0,0,0,EndColour[3]};
			const auto StartTint = Tint(StartColour,Themes[TexIndex]), EndTint = Tint(EndColour,Themes[TexIndex]);
			const auto A0 = Offset(A,Start,-8.5f,Rule), B0 = Offset(B,End,-8.5f,Rule);
			const auto A1 = Offset(A,Start,-2.5f,Rule), B1 = Offset(B0,End,6.f,Rule);
			const auto A2 = Offset(A,Start,2.5f,Rule), B2 = Offset(B,End,2.5f,Rule);
			const auto A3 = Offset(A,Start,8.5f,Rule), B3 = Offset(B2,End,6.f,Rule);
			const auto Emit = [&](FPoint P,FColour C) { Vertices.push_back({{P[0],P[1],0},C,{}}); };
			Emit(A0,{}); Emit(B0,{}); Emit(B1,EndBlack);
			Emit(B1,EndBlack); Emit(A1,StartBlack); Emit(A0,{});
			Emit(A1,StartTint); Emit(B1,EndTint); Emit(B2,EndTint);
			Emit(B2,EndTint); Emit(A2,StartTint); Emit(A1,StartTint);
			Emit(A2,StartBlack); Emit(B2,EndBlack); Emit(A3,{});
			Emit(B2,EndBlack); Emit(B3,{}); Emit(A3,{});
		}
	}

	FRoundMapPaths FRoundMapConnections::BuildPaths(const FRoundMapVisibility& Visibility) const &
	{
		FRoundMapPaths Mesh;
		if (PathTheme >= std::size(Themes) || Visibility.Stages.size() < MapStages.size()) { return Mesh; }
		Mesh.Owner = this;
		Mesh.Theme = PathTheme;
		Mesh.Rule = PathArithmetic;
		std::size_t Size = 0;
		for (std::size_t I = 0; I < Portals.size(); ++I)
		{
			const auto Path = Connection(I,Visibility.Stages);
			if (!Path) { continue; }
			const auto Count = 18*(1+Path->Bends.size());
			const bool Marked = Visibility.Stages[Portals[I].Stage].Marked && Visibility.Stages[Portals[*Portals[I].Peer].Stage].Marked;
			Mesh.Ranges.push_back({I,Size,Count,Marked});
			Size += Count;
		}
		Mesh.Vertices.reserve(Size);
		Mesh.BaseAlpha.reserve(Size);
		Mesh.Refresh(Visibility);
		return Mesh;
	}

	bool FRoundMapPaths::Refresh(const FRoundMapVisibility& Visibility)
	{
		if (!Owner || Visibility.Stages.size() < Owner->StageCount()) { return false; }
		Vertices.clear();
		BaseAlpha.clear();
		for (const auto& Range : Ranges)
		{
			const auto Path = Owner->Connection(Range.Portal,Visibility.Stages);
			AppendRoundMapPath(Vertices,*Path,Theme,Rule);
		}
		for (const auto& V : Vertices) { BaseAlpha.push_back(V.Colour[3]/255.f); }
		return true;
	}

	void FRoundMapPaths::Queue(FDisplayList& List, const FRoundMapPathSettings& Settings)
	{
		const auto Scale = Settings.Dimmed ? static_cast<uint8>(Settings.Opacity*0.75f) : Settings.Opacity;
		for (std::size_t I = 0; I < Vertices.size(); ++I)
		{
			Vertices[I].Colour[3] = static_cast<uint8>(Scale*BaseAlpha[I]);
		}
		if (Settings.FocusedStage >= 0) { return; }
		FShapeDrawItem Item;
		Item.Kind = static_cast<uint32>(EShapeKind::Triangles);
		Item.Flags = ShapeDrawFlags::Bilinear;
		Item.Mask = Settings.Mask;
		for (const auto& Range : Ranges)
		{
			if (!Range.BothStagesMarked && Settings.Frame%40 < 20) { continue; }
			Item.Vertices = std::span(Vertices).subspan(Range.First,Range.Count);
			List.Queue(Settings.View,0,0,Item);
		}
	}
}
