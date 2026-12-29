#pragma once

#include "easygen/core/map.hpp"
#include "easygen/core/terrain.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace easygen
{
	struct TerrainMapImport
	{
		Terrain          terrain;
		TerrainMaterial  material;
		std::string      shaderName;
		std::string      alphamapPath;
		std::vector<std::string> warnings;
	};

	bool importTerrainFromMap(const Map& map, const std::filesystem::path& mapPath, const std::filesystem::path& gameRoot, TerrainMapImport& result, std::string& error);
}
