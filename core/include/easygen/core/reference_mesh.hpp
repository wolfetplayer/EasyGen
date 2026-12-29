#pragma once

#include "easygen/core/map.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace easygen
{
	struct ReferenceTriangle
	{
		Vec3                 a;
		Vec3                 b;
		Vec3                 c;
		Vec3                 normal;
		std::array<float, 3> color;
		std::string          shader;
		bool                 utility = false;
	};

	struct ReferenceMesh
	{
		std::vector<ReferenceTriangle> triangles;
		Vec3                           minBounds;
		Vec3                           maxBounds;
		Vec3                           groundMinBounds;
		Vec3                           groundMaxBounds;
		double                         floorHeight = 0.0;
		bool                           hasGroundBounds = false;
		std::size_t                    brushTriangles = 0;
		std::size_t                    patchTriangles = 0;
		std::size_t                    skippedBrushes = 0;
		std::size_t                    skippedPatches = 0;
		std::size_t                    utilityTriangles = 0;
	};

	bool isUtilityShader(const std::string& shader);
	ReferenceMesh buildReferenceMesh(const Map& map);
}
