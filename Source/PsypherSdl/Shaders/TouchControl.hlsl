// A control of the touch pad, drawn by the distances to its shapes so that it is sharp at any size: a dark disc with a light rim and its
// sign, or the stick's bowl and its knob where the finger has it, or the directional pad's cross; lighter while it is held.

#include "SdlBindings.hlsli"

cbuffer FParameters : register(b0, space3)
{
	float2 Middle;
	float Radius;
	uint Sign;
	float2 Knob;
	uint Held;
	float Strength;
};

// As FTouchPadRenderer numbers them.
static const uint Sign_Stick = 0, Sign_Triangle = 1, Sign_Circle = 2, Sign_Cross = 3, Sign_Square = 4, Sign_L1 = 5, Sign_R1 = 6, Sign_Options = 7,
	Sign_TouchPad = 8, Sign_Ways = 9, Sign_L2 = 10, Sign_R2 = 11;

// The letters' strokes, on a grid of 3.5 by 6; the digit begins 5 to the right.
static const float4 LetterL[2] = {float4(0.0, 0.0, 0.0, 6.0), float4(0.0, 6.0, 3.0, 6.0)};
static const float4 LetterR[7] = {float4(0.0, 6.0, 0.0, 0.0), float4(0.0, 0.0, 2.5, 0.0), float4(2.5, 0.0, 3.5, 1.0), float4(3.5, 1.0, 3.5, 2.0),
	float4(3.5, 2.0, 2.5, 3.0), float4(2.5, 3.0, 0.0, 3.0), float4(1.5, 3.0, 3.5, 6.0)};
static const float4 One[3] = {float4(5.5, 1.0, 6.5, 0.0), float4(6.5, 0.0, 6.5, 6.0), float4(5.5, 6.0, 7.5, 6.0)};
static const float4 Two[6] = {float4(5.0, 1.0, 6.0, 0.0), float4(6.0, 0.0, 7.2, 0.0), float4(7.2, 0.0, 8.2, 1.0), float4(8.2, 1.0, 8.2, 2.2),
	float4(8.2, 2.2, 5.0, 6.0), float4(5.0, 6.0, 8.2, 6.0)};

float Line(float2 At, float4 Ends)
{
	const float2 Along = Ends.zw - Ends.xy;
	return length(At - Ends.xy - Along * saturate(dot(At - Ends.xy, Along) / dot(Along, Along)));
}

float Box(float2 At, float2 Half)
{
	const float2 Past = abs(At) - Half;
	return length(max(Past, 0.0)) + min(max(Past.x, Past.y), 0.0);
}

// Pointing up, its corners Size from its middle.
float Triangle(float2 At, float Size)
{
	const float Slope = sqrt(3.0), Half = Size * Slope * 0.5;
	float2 P = float2(abs(At.x) - Half, Half / Slope - At.y);
	if (P.x + Slope * P.y > 0.0)
	{
		P = float2(P.x - Slope * P.y, -Slope * P.x - P.y) * 0.5;
	}
	P.x -= clamp(P.x, -2.0 * Half, 0.0);
	return -length(P) * sign(P.y);
}

float Letters(float2 At)
{
	float Away = 1e9;
	int Each;
	if (Sign == Sign_L1 || Sign == Sign_L2)
	{
		for (Each = 0; Each < 2; ++Each) { Away = min(Away, Line(At, LetterL[Each])); }
	}
	else
	{
		for (Each = 0; Each < 7; ++Each) { Away = min(Away, Line(At, LetterR[Each])); }
	}
	if (Sign == Sign_L1 || Sign == Sign_R1)
	{
		for (Each = 0; Each < 3; ++Each) { Away = min(Away, Line(At, One[Each])); }
	}
	else
	{
		for (Each = 0; Each < 6; ++Each) { Away = min(Away, Line(At, Two[Each])); }
	}
	return Away;
}

float SignAway(float2 At)
{
	const float Stroke = Radius * 0.055;
	switch (Sign)
	{
	case Sign_Triangle: return abs(Triangle(At - float2(0.0, Radius * 0.08), Radius * 0.46)) - Stroke;
	case Sign_Circle: return abs(length(At) - Radius * 0.42) - Stroke;
	case Sign_Cross:
	{
		const float Arm = Radius * 0.36;
		return min(Line(At, float4(-Arm, -Arm, Arm, Arm)), Line(At, float4(-Arm, Arm, Arm, -Arm))) - Stroke;
	}
	case Sign_Square: return abs(Box(At, float2(Radius, Radius) * 0.34)) - Stroke;
	case Sign_L1:
	case Sign_R1:
	case Sign_L2:
	case Sign_R2:
	{
		const float Unit = Radius * 0.11;
		return Letters(At / Unit + float2(3.9, 3.0)) * Unit - Stroke;
	}
	case Sign_Options:
	{
		// Three lines, as on the button.
		const float Apart = Radius * 0.26, Half = Radius * 0.36;
		const float Nearest = clamp(floor(At.y / Apart + 0.5), -1.0, 1.0) * Apart;
		return Line(At, float4(-Half, Nearest, Half, Nearest)) - Stroke;
	}
	default: return abs(Box(At, float2(Radius * 0.42, Radius * 0.24)) - Radius * 0.08) - Stroke;
	}
}

float3 SignColour()
{
	switch (Sign)
	{
	case Sign_Triangle: return float3(0.35, 0.86, 0.68);
	case Sign_Circle: return float3(1.0, 0.42, 0.45);
	case Sign_Cross: return float3(0.52, 0.70, 1.0);
	case Sign_Square: return float3(0.95, 0.56, 0.86);
	default: return float3(0.92, 0.92, 0.92);
	}
}

// How much of a pixel a shape covers, by how far the pixel is from its edge (within it: less than 0).
float Covered(float Away) { return saturate(0.5 - Away); }

float4 Over(float4 Under, float3 Colour, float Alpha) { return float4(Colour * Alpha, Alpha) + Under * (1.0 - Alpha); }

// Its colours are weighed by their alpha.
float4 MainPS(float4 Position : SV_Position) : SV_Target0
{
	const float2 At = Position.xy - Middle;
	const float Rim = max(0.75, Radius * 0.02);
	const float3 Dark = float3(0.04, 0.04, 0.06), Light = float3(0.85, 0.87, 0.9);
	const bool bHeld = Held != 0;
	const float Disc = length(At) - Radius;
	float4 Result = 0.0;
	if (Sign == Sign_Stick)
	{
		Result = Over(Result, Dark, Covered(Disc) * 0.3);
		Result = Over(Result, Light, Covered(abs(Disc + Rim) - Rim) * 0.45);
		const float Ball = length(At - Knob * Radius) - Radius * 0.45;
		Result = Over(Result, bHeld ? Light : Dark, Covered(Ball) * (bHeld ? 0.55 : 0.5));
		Result = Over(Result, Light, Covered(abs(Ball + Rim) - Rim) * 0.7);
	}
	else if (Sign == Sign_Ways)
	{
		// Its arms, and on each an arrow; the knob tells the ways that are held.
		const float Half = Radius * 0.31, Round = Radius * 0.09;
		const float Arms = min(Box(At, float2(Radius, Half) - Round), Box(At, float2(Half, Radius) - Round)) - Round;
		Result = Over(Result, Dark, Covered(Arms) * 0.4);
		const float2 Out[4] = {float2(0.0, -1.0), float2(0.0, 1.0), float2(-1.0, 0.0), float2(1.0, 0.0)};
		for (int Each = 0; Each < 4; ++Each)
		{
			const float2 Way = Out[Each];
			// Turned so that it points up.
			const float2 Turned = float2(dot(At, float2(-Way.y, Way.x)), -dot(At, Way));
			const bool bPressed = dot(Knob, Way) > 0.5;
			if (bPressed)
			{
				Result = Over(Result, Light, Covered(max(Arms, Turned.y + Half)) * 0.5);
			}
			Result = Over(Result, bPressed ? float3(1.0, 1.0, 1.0) : Light, Covered(Triangle(Turned + float2(0.0, Radius * 0.66), Radius * 0.17)) * 0.8);
		}
		Result = Over(Result, Light, Covered(abs(Arms + Rim) - Rim) * 0.6);
	}
	else
	{
		const float3 Colour = SignColour();
		Result = Over(Result, bHeld ? Colour : Dark, Covered(Disc) * (bHeld ? 0.5 : 0.35));
		Result = Over(Result, Light, Covered(abs(Disc + Rim) - Rim) * 0.6);
		Result = Over(Result, bHeld ? float3(1.0, 1.0, 1.0) : Colour, Covered(SignAway(At)) * 0.9);
	}
	return Result * Strength;
}
