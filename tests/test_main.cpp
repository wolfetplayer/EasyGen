#include "easygen/core/map_parser.hpp"
#include "easygen/core/map_report.hpp"

#include <filesystem>
#include <iostream>
#include <string>

#ifndef EASYGEN_FIXTURE_DIR
#define EASYGEN_FIXTURE_DIR "tests/fixtures"
#endif

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line)
	{
		if (!condition)
		{
			std::cerr << "test_main.cpp:" << line << ": check failed: " << expression << '\n';
			++failures;
		}
	}

	std::filesystem::path fixture(const char* name)
	{
		return std::filesystem::path(EASYGEN_FIXTURE_DIR) / name;
	}

	void testClassic()
	{
		const easygen::Map map = easygen::parseMapFile(fixture("classic.map"));
		check(map.entities.size() == 4, "map.entities.size() == 4", __LINE__);
		check(map.warnings.empty(), "map.warnings.empty()", __LINE__);
		check(map.entities[0].classname() == "worldspawn", "worldspawn", __LINE__);
		check(map.entities[0].find("message") != nullptr && *map.entities[0].find("message") == "classic { } test", "quoted braces", __LINE__);
		check(map.entities[0].brushes.size() == 1, "worldspawn brush count", __LINE__);
		check(map.entities[0].brushes[0].planes.size() == 4, "classic plane count", __LINE__);
		check(map.entities[0].brushes[0].planes[0].texture == "common/terrain", "classic texture", __LINE__);
		check(map.entities[1].brushes.size() == 1, "terrain brush count", __LINE__);
		check(map.entities[2].patches.size() == 1, "patch count", __LINE__);
		check(map.entities[2].patches[0].width == 3, "patch width", __LINE__);
		check(map.entities[2].patches[0].height == 3, "patch height", __LINE__);
		check(map.entities[2].patches[0].controlPoints.size() == 9, "patch points", __LINE__);
		check(map.entities[3].classname() == "misc_model", "misc_model", __LINE__);

		const easygen::MapReport report = easygen::buildReport(map, "classic.map", 100, 10);
		check(report.entities == 4, "report entities", __LINE__);
		check(report.worldspawn == 1, "report worldspawn", __LINE__);
		check(report.terrainEntities == 1, "report terrain entities", __LINE__);
		check(report.classicBrushes == 2, "report classic brushes", __LINE__);
		check(report.patchDef2 == 1, "report patchDef2", __LINE__);
		check(report.modelEntities == 1, "report models", __LINE__);
		check(report.classnames.at("func_group") == 2, "report func_group", __LINE__);

		const std::string text = easygen::formatReport(report);
		check(text.find("Terrain entities: 1") != std::string::npos, "human report terrain", __LINE__);
		const std::string json = easygen::formatReportJson(report);
		check(json.find("\"terrain_entities\": 1") != std::string::npos, "json report terrain", __LINE__);
		check(json.find("\"func_group\": 2") != std::string::npos, "json report classname", __LINE__);
	}

	void testBrushDef()
	{
		const easygen::Map map = easygen::parseMapFile(fixture("brushdef.map"));
		check(map.entities.size() == 1, "brushdef entities", __LINE__);
		check(map.warnings.empty(), "brushdef warnings", __LINE__);
		check(map.entities[0].brushes.size() == 3, "brushdef brush count", __LINE__);
		check(map.entities[0].brushes[0].syntax == easygen::BrushSyntax::BrushDef, "brushDef syntax", __LINE__);
		check(map.entities[0].brushes[1].syntax == easygen::BrushSyntax::BrushDef2, "brushDef2 syntax", __LINE__);
		check(map.entities[0].brushes[2].syntax == easygen::BrushSyntax::BrushDef3, "brushDef3 syntax", __LINE__);
		check(map.entities[0].brushes[0].planes.size() == 2, "brushDef planes", __LINE__);
		check(map.entities[0].brushes[0].planes[0].texture == "common/terrain", "brushDef texture", __LINE__);

		const easygen::MapReport report = easygen::buildReport(map, "brushdef.map", 0, 0);
		check(report.brushDefBrushes == 1, "report brushDef", __LINE__);
		check(report.brushDef2Brushes == 1, "report brushDef2", __LINE__);
		check(report.brushDef3Brushes == 1, "report brushDef3", __LINE__);
	}

	void testPatchDef3()
	{
		const easygen::Map map = easygen::parseMapFile(fixture("patchdef3.map"));
		check(map.entities.size() == 1, "patchdef3 entities", __LINE__);
		check(map.warnings.empty(), "patchdef3 warnings", __LINE__);
		check(map.entities[0].patches.size() == 1, "patchdef3 patch count", __LINE__);
		const easygen::Patch& patch = map.entities[0].patches[0];
		check(patch.syntax == easygen::PatchSyntax::PatchDef3, "patchdef3 syntax", __LINE__);
		check(patch.shader == "props/barrel", "patchdef3 shader", __LINE__);
		check(patch.width == 3 && patch.height == 3, "patchdef3 size", __LINE__);
		check(patch.controlPoints.size() == 9, "patchdef3 points", __LINE__);
		check(patch.controlPoints.front().position.x == 0.0, "patchdef3 first x", __LINE__);
		check(patch.controlPoints.back().position.x == 2.0, "patchdef3 last x", __LINE__);
	}

	void testUnknown()
	{
		const easygen::Map map = easygen::parseMapFile(fixture("unknown.map"));
		check(map.entities.size() == 1, "unknown entities", __LINE__);
		check(map.warnings.size() == 1, "unknown warnings", __LINE__);
		check(map.warnings[0].find("unsupported block 'foo'") != std::string::npos, "unknown warning text", __LINE__);
	}

	void testBroken()
	{
		bool caught = false;
		try
		{
			(void)easygen::parseMapFile(fixture("broken.map"));
		}
		catch (const easygen::MapParseError& error)
		{
			caught = error.line() > 0;
		}
		check(caught, "broken map throws MapParseError", __LINE__);
	}
}

int main()
{
	testClassic();
	testBrushDef();
	testPatchDef3();
	testUnknown();
	testBroken();

	if (failures != 0)
	{
		std::cerr << failures << " test(s) failed\n";
		return 1;
	}

	std::cout << "all tests passed\n";
	return 0;
}
