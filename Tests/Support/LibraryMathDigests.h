#pragma once

#include <array>
#include <string_view>

namespace Psypher::Tests
{
	/** The C library's mathematics, as the PS4's own library digests each case of the core's test. */
	namespace LibraryMathDigests
	{
		/** Each case's 256 results of exp2f: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Exp2f = {
			"1bed663159436ebb", "f6c8f0fede3d27ee", "b07d79b734172c7a", "b6a3ca8aa79f654f",
			"bbbdbe01c9a15256", "672f0bb9fb0d93d4", "b1c4ba0d99a61f57", "eba9a6d6b71c1211",
			"50985324894cdcc8", "de6489519b67cff8", "4437a2c77129c50d", "8d43e0d97db092df",
			"5261de33a3127d20", "c2fad88236df95d6", "ce3a63b8898f236e", "66e917f86764c975",
		};

		/** Each case's 256 results of expf: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Expf = {
			"f0534a10ce47ab6f", "a56e7fcf1df74db1", "a4b3a27869f40f6a", "75171da5c4727d37",
			"c385a5aa7b20a389", "926c44d733a284ed", "3366e45b09806e49", "c44bcdf2f53667ad",
			"d2c8f081a984beaa", "a751e5d0c335d6c8", "9b2f8e1243ea0e9a", "87badb7781c1df6b",
			"b4603fd0b5734bfd", "202b413cd0c4c7dd", "c87223ea0e5ff100", "23b6aef7d0946495",
		};

		/** Each case's 256 results of logf: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Logf = {
			"575d858a7f9ff3da", "8e6944e97e31a4aa", "8f2e3589501b9cd9", "f1af5f7084bf409b",
			"3a2e51050253dad6", "82d05bcbddbeb558", "40722a6bcff9172d", "c0a052c59a7c818d",
			"6cec92f588376079", "774f1dfaa0d6037b", "f4e75bed51b1620d", "613fb6fb389ff32d",
			"b27a0b87b4f34415", "c3079d7979108d7a", "a31d8907d1eef1e5", "10784688eb1d1395",
		};

		/** Each case's 256 results of powf: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Powf = {
			"9f618f96e37aec0c", "b710454adb150372", "4f9b552c70d2c805", "93a5421ab1853118",
			"3691d029c5c8a350", "df56fb98d012ca82", "bc9d80e7aa951c66", "77500246b508d2c6",
			"45ee833179f36fc1", "babdba515c824869", "6daf139d6b433642", "cb8801808c4a963e",
			"cc69f567a2e5f00a", "597a5989f5fe82ee", "7de6d4727a3a522a", "d7fb294c264d2637",
		};

		/** Each case's 256 results of sinf: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Sinf = {
			"f2b9a30b7acfd671", "644f9c0352a1ac00", "2e511514451387ea", "eab1e61606930bb7",
			"5a60371a4c1b6b7a", "c25a692b45c13ab2", "a927a3c89e042a91", "d79d0fea348206f6",
			"9da7344386e3b6fe", "cd86f9ce97d990ce", "2d7de4464e4bc2ab", "50b18290bad218d9",
			"7510a81fd1c74cb2", "87b2f8fbb246a2cd", "66f19d1a89cfa4e7", "88768e5599f585af",
		};

		/** Each case's 256 results of cosf: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Cosf = {
			"78d8085e1cf0673f", "1db7c2f408635393", "e585fcb8a517e1d5", "e9fc28f3f3a61475",
			"a7ff9417b46eb24c", "93b7c7b63c5e8edb", "39e44c7f7d0d83ab", "7d6f24a758e29162",
			"b017e94db8607c86", "af17740c2987b235", "4d65ab4fa27cdaf9", "1a52de4f13086446",
			"4f09b8abd920910f", "21509062b32cc4bc", "00515a5d1868c49e", "1ba33ce0213d5276",
		};

		/** Each case's 256 results of tan: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Tan = {
			"9694a1e8e0340d11", "32a2b99f11c011c4", "fdc718e97f9fbfc1", "8c3e1d7b8d7404de",
			"6d87895a20ff20e6", "6ea0ac79f10b9190", "bc90bfa4a4aa5858", "22c1214501c25617",
			"5046f9e0a3d7ab40", "b609dde35241757e", "c0654c90b15c2fc8", "ed47569d2fd55875",
			"82042f049496c2e4", "497cebdbbcfb109e", "bc031ed9d6fd6f6f", "cbc0750de7d7a9b8",
		};

		/** Each case's 256 results of atanf: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Atanf = {
			"5e190171a4cfc751", "3461073ac44beafb", "9bff6c65ac12235c", "fe89fc5884c2d212",
			"0e32d25e59b983be", "56cf0c5bf15b551c", "3666a63f70172e3d", "1572daec7f8e9234",
			"3420ec13e2f02e88", "c45ed5704ee4fe04", "b32a2246f5d438d3", "a226cc7ace0a34b2",
			"5c1ab054cdfcc822", "a6d0ffa887d10015", "d3cedc7c8e519c0a", "6aad741ff39f4542",
		};

		/** Each case's 256 results of atan2f: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Atan2f = {
			"18efd4e2a7426041", "60309da5402152cc", "77d113ef6ffc2022", "fa0a29633500a549",
			"90b2b1ddbf24fbb7", "b39c850a8ee0b741", "ba3f2e762e6d8d0e", "dc067b3e435c4476",
			"da375e19e5e9bb57", "8cfa8d2c6970feef", "940b3db237c5bd62", "ac74a67763bb9daa",
			"786d5232f205f436", "4250a2dea1e11741", "a21289058c0de7f0", "24a3d59618a56b32",
		};

		/** Each case's 256 results of acosf: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Acosf = {
			"365d15eb8e3283fb", "73295d9a53e2d9df", "3af0ebcd320329de", "3bfb6dddabf47ff8",
			"bd79040bc335c17b", "e2cfa6b0974ced7f", "df1b9d5f59e085f9", "01dd9ecdeb4841a4",
			"ec76ec8850132626", "7a00ab4645cbf765", "b0a96dd4a7b0ce51", "d553c5b78e0a9ea9",
			"4efcc027225c7a11", "cf978d31706e0474", "e1dbde692443efea", "8a96c2efc7ad260f",
		};

		/** Each case's 256 results of fmodf: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Fmodf = {
			"cd56218da3594679", "9c1197029bce4514", "f29ecf0df6c2bcc6", "f1f145eee662fdfb",
			"0039cc134d2e5b6c", "4f9dcca70f9e9454", "488e5cf278971299", "8d1e16e6b8f9cef1",
			"aec34d574b91c44a", "bdc3c3cbea661747", "b8f2a202befe6362", "e548e92e7d53280d",
			"ecc530220cc8b7c0", "adc26136f831a61a", "91aab93b1139711b", "29631847d7b06d0c",
		};

		/** Each case's 256 results of modf: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Modf = {
			"5a22c54c42d9a5e3", "0d47b002f9cd12ad", "a9fd0baadc45cb8e", "94eec901ce04194a",
			"e526bcaae3050951", "757dcf80c358c578", "5dd296a7b17fcb0c", "6335e6c78c08cac6",
			"82e9ccf4dcc8b3d7", "3d145a8d2c991688", "04f2e5251ebf9062", "b4b63f3f0295a143",
			"1bb166b29f4e8ca2", "1be01ae5f9b3a25f", "fe72b65bf3c13e25", "39e7d44e08c4da4f",
		};

		/** Each case's 256 results of tanf: the original's, made by the oracle. */
		inline constexpr std::array<std::string_view, 16> Tanf = {
			"e4777e3d7d6ba0db", "e94a7346e3efeb51", "2b21d9e55c10ce81", "71bbdeb35e10db0d",
			"e5c30f74b858f542", "244e34f38e15c238", "05a4a8a965a6890e", "14c6556ac3e7153f",
			"fa1ded3f561a29f2", "3854f18062eb3103", "17d1c0750189aa5c", "37965012644cea2a",
			"eba6a71d2dde8b7f", "10523e0f475d734f", "0f902697e007960a", "779af586de72f4ea",
		};
	}
}
