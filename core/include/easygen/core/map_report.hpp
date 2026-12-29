#pragma once

#include "easygen/core/map.hpp"

#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace easygen
{
	struct MapReport
	{
		std::string                                source;
		std::size_t                                bytes = 0;
		std::size_t                                lines = 0;
		std::size_t                                entities = 0;
		std::size_t                                worldspawn = 0;
		std::size_t                                terrainEntities = 0;
		std::size_t                                classicBrushes = 0;
		std::size_t                                brushDefBrushes = 0;
		std::size_t                                brushDef2Brushes = 0;
		std::size_t                                brushDef3Brushes = 0;
		std::size_t                                patchDef2 = 0;
		std::size_t                                patchDef3 = 0;
		std::size_t                                modelEntities = 0;
		std::map<std::string, std::size_t>         classnames;
		std::map<std::string, std::size_t>         modelClassnames;
		std::vector<std::string>                   warnings;
	};

	MapReport   buildReport(const Map& map, std::string source, std::size_t bytes, std::size_t lines);
	std::string formatReport(const MapReport& report);
	std::string formatReportJson(const MapReport& report);
}
