#include "easygen/core/map_parser.hpp"
#include "easygen/core/map_report.hpp"
#include "easygen/core/math.hpp"
#include "easygen/core/reference_mesh.hpp"
#include "easygen/core/terrain.hpp"
#include "easygen/core/texture_library.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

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

	std::vector<unsigned char> readBinary(const std::filesystem::path& path)
	{
		std::ifstream file(path, std::ios::binary);
		return std::vector<unsigned char>(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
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

	void testReferenceMesh()
	{
		const easygen::Map map = easygen::parseMapFile(fixture("cube.map"));
		const easygen::ReferenceMesh mesh = easygen::buildReferenceMesh(map);
		check(mesh.brushTriangles == 12, "cube brush triangles", __LINE__);
		check(mesh.triangles.size() == 12, "cube triangle count", __LINE__);
		check(mesh.skippedBrushes == 0, "cube skipped brushes", __LINE__);
		check(mesh.utilityTriangles == 10, "cube utility triangles", __LINE__);
		check(std::fabs(mesh.minBounds.x) < 1e-6, "cube min x", __LINE__);
		check(std::fabs(mesh.maxBounds.x - 64.0) < 1e-6, "cube max x", __LINE__);
		check(std::fabs(mesh.maxBounds.z - 64.0) < 1e-6, "cube max z", __LINE__);
		check(std::fabs(mesh.floorHeight - 64.0) < 1e-6, "cube floor height", __LINE__);
		check(easygen::isUtilityShader("common/caulk"), "caulk is utility", __LINE__);
		check(easygen::isUtilityShader("skies/sky_dark"), "sky is utility", __LINE__);
		check(!easygen::isUtilityShader("wood/wood_m05a"), "wood is not utility", __LINE__);
	}

	void testTerrain()
	{
		easygen::Terrain terrain;
		terrain.reset(2, 2, 0.0, 0.0, 128.0, 128.0, 10.0);
		check(terrain.valid(), "terrain valid", __LINE__);
		check(std::fabs(terrain.heightAt(0, 0) - 10.0) < 1e-6, "terrain base height", __LINE__);
		terrain.setHeight(1, 1, 20.0);
		check(std::fabs(terrain.heightAt(1, 1) - 20.0) < 1e-6, "terrain set height", __LINE__);

		easygen::Terrain fitted;
		fitted.fitToBounds(easygen::Vec3{ 0.0, 0.0, 0.0 }, easygen::Vec3{ 1000.0, 500.0, 0.0 }, 0.0, 4, 2);
		check(fitted.cellsX() == 4 && fitted.cellsY() == 2, "terrain fit cells", __LINE__);

		easygen::Vec3 hit;
		const easygen::Ray ray{ easygen::Vec3{ 64.0, 64.0, 500.0 }, easygen::Vec3{ 0.0, 0.0, -1.0 } };
		check(terrain.raycast(ray, hit), "terrain raycast", __LINE__);
		check(hit.z > 9.0 && hit.z < 21.0, "terrain raycast height", __LINE__);

		easygen::Terrain sculpted;
		sculpted.reset(8, 8, 0.0, 0.0, 512.0, 512.0, 0.0);
		sculpted.sculpt(easygen::Vec3{ 256.0, 256.0, 0.0 }, 160.0, 2.0, easygen::SculptTool::Raise, 0.1);
		check(sculpted.maxHeight() > 0.0, "terrain raise", __LINE__);

		easygen::TerrainMaterial material = easygen::defaultTerrainMaterial();
		material.layers.resize(2);
		material.layers[0].texture = "textures/test/grass.tga";
		material.layers[0].color = { 1.0f, 0.0f, 0.0f };
		material.layers[1].texture = "textures/test/rock.tga";
		material.layers[1].color = { 0.0f, 1.0f, 0.0f };
		terrain.paintLayer(easygen::Vec3{ 0.0, 0.0, 10.0 }, 32.0, 1);
		check(terrain.layerAt(0, 0) == 1, "terrain paint layer", __LINE__);
		check(terrain.layerAt(2, 2) == 0, "terrain default layer", __LINE__);

		easygen::TerrainExportOptions options;
		options.topShader = "common/terrain";
		options.shaderBase = "test/terrain";
		options.alphamap = "maps/test_alpha.pcx";
		options.layers = 2;
		std::string error;
		const std::filesystem::path output = std::filesystem::temp_directory_path() / "easygen-terrain-export-test.map";
		check(easygen::exportTerrainMap(terrain, output.string(), options, error), "terrain export", __LINE__);

		const easygen::Map exported = easygen::parseMapFile(output);
		check(exported.entities.size() == 2, "export entity count", __LINE__);
		check(exported.entities[0].classname() == "worldspawn", "export worldspawn", __LINE__);
		check(exported.entities[1].classname() == "func_group", "export terrain group", __LINE__);
		check(exported.entities[1].find("terrain") != nullptr && *exported.entities[1].find("terrain") == "1", "export terrain flag", __LINE__);
		check(exported.entities[1].find("shader") != nullptr && *exported.entities[1].find("shader") == "test/terrain", "export shader key", __LINE__);
		check(exported.entities[1].find("alphamap") != nullptr && *exported.entities[1].find("alphamap") == "maps/test_alpha.pcx", "export alphamap key", __LINE__);
		check(exported.entities[1].find("layers") != nullptr && *exported.entities[1].find("layers") == "2", "export layers key", __LINE__);
		check(exported.entities[0].find("vertexremapshader0") != nullptr, "export vertex remap", __LINE__);
		check(exported.entities[1].brushes.size() == 8, "export brush count", __LINE__);
		check(exported.entities[1].brushes[0].planes.size() == 5, "export brush planes", __LINE__);
		check(exported.entities[1].brushes[0].planes[0].texture == "common/terrain", "export top shader", __LINE__);
		check(exported.warnings.empty(), "export warnings", __LINE__);
		std::filesystem::remove(output);

		const std::filesystem::path materialRoot = std::filesystem::temp_directory_path() / "easygen-material-test";
		std::filesystem::remove_all(materialRoot);
		check(easygen::exportTerrainMaterial(terrain, material, options, materialRoot.string(), "test.shader", error), "material export", __LINE__);

		const std::vector<unsigned char> pcx = readBinary(materialRoot / "maps" / "test_alpha.pcx");
		check(pcx.size() > 128 + 768, "pcx size", __LINE__);
		check(pcx[0] == 0x0A && pcx[2] == 1 && pcx[3] == 8, "pcx header", __LINE__);
		check((pcx[8] | (pcx[9] << 8)) == 2 && (pcx[10] | (pcx[11] << 8)) == 2, "pcx dimensions", __LINE__);

		const std::size_t bytesPerLine = static_cast<std::size_t>(pcx[66] | (pcx[67] << 8));
		std::size_t          pos = 128;
		std::vector<std::vector<unsigned char>> rows;
		for (int y = 0; y < 3; ++y)
		{
			std::vector<unsigned char> row;
			while (row.size() < bytesPerLine && pos < pcx.size())
			{
				const unsigned char value = pcx[pos++];
				if (value >= 0xC0)
				{
					const int run = value & 0x3F;
					const unsigned char pixel = pcx[pos++];
					for (int i = 0; i < run; ++i)
					{
						row.push_back(pixel);
					}
				}
				else
				{
					row.push_back(value);
				}
			}
			rows.push_back(row);
		}
		check(pos < pcx.size() && pcx[pos] == 0x0C, "pcx palette marker", __LINE__);
		++pos;
		check(pcx.size() >= pos + 768, "pcx palette size", __LINE__);
		check(pcx[pos] == 255 && pcx[pos + 1] == 0 && pcx[pos + 2] == 0, "pcx palette color 0", __LINE__);
		check(pcx[pos + 3] == 0 && pcx[pos + 4] == 255 && pcx[pos + 5] == 0, "pcx palette color 1", __LINE__);
		check(rows[0][0] == 0, "pcx top row", __LINE__);
		check(rows[2][0] == 1, "pcx bottom row", __LINE__);

		const std::vector<unsigned char> shaderBytes = readBinary(materialRoot / "scripts" / "test.shader");
		const std::string shaderText(shaderBytes.begin(), shaderBytes.end());
		check(shaderText.find("textures/test/terrain_0") != std::string::npos, "shader layer 0", __LINE__);
		check(shaderText.find("textures/test/terrain_0to1") != std::string::npos, "shader blend", __LINE__);
		check(shaderText.find("textures/test/terrain.vertex") != std::string::npos, "shader vertex", __LINE__);
		check(shaderText.find("blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA") != std::string::npos, "shader blend func", __LINE__);
		std::filesystem::remove_all(materialRoot);
	}

	void testTextureLibrary()
	{
		const std::filesystem::path root = std::filesystem::temp_directory_path() / "easygen-texture-test";
		std::filesystem::remove_all(root);
		std::filesystem::create_directories(root / "textures" / "test");
		const std::filesystem::path file = root / "textures" / "test" / "tex.tga";
		const unsigned char header[18] = {
			0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			2, 0, 2, 0, 24, 0
		};
		const unsigned char pixels[12] = {
			0, 0, 255,
			0, 255, 0,
			255, 0, 0,
			255, 255, 255
		};
		std::ofstream out(file, std::ios::binary);
		out.write(reinterpret_cast<const char*>(header), sizeof(header));
		out.write(reinterpret_cast<const char*>(pixels), sizeof(pixels));
		out.close();

		easygen::TextureLibrary library;
		library.addSearchRoot(root);
		const auto image = library.load("test/tex");
		check(image != nullptr, "texture load", __LINE__);
		check(image && image->width == 2 && image->height == 2, "texture size", __LINE__);
		check(image && image->rgba.size() == 16, "texture rgba size", __LINE__);
		check(image && image->source == "textures/test/tex.tga", "texture source", __LINE__);
		bool hasRed = false;
		if (image)
		{
			for (std::size_t i = 0; i + 3 < image->rgba.size(); i += 4)
			{
				if (image->rgba[i] == 255 && image->rgba[i + 1] == 0 && image->rgba[i + 2] == 0)
				{
					hasRed = true;
				}
			}
		}
		check(hasRed, "texture red pixel", __LINE__);
		std::filesystem::remove_all(root);
	}
}

int main()
{
	testClassic();
	testBrushDef();
	testPatchDef3();
	testUnknown();
	testBroken();
	testReferenceMesh();
	testTerrain();
	testTextureLibrary();

	if (failures != 0)
	{
		std::cerr << failures << " test(s) failed\n";
		return 1;
	}

	std::cout << "all tests passed\n";
	return 0;
}
