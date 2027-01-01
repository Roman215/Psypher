#pragma once

// Written from the game's programs; held to them by the project's tools. Do not edit.

#include "Foundation/Types.h"

namespace Psypher::Cri::HcaTableData
{
	/** A stereo band's share for the first channel of a pair, by the block's intensity (the second's is 2 less it). */
	inline constexpr float Intensity[] = {
		0x1p+1f, 0x1.db6db6p+0f, 0x1.b6db6ep+0f, 0x1.924924p+0f, 0x1.6db6dcp+0f, 0x1.492492p+0f, 0x1.24924ap+0f, 0x1p+0f,
		0x1.b6db6ep-1f, 0x1.6db6dcp-1f, 0x1.24924ap-1f, 0x1.b6db6ep-2f, 0x1.24924ap-2f, 0x1.24924ap-3f, 0.0f, 0.0f,
	};

	/** A rebuilt high band's gain, by its group's scale factor less its source band's, plus 63. */
	inline constexpr float HighBandScale[] = {
		0.0f, 0x1.4160a2p-26f, 0x1.ac36bcp-26f, 0x1.1d4874p-25f, 0x1.7c1edp-25f, 0x1.fa7c18p-25f, 0x1.516daap-24f,
		0x1.c199bep-24f, 0x1.2b87fep-23f, 0x1.8f1aeap-23f, 0x1.09e3ecp-22f, 0x1.6247ecp-22f, 0x1.d80e32p-22f,
		0x1.3a7db4p-21f, 0x1.a309bep-21f, 0x1.172b84p-20f, 0x1.73f9a4p-20f, 0x1.efa1bep-20f, 0x1.4a32bp-19f,
		0x1.b7f77p-19f, 0x1.251ce4p-18f, 0x1.868d9ap-18f, 0x1.04315ep-17f, 0x1.5ab07ep-17f, 0x1.cdf0b6p-17f,
		0x1.33c08cp-16f, 0x1.9a0f18p-16f, 0x1.11301ep-15f, 0x1.6c0128p-15f, 0x1.e502eep-15f, 0x1.431f5ep-14f,
		0x1.ae89fap-14f, 0x1.1ed502p-13f, 0x1.7e2f34p-13f, 0x1.fd3c22p-13f, 0x1.5342b6p-12f, 0x1.c40ab6p-12f,
		0x1.2d285ap-11f, 0x1.9145bp-11f, 0x1.0b5586p-10f, 0x1.643464p-10f, 0x1.da9e6p-10f, 0x1.3c32dcp-9f, 0x1.a5503cp-9f,
		0x1.18af94p-8f, 0x1.75feb6p-8f, 0x1.f252b4p-8f, 0x1.4bfdaep-7f, 0x1.ba5b04p-7f, 0x1.26b456p-6f, 0x1.88ac7ep-6f,
		0x1.059b0ep-5f, 0x1.5c9268p-5f, 0x1.d072d4p-5f, 0x1.356c56p-4f, 0x1.9c4918p-4f, 0x1.12abdcp-3f, 0x1.6dfb24p-3f,
		0x1.e7a52p-3f, 0x1.44e086p-2f, 0x1.b0e072p-2f, 0x1.2063b8p-1f, 0x1.804276p-1f, 0x1p+0f, 0x1.551a4cp+0f,
		0x1.c67f12p+0f, 0x1.2ecafap+1f, 0x1.93737cp+1f, 0x1.0cc922p+2f, 0x1.662388p+2f, 0x1.dd322p+2f, 0x1.3dea64p+3f,
		0x1.a799e2p+3f, 0x1.1a35bep+4f, 0x1.780694p+4f, 0x1.f50766p+4f, 0x1.4dcb2ap+5f, 0x1.bcc1eap+5f, 0x1.284dfep+6f,
		0x1.8ace54p+6f, 0x1.0706b2p+7f, 0x1.5e76f2p+7f, 0x1.d2f87p+7f, 0x1.371a74p+8f, 0x1.9e8632p+8f, 0x1.1429aap+9f,
		0x1.6ff7ep+9f, 0x1.ea4afap+9f, 0x1.46a41ep+10f, 0x1.b33a2cp+10f, 0x1.21f49ap+11f, 0x1.82589ap+11f,
		0x1.0163dap+12f, 0x1.56f474p+12f, 0x1.c8f6dap+12f, 0x1.306fep+13f, 0x1.95a44cp+13f, 0x1.0e3ec4p+14f,
		0x1.68155ep+14f, 0x1.dfc974p+14f, 0x1.3fa45p+15f, 0x1.a9e6b6p+15f, 0x1.1bbe08p+16f, 0x1.7a1148p+16f,
		0x1.f7bfdap+16f, 0x1.4f9b28p+17f, 0x1.bf2c26p+17f, 0x1.29e9ep+18f, 0x1.8cf322p+18f, 0x1.087452p+19f,
		0x1.605e1cp+19f, 0x1.d5818ep+19f, 0x1.38cae6p+20f, 0x1.a0c668p+20f, 0x1.15a98cp+21f, 0x1.71f75ep+21f,
		0x1.ecf482p+21f, 0x1.486a2cp+22f, 0x1.b59728p+22f, 0x1.2387a6p+23f, 0x1.8471a4p+23f, 0x1.02c9a4p+24f,
		0x1.58d12ep+24f, 0x1.cb720ep+24f, 0x1.32171p+25f, 0x1.97d82ap+25f, 0.0f, 0.0f,
	};

	/** A quantized value by resolution (below 8) and code. */
	inline constexpr float CodeValues[][16] = {
		{
			0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
		},
		{
			0.0f, 0.0f, 0x1p+0f, -0x1p+0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
		},
		{
			0.0f, 0.0f, 0x1p+0f, 0x1p+0f, -0x1p+0f, -0x1p+0f, 0x1p+1f, -0x1p+1f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
			0.0f,
		},
		{
			0.0f, 0.0f, 0x1p+0f, -0x1p+0f, 0x1p+1f, -0x1p+1f, 0x1.8p+1f, -0x1.8p+1f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
			0.0f, 0.0f,
		},
		{
			0.0f, 0.0f, 0x1p+0f, 0x1p+0f, -0x1p+0f, -0x1p+0f, 0x1p+1f, 0x1p+1f, -0x1p+1f, -0x1p+1f, 0x1.8p+1f, 0x1.8p+1f,
			-0x1.8p+1f, -0x1.8p+1f, 0x1p+2f, -0x1p+2f,
		},
		{
			0.0f, 0.0f, 0x1p+0f, 0x1p+0f, -0x1p+0f, -0x1p+0f, 0x1p+1f, 0x1p+1f, -0x1p+1f, -0x1p+1f, 0x1.8p+1f, -0x1.8p+1f,
			0x1p+2f, -0x1p+2f, 0x1.4p+2f, -0x1.4p+2f,
		},
		{
			0.0f, 0.0f, 0x1p+0f, 0x1p+0f, -0x1p+0f, -0x1p+0f, 0x1p+1f, -0x1p+1f, 0x1.8p+1f, -0x1.8p+1f, 0x1p+2f, -0x1p+2f,
			0x1.4p+2f, -0x1.4p+2f, 0x1.8p+2f, -0x1.8p+2f,
		},
		{
			0.0f, 0.0f, 0x1p+0f, -0x1p+0f, 0x1p+1f, -0x1p+1f, 0x1.8p+1f, -0x1.8p+1f, 0x1p+2f, -0x1p+2f, 0x1.4p+2f,
			-0x1.4p+2f, 0x1.8p+2f, -0x1.8p+2f, 0x1.cp+2f, -0x1.cp+2f,
		},
	};

	/** The bits a code takes by resolution (below 8) and code. */
	inline constexpr int8 CodeBits[][16] = {
		{
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		},
		{
			1, 1, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		},
		{
			2, 2, 2, 2, 2, 2, 3, 3, 0, 0, 0, 0, 0, 0, 0, 0,
		},
		{
			2, 2, 3, 3, 3, 3, 3, 3, 0, 0, 0, 0, 0, 0, 0, 0,
		},
		{
			3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4,
		},
		{
			3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4,
		},
		{
			3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
		},
		{
			3, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
		},
	};

	/** The bits read for a code, by resolution. */
	inline constexpr uint8 CodeWidths[] = {
		0, 2, 3, 3, 4, 4, 4, 4, 5, 6, 7, 8, 9, 10, 11, 12,
	};

	/** A band's resolution by its place on the noise curve, from 3 below it (past the end: 1). */
	inline constexpr uint8 Resolutions[] = {
		14, 14, 14, 14, 14, 14, 13, 13, 13, 13, 13, 13, 12, 12, 12, 12, 12, 12, 11, 11, 11, 11, 11, 11, 10, 10, 10, 10,
		10, 10, 10, 9, 9, 9, 9, 9, 9, 8, 8, 8, 8, 8, 8, 7, 6, 6, 5, 4, 4, 4, 3, 3, 3, 2, 2, 2, 2,
	};

	/** A resolution's quantizing step. */
	inline constexpr float Ranges[] = {
		0.0f, 0x1.555556p-1f, 0x1.99999ap-2f, 0x1.24924ap-2f, 0x1.c71c72p-3f, 0x1.745d18p-3f, 0x1.3b13b2p-3f,
		0x1.111112p-3f, 0x1.08421p-4f, 0x1.041042p-5f, 0x1.020408p-6f, 0x1.010102p-7f, 0x1.00804p-8f, 0x1.00401p-9f,
		0x1.002004p-10f, 0x1.001002p-11f,
	};

	/** A scale factor's gain. */
	inline constexpr float Scales[] = {
		0x1.551a4cp-23f, 0x1.c67f12p-23f, 0x1.2ecafap-22f, 0x1.93737cp-22f, 0x1.0cc922p-21f, 0x1.662388p-21f,
		0x1.dd322p-21f, 0x1.3dea64p-20f, 0x1.a799e2p-20f, 0x1.1a35bep-19f, 0x1.780694p-19f, 0x1.f50766p-19f,
		0x1.4dcb2ap-18f, 0x1.bcc1eap-18f, 0x1.284dfep-17f, 0x1.8ace54p-17f, 0x1.0706b2p-16f, 0x1.5e76f2p-16f,
		0x1.d2f87p-16f, 0x1.371a74p-15f, 0x1.9e8632p-15f, 0x1.1429aap-14f, 0x1.6ff7ep-14f, 0x1.ea4afap-14f,
		0x1.46a41ep-13f, 0x1.b33a2cp-13f, 0x1.21f49ap-12f, 0x1.82589ap-12f, 0x1.0163dap-11f, 0x1.56f474p-11f,
		0x1.c8f6dap-11f, 0x1.306fep-10f, 0x1.95a44cp-10f, 0x1.0e3ec4p-9f, 0x1.68155ep-9f, 0x1.dfc974p-9f, 0x1.3fa45p-8f,
		0x1.a9e6b6p-8f, 0x1.1bbe08p-7f, 0x1.7a1148p-7f, 0x1.f7bfdap-7f, 0x1.4f9b28p-6f, 0x1.bf2c26p-6f, 0x1.29e9ep-5f,
		0x1.8cf322p-5f, 0x1.087452p-4f, 0x1.605e1cp-4f, 0x1.d5818ep-4f, 0x1.38cae6p-3f, 0x1.a0c668p-3f, 0x1.15a98cp-2f,
		0x1.71f75ep-2f, 0x1.ecf482p-2f, 0x1.486a2cp-1f, 0x1.b59728p-1f, 0x1.2387a6p+0f, 0x1.8471a4p+0f, 0x1.02c9a4p+1f,
		0x1.58d12ep+1f, 0x1.cb720ep+1f, 0x1.32171p+2f, 0x1.97d82ap+2f, 0x1.0fb66ap+3f, 0x1.6a09e6p+3f,
	};

	/** The transform's third stage: its rotations' starting vector, and their cosines. */
	inline constexpr float ThirdStageVectors[][4] = {
		{
			-0x1.44cf32p-1f, -0x1.e2b5d4p-2f, -0x1.294062p-2f, -0x1.917a6cp-4f,
		},
		{
			0x1.fd88dap-1f, 0x1.e9f416p-1f, 0x1.c38b3p-1f, 0x1.8bc806p-1f,
		},
	};

	/** The third stage's starting r, p and q, its constant and its two cosines. */
	inline constexpr float ThirdStageScalars[] = {
		-0x1.1c73b4p-1f, -0x1.8f8b84p-3f, -0x1.1517a8p-5f, 0x1.4e7aeap-4f, 0x1.f6297cp-1f, 0x1.a9b662p-1f,
	};

	/** The fourth stage's four vectors, the first two changing sign as they rotate. */
	inline constexpr float FourthStageVectors[][4] = {
		{
			-0x1.b5d1p-2f, -0x1.07387ap-1f, -0x1.30ff8p-1f, -0x1.57d694p-1f,
		},
		{
			-0x1.91f66p-5f, -0x1.2c8106p-3f, -0x1.f19f98p-3f, -0x1.58f9a8p-2f,
		},
		{
			0x1.ff621ep-1f, 0x1.fa7558p-1f, 0x1.f0a7fp-1f, 0x1.e2121p-1f,
		},
		{
			0x1.ced7bp-1f, 0x1.b72834p-1f, 0x1.9b3e04p-1f, 0x1.7b5df2p-1f,
		},
	};

	/** The last stage's eleven runs: the window's four quarters, two rotations of 16, six of 32. */
	inline constexpr float LastStage[] = {
		0x1.6a09ep-11f, 0x1.03077p-9f, 0x1.e18a7p-9f, 0x1.7724dp-8f, 0x1.095012p-7f, 0x1.6104p-7f, 0x1.c25098p-7f,
		0x1.167e2ep-6f, 0x1.507324p-6f, 0x1.8eff7ap-6f, 0x1.d2222p-6f, 0x1.0cef9ap-5f, 0x1.331f88p-5f, 0x1.5ba6b8p-5f,
		0x1.868c86p-5f, 0x1.b3d982p-5f, 0x1.e3975p-5f, 0x1.0ae83cp-4f, 0x1.254826p-4f, 0x1.40f168p-4f, 0x1.5dea44p-4f,
		0x1.7c393cp-4f, 0x1.9be4f6p-4f, 0x1.bcf43ap-4f, 0x1.df6ddap-4f, 0x1.01ac56p-3f, 0x1.145db4p-3f, 0x1.27ce54p-3f,
		0x1.3c0162p-3f, 0x1.50f9e4p-3f, 0x1.66baaap-3f, 0x1.7d4642p-3f, 0x1.949eeap-3f, 0x1.acc67ep-3f, 0x1.c5be6ep-3f,
		0x1.df87a2p-3f, 0x1.fa227p-3f, 0x1.0ac744p-2f, 0x1.18e56ep-2f, 0x1.276ac2p-2f, 0x1.3655dep-2f, 0x1.45a4dep-2f,
		0x1.555556p-2f, 0x1.656444p-2f, 0x1.75ce0cp-2f, 0x1.868e6ep-2f, 0x1.97a07ap-2f, 0x1.a8fe8cp-2f, 0x1.baa25p-2f,
		0x1.cc84b8p-2f, 0x1.de9dfep-2f, 0x1.f0e5aep-2f, 0x1.01a952p-1f, 0x1.0aed94p-1f, 0x1.143a76p-1f, 0x1.1d8a9p-1f,
		0x1.26d84ap-1f, 0x1.301de4p-1f, 0x1.395584p-1f, 0x1.427944p-1f, 0x1.4b834ap-1f, 0x1.546dcep-1f, 0x1.5d333p-1f,
		0x1.65ce0ap-1f, -0x1.6e393cp-1f, -0x1.766ffcp-1f, -0x1.7e6de4p-1f, -0x1.862fp-1f, -0x1.8dafccp-1f,
		-0x1.94ed48p-1f, -0x1.9be4f8p-1f, -0x1.a294dep-1f, -0x1.a8fb8ap-1f, -0x1.af1806p-1f, -0x1.b4e9dcp-1f,
		-0x1.ba710ep-1f, -0x1.bfae0ep-1f, -0x1.c4a1b4p-1f, -0x1.c94d32p-1f, -0x1.cdb21p-1f, -0x1.d1d21cp-1f,
		-0x1.d5af62p-1f, -0x1.d94c22p-1f, -0x1.dcaac4p-1f, -0x1.dfcdcep-1f, -0x1.e2b7dep-1f, -0x1.e56ba2p-1f,
		-0x1.e7ebccp-1f, -0x1.ea3b12p-1f, -0x1.ec5c26p-1f, -0x1.ee51aep-1f, -0x1.f01e4p-1f, -0x1.f1c468p-1f,
		-0x1.f34698p-1f, -0x1.f4a72ep-1f, -0x1.f5e872p-1f, -0x1.f70c9p-1f, -0x1.f8159cp-1f, -0x1.f9059p-1f,
		-0x1.f9de4cp-1f, -0x1.faa196p-1f, -0x1.fb511cp-1f, -0x1.fbee6ep-1f, -0x1.fc7b0cp-1f, -0x1.fcf854p-1f,
		-0x1.fd6798p-1f, -0x1.fdca0ep-1f, -0x1.fe20d8p-1f, -0x1.fe6d06p-1f, -0x1.feaf94p-1f, -0x1.fee96cp-1f,
		-0x1.ff1b6cp-1f, -0x1.ff465cp-1f, -0x1.ff6af6p-1f, -0x1.ff89ecp-1f, -0x1.ffa3dap-1f, -0x1.ffb95ap-1f,
		-0x1.ffcaf2p-1f, -0x1.ffd92p-1f, -0x1.ffe45cp-1f, -0x1.ffed1p-1f, -0x1.fff3ap-1f, -0x1.fff864p-1f,
		-0x1.fffbb4p-1f, -0x1.fffddap-1f, -0x1.ffff1ep-1f, -0x1.ffffbep-1f, -0x1.fffff8p-1f, 0x1.ffd886p-1f,
		0x1.fe9cdap-1f, 0x1.fc2648p-1f, 0x1.f8765p-1f, 0x1.f38f3ap-1f, 0x1.ed740ep-1f, 0x1.e6288ep-1f, 0x1.ddb13cp-1f,
		0x1.d4134ep-1f, 0x1.c954b2p-1f, 0x1.bd7c0ap-1f, 0x1.b090a6p-1f, 0x1.a29a7ap-1f, 0x1.93a224p-1f, 0x1.83b0ep-1f,
		0x1.72d084p-1f, -0x1.92156p-6f, -0x1.2d520ap-4f, -0x1.f564e6p-4f, -0x1.5e2144p-3f, -0x1.c0b826p-3f,
		-0x1.111d26p-2f, -0x1.4135cap-2f, -0x1.708854p-2f, -0x1.9ef794p-2f, -0x1.cc66eap-2f, -0x1.f8ba4ep-2f,
		-0x1.11eb36p-1f, -0x1.26d054p-1f, -0x1.3affa2p-1f, -0x1.4e6cacp-1f, -0x1.610b76p-1f, 0x1.fff622p-1f,
		0x1.ffa72ep-1f, 0x1.ff0956p-1f, 0x1.fe1cbp-1f, 0x1.fce16p-1f, 0x1.fb5798p-1f, 0x1.f97f92p-1f, 0x1.f7599ap-1f,
		0x1.f4e604p-1f, 0x1.f2253p-1f, 0x1.ef178ap-1f, 0x1.ebbd8cp-1f, 0x1.e817bap-1f, 0x1.e426a4p-1f, 0x1.dfeae6p-1f,
		0x1.db6526p-1f, 0x1.d69618p-1f, 0x1.d17e78p-1f, 0x1.cc1f1p-1f, 0x1.c678b4p-1f, 0x1.c08c42p-1f, 0x1.ba5aa6p-1f,
		0x1.b3e4d4p-1f, 0x1.ad2bcap-1f, 0x1.a63092p-1f, 0x1.9ef43ep-1f, 0x1.9777fp-1f, 0x1.8fbccap-1f, 0x1.87c4p-1f,
		0x1.7f8ecep-1f, 0x1.771e76p-1f, 0x1.6e7446p-1f, -0x1.921d2p-7f, -0x1.2d8658p-5f, -0x1.f656e8p-5f, -0x1.5f6dp-4f,
		-0x1.c3785cp-4f, -0x1.139f0cp-3f, -0x1.45576cp-3f, -0x1.76dd9ep-3f, -0x1.a82a02p-3f, -0x1.d934fep-3f,
		-0x1.04fb8p-2f, -0x1.1d3444p-2f, -0x1.35410cp-2f, -0x1.4d1e24p-2f, -0x1.64c7dep-2f, -0x1.7c3a94p-2f,
		-0x1.9372a6p-2f, -0x1.aa6c82p-2f, -0x1.c1249ep-2f, -0x1.d79776p-2f, -0x1.edc196p-2f, -0x1.01cfc8p-1f,
		-0x1.0c9704p-1f, -0x1.1734d6p-1f, -0x1.21a79ap-1f, -0x1.2bedb2p-1f, -0x1.36058cp-1f, -0x1.3fed96p-1f,
		-0x1.49a44ap-1f, -0x1.53282ap-1f, -0x1.5c77bcp-1f, -0x1.659192p-1f, 0x1.fffd88p-1f, 0x1.ffe9ccp-1f,
		0x1.ffc252p-1f, 0x1.ff871ep-1f, 0x1.ff383p-1f, 0x1.fed58ep-1f, 0x1.fe5f3ap-1f, 0x1.fdd53ap-1f, 0x1.fd3792p-1f,
		0x1.fc8646p-1f, 0x1.fbc162p-1f, 0x1.fae8e8p-1f, 0x1.f9fce6p-1f, 0x1.f8fd6p-1f, 0x1.f7ea62p-1f, 0x1.f6c3f8p-1f,
		0x1.f58a2cp-1f, 0x1.f43d08p-1f, 0x1.f2dc9cp-1f, 0x1.f168f6p-1f, 0x1.efe22p-1f, 0x1.ee482ep-1f, 0x1.ec9b2ep-1f,
		0x1.eadb2ep-1f, 0x1.e90844p-1f, 0x1.e7227ep-1f, 0x1.e529fp-1f, 0x1.e31eaep-1f, 0x1.e100ccp-1f, 0x1.ded06p-1f,
		0x1.dc8d7cp-1f, 0x1.da383ap-1f, 0x1.d7d0bp-1f, 0x1.d556f6p-1f, 0x1.d2cb22p-1f, 0x1.d02d5p-1f, 0x1.cd7d98p-1f,
		0x1.cabc16p-1f, 0x1.c7e8e6p-1f, 0x1.c5042p-1f, 0x1.c20de4p-1f, 0x1.bf064ep-1f, 0x1.bbed7cp-1f, 0x1.b8c38ep-1f,
		0x1.b588ap-1f, 0x1.b23cd4p-1f, 0x1.aee04cp-1f, 0x1.ab7326p-1f, 0x1.a7f586p-1f, 0x1.a4678cp-1f, 0x1.a0c95ep-1f,
		0x1.9d1b2p-1f, 0x1.995cf2p-1f, 0x1.958efep-1f, 0x1.91b166p-1f, 0x1.8dc454p-1f, 0x1.89c7eap-1f, 0x1.85bc52p-1f,
		0x1.81a1b4p-1f, 0x1.7d7836p-1f, 0x1.794006p-1f, 0x1.74f948p-1f, 0x1.70a42cp-1f, 0x1.6c40d8p-1f, -0x1.921f1p-8f,
		-0x1.2d936cp-6f, -0x1.f69374p-6f, -0x1.5fc00ep-5f, -0x1.c428d2p-5f, -0x1.144014p-4f, -0x1.466118p-4f,
		-0x1.787586p-4f, -0x1.aa7b72p-4f, -0x1.dc70ecp-4f, -0x1.072a04p-3f, -0x1.20116ep-3f, -0x1.38edbcp-3f,
		-0x1.51bdf8p-3f, -0x1.6a813p-3f, -0x1.83366ep-3f, -0x1.9bdccp-3f, -0x1.b4732ep-3f, -0x1.ccf8ccp-3f,
		-0x1.e56ca2p-3f, -0x1.fdcdc2p-3f, -0x1.0b0d9cp-2f, -0x1.172a0ep-2f, -0x1.233bbap-2f, -0x1.2f422ep-2f,
		-0x1.3b3cfp-2f, -0x1.472b8ap-2f, -0x1.530d88p-2f, -0x1.5ee274p-2f, -0x1.6aa9d8p-2f, -0x1.76634p-2f,
		-0x1.820e3cp-2f, -0x1.8daa52p-2f, -0x1.993716p-2f, -0x1.a4b412p-2f, -0x1.b020d6p-2f, -0x1.bb7cf2p-2f,
		-0x1.c6c7f4p-2f, -0x1.d2016ep-2f, -0x1.dd28f2p-2f, -0x1.e83e0ep-2f, -0x1.f3405ap-2f, -0x1.fe2f64p-2f,
		-0x1.048562p-1f, -0x1.09e908p-1f, -0x1.0f426cp-1f, -0x1.14915ap-1f, -0x1.19d5ap-1f, -0x1.1f0f08p-1f,
		-0x1.243d6p-1f, -0x1.296072p-1f, -0x1.2e780ep-1f, -0x1.3384p-1f, -0x1.388418p-1f, -0x1.3d7824p-1f,
		-0x1.425ff2p-1f, -0x1.473b52p-1f, -0x1.4c0a14p-1f, -0x1.50cc0ap-1f, -0x1.558104p-1f, -0x1.5a28d2p-1f,
		-0x1.5ec34ap-1f, -0x1.63503ap-1f, -0x1.67cf78p-1f,
	};

}
