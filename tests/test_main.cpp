#include "easygen/core/map_parser.hpp"
#include "easygen/core/map_report.hpp"
#include "easygen/core/math.hpp"
#include "easygen/core/image_io.hpp"
#include "easygen/core/mdf.hpp"
#include "easygen/core/model.hpp"
#include "easygen/core/modifier.hpp"
#include "easygen/core/project.hpp"
#include "easygen/core/reference_mesh.hpp"
#include "easygen/core/terrain.hpp"
#include "easygen/core/terrain_import.hpp"
#include "easygen/core/texture_library.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>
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
		easygen::Terrain flattened;
		flattened.reset(8, 8, 0.0, 0.0, 512.0, 512.0, 0.0);
		flattened.sculpt(easygen::Vec3{ 256.0, 256.0, 0.0 }, 160.0, 20.0, easygen::SculptTool::Flatten, 0.1, 5.0, true, 2.0);
		check(std::fabs(flattened.heightAt(4, 4) - 5.0) < 1e-6, "terrain flatten height", __LINE__);
		easygen::Terrain noisy;
		noisy.reset(8, 8, 0.0, 0.0, 512.0, 512.0, 0.0);
		noisy.sculpt(easygen::Vec3{ 256.0, 256.0, 0.0 }, 160.0, 2.0, easygen::SculptTool::Noise, 0.1);
		check(noisy.maxHeight() > 0.0 && noisy.minHeight() < 0.0, "terrain noise brush", __LINE__);
		check(std::fabs(noisy.heightAt(0, 0)) < 1e-6, "terrain noise brush stays inside radius", __LINE__);
		easygen::Terrain noisyAgain;
		noisyAgain.reset(8, 8, 0.0, 0.0, 512.0, 512.0, 0.0);
		noisyAgain.sculpt(easygen::Vec3{ 256.0, 256.0, 0.0 }, 160.0, 2.0, easygen::SculptTool::Noise, 0.1);
		check(std::fabs(noisy.heightAt(4, 4) - noisyAgain.heightAt(4, 4)) < 1e-9, "terrain noise brush deterministic", __LINE__);
		easygen::Terrain terraced;
		terraced.reset(8, 8, 0.0, 0.0, 512.0, 512.0, 0.0);
		terraced.setHeight(4, 4, 27.0);
		terraced.sculpt(easygen::Vec3{ 256.0, 256.0, 0.0 }, 160.0, 20.0, easygen::SculptTool::Terrace, 0.1, 0.0, false, 2.0, false, 0.0, 0.0, 10.0);
		check(std::fabs(terraced.heightAt(4, 4) - 30.0) < 1e-6, "terrain terrace brush", __LINE__);
		easygen::Terrain setHeight;
		setHeight.reset(8, 8, 0.0, 0.0, 512.0, 512.0, 0.0);
		setHeight.sculpt(easygen::Vec3{ 256.0, 256.0, 0.0 }, 160.0, 2.0, easygen::SculptTool::SetHeight, 0.1, 50.0, true);
		check(std::fabs(setHeight.heightAt(4, 4) - 50.0) < 1e-6, "terrain set height brush", __LINE__);
		easygen::Terrain inflated;
		inflated.reset(8, 8, 0.0, 0.0, 512.0, 512.0, 0.0);
		inflated.sculpt(easygen::Vec3{ 256.0, 256.0, 0.0 }, 160.0, 2.0, easygen::SculptTool::Inflate, 0.1);
		check(inflated.maxHeight() > 0.0, "terrain inflate brush", __LINE__);
		easygen::Terrain pinched;
		pinched.reset(8, 8, 0.0, 0.0, 512.0, 512.0, 0.0);
		pinched.sculpt(easygen::Vec3{ 256.0, 256.0, 0.0 }, 160.0, 2.0, easygen::SculptTool::Pinch, 0.1);
		check(pinched.minHeight() < 0.0, "terrain pinch brush", __LINE__);
		easygen::Terrain erodedBrush;
		erodedBrush.reset(8, 8, 0.0, 0.0, 512.0, 512.0, 0.0);
		erodedBrush.setHeight(4, 4, 100.0);
		erodedBrush.sculpt(easygen::Vec3{ 256.0, 256.0, 0.0 }, 160.0, 8.0, easygen::SculptTool::Erosion, 0.1);
		check(erodedBrush.maxHeight() < 100.0, "terrain erosion brush", __LINE__);
		easygen::Terrain ridge;
		ridge.reset(8, 8, 0.0, 0.0, 512.0, 512.0, 0.0);
		ridge.sculpt(easygen::Vec3{ 256.0, 256.0, 0.0 }, 160.0, 2.0, easygen::SculptTool::Ridge, 0.1);
		check(ridge.maxHeight() > 0.0, "terrain ridge brush", __LINE__);
		easygen::Terrain carve;
		carve.reset(8, 8, 0.0, 0.0, 512.0, 512.0, 0.0);
		carve.sculpt(easygen::Vec3{ 256.0, 256.0, 0.0 }, 160.0, 2.0, easygen::SculptTool::Carve, 0.1);
		check(carve.minHeight() < 0.0, "terrain carve brush", __LINE__);
		easygen::Terrain masked;
		masked.reset(8, 8, 0.0, 0.0, 512.0, 512.0, 0.0);
		masked.sculpt(easygen::Vec3{ 256.0, 256.0, 0.0 }, 160.0, 2.0, easygen::SculptTool::Raise, 0.1, 0.0, false, 2.0, false, 0.0, 0.0, 32.0, true, 45.0, 90.0);
		check(masked.maxHeight() == 0.0, "terrain slope mask blocks flat ground", __LINE__);
		masked.sculpt(easygen::Vec3{ 256.0, 256.0, 0.0 }, 160.0, 2.0, easygen::SculptTool::Raise, 0.1, 0.0, false, 2.0, false, 0.0, 0.0, 32.0, true, 0.0, 10.0);
		check(masked.maxHeight() > 0.0, "terrain slope mask allows flat ground", __LINE__);
		easygen::Terrain softPainted;
		softPainted.reset(8, 8, 0.0, 0.0, 512.0, 512.0, 0.0);
		softPainted.paintLayer(easygen::Vec3{ 256.0, 256.0, 0.0 }, 160.0, 1, 1.0);
		int softInside = 0;
		int softPaintedCount = 0;
		for (int y = 0; y <= 8; ++y)
		{
			for (int x = 0; x <= 8; ++x)
			{
				const double dx = x * 64.0 - 256.0;
				const double dy = y * 64.0 - 256.0;
				if (dx * dx + dy * dy < 160.0 * 160.0)
				{
					++softInside;
					if (softPainted.layerAt(x, y) == 1)
					{
						++softPaintedCount;
					}
				}
			}
		}
		check(softPaintedCount > 0 && softPaintedCount < softInside, "terrain soft paint dithers edge", __LINE__);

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
		std::filesystem::create_directories(root / "models");
		std::filesystem::copy_file(file, root / "models" / "ignored.tga");
		std::filesystem::create_directories(root / "models" / "test");
		std::filesystem::copy_file(file, root / "models" / "test" / "tree.tga");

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
		const std::vector<std::string> listed = library.listTextures();
		check(listed.size() == 1 && listed[0] == "textures/test/tex", "texture list", __LINE__);
		easygen::TextureLibrary texturesFolderLibrary;
		texturesFolderLibrary.addSearchRoot(root / "textures");
		const auto directImage = texturesFolderLibrary.load("test/tex");
		check(directImage != nullptr, "texture load from textures folder root", __LINE__);
		const auto normalizedImage = texturesFolderLibrary.load("textures/test/tex");
		check(normalizedImage != nullptr, "texture load from textures folder root with prefix", __LINE__);
		const auto modelImage = library.load("models/test/tree");
		check(modelImage != nullptr, "texture load from models path", __LINE__);
		const std::vector<std::string> listedFromTexturesFolder = texturesFolderLibrary.listTextures();
		check(listedFromTexturesFolder.size() == 1 && listedFromTexturesFolder[0] == "test/tex",
			"texture list from textures folder root", __LINE__);
		std::filesystem::remove_all(root);
	}

	void testHeightmap()
	{
		easygen::Terrain terrain;
		terrain.reset(3, 2, 0.0, 0.0, 384.0, 256.0, 0.0);
		for (int y = 0; y <= terrain.cellsY(); ++y)
		{
			for (int x = 0; x <= terrain.cellsX(); ++x)
			{
				terrain.setHeight(x, y, -32.0 + static_cast<double>(x * 17 + y * 23));
			}
		}

		const std::filesystem::path path = std::filesystem::temp_directory_path() / "easygen-heightmap-test.bmp";
		std::string error;
		check(easygen::exportHeightmapBmp(terrain, path.string(), -64.0, 128.0, error), "heightmap export", __LINE__);
		const std::vector<unsigned char> bytes = readBinary(path);
		check(bytes.size() > 54 && bytes[0] == 'B' && bytes[1] == 'M', "heightmap BMP header", __LINE__);

		easygen::Terrain imported;
		imported.reset(3, 2, 0.0, 0.0, 384.0, 256.0, 0.0);
		easygen::HeightmapImportOptions options;
		options.minHeight = -64.0;
		options.maxHeight = 128.0;
		check(easygen::importHeightmapBmp(imported, path.string(), options, error), "heightmap import", __LINE__);
		for (int y = 0; y <= terrain.cellsY(); ++y)
		{
			for (int x = 0; x <= terrain.cellsX(); ++x)
			{
				check(std::fabs(terrain.heightAt(x, y) - imported.heightAt(x, y)) < 1.0, "heightmap roundtrip", __LINE__);
			}
		}

		easygen::Terrain resized;
		resized.reset(1, 1, 0.0, 0.0, 100.0, 100.0, 0.0);
		options.resizeToImage = true;
		check(easygen::importHeightmapBmp(resized, path.string(), options, error), "heightmap resize import", __LINE__);
		check(resized.cellsX() == 3 && resized.cellsY() == 2, "heightmap resize dimensions", __LINE__);
		easygen::Terrain mapped;
		mapped.reset(1, 1, 0.0, 0.0, 128.0, 128.0, 0.0);
		easygen::HeightmapImportOptions mappedOptions;
		mappedOptions.minHeight = -10.0;
		mappedOptions.maxHeight = 10.0;
		mappedOptions.targetCellsX = 4;
		mappedOptions.targetCellsY = 3;
		mappedOptions.verticalScale = 2.0;
		mappedOptions.clipMin = 0.2;
		mappedOptions.clipMax = 0.8;
		mappedOptions.smoothingPasses = 2;
		check(easygen::importHeightmapBmp(mapped, path.string(), mappedOptions, error), "heightmap mapped import", __LINE__);
		check(mapped.cellsX() == 4 && mapped.cellsY() == 3, "heightmap mapped dimensions", __LINE__);
		check(mapped.maxHeight() <= 30.0 + 1e-6 && mapped.minHeight() >= -10.0 - 1e-6, "heightmap mapped range", __LINE__);
		std::filesystem::remove(path);
	}

	void testAlphamap()
	{
		easygen::Terrain terrain;
		terrain.reset(2, 1, 0.0, 0.0, 256.0, 128.0, 0.0);
		easygen::TerrainMaterial material;
		material.layers.resize(2);
		material.layers[0].name = "Ground";
		material.layers[0].texture = "textures/test/ground";
		material.layers[0].color = { 1.0f, 0.0f, 0.0f };
		material.layers[1].name = "Rock";
		material.layers[1].texture = "textures/test/rock";
		material.layers[1].color = { 0.0f, 1.0f, 0.0f };
		terrain.setLayer(0, 0, 0);
		terrain.setLayer(1, 0, 1);
		terrain.setLayer(2, 0, 0);
		terrain.setLayer(0, 1, 1);
		terrain.setLayer(1, 1, 1);
		terrain.setLayer(2, 1, 0);

		const std::filesystem::path path = std::filesystem::temp_directory_path() / "easygen-alphamap-test.pcx";
		std::string error;
		check(easygen::exportAlphamapPcx(terrain, material, path.string(), error), "alphamap export", __LINE__);

		easygen::Terrain importedTerrain;
		importedTerrain.reset(2, 1, 0.0, 0.0, 256.0, 128.0, 0.0);
		easygen::TerrainMaterial importedMaterial;
		importedMaterial.layers.resize(2);
		check(easygen::importAlphamapPcx(importedTerrain, importedMaterial, path.string(), 8, error), "alphamap import", __LINE__);
		for (int y = 0; y <= terrain.cellsY(); ++y)
		{
			for (int x = 0; x <= terrain.cellsX(); ++x)
			{
				check(terrain.layerAt(x, y) == importedTerrain.layerAt(x, y), "alphamap roundtrip", __LINE__);
			}
		}
		check(std::fabs(importedMaterial.layers[0].color[0] - 1.0f) < 0.01f, "alphamap palette red", __LINE__);
		check(std::fabs(importedMaterial.layers[1].color[1] - 1.0f) < 0.01f, "alphamap palette green", __LINE__);
		std::filesystem::remove(path);
	}

	void testProject()
	{
		easygen::Project project;
		project.terrain.reset(2, 2, -128.0, -128.0, 128.0, 128.0, 0.0);
		project.terrain.setHeight(1, 1, 24.0);
		project.terrain.setLayer(2, 2, 1);
		project.terrain.swapDiagonal(0, 0);
		project.terrain.setTriangleExcluded(1, 1, 1, true);
		project.material.layers.resize(2);
		project.material.layers[0].name = "Ground";
		project.material.layers[0].texture = "textures/test/ground";
		project.material.layers[0].color = { 0.25f, 0.5f, 0.75f };
		project.material.layers[1].name = "Rock";
		project.material.layers[1].texture = "textures/test/rock";
		project.material.layers[0].textureScale = 128.0f;
		project.material.layers[1].textureScale = 512.0f;
		project.material.layers[0].surfaceSteps = "grasssteps";
		project.material.layers[1].surfaceSteps = "snowsteps";
		project.material.referenceTextureScale = 320.0f;
		project.settings.activeLayer = 1;
		project.settings.referencePath = "maps/test.map";
		project.settings.textureRoot = "C:/game";
		project.settings.terrainTopShader = "common/terrain";
		project.settings.brushRadius = 321.0f;
		project.settings.cameraYaw = 1.25;
		project.models.push_back({ "models/test.md3", { 1.0, 2.0, 3.0 }, 45.0, 2.0, "C:/source/models/test.md3" });
		project.modifiers.push_back({
			static_cast<int>(easygen::TerrainModifierType::Hill),
			static_cast<int>(easygen::TerrainModifierMode::Add),
			10.0, 20.0, 300.0, -80.0, 1.5, 7u, 32, true
		});

		const std::filesystem::path path = std::filesystem::temp_directory_path() / "easygen-project-test.egn";
		std::string error;
		check(easygen::saveProject(project, path.string(), error), "project save", __LINE__);
		easygen::Project loaded;
		check(easygen::loadProject(loaded, path.string(), error), "project load", __LINE__);
		check(loaded.terrain.cellsX() == 2 && loaded.terrain.cellsY() == 2, "project terrain dimensions", __LINE__);
		check(std::fabs(loaded.terrain.heightAt(1, 1) - 24.0) < 1e-6, "project height", __LINE__);
		check(loaded.terrain.layerAt(2, 2) == 1, "project alpha", __LINE__);
		check(loaded.material.layers.size() == 2, "project material layers", __LINE__);
		check(loaded.material.layers[1].texture == "textures/test/rock", "project texture", __LINE__);
		check(std::fabs(loaded.material.layers[0].textureScale - 128.0f) < 1e-6, "project layer texture scale", __LINE__);
		check(std::fabs(loaded.material.layers[1].textureScale - 512.0f) < 1e-6, "project layer texture scale 2", __LINE__);
		check(loaded.material.layers[0].surfaceSteps == "grasssteps", "project layer surface steps", __LINE__);
		check(loaded.material.layers[1].surfaceSteps == "snowsteps", "project layer surface steps 2", __LINE__);
		check(std::fabs(loaded.material.referenceTextureScale - 320.0f) < 1e-6, "project reference texture scale", __LINE__);
		check(std::fabs(loaded.settings.textureScale - 320.0f) < 1e-6, "project settings texture scale", __LINE__);
		check(loaded.settings.activeLayer == 1, "project active layer", __LINE__);
		check(loaded.settings.referencePath == "maps/test.map", "project reference", __LINE__);
		check(std::fabs(loaded.settings.cameraYaw - 1.25) < 1e-6, "project camera", __LINE__);
		check(loaded.terrain.faceInverted(0, 0), "project face inversion", __LINE__);
		check(loaded.terrain.triangleExcluded(1, 1, 1), "project excluded triangle", __LINE__);
		check(loaded.models.size() == 1 && loaded.models[0].path == "models/test.md3", "project model path", __LINE__);
		check(loaded.models[0].sourcePath == "C:/source/models/test.md3", "project model source path", __LINE__);
		check(std::fabs(loaded.models[0].origin.z - 3.0) < 1e-6, "project model origin", __LINE__);
		check(loaded.modifiers.size() == 1, "project modifier count", __LINE__);
		check(loaded.modifiers[0].type == static_cast<int>(easygen::TerrainModifierType::Hill), "project modifier type", __LINE__);
		check(std::fabs(loaded.modifiers[0].radius - 300.0) < 1e-6, "project modifier radius", __LINE__);
		check(std::fabs(loaded.modifiers[0].height + 80.0) < 1e-6, "project modifier negative height", __LINE__);
		check(loaded.modifiers[0].iterations == 32 && loaded.modifiers[0].enabled, "project modifier options", __LINE__);
		std::filesystem::remove(path);
	}

	void testProjectReferenceResolution()
	{
		const std::filesystem::path root = std::filesystem::temp_directory_path() / "easygen-reference-resolution-test";
		std::error_code code;
		std::filesystem::remove_all(root, code);
		std::filesystem::create_directories(root / "project" / "maps", code);
		std::filesystem::create_directories(root / "maps", code);
		const std::filesystem::path projectPath = root / "project" / "sv_barn.egn";
		const std::filesystem::path projectMap = root / "project" / "maps" / "sv_barn.map";
		const std::filesystem::path siblingMap = root / "project" / "sv_barn_sibling.map";
		{
			std::ofstream out(projectMap, std::ios::binary);
			out << "// test\n";
		}
		{
			std::ofstream out(siblingMap, std::ios::binary);
			out << "// test\n";
		}

		std::string resolved;
		check(easygen::resolveProjectAssetPath(projectPath.string(), "C:/Users/other/maps/sv_barn.map", resolved),
			"stale absolute reference path resolves", __LINE__);
		check(!resolved.empty() && std::filesystem::equivalent(resolved, projectMap, code),
			"stale reference resolves to project maps folder", __LINE__);
		check(easygen::resolveProjectAssetPath(projectPath.string(), "maps/sv_barn.map", resolved),
			"relative reference path resolves", __LINE__);
		check(!resolved.empty() && std::filesystem::equivalent(resolved, projectMap, code),
			"relative reference resolves against project directory", __LINE__);
		check(easygen::resolveProjectAssetPath(projectPath.string(), "C:/elsewhere/sv_barn_sibling.map", resolved),
			"stale reference resolves next to project", __LINE__);
		check(!resolved.empty() && std::filesystem::equivalent(resolved, siblingMap, code),
			"sibling reference resolves next to project", __LINE__);
		check(!easygen::resolveProjectAssetPath(projectPath.string(), "C:/elsewhere/missing.map", resolved),
			"missing reference path is not resolved", __LINE__);
		check(!easygen::resolveProjectAssetPath(projectPath.string(), "", resolved),
			"empty reference path is not resolved", __LINE__);

		const std::filesystem::path outputDir = root / "project" / "out";
		const std::filesystem::path gameDir = root / "game";
		std::filesystem::create_directories(outputDir, code);
		std::filesystem::create_directories(gameDir, code);
		check(easygen::resolveProjectPath(projectPath.string(), "C:/Users/other/game/main", gameDir.string(), resolved),
			"stale material root falls back", __LINE__);
		check(!resolved.empty() && std::filesystem::equivalent(resolved, gameDir, code),
			"stale material root uses fallback folder", __LINE__);
		check(easygen::resolveProjectPath(projectPath.string(), "out", gameDir.string(), resolved),
			"relative material root resolves", __LINE__);
		check(!resolved.empty() && std::filesystem::equivalent(resolved, outputDir, code),
			"relative material root resolves against project directory", __LINE__);
		check(easygen::resolveProjectPath(projectPath.string(), gameDir.string(), "", resolved),
			"existing material root is kept", __LINE__);
		check(!resolved.empty() && std::filesystem::equivalent(resolved, gameDir, code),
			"existing material root resolves to itself", __LINE__);
		check(easygen::resolveProjectPath(projectPath.string(), "C:/elsewhere/game", "", resolved),
			"stale material root falls back to project folder", __LINE__);
		check(!resolved.empty() && std::filesystem::equivalent(resolved, projectPath.parent_path(), code),
			"stale material root uses project folder", __LINE__);
		const std::filesystem::path mapsProject = root / "game" / "maps" / "sv_barn.egn";
		check(easygen::resolveProjectPath(mapsProject.string(), "C:/elsewhere/game/main", "", resolved),
			"stale material root falls back from maps folder", __LINE__);
		check(!resolved.empty() && std::filesystem::equivalent(resolved, root / "game", code),
			"stale material root uses parent of maps folder", __LINE__);
		const std::filesystem::path pk3Root = gameDir / "etmain.pk3";
		{
			std::ofstream out(pk3Root, std::ios::binary);
			out << "PK\x03\x04";
		}
		check(easygen::resolveProjectPath(projectPath.string(), pk3Root.string(), gameDir.string(), resolved, false),
			"pk3 texture root is kept", __LINE__);
		check(!resolved.empty() && std::filesystem::equivalent(resolved, pk3Root, code),
			"pk3 texture root resolves to itself", __LINE__);
		check(easygen::resolveProjectPath(projectPath.string(), pk3Root.string(), gameDir.string(), resolved),
			"directory-only resolution skips pk3", __LINE__);
		check(!resolved.empty() && std::filesystem::equivalent(resolved, gameDir, code),
			"directory-only resolution falls back from pk3", __LINE__);
		std::filesystem::remove_all(root, code);
	}

	void testTerrainOperations()
	{
		easygen::Terrain terrain;
		terrain.reset(2, 2, 0.0, 0.0, 128.0, 128.0, 0.0);
		for (int y = 0; y <= 2; ++y)
		{
			for (int x = 0; x <= 2; ++x)
			{
				terrain.setHeight(x, y, static_cast<double>(x * 10 + y * 100));
			}
		}
		terrain.swapDiagonal(0, 0);
		terrain.setTriangleExcluded(0, 0, 0, true);
		check(terrain.faceInverted(0, 0), "terrain swap diagonal", __LINE__);
		check(terrain.triangleExcluded(0, 0, 0), "terrain exclude triangle", __LINE__);
		check(terrain.brushCount(false) == 7, "terrain brush count exported", __LINE__);
		check(terrain.brushCount(true) == 8, "terrain brush count all", __LINE__);

		easygen::Terrain flipped = terrain;
		flipped.flipX();
		check(std::fabs(flipped.heightAt(2, 0) - terrain.heightAt(0, 0)) < 1e-6, "terrain flip x", __LINE__);
		check(!flipped.faceInverted(0, 0), "terrain flip clears face flags", __LINE__);

		easygen::Terrain mirrored;
		mirrored.reset(2, 2, 0.0, 0.0, 128.0, 128.0, 0.0);
		mirrored.setHeight(0, 0, 10.0);
		mirrored.mirrorX(false);
		check(std::fabs(mirrored.heightAt(2, 0) - 10.0) < 1e-6, "terrain mirror x", __LINE__);
		mirrored.mirrorX(true);
		check(mirrored.cellsX() == 4, "terrain mirror x enlarge cells", __LINE__);
		check(std::fabs(mirrored.maxX() - 256.0) < 1e-6, "terrain mirror x enlarge width", __LINE__);

		easygen::Terrain resized;
		resized.reset(2, 2, 0.0, 0.0, 128.0, 128.0, 0.0);
		resized.setHeight(1, 1, 24.0);
		resized.setLayer(1, 1, 1);
		resized.resize(4, 4, 0.0, 0.0, 256.0, 256.0, true, 0.0, 1, 1);
		check(resized.cellsX() == 4 && resized.cellsY() == 4, "terrain locked resize cells", __LINE__);
		check(std::fabs(resized.heightAt(2, 2) - 24.0) < 1e-6, "terrain locked resize height", __LINE__);
		check(resized.layerAt(2, 2) == 1, "terrain locked resize layer", __LINE__);
		check(std::fabs(resized.heightAt(0, 0)) < 1e-6, "terrain locked resize new area height", __LINE__);

		easygen::Terrain paintingOnly;
		paintingOnly.reset(2, 2, 0.0, 0.0, 128.0, 128.0, 0.0);
		paintingOnly.setHeight(1, 1, 24.0);
		paintingOnly.setLayer(1, 1, 1);
		paintingOnly.resize(4, 4, 0.0, 0.0, 256.0, 256.0, false, 0.0, 1, 1, true);
		check(std::fabs(paintingOnly.heightAt(2, 2)) < 1e-6, "terrain resize reset heights only", __LINE__);
		check(paintingOnly.layerAt(2, 2) == 1, "terrain resize preserves painting independently", __LINE__);

		easygen::Terrain heightOnly;
		heightOnly.reset(2, 2, 0.0, 0.0, 128.0, 128.0, 0.0);
		heightOnly.setHeight(1, 1, 24.0);
		heightOnly.setLayer(1, 1, 1);
		heightOnly.resize(4, 4, 0.0, 0.0, 256.0, 256.0, true, 0.0, 1, 1, false);
		check(std::fabs(heightOnly.heightAt(2, 2) - 24.0) < 1e-6, "terrain resize preserves heights independently", __LINE__);
		check(heightOnly.layerAt(2, 2) == 0, "terrain resize clears painting independently", __LINE__);

		easygen::Terrain anchored;
		anchored.reset(2, 2, 0.0, 0.0, 128.0, 128.0, 0.0);
		anchored.setHeight(1, 1, 24.0);
		anchored.setLayer(1, 1, 1);
		anchored.resize(4, 4, 0.0, 0.0, 256.0, 256.0, true, 0.0, 0, 0, true);
		check(std::fabs(anchored.heightAt(1, 1) - 24.0) < 1e-6, "terrain resize anchors height at min corner", __LINE__);
		check(anchored.layerAt(1, 1) == 1, "terrain resize anchors painting at min corner", __LINE__);
		check(std::fabs(anchored.heightAt(2, 2)) < 1e-6, "terrain resize extends beyond min corner", __LINE__);

		easygen::Terrain centered;
		centered.reset(2, 2, 0.0, 0.0, 128.0, 128.0, 0.0);
		centered.setHeight(1, 1, 24.0);
		centered.setLayer(1, 1, 1);
		centered.resize(4, 4, 0.0, 0.0, 256.0, 256.0, true, 0.0, 1, 1, true);
		check(std::fabs(centered.minX() + 64.0) < 1e-6 && std::fabs(centered.maxX() - 192.0) < 1e-6,
			"terrain center resize extends both sides", __LINE__);
		check(std::fabs(centered.heightAt(2, 2) - 24.0) < 1e-6, "terrain center resize keeps height in place", __LINE__);
		check(centered.layerAt(2, 2) == 1, "terrain center resize keeps painting in place", __LINE__);

		easygen::Terrain rightAligned;
		rightAligned.reset(2, 2, 0.0, 0.0, 128.0, 128.0, 0.0);
		rightAligned.setHeight(1, 1, 24.0);
		rightAligned.setLayer(1, 1, 1);
		rightAligned.resize(4, 4, 0.0, 0.0, 256.0, 256.0, true, 0.0, 2, 2, true);
		check(std::fabs(rightAligned.minX() + 128.0) < 1e-6 && std::fabs(rightAligned.maxX() - 128.0) < 1e-6,
			"terrain right resize extends left", __LINE__);
		check(std::fabs(rightAligned.heightAt(3, 3) - 24.0) < 1e-6, "terrain right resize keeps height in place", __LINE__);
		check(rightAligned.layerAt(3, 3) == 1, "terrain right resize keeps painting in place", __LINE__);

		easygen::Terrain cropped;
		cropped.reset(2, 2, 0.0, 0.0, 128.0, 128.0, 0.0);
		for (int y = 0; y <= 2; ++y)
		{
			for (int x = 0; x <= 2; ++x)
			{
				cropped.setHeight(x, y, static_cast<double>(x * 10 + y * 100));
			}
		}
		cropped.resize(1, 1, 0.0, 0.0, 64.0, 64.0, true, 0.0, 2, 2);
		check(std::fabs(cropped.heightAt(0, 0) - 110.0) < 1e-6, "terrain locked crop x", __LINE__);
		check(std::fabs(cropped.heightAt(1, 1) - 220.0) < 1e-6, "terrain locked crop corner", __LINE__);

		easygen::Terrain scaled;
		scaled.reset(2, 2, 0.0, 0.0, 128.0, 128.0, 0.0);
		scaled.setHeight(0, 0, 100.0);
		scaled.setMaxHeight(50.0);
		check(std::fabs(scaled.maxHeight() - 50.0) < 1e-6, "terrain max height", __LINE__);
		scaled.translate(64.0, 32.0, 5.0);
		check(std::fabs(scaled.minX() - 64.0) < 1e-6, "terrain translate x", __LINE__);
		check(std::fabs(scaled.heightAt(0, 0) - 55.0) < 1e-6, "terrain translate z", __LINE__);

		easygen::Terrain posterized;
		posterized.reset(2, 2, 0.0, 0.0, 128.0, 128.0, 0.0);
		for (int y = 0; y <= 2; ++y)
		{
			for (int x = 0; x <= 2; ++x)
			{
				posterized.setHeight(x, y, static_cast<double>((x + y) * 25));
			}
		}
		easygen::TerrainMaterial posterizedMaterial;
		posterizedMaterial.layers.resize(2);
		std::string error;
		check(easygen::posterizeTerrain(posterized, posterizedMaterial, 4, error), "posterize terrain", __LINE__);
		check(posterizedMaterial.layers.size() == 4, "posterize layers", __LINE__);
		check(posterized.layerAt(0, 0) == 0, "posterize low", __LINE__);
		check(posterized.layerAt(2, 2) == 3, "posterize high", __LINE__);
		check(easygen::posterizeTerrain(posterized, posterizedMaterial, 256, error), "posterize 256 layers", __LINE__);
		check(posterizedMaterial.layers.size() == 256, "posterize 256 layer count", __LINE__);
		check(posterized.layerAt(2, 2) == 255, "posterize 256 high", __LINE__);
	}

	void testThreeLayerTriangles()
	{
		easygen::Terrain terrain;
		terrain.reset(1, 1, 0.0, 0.0, 64.0, 64.0, 0.0);
		terrain.setLayer(0, 0, 0);
		terrain.setLayer(1, 0, 0);
		terrain.setLayer(1, 1, 1);
		terrain.setLayer(0, 1, 0);

		check(terrain.countThreeLayerTriangles() == 0, "three-layer count clean", __LINE__);
		check(terrain.wouldCreateThreeLayerTriangle(1, 0, 2), "three-layer guard detects", __LINE__);
		check(!terrain.wouldCreateThreeLayerTriangle(1, 0, 1), "three-layer guard allows", __LINE__);
		terrain.paintLayer({ 64.0, 0.0, 0.0 }, 1.0, 2, 0.0);
		check(terrain.layerAt(1, 0) == 0, "three-layer paint guard", __LINE__);
		terrain.paintLayer({ 64.0, 0.0, 0.0 }, 1.0, 1, 0.0);
		check(terrain.layerAt(1, 0) == 1, "three-layer paint allowed", __LINE__);
		check(terrain.countThreeLayerTriangles() == 0, "three-layer paint result valid", __LINE__);

		terrain.setLayer(0, 0, 0);
		terrain.setLayer(1, 0, 1);
		terrain.setLayer(1, 1, 2);
		terrain.setLayer(0, 1, 0);
		check(terrain.countThreeLayerTriangles() == 1, "three-layer count", __LINE__);
		check(terrain.repairThreeLayerTriangles() > 0, "three-layer repair changed", __LINE__);
		check(terrain.countThreeLayerTriangles() == 0, "three-layer repair clean", __LINE__);
		check(terrain.layerAt(1, 1) == 1, "three-layer repair highest to median", __LINE__);

		terrain.setLayer(0, 0, 0);
		terrain.setLayer(1, 0, 0);
		terrain.setLayer(1, 1, 1);
		terrain.setLayer(0, 1, 0);
		terrain.paintLayer({ 32.0, 32.0, 0.0 }, 100.0, 2, 0.0);
		check(terrain.layerAt(0, 0) == 2 && terrain.layerAt(1, 0) == 2 &&
		      terrain.layerAt(1, 1) == 2 && terrain.layerAt(0, 1) == 2,
		      "three-layer batch paint", __LINE__);
		check(terrain.countThreeLayerTriangles() == 0, "three-layer batch paint valid", __LINE__);

		easygen::Terrain grid;
		grid.reset(2, 2, 0.0, 0.0, 128.0, 128.0, 0.0);
		for (int y = 0; y <= 2; ++y)
		{
			for (int x = 0; x <= 2; ++x)
			{
				grid.setLayer(x, y, x + y);
			}
		}
		check(grid.countThreeLayerTriangles() > 0, "three-layer grid invalid", __LINE__);
		grid.repairThreeLayerTriangles();
		check(grid.countThreeLayerTriangles() == 0, "three-layer grid repaired", __LINE__);
	}

	void testModifiers()
	{
		easygen::Terrain terrain;
		terrain.reset(8, 8, 0.0, 0.0, 512.0, 512.0, 0.0);
		easygen::TerrainModifier modifier;
		modifier.type = easygen::TerrainModifierType::Hill;
		modifier.mode = easygen::TerrainModifierMode::Add;
		modifier.x = 256.0;
		modifier.y = 256.0;
		modifier.radius = 256.0;
		modifier.height = 100.0;
		std::string error;
		check(easygen::applyTerrainModifier(terrain, modifier, error), "modifier hill", __LINE__);
		check(terrain.maxHeight() > 50.0, "modifier hill height", __LINE__);

		modifier.type = easygen::TerrainModifierType::Level;
		modifier.mode = easygen::TerrainModifierMode::Replace;
		modifier.height = 40.0;
		check(easygen::applyTerrainModifier(terrain, modifier, error), "modifier level", __LINE__);
		check(std::fabs(terrain.heightAt(4, 4) - 40.0) < 1e-6, "modifier level height", __LINE__);

		modifier.type = easygen::TerrainModifierType::Noise;
		modifier.mode = easygen::TerrainModifierMode::Add;
		modifier.height = 20.0;
		modifier.seed = 7;
		const double before = terrain.heightAt(4, 4);
		check(easygen::applyTerrainModifier(terrain, modifier, error), "modifier noise", __LINE__);
		check(std::fabs(terrain.heightAt(4, 4) - before) > 1e-6, "modifier noise changes height", __LINE__);

		easygen::Terrain eroded;
		eroded.reset(8, 8, 0.0, 0.0, 512.0, 512.0, 0.0);
		eroded.setHeight(4, 4, 200.0);
		modifier.type = easygen::TerrainModifierType::Erosion;
		modifier.radius = 512.0;
		modifier.height = 80.0;
		modifier.iterations = 32;
		check(easygen::applyTerrainModifier(eroded, modifier, error), "modifier erosion", __LINE__);
		check(eroded.maxHeight() < 200.0, "modifier erosion lowers peak", __LINE__);
	}

	void testMdf()
	{
		const std::filesystem::path path = std::filesystem::temp_directory_path() / "easygen-mdf-test.mdf";
		{
			std::ofstream out(path, std::ios::binary);
			out << "beginSETUP\n"
			       "fl_modeAdd = 1\n"
			       "fl_modeCompare = 1\n"
			       "fl_Radius = 1\n"
			       "description = test modifier\n"
			       "endSETUP\n"
			       "beginCODE\n"
			       "ex_dist2 d,PX,PY,MX,MY\n"
			       "sqr MR\n"
			       "div d,MR\n"
			       "add d,1\n"
			       "mov NEWZ,MH\n"
			       "div NEWZ,d\n"
			       "endCODE\n";
		}
		easygen::MdfProgram program;
		std::string error;
		check(easygen::loadMdf(path.string(), program, error), "mdf load", __LINE__);
		check(program.modeAdd && program.modeCompare && program.radius, "mdf setup flags", __LINE__);

		easygen::Terrain terrain;
		terrain.reset(8, 8, 0.0, 0.0, 512.0, 512.0, 0.0);
		check(easygen::applyMdfModifier(terrain, program, 256.0, 256.0, 256.0, 100.0, 0, error), "mdf apply", __LINE__);
		check(terrain.maxHeight() > 50.0, "mdf hill height", __LINE__);
		std::filesystem::remove(path);

		const std::filesystem::path sourceRoot = std::filesystem::path(EASYGEN_FIXTURE_DIR).parent_path().parent_path();
		const std::filesystem::path hillPath = sourceRoot / "misc" / "modifiers" / "Hill.mdf";
		if (std::filesystem::is_regular_file(hillPath))
		{
			easygen::MdfProgram hill;
			check(easygen::loadMdf(hillPath.string(), hill, error), "legacy hill mdf load", __LINE__);
			easygen::Terrain hillTerrain;
			hillTerrain.reset(8, 8, 0.0, 0.0, 512.0, 512.0, 0.0);
			check(easygen::applyMdfModifier(hillTerrain, hill, 256.0, 256.0, 256.0, 100.0, 0, error), "legacy hill mdf apply", __LINE__);
			check(hillTerrain.maxHeight() > 50.0, "legacy hill mdf height", __LINE__);
		}
	}

	void testTerrainImport()
	{
		const std::filesystem::path root = std::filesystem::temp_directory_path() / "easygen-terrain-import-test";
		std::filesystem::remove_all(root);
		std::filesystem::create_directories(root / "maps");
		std::filesystem::create_directories(root / "scripts");
		{
			std::ofstream shader(root / "scripts" / "test.shader", std::ios::binary);
			shader << "textures/test/terrain_0\n{\n{\nmap textures/test/ground.tga\n}\n}\n";
			shader << "textures/test/terrain_1\n{\n{\nmap textures/test/rock.tga\n}\n}\n";
		}

		easygen::Terrain terrain;
		terrain.reset(2, 2, 0.0, 0.0, 256.0, 256.0, 0.0);
		for (int y = 0; y <= 2; ++y)
		{
			for (int x = 0; x <= 2; ++x)
			{
				terrain.setHeight(x, y, static_cast<double>(x * 10 + y * 20));
			}
		}
		terrain.setLayer(2, 2, 1);
		easygen::TerrainMaterial material;
		material.layers.resize(2);
		material.layers[0].color = { 1.0f, 0.0f, 0.0f };
		material.layers[1].color = { 0.0f, 1.0f, 0.0f };
		std::string error;
		const std::filesystem::path mapPath = root / "test.map";
		const std::filesystem::path alphaPath = root / "maps" / "test_alpha.pcx";
		easygen::TerrainExportOptions options;
		options.shaderBase = "test/terrain";
		options.alphamap = "maps/test_alpha.pcx";
		options.layers = 2;
		check(easygen::exportAlphamapPcx(terrain, material, alphaPath.string(), error), "terrain import alpha export", __LINE__);
		check(easygen::exportTerrainMap(terrain, mapPath.string(), options, error), "terrain import map export", __LINE__);

		const easygen::Map map = easygen::parseMapFile(mapPath);
		easygen::TerrainMapImport imported;
		check(easygen::importTerrainFromMap(map, mapPath, root, imported, error), "terrain import", __LINE__);
		check(imported.terrain.cellsX() == 2 && imported.terrain.cellsY() == 2, "terrain import dimensions", __LINE__);
		check(std::fabs(imported.terrain.heightAt(2, 2) - 60.0) < 0.01, "terrain import height", __LINE__);
		check(imported.terrain.layerAt(2, 2) == 1, "terrain import alpha", __LINE__);
		check(imported.material.layers.size() == 2, "terrain import layers", __LINE__);
		check(imported.material.layers[0].texture == "textures/test/ground.tga", "terrain import shader layer 0", __LINE__);
		check(imported.material.layers[1].texture == "textures/test/rock.tga", "terrain import shader layer 1", __LINE__);
		std::filesystem::remove_all(root);
	}

	void testExportOptions()
	{
		easygen::Terrain terrain;
		terrain.reset(2, 2, 0.0, 0.0, 128.0, 128.0, 0.0);
		easygen::TerrainMaterial material;
		material.layers.resize(2);
		material.layers[0].texture = "textures/test/ground";
		material.layers[1].texture = "textures/test/rock";
		material.referenceTextureScale = 256.0f;
		material.layers[0].textureScale = 128.0f;
		material.layers[1].textureScale = 512.0f;

		easygen::TerrainExportOptions options;
		options.shaderBase = "test/terrain";
		options.layers = 2;
		options.shaderTemplate = easygen::TerrainExportOptions::ShaderTemplate::Q3Map2;
		options.thinMesh = true;
		options.addPlayerStart = true;
		options.enableBreath = true;
		options.enableDust = true;
		options.gridsize = "128 128 256";
		options.skybox = true;
		options.includeModels = true;
		options.models.push_back({ "models/test.md3", { 64.0, 64.0, 0.0 }, 45.0, 2.0 });

		const std::filesystem::path path = std::filesystem::temp_directory_path() / "easygen-export-options-test.map";
		std::string error;
		check(easygen::exportTerrainMap(terrain, path.string(), options, error), "export options map", __LINE__);
		const easygen::Map map = easygen::parseMapFile(path);
		check(map.entities.size() == 4, "export options entity count", __LINE__);
		const easygen::Entity& world = map.entities[0];
		check(world.classname() == "worldspawn", "export options worldspawn", __LINE__);
		check(world.brushes.size() == 6, "export options skybox brushes", __LINE__);
		check(world.find("enableBreath") != nullptr, "export options breath", __LINE__);
		check(world.find("enableDust") != nullptr, "export options dust", __LINE__);
		check(world.find("gridsize") != nullptr && *world.find("gridsize") == "128 128 256", "export options gridsize", __LINE__);
		check(map.entities[1].classname() == "info_player_start", "export options player start", __LINE__);
		check(map.entities[2].classname() == "func_group", "export options terrain", __LINE__);
		check(map.entities[2].brushes.size() == 8, "export options terrain brushes", __LINE__);
		check(map.entities[3].classname() == "misc_model", "export options model", __LINE__);

		const std::string q3map2 = easygen::generateTerrainShader(terrain, material, "test/terrain", easygen::TerrainExportOptions::ShaderTemplate::Q3Map2);
		check(q3map2.find("q3map_lightmapsamplesize") != std::string::npos, "q3map2 shader", __LINE__);
		check(q3map2.find("textures/test/terrain.vertex") != std::string::npos, "q3map2 vertex shader", __LINE__);
		check(q3map2.find("tcmod scale 0.250000 0.250000") != std::string::npos, "q3map2 per-layer scale", __LINE__);
		check(q3map2.find("tcmod scale 0.062500 0.062500") != std::string::npos, "q3map2 per-layer scale 2", __LINE__);
		const std::string wolfet = easygen::generateTerrainShader(terrain, material, "test/terrain", easygen::TerrainExportOptions::ShaderTemplate::WolfET);
		check(wolfet.find("q3map_baseshader") != std::string::npos, "wolfet shader", __LINE__);
		check(wolfet.find("textures/test/terrain_base") != std::string::npos, "wolfet base shader", __LINE__);
		check(wolfet.find("tcmod scale 0.250000 0.250000") != std::string::npos, "wolfet per-layer scale", __LINE__);
		check(wolfet.find("tcmod scale 0.062500 0.062500") != std::string::npos, "wolfet per-layer scale 2", __LINE__);
		const std::string standard = easygen::generateTerrainShader(terrain, material, "test/terrain", easygen::TerrainExportOptions::ShaderTemplate::Standard);
		check(standard.find("surfaceparm nolightmap") != std::string::npos, "standard shader", __LINE__);
		check(standard.find("tcmod scale 1.000000 1.000000") == std::string::npos, "standard identity scale omitted", __LINE__);
		check(standard.find("tcmod scale 0.250000 0.250000") != std::string::npos, "standard per-layer scale 2", __LINE__);
		check(standard.find("tcmod scale 0.062500 0.062500") != std::string::npos, "standard per-layer scale 3", __LINE__);
		check(wolfet.find("surfaceparm grasssteps") != std::string::npos, "wolfet default surface steps", __LINE__);
		check(standard.find("surfaceparm grasssteps") == std::string::npos, "standard default no surface steps", __LINE__);
		check(q3map2.find("surfaceparm grasssteps") == std::string::npos, "q3map2 default no surface steps", __LINE__);

		material.layers[0].surfaceSteps = "grasssteps";
		material.layers[1].surfaceSteps = "snowsteps";
		const std::string standardSteps = easygen::generateTerrainShader(terrain, material, "test/terrain", easygen::TerrainExportOptions::ShaderTemplate::Standard);
		check(standardSteps.find("surfaceparm grasssteps") != std::string::npos, "standard layer surface steps", __LINE__);
		check(standardSteps.find("surfaceparm snowsteps") != std::string::npos, "standard layer surface steps 2", __LINE__);
		const std::string q3map2Steps = easygen::generateTerrainShader(terrain, material, "test/terrain", easygen::TerrainExportOptions::ShaderTemplate::Q3Map2);
		const std::size_t blendStart = q3map2Steps.find("textures/test/terrain_0to1");
		const std::size_t blendEnd = q3map2Steps.find("textures/test/terrain.vertex", blendStart);
		const std::string blendBlock = blendStart != std::string::npos && blendEnd != std::string::npos
			? q3map2Steps.substr(blendStart, blendEnd - blendStart)
			: std::string();
		check(blendBlock.find("surfaceparm snowsteps") != std::string::npos, "blend uses higher layer surface steps", __LINE__);
		check(blendBlock.find("surfaceparm grasssteps") == std::string::npos, "blend omits lower layer surface steps", __LINE__);
		const std::string wolfetSteps = easygen::generateTerrainShader(terrain, material, "test/terrain", easygen::TerrainExportOptions::ShaderTemplate::WolfET);
		check(wolfetSteps.find("surfaceparm grasssteps") != std::string::npos, "wolfet layer surface steps", __LINE__);
		check(wolfetSteps.find("surfaceparm snowsteps") != std::string::npos, "wolfet layer surface steps 2", __LINE__);
		material.layers[0].surfaceSteps = "none";
		material.layers[1].surfaceSteps = "none";
		const std::string wolfetNoSteps = easygen::generateTerrainShader(terrain, material, "test/terrain", easygen::TerrainExportOptions::ShaderTemplate::WolfET);
		check(wolfetNoSteps.find("surfaceparm grasssteps") == std::string::npos, "wolfet explicit none surface steps", __LINE__);
		material.layers[0].surfaceSteps.clear();
		material.layers[1].surfaceSteps.clear();
		const std::filesystem::path shaderRoot = std::filesystem::temp_directory_path() / "easygen-shader-override-test";
		std::filesystem::remove_all(shaderRoot);
		easygen::TerrainExportOptions overrideOptions = options;
		overrideOptions.shaderOverride = "// custom shader\n";
		check(easygen::exportTerrainMaterial(terrain, material, overrideOptions, shaderRoot.string(), "custom.shader", error), "shader override export", __LINE__);
		const std::vector<unsigned char> customShader = readBinary(shaderRoot / "scripts" / "custom.shader");
		check(std::string(customShader.begin(), customShader.end()) == "// custom shader\n", "shader override content", __LINE__);
		std::filesystem::remove_all(shaderRoot);

		const std::filesystem::path insertPath = std::filesystem::temp_directory_path() / "easygen-insert-test.map";
		{
			std::ofstream out(insertPath, std::ios::binary);
			out << "{\n\"classname\" \"worldspawn\"\n}\n";
		}
		easygen::TerrainExportOptions insertOptions = options;
		insertOptions.insertIntoExisting = true;
		insertOptions.includeModels = false;
		insertOptions.skybox = false;
		check(easygen::exportTerrainMap(terrain, insertPath.string(), insertOptions, error), "insert existing map", __LINE__);
		const easygen::Map inserted = easygen::parseMapFile(insertPath);
		check(inserted.entities.size() == 2, "insert existing entity count", __LINE__);
		check(inserted.entities[0].find("vertexremapshader0") != nullptr, "insert existing remap", __LINE__);
		check(inserted.entities[1].classname() == "func_group", "insert existing terrain", __LINE__);
		easygen::Terrain excluded = terrain;
		excluded.setTriangleExcluded(0, 0, 0, true);
		easygen::TerrainExportOptions triangleOptions;
		triangleOptions.shaderBase = "test/terrain";
		triangleOptions.layers = 2;
		const std::filesystem::path trianglePath = std::filesystem::temp_directory_path() / "easygen-triangle-export-test.map";
		check(easygen::exportTerrainMap(excluded, trianglePath.string(), triangleOptions, error), "triangle export", __LINE__);
		check(easygen::parseMapFile(trianglePath).entities[1].brushes.size() == 7, "triangle exclusion export", __LINE__);
		triangleOptions.exportAllTriangles = true;
		check(easygen::exportTerrainMap(excluded, trianglePath.string(), triangleOptions, error), "triangle export all", __LINE__);
		check(easygen::parseMapFile(trianglePath).entities[1].brushes.size() == 8, "triangle export all", __LINE__);
		check(excluded.brushCount(false) == 7, "terrain brush count excludes", __LINE__);
		check(excluded.brushCount(true) == 8, "terrain brush count includes", __LINE__);
		std::filesystem::remove(trianglePath);
		std::filesystem::remove(path);
		std::filesystem::remove(insertPath);
	}

	void testShaderScale()
	{
		// Regression for exported shader texture scale: the in-game tiling must match
		// the viewport, which repeats each layer every textureScale world units.
		easygen::Terrain terrain;
		terrain.reset(2, 2, 0.0, 0.0, 512.0, 512.0, 0.0);
		easygen::TerrainMaterial material;
		material.layers.resize(2);
		material.layers[0].texture = "textures/test/ground";
		material.layers[1].texture = "textures/test/rock";
		material.layers[0].width = 128;
		material.layers[0].height = 128;
		material.layers[1].width = 1024;
		material.layers[1].height = 1024;
		material.referenceTextureScale = 1280.0f;
		material.layers[0].textureScale = 1280.0f;
		material.layers[1].textureScale = 640.0f;

		const std::string q3map2 = easygen::generateTerrainShader(terrain, material, "test/terrain", easygen::TerrainExportOptions::ShaderTemplate::Q3Map2);
		check(q3map2.find("q3map_tcGen ivector ( 256 0 0 ) ( 0 256 0 )") != std::string::npos, "shader scale cell tcgen", __LINE__);
		check(q3map2.find("tcmod scale 0.025000 0.025000") != std::string::npos, "shader scale q3map2 0.025", __LINE__);
		check(q3map2.find("tcmod scale 0.050000 0.050000") != std::string::npos, "shader scale q3map2 0.05", __LINE__);

		// The legacy global reference scale must not influence exported tiling.
		material.referenceTextureScale = 256.0f;
		const std::string q3map2Again = easygen::generateTerrainShader(terrain, material, "test/terrain", easygen::TerrainExportOptions::ShaderTemplate::Q3Map2);
		check(q3map2 == q3map2Again, "shader scale ignores reference scale", __LINE__);

		const std::string wolfet = easygen::generateTerrainShader(terrain, material, "test/terrain", easygen::TerrainExportOptions::ShaderTemplate::WolfET);
		check(wolfet.find("tcmod scale 0.025000 0.025000") != std::string::npos, "shader scale wolfet 0.025", __LINE__);
		check(wolfet.find("tcmod scale 0.050000 0.050000") != std::string::npos, "shader scale wolfet 0.05", __LINE__);

		const std::string standard = easygen::generateTerrainShader(terrain, material, "test/terrain", easygen::TerrainExportOptions::ShaderTemplate::Standard);
		check(standard.find("tcmod scale 0.025000 0.025000") != std::string::npos, "shader scale standard 0.025", __LINE__);
		check(standard.find("tcmod scale 0.050000 0.050000") != std::string::npos, "shader scale standard 0.05", __LINE__);

		// Non-square cells need different s and t factors.
		terrain.reset(2, 2, 0.0, 0.0, 512.0, 256.0, 0.0);
		const std::string nonSquare = easygen::generateTerrainShader(terrain, material, "test/terrain", easygen::TerrainExportOptions::ShaderTemplate::Q3Map2);
		check(nonSquare.find("q3map_tcGen ivector ( 256 0 0 ) ( 0 128 0 )") != std::string::npos, "shader scale non-square tcgen", __LINE__);
		check(nonSquare.find("tcmod scale 0.025000 0.025000") != std::string::npos, "shader scale non-square factors", __LINE__);
	}

	void testShaderOnlyExport()
	{
		easygen::Terrain terrain;
		terrain.reset(2, 2, 0.0, 0.0, 512.0, 512.0, 0.0);
		easygen::TerrainMaterial material;
		material.layers.resize(1);
		material.layers[0].texture = "textures/test/ground";
		material.layers[0].textureScale = 512.0f;
		easygen::TerrainExportOptions options;
		options.shaderBase = "test/terrain";
		options.alphamap = "maps/should_not_be_written.pcx";
		options.shaderTemplate = easygen::TerrainExportOptions::ShaderTemplate::Q3Map2;

		const std::filesystem::path root = std::filesystem::temp_directory_path() / "easygen-shader-only-test";
		std::filesystem::remove_all(root);
		std::string error;
		check(easygen::exportTerrainShader(terrain, material, options, root.string(), "only.shader", error), "shader only export", __LINE__);
		const std::filesystem::path shaderPath = root / "scripts" / "only.shader";
		check(std::filesystem::is_regular_file(shaderPath), "shader only file written", __LINE__);
		check(!std::filesystem::exists(root / "maps" / "should_not_be_written.pcx"), "shader only skips alphamap", __LINE__);
		const std::vector<unsigned char> shader = readBinary(shaderPath);
		const std::string shaderText(shader.begin(), shader.end());
		check(shaderText == easygen::generateTerrainShader(terrain, material, options.shaderBase, options.shaderTemplate), "shader only content", __LINE__);

		std::filesystem::create_directories(root);
		{
			std::ofstream blocker(root / "blocker", std::ios::binary);
			blocker << "not a folder";
		}
		std::string failure;
		check(!easygen::exportTerrainShader(terrain, material, options, (root / "blocker" / "nested").string(), "only.shader", failure),
			"shader export fails when folder cannot be created", __LINE__);
		check(failure.find("cannot create shader folder") != std::string::npos, "shader export folder error message", __LINE__);
		std::filesystem::remove_all(root);
	}

	void testModelLoader()
	{
		const std::filesystem::path path = std::filesystem::temp_directory_path() / "easygen-model-test.md3";
		std::ofstream out(path, std::ios::binary);
		auto writePod = [&](const auto& value) {
			out.write(reinterpret_cast<const char*>(&value), sizeof(value));
		};
		auto writeName = [&](const char* value, std::size_t size) {
			char buffer[68]{};
			std::strncpy(buffer, value, size - 1);
			out.write(buffer, static_cast<std::streamsize>(size));
		};
		out.write("IDP3", 4);
		writePod(static_cast<std::int32_t>(15));
		writeName("test", 68);
		writePod(static_cast<std::int32_t>(1));
		writePod(static_cast<std::int32_t>(0));
		writePod(static_cast<std::int32_t>(1));
		writePod(static_cast<std::int32_t>(1));
		writePod(static_cast<std::int32_t>(108));
		writePod(static_cast<std::int32_t>(108));
		writePod(static_cast<std::int32_t>(108));
		writePod(static_cast<std::int32_t>(344));
		out.write("IDP3", 4);
		writeName("surface", 68);
		writePod(static_cast<std::int32_t>(1));
		writePod(static_cast<std::int32_t>(1));
		writePod(static_cast<std::int32_t>(3));
		writePod(static_cast<std::int32_t>(1));
		writePod(static_cast<std::int32_t>(176));
		writePod(static_cast<std::int32_t>(108));
		writePod(static_cast<std::int32_t>(188));
		writePod(static_cast<std::int32_t>(212));
		writePod(static_cast<std::int32_t>(236));
		writeName("common/caulk", 68);
		writePod(static_cast<std::int32_t>(0));
		writePod(static_cast<std::int32_t>(1));
		writePod(static_cast<std::int32_t>(2));
		for (int i = 0; i < 3; ++i)
		{
			writePod(0.0f);
			writePod(0.0f);
		}
		for (int i = 0; i < 3; ++i)
		{
			writePod(static_cast<std::int16_t>(0));
			writePod(static_cast<std::int16_t>(0));
			writePod(static_cast<std::int16_t>(0));
			writePod(static_cast<std::uint16_t>(0));
		}
		out.close();

		easygen::Md3Model model;
		std::string error;
		check(model.load(path.string(), error), "model load", __LINE__);
		check(model.surfaces.size() == 1, "model surfaces", __LINE__);
		check(model.surfaces[0].vertices.size() == 3, "model vertices", __LINE__);
		check(model.surfaces[0].triangles.size() == 1, "model triangles", __LINE__);
		check(model.surfaces[0].shader == "common/caulk", "model shader", __LINE__);
		const std::vector<unsigned char> modelBytes = readBinary(path);
		easygen::Md3Model memoryModel;
		check(memoryModel.loadFromMemory(modelBytes, "memory.md3", error), "model load from memory", __LINE__);
		check(memoryModel.surfaces.size() == 1 && memoryModel.surfaces[0].vertices.size() == 3, "model memory data", __LINE__);
		const std::filesystem::path modelRoot = std::filesystem::temp_directory_path() / "easygen-model-library-test";
		std::filesystem::remove_all(modelRoot);
		std::filesystem::create_directories(modelRoot / "models");
		std::filesystem::copy_file(path, modelRoot / "models" / "test.md3");
		easygen::TextureLibrary modelLibrary;
		modelLibrary.addSearchRoot(modelRoot);
		const std::vector<std::string> models = modelLibrary.listModels();
		check(models.size() == 1 && models[0] == "models/test.md3", "model list", __LINE__);
		std::vector<unsigned char> loadedModelData;
		check(modelLibrary.loadModelData("models/test.md3", loadedModelData), "model data load", __LINE__);
		check(loadedModelData == modelBytes, "model data contents", __LINE__);
		check(modelLibrary.loadModelData("test.md3", loadedModelData), "model data load without models prefix", __LINE__);
		std::filesystem::create_directories(modelRoot / "textures");
		easygen::TextureLibrary texturesModelLibrary;
		texturesModelLibrary.addSearchRoot(modelRoot / "textures");
		const std::vector<std::string> modelsFromTexturesRoot = texturesModelLibrary.listModels();
		check(modelsFromTexturesRoot.size() == 1 && modelsFromTexturesRoot[0] == "models/test.md3",
			"model list from textures root", __LINE__);
		check(texturesModelLibrary.loadModelData("models/test.md3", loadedModelData),
			"model data load from textures root", __LINE__);
		check(easygen::normalizeModelExportPath("C:/RTCW Mapping/work/main/models/mapobjects/crate/crate.md3") ==
			"models/mapobjects/crate/crate.md3", "model export path trims absolute prefix", __LINE__);
		check(easygen::normalizeModelExportPath("C:/models/backup/main/models/props/tree.md3") ==
			"models/props/tree.md3", "model export path uses last models folder", __LINE__);
		const std::filesystem::path modelExportRoot = std::filesystem::temp_directory_path() / "easygen-model-export-root";
		std::filesystem::remove_all(modelExportRoot);
		std::filesystem::create_directories(modelExportRoot / "props");
		check(easygen::normalizeModelExportPath((modelExportRoot / "props" / "tree.md3").generic_string(), modelExportRoot.generic_string()) ==
			"props/tree.md3", "model export path uses texture root", __LINE__);
		check(easygen::normalizeModelExportPath("C:/RTCW Mapping/work/main/props/tree.md3") ==
			"props/tree.md3", "model export path uses game root", __LINE__);
		check(easygen::normalizeModelExportPath("C:/Downloads/tree.md3") ==
			"models/tree.md3", "model export path fallback", __LINE__);
		check(easygen::normalizeModelExportPath("models\\test\\tree.md3") ==
			"models/test/tree.md3", "model export path relative", __LINE__);
		check(easygen::normalizeModelExportPath("props/tree.md3") ==
			"props/tree.md3", "model export path relative non-model", __LINE__);
		check(easygen::normalizeModelExportPath("C:/Game/Main/Models/Tree/Tree.md3") ==
			"models/Tree/Tree.md3", "model export path keeps case below models", __LINE__);
		check(easygen::normalizeModelExportPath("C:/Game/main/models/props/../tree.md3") ==
			"models/tree.md3", "model export path normalizes dot segments", __LINE__);
		std::filesystem::remove_all(modelExportRoot);
		std::filesystem::remove_all(modelRoot);
		std::filesystem::remove(path);
	}

	void testLegacyProject()
	{
		const std::filesystem::path path = std::filesystem::temp_directory_path() / "easygen-legacy-project-test.egn";
		std::ofstream out(path, std::ios::binary);
		const char appName[8] = { 'E', 'A', 'S', 'Y', 'G', 'E', 'N', '\0' };
		const float version = 1.4f;
		out.write(appName, sizeof(appName));
		out.write(reinterpret_cast<const char*>(&version), sizeof(version));

		auto writeBlock = [&](const char* name, const std::vector<unsigned char>& data) {
			char blockName[32]{};
			std::strncpy(blockName, name, sizeof(blockName) - 1);
			const std::int32_t size = static_cast<std::int32_t>(data.size());
			out.write(blockName, sizeof(blockName));
			out.write(reinterpret_cast<const char*>(&size), sizeof(size));
			out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
		};
		auto appendPod = [](std::vector<unsigned char>& data, const auto& value) {
			const unsigned char* bytes = reinterpret_cast<const unsigned char*>(&value);
			data.insert(data.end(), bytes, bytes + sizeof(value));
		};

		std::vector<unsigned char> alphaBlock;
		const std::int32_t layers = 2;
		appendPod(alphaBlock, layers);
		const std::uint32_t colors[2] = { 0x000000FFu, 0x0000FF00u };
		const char* textures[2] = { "ground.tga", "rock.tga" };
		for (int i = 0; i < 2; ++i)
		{
			appendPod(alphaBlock, colors[i]);
			char filename[255]{};
			std::strncpy(filename, textures[i], sizeof(filename) - 1);
			alphaBlock.insert(alphaBlock.end(), filename, filename + sizeof(filename));
		}
		writeBlock("ALPHAMAPMAN", alphaBlock);

		std::vector<unsigned char> gridBlock;
		const std::int32_t cellsX = 2;
		const std::int32_t cellsY = 1;
		const float widthX = 256.0f;
		const float widthY = 128.0f;
		const float originX = 0.0f;
		const float originY = 0.0f;
		const float originZ = 0.0f;
		appendPod(gridBlock, cellsX);
		appendPod(gridBlock, cellsY);
		appendPod(gridBlock, widthX);
		appendPod(gridBlock, widthY);
		appendPod(gridBlock, originX);
		appendPod(gridBlock, originY);
		appendPod(gridBlock, originZ);
		for (int i = 0; i < 6; ++i)
		{
			appendPod(gridBlock, static_cast<float>(i));
		}
		const std::int32_t alpha[6] = { 0, 1, 0, 1, 1, 0 };
		for (const std::int32_t index : alpha)
		{
			appendPod(gridBlock, index);
		}
		gridBlock.insert(gridBlock.end(), 2 * 28 + 4, 0);
		writeBlock("GRID", gridBlock);
		out.close();

		easygen::Project loaded;
		std::string error;
		check(easygen::loadProject(loaded, path.string(), error), "legacy project load", __LINE__);
		check(loaded.terrain.cellsX() == 2 && loaded.terrain.cellsY() == 1, "legacy project dimensions", __LINE__);
		check(std::fabs(loaded.terrain.heightAt(2, 1) - 5.0) < 1e-6, "legacy project height", __LINE__);
		check(loaded.terrain.layerAt(1, 0) == 1, "legacy project alpha", __LINE__);
		check(loaded.material.layers.size() == 2, "legacy project layers", __LINE__);
		check(loaded.material.layers[1].texture == "rock.tga", "legacy project texture", __LINE__);
		check(std::fabs(loaded.material.layers[0].color[0] - 1.0f) < 0.01f, "legacy project color", __LINE__);
		std::filesystem::remove(path);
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
	testHeightmap();
	testAlphamap();
	testProject();
	testProjectReferenceResolution();
	testTerrainOperations();
	testThreeLayerTriangles();
	testModifiers();
	testMdf();
	testTerrainImport();
	testExportOptions();
	testShaderScale();
	testShaderOnlyExport();
	testModelLoader();
	testLegacyProject();

	if (failures != 0)
	{
		std::cerr << failures << " test(s) failed\n";
		return 1;
	}

	std::cout << "all tests passed\n";
	return 0;
}
