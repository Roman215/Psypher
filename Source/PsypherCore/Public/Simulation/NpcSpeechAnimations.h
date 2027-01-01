#pragma once

#include "Foundation/Types.h"

#include <span>

namespace Psypher
{
	struct FCharacterFields;
	enum class ENpcTalkMode { None, Mouth, KeepTime, Restart, Transition };

	/** Refined NPC body and mouth selectors. Facing is sampled again on each request. */
	class PSYPHERCORE_API FNpcSpeechAnimations
	{
	public:
		static const FNpcSpeechAnimations* For(const FCharacterFields& Character);
		/** A speaker's whose poses are its own class's: none mapped, its talk none of the scenes'. */
		static const FNpcSpeechAnimations& Plain();
		/** A merchant's, whose own table poses their body, by how its talking poses take up from its others. */
		static const FNpcSpeechAnimations& OfMerchant(ENpcTalkMode Mode);
		int32 Resolve(int32 Request, float Facing, bool Cornelius = false) const;
		ENpcTalkMode TalkMode() const { return Mode; }
		int32 NpcType() const { return Type; }
		/** What its walk gains a frame and reaches at most, and what is left a frame of its speed as it brakes. */
		float WalkGain() const { return Gain; }
		float WalkSpeed() const { return Speed; }
		float BrakingFactor() const { return Braking; }

	private:
		using FMap = std::span<const int16>;
		constexpr FNpcSpeechAnimations(int32 InType, int32 InVariant, ENpcTalkMode InMode,
			float InGain, float InBraking, float InSpeed, FMap InDefault, FMap InLeft)
			: Type(InType), Variant(InVariant), Mode(InMode), Gain(InGain), Braking(InBraking), Speed(InSpeed),
			  Default(InDefault), Left(InLeft) {}
		int32 Type, Variant;
		ENpcTalkMode Mode;
		float Gain, Braking, Speed;
		FMap Default, Left;
		static const FNpcSpeechAnimations Profiles[];
	};
}
