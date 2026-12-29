#include "easygen/core/terrain_import.hpp"

#include "easygen/core/image_io.hpp"
#include "easygen/core/math.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <sstream>
#include <unordered_map>

namespace easygen
{
	namespace
	{
		bool readText(const std::filesystem::path& path, std::string& text)
		{
			std::ifstream file(path, std::ios::binary);
			if (!file)
			{
				return false;
			}
			std::ostringstream buffer;
			buffer << file.rdbuf();
			text = buffer.str();
			return true;
		}

		void sortUnique(std::vector<double>& values)
		{
			std::sort(values.begin(), values.end());
			std::vector<double> unique;
			for (const double value : values)
			{
				if (unique.empty() || std::fabs(value - unique.back()) > 0.01)
				{
					unique.push_back(value);
				}
			}
			values = std::move(unique);
		}

		int nearestIndex(const std::vector<double>& values, double value)
		{
			const auto it = std::lower_bound(values.begin(), values.end(), value);
			if (it == values.begin())
			{
				return 0;
			}
			if (it == values.end())
			{
				return static_cast<int>(values.size()) - 1;
			}
			const int upper = static_cast<int>(it - values.begin());
			const int lower = upper - 1;
			return std::fabs(values[static_cast<std::size_t>(lower)] - value) <= std::fabs(values[static_cast<std::size_t>(upper)] - value) ? lower : upper;
		}

		bool tokenBoundary(const std::string& text, std::size_t position, std::size_t length)
		{
			const auto isToken = [](char c) {
				return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '/' || c == '-' || c == '.';
			};
			return (position == 0 || !isToken(text[position - 1])) &&
			       (position + length >= text.size() || !isToken(text[position + length]));
		}

		std::string findShaderMap(const std::string& text, const std::string& shaderName)
		{
			std::size_t position = 0;
			while ((position = text.find(shaderName, position)) != std::string::npos)
			{
				if (!tokenBoundary(text, position, shaderName.size()))
				{
					position += shaderName.size();
					continue;
				}
				const std::size_t open = text.find_first_not_of(" \t\r\n", position + shaderName.size());
				if (open == std::string::npos || text[open] != '{')
				{
					position += shaderName.size();
					continue;
				}
				int depth = 1;
				std::size_t blockEnd = open + 1;
				while (blockEnd < text.size() && depth > 0)
				{
					if (text[blockEnd] == '{')
					{
						++depth;
					}
					else if (text[blockEnd] == '}')
					{
						--depth;
					}
					++blockEnd;
				}
				std::size_t cursor = open + 1;
				while ((cursor = text.find("map", cursor)) != std::string::npos && cursor < blockEnd)
				{
					if (!tokenBoundary(text, cursor, 3))
					{
						cursor += 3;
						continue;
					}
					const std::size_t start = text.find_first_not_of(" \t\r\n", cursor + 3);
					if (start == std::string::npos || text[start] == '{' || text[start] == '}')
					{
						cursor += 3;
						continue;
					}
					std::size_t end = start;
					while (end < text.size() && text[end] != ' ' && text[end] != '\t' && text[end] != '\r' && text[end] != '\n' && text[end] != '}')
					{
						++end;
					}
					std::string map = text.substr(start, end - start);
					if (!map.empty() && map[0] != '$')
					{
						std::replace(map.begin(), map.end(), '\\', '/');
						return map;
					}
					cursor = end;
				}
				break;
			}
			return {};
		}

		void findShaderTextures(const std::filesystem::path& scripts, const std::string& shaderName, TerrainMaterial& material)
		{
			if (shaderName.empty() || !std::filesystem::is_directory(scripts))
			{
				return;
			}
			std::error_code code;
			for (const auto& entry : std::filesystem::directory_iterator(scripts, code))
			{
				if (!entry.is_regular_file() || entry.path().extension() != ".shader")
				{
					continue;
				}
				std::string text;
				if (!readText(entry.path(), text))
				{
					continue;
				}
				for (std::size_t i = 0; i < material.layers.size(); ++i)
				{
					if (!material.layers[i].texture.empty())
					{
						continue;
					}
					const std::string target = "textures/" + shaderName + "_" + std::to_string(i);
					const std::string texture = findShaderMap(text, target);
					if (!texture.empty())
					{
						material.layers[i].texture = texture;
					}
				}
			}
		}

		std::filesystem::path findAlphamap(const std::filesystem::path& mapPath, const std::filesystem::path& gameRoot, const std::string& alphamap)
		{
			if (alphamap.empty())
			{
				return {};
			}
			const std::filesystem::path relative(alphamap);
			const std::filesystem::path candidates[] = {
				gameRoot / relative,
				mapPath.parent_path() / relative,
				mapPath.parent_path().parent_path() / relative,
				gameRoot / "maps" / relative.filename()
			};
			for (const std::filesystem::path& candidate : candidates)
			{
				std::error_code code;
				if (std::filesystem::is_regular_file(candidate, code))
				{
					return candidate;
				}
			}
			return {};
		}
	}

	bool importTerrainFromMap(const Map& map, const std::filesystem::path& mapPath, const std::filesystem::path& gameRoot, TerrainMapImport& result, std::string& error)
	{
		const Entity* terrainEntity = nullptr;
		for (const Entity& entity : map.entities)
		{
			if (entity.classname() == "func_group")
			{
				const std::string* terrain = entity.find("terrain");
				if (terrain != nullptr && *terrain == "1")
				{
					terrainEntity = &entity;
					break;
				}
			}
		}
		if (terrainEntity == nullptr)
		{
			error = "map has no func_group terrain entity";
			return false;
		}

		std::vector<Vec3> topPoints;
		for (const Brush& brush : terrainEntity->brushes)
		{
			if (brush.planes.empty())
			{
				continue;
			}
			const BrushPlane* top = nullptr;
			double best = -std::numeric_limits<double>::max();
			for (const BrushPlane& plane : brush.planes)
			{
				const double averageZ = (plane.points[0].z + plane.points[1].z + plane.points[2].z) / 3.0;
				if (averageZ > best)
				{
					best = averageZ;
					top = &plane;
				}
			}
			if (top == nullptr)
			{
				continue;
			}
			topPoints.push_back(top->points[0]);
			topPoints.push_back(top->points[1]);
			topPoints.push_back(top->points[2]);
		}
		if (topPoints.empty())
		{
			error = "terrain entity has no triangle brushes";
			return false;
		}

		std::vector<double> xs;
		std::vector<double> ys;
		for (const Vec3& point : topPoints)
		{
			xs.push_back(point.x);
			ys.push_back(point.y);
		}
		sortUnique(xs);
		sortUnique(ys);
		if (xs.size() < 2 || ys.size() < 2 || xs.size() > 1025 || ys.size() > 1025)
		{
			error = "terrain grid dimensions are unsupported";
			return false;
		}

		const int cellsX = static_cast<int>(xs.size()) - 1;
		const int cellsY = static_cast<int>(ys.size()) - 1;
		const std::size_t rowSize = xs.size();
		std::vector<double> heights(rowSize * ys.size(), 0.0);
		std::vector<int> counts(rowSize * ys.size(), 0);
		for (const Vec3& point : topPoints)
		{
			const int x = nearestIndex(xs, point.x);
			const int y = nearestIndex(ys, point.y);
			const std::size_t index = static_cast<std::size_t>(y) * rowSize + static_cast<std::size_t>(x);
			heights[index] = (heights[index] * static_cast<double>(counts[index]) + point.z) / static_cast<double>(counts[index] + 1);
			++counts[index];
		}
		for (int y = 0; y <= cellsY; ++y)
		{
			for (int x = 0; x <= cellsX; ++x)
			{
				const std::size_t index = static_cast<std::size_t>(y) * rowSize + static_cast<std::size_t>(x);
				if (counts[index] != 0)
				{
					continue;
				}
				double total = 0.0;
				int count = 0;
				for (int dy = -1; dy <= 1; ++dy)
				{
					for (int dx = -1; dx <= 1; ++dx)
					{
						const int nx = x + dx;
						const int ny = y + dy;
						if (nx < 0 || ny < 0 || nx > cellsX || ny > cellsY)
						{
							continue;
						}
						const std::size_t neighbor = static_cast<std::size_t>(ny) * rowSize + static_cast<std::size_t>(nx);
						if (counts[neighbor] != 0)
						{
							total += heights[neighbor];
							++count;
						}
					}
				}
				if (count != 0)
				{
					heights[index] = total / static_cast<double>(count);
				}
			}
		}

		Terrain terrain;
		terrain.reset(cellsX, cellsY, xs.front(), ys.front(), xs.back(), ys.back(), 0.0);
		for (int y = 0; y <= cellsY; ++y)
		{
			for (int x = 0; x <= cellsX; ++x)
			{
				terrain.setHeight(x, y, heights[static_cast<std::size_t>(y) * rowSize + static_cast<std::size_t>(x)]);
				terrain.setLayer(x, y, 0);
			}
		}
		terrain.clearDirty();

		const std::string* layerKey = terrainEntity->find("layers");
		const std::string* shaderKey = terrainEntity->find("shader");
		const std::string* alphamapKey = terrainEntity->find("alphamap");
		int layerCount = layerKey != nullptr ? std::max(1, std::min(256, std::atoi(layerKey->c_str()))) : 1;
		TerrainMaterial material;
		material.layers.resize(static_cast<std::size_t>(layerCount));
		for (int i = 0; i < layerCount; ++i)
		{
			TerrainLayer& layer = material.layers[static_cast<std::size_t>(i)];
			layer.name = "Layer " + std::to_string(i);
		}

		result.shaderName = shaderKey != nullptr ? *shaderKey : std::string();
		result.alphamapPath = alphamapKey != nullptr ? *alphamapKey : std::string();
		const std::filesystem::path alphamapFile = findAlphamap(mapPath, gameRoot, result.alphamapPath);
		if (!alphamapFile.empty())
		{
			std::string alphamapError;
			if (!importAlphamapPcx(terrain, material, alphamapFile.string(), layerCount, alphamapError))
			{
				result.warnings.push_back("alphamap not imported: " + alphamapError);
			}
		}
		else if (!result.alphamapPath.empty())
		{
			result.warnings.push_back("alphamap file not found: " + result.alphamapPath);
		}

		const std::filesystem::path scripts = gameRoot / "scripts";
		findShaderTextures(scripts, result.shaderName, material);
		for (std::size_t i = 0; i < material.layers.size(); ++i)
		{
			if (material.layers[i].texture.empty())
			{
				material.layers[i].texture = "textures/terrain/terrain_" + std::to_string(i);
			}
		}

		result.terrain = terrain;
		result.material = material;
		return true;
	}
}
