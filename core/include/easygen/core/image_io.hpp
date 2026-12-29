#pragma once

#include "easygen/core/terrain.hpp"

#include <string>

namespace easygen
{
	struct HeightmapImportOptions
	{
		double minHeight = 0.0;
		double maxHeight = 1024.0;
		bool   resizeToImage = false;
	};

	bool importHeightmapBmp(Terrain& terrain, const std::string& path, const HeightmapImportOptions& options, std::string& error);
	bool exportHeightmapBmp(const Terrain& terrain, const std::string& path, double minHeight, double maxHeight, std::string& error);
	bool importAlphamapPcx(Terrain& terrain, TerrainMaterial& material, const std::string& path, int maxLayers, std::string& error);
}
