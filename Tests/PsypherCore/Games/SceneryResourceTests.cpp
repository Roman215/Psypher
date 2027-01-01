#include "Games/SceneryResources.h"

#include <catch_amalgamated.hpp>

using namespace Psypher;

TEST_CASE("Scenery resolves animation and picture names with their respective HD prefixes", "[GameFiles]")
{
	FItemTree Tree;
	FItemSprite Sprite{};
	Sprite.MbsResID = 0;
	Sprite.FtxResID = 1;
	Tree.Resources = {"Area/sub/RE_One_RE_Two.mbs", "Character/mixed/CHARACTER/Some.ftx"};
	auto Paths = SceneryResources(Tree, Sprite);
	CHECK(Paths.Animation == "AREA/REHD_TWO.MBS");
	CHECK(Paths.Picture == "CHARACTER/HD_SOME.FTX");
	Tree.Resources = {"areaX/test", "Area\\RE_A.ftx"};
	Paths = SceneryResources(Tree, Sprite);
	CHECK(Paths.Animation == "AREA/REHD_AREAX/TEST");
	CHECK(Paths.Picture == "AREA/HD_AREA\\RE_A.FTX");
	Tree.Resources = {"Area/\x83\x61_x", "Elsewhere/Mixed.ftx"};
	Paths = SceneryResources(Tree, Sprite);
	CHECK(Paths.Animation == "AREA/REHD_\x83\x61_X");
	CHECK(Paths.Picture == "Elsewhere/Mixed.ftx");
	Tree.Resources = {"Area/" + std::string(300,'a'), std::string(300,'b')};
	Paths = SceneryResources(Tree, Sprite);
	CHECK(Paths.Animation == "AREA/REHD_" + std::string(248,'A'));
	CHECK(Paths.Picture == std::string(259,'b'));
	Sprite.MbsResID = 0xffff;
	Sprite.FtxResID = 7;
	Paths = SceneryResources(Tree, Sprite);
	CHECK(Paths.Animation.empty());
	CHECK(Paths.Picture.empty());
}
