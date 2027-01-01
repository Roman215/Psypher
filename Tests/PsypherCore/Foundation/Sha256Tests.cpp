#include "Foundation/Sha256.h"

#include <catch_amalgamated.hpp>

#include <string_view>
#include <vector>

using namespace Psypher;

namespace
{
	std::span<const uint8> Bytes(std::string_view Text)
	{
		return {reinterpret_cast<const uint8*>(Text.data()), Text.size()};
	}
}

TEST_CASE("SHA-256 gives FIPS 180-4's digests", "[Foundation]")
{
	CHECK(FSha256::ToHex(FSha256::Hash(Bytes(""))) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
	CHECK(FSha256::ToHex(FSha256::Hash(Bytes("abc"))) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
	CHECK(FSha256::ToHex(FSha256::Hash(Bytes("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")))
		== "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");

	FSha256 Million;
	const std::vector<uint8> Thousand(1000, 'a');
	for (int32 Part = 0; Part < 1000; ++Part)
	{
		Million.Update(Thousand);
	}
	CHECK(FSha256::ToHex(Million.Finish()) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

TEST_CASE("HMAC-SHA-256 gives RFC 4231's codes, a key longer than a block hashed first", "[Foundation]")
{
	const std::vector<uint8> Twenty(20, 0x0B);
	CHECK(FSha256::ToHex(FSha256::Hmac(Twenty, Bytes("Hi There"))) == "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7");
	CHECK(FSha256::ToHex(FSha256::Hmac(Bytes("Jefe"), Bytes("what do ya want for nothing?")))
		== "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
	const std::vector<uint8> Long(131, 0xAA);
	CHECK(FSha256::ToHex(FSha256::Hmac(Long, Bytes("Test Using Larger Than Block-Size Key - Hash Key First")))
		== "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54");
}
