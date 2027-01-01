#include "Simulation/Player/Gwendolyn.h"

#include "Simulation/Player/PlayerFlags.h"

#include <algorithm>
#include <utility>

namespace Psypher
{
	using namespace PlayerFlags;

	namespace
	{
		/** Gwendolyn's animations for the requests whose answer is fixed: request, animation. */
		constexpr std::pair<int32, int32> FixedAnimations[] = {
			{10000, 0}, {10001, 67}, {10002, 11}, {10003, 10}, {10018, 22}, {10019, 39}, {10021, 68}, {10022, 69}, {10023, 70}, {10028, 71},
			{10029, 75}, {10035, 44}, {10036, 45}, {10038, 48}, {10039, 49}, {10041, 43}, {10050, 238}, {10051, 239},
			{10058, 233}, {10059, 234}, {10060, 236}, {10061, 238}, {10064, 159}, {10065, 160}, {10066, 161}, {10067, 156},
			{10068, 157}, {10069, 158}, {10070, 83}, {10071, 84}, {10072, 85}, {10073, 86}, {10074, 87}, {10075, 88},
			{10076, 90}, {10077, 91}, {10078, 92}, {10079, 89}, {10080, 93}, {10081, 82}, {10082, 94}, {20001, 24},
			{20002, 40}, {20003, 2}, {20004, 3}, {20005, 5}, {20006, 164}, {20007, 59}, {20011, 63}, {20014, 74}, {20015, 6},
			{20016, 7}, {20018, 8}, {20019, 9}, {20020, 107}, {20021, 112}, {20022, 113}, {20023, 114}, {20024, 115},
			{20025, 108}, {20026, 109}, {20027, 110}, {20028, 111}, {20029, 97}, {20030, 98}, {20031, 99}, {20032, 100},
			{20033, 103}, {20036, 133}, {20037, 134}, {20038, 135}, {20039, 136}, {20040, 139}, {20042, 146}, {20043, 146},
			{20044, 147}, {20045, 147}, {20046, 195}, {20047, 196}, {20048, 164}, {20049, 166}, {20050, 167}, {20051, 76},
			{20052, 77}, {20053, 78}, {20054, 79}, {20055, 80}, {20056, 81}, {20057, 266}, {20058, 295}, {20061, 266},
			{20062, 268}, {20063, 272}, {20064, 276}, {20065, 276}, {20066, 266}, {20067, 269}, {20068, 273}, {20069, 277},
			{20070, 277}, {20071, 294}, {20072, 296}, {20073, 1}, {20074, 297}, {20075, 298}, {20076, 299}, {20077, 294},
			{20078, 296}, {20079, 1}, {20080, 297}, {20081, 298}, {20082, 299}, {20083, 300}, {20084, 301}, {20085, 302},
			{20086, 306}, {20087, 307}, {20088, 308}, {20089, 309}, {20090, 310}, {20091, 311}, {20092, 312}, {20093, 313},
			{20094, 314}
		};

		/** Her fall for each of her airborne animations (21-36), the one her landing begins with. */
		constexpr int16 Landings[] = {22, 39, 39, 39, 39, 39, 30, 30, 30, 39, 39, 39, 37, 37, 37, 37};

		/** The run's loop: one of three animations, weighted. */
		constexpr int16 RunLoops[] = {12, 13, 14};
		constexpr uint32 RunLoopWeights[] = {0x5709, 0x547A, 0x547A};
	}

	int32 FGwendolyn::FallAnimation()
	{
		if (bFrogForm)
		{
			return FrogFallAnimation();
		}
		const int16 Playing = BodySprite.Animation;
		return Playing >= 21 && Playing < 37 ? Landings[Playing - 21] : 39;
	}

	int32 FGwendolyn::MapAnimation(int32 Request)
	{
		// A frog, every character takes the frog's poses.
		if (bFrogForm)
		{
			return FrogAnimation(Request);
		}
		const int16 Playing = BodySprite.Animation;
		switch (Request)
		{
		case 10004:
		{
			uint32 Roll = Random.Next() % 0xFFFD;
			++Draws;
			std::size_t Index = 0;
			uint32 Weight = RunLoopWeights[0];
			while (Roll != Weight && Weight <= Roll)
			{
				if (Index + 1 > 2)
				{
					return 0;
				}
				Roll -= Weight;
				Weight = RunLoopWeights[++Index];
			}
			return RunLoops[Index];
		}
		case 10005:
			if ((static_cast<uint16>(Playing) & 0xFFFE) == 10)
			{
				return (Body.Motion.ContactFlags & Contact::CancelWindow) == 0 ? 15 : 16;
			}
			return 17;
		case 10016:
			if (IsCrouchAnimation())
			{
				return 19;
			}
			return Commands[CommandSlot::Jump].Repeats != 0 ? 25 : 18;
		case 10017:
			return Commands[CommandSlot::Jump].Repeats != 0 ? 26 : 21;
		case 10020:
			return static_cast<uint32>(Playing - 27) < 3 ? 31 : 23;
		case 10031:
			return !Grounded() ? 53 : (static_cast<uint32>(Playing - 53) < 3 ? 58 : 41);
		case 10032:
			return Grounded() && (static_cast<uint16>(Playing) | 2) == 55 ? 58 : (Grounded() ? 42 : 54);
		case 10033:
			return Grounded() ? 50 : 55;
		case 10034:
			return Grounded() ? 51 : 56;
		case 20008:
			return Grounded() ? 60 : 62;
		case 20009:
			return Grounded() ? 61 : 62;
		case 20012:
			return Grounded() ? 64 : 66;
		case 20013:
			return Grounded() ? 65 : 66;
		case 20041:
			return Grounded() ? 105 : 106;
		default:
			break;
		}
		const auto Found = std::lower_bound(std::begin(FixedAnimations), std::end(FixedAnimations), Request,
			[](const std::pair<int32, int32>& Entry, int32 Value) { return Entry.first < Value; });
		return Found != std::end(FixedAnimations) && Found->first == Request ? Found->second : -1;
	}
}
