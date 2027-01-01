#pragma once

#include "easygen/core/map.hpp"

#include <string>
#include <vector>

namespace easygen
{
	struct Md3Vertex
	{
		float x = 0.0f;
		float y = 0.0f;
		float z = 0.0f;
		float s = 0.0f;
		float t = 0.0f;
	};

	struct Md3Triangle
	{
		int a = 0;
		int b = 0;
		int c = 0;
	};

	struct Md3Surface
	{
		std::string              name;
		std::string              shader;
		std::vector<Md3Vertex>   vertices;
		std::vector<Md3Triangle> triangles;
	};

	struct Md3Model
	{
		std::string               name;
		std::vector<Md3Surface>   surfaces;
		Vec3                      minBounds;
		Vec3                      maxBounds;

		bool load(const std::string& path, std::string& error);
		bool loadFromMemory(const std::vector<unsigned char>& data, const std::string& label, std::string& error);
	};

	// Convert a model file path into the game-relative path used by misc_model.
	// Prefers the last "models" directory component, then textureRoot-relative
	// paths, then a known game root folder. Always returns forward slashes.
	std::string normalizeModelExportPath(const std::string& path, const std::string& textureRoot = {});
}
