#include "Simulation/MerchantAnimations.h"

#include "Data/MerchantAnimationData.h"
#include "Formats/ItemTree.h"

#include <algorithm>

namespace Psypher
{
	namespace
	{
		std::span<const MerchantAnimationData::FEntry> Mappings(EMerchantAppearance Appearance)
		{
			using namespace MerchantAnimationData;
			switch (Appearance)
			{
			case EMerchantAppearance::Merchant: return VenderA;
			case EMerchantAppearance::Ghost: return Ghost;
			case EMerchantAppearance::Goblin: return Goblin;
			case EMerchantAppearance::Town: return Npc;
			case EMerchantAppearance::Pooka: return Pooka;
			case EMerchantAppearance::PookaSecond: return PookaSecond;
			}
			return {};
		}
	}

	std::optional<EMerchantAppearance> MerchantAppearance(const FCharacterFields& Character)
	{
		if (!Character.Npc || Character.VariType < 0) { return {}; }
		if (Character.ObjType == 38 && Character.VariType <= 1) { return EMerchantAppearance::Town; }
		if (Character.ObjType == 39 && Character.VariType == 1) { return EMerchantAppearance::PookaSecond; }
		if (Character.VariType != 0) { return {}; }
		switch (Character.ObjType)
		{
		case 35: return EMerchantAppearance::Merchant;
		case 36: return EMerchantAppearance::Ghost;
		case 37: return EMerchantAppearance::Goblin;
		case 39: return EMerchantAppearance::Pooka;
		default: return {};
		}
	}

	int32 MerchantAnimationNumber(EMerchantAppearance Appearance, int32 Request, bool Cornelius)
	{
		if (Request >= 10000) { return -1; }
		const auto Map = Mappings(Appearance);
		const auto It = std::ranges::lower_bound(Map, Request, {}, &MerchantAnimationData::FEntry::Request);
		return It != Map.end() && It->Request == Request ? (Cornelius ? It->Cornelius : It->Ordinary) : Request;
	}
}
