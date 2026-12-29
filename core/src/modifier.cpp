#include "easygen/core/modifier.hpp"

#include "easygen/core/mdf.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace easygen
{
	namespace
	{
		double randomValue(int x, int y, unsigned seed)
		{
			std::uint32_t value = static_cast<std::uint32_t>(x) * 374761393u +
			                      static_cast<std::uint32_t>(y) * 668265263u +
			                      static_cast<std::uint32_t>(seed) * 2246822519u;
			value = (value ^ (value >> 13)) * 1274126177u;
			value ^= value >> 16;
			return static_cast<double>(value & 0xFFFFFFu) / static_cast<double>(0xFFFFFFu);
		}

		void applyValue(TerrainModifierMode mode, double& value, double newValue)
		{
			if (mode == TerrainModifierMode::Add)
			{
				value += newValue;
			}
			else if (mode == TerrainModifierMode::Compare)
			{
				value = std::max(value, newValue);
			}
			else
			{
				value = newValue;
			}
		}
	}

	bool applyTerrainModifier(Terrain& terrain, const TerrainModifier& modifier, std::string& error)
	{
		if (!terrain.valid())
		{
			error = "terrain is not initialized";
			return false;
		}
		if (modifier.type == TerrainModifierType::Mdf)
		{
			if (!modifier.program || !modifier.program->loaded())
			{
				error = "MDF modifier is not loaded";
				return false;
			}
			return applyMdfModifier(terrain, *modifier.program, modifier.x, modifier.y, modifier.radius, modifier.height, static_cast<int>(modifier.mode), error);
		}
		if (modifier.radius <= 0.0 && modifier.type != TerrainModifierType::Scale)
		{
			error = "modifier radius must be positive";
			return false;
		}

		const int cellsX = terrain.cellsX();
		const int cellsY = terrain.cellsY();
		const std::vector<double> source = [&]() {
			std::vector<double> values;
			values.reserve(static_cast<std::size_t>(cellsX + 1) * static_cast<std::size_t>(cellsY + 1));
			for (int y = 0; y <= cellsY; ++y)
			{
				for (int x = 0; x <= cellsX; ++x)
				{
					values.push_back(terrain.heightAt(x, y));
				}
			}
			return values;
		}();
		const double maxHeight = terrain.maxHeight();

		for (int y = 0; y <= cellsY; ++y)
		{
			for (int x = 0; x <= cellsX; ++x)
			{
				const double worldX = terrain.minX() + static_cast<double>(x) * terrain.cellWidth();
				const double worldY = terrain.minY() + static_cast<double>(y) * terrain.cellHeight();
				const double distance = std::sqrt((worldX - modifier.x) * (worldX - modifier.x) + (worldY - modifier.y) * (worldY - modifier.y));
				if (modifier.type != TerrainModifierType::Scale && distance > modifier.radius)
				{
					continue;
				}
				const double current = source[static_cast<std::size_t>(y) * static_cast<std::size_t>(cellsX + 1) + static_cast<std::size_t>(x)];
				double newValue = current;
				switch (modifier.type)
				{
				case TerrainModifierType::Hill:
					newValue = modifier.height / (1.0 + (distance * distance) / (modifier.radius * modifier.radius));
					break;
				case TerrainModifierType::Sphere:
					newValue = std::sqrt(std::max(0.0, modifier.radius * modifier.radius - distance * distance)) + modifier.height;
					break;
				case TerrainModifierType::Cone:
					newValue = (modifier.radius - distance) * modifier.height / modifier.radius;
					break;
				case TerrainModifierType::Noise:
					newValue = modifier.height * (randomValue(x, y, modifier.seed) - 0.5) * (1.0 - distance / modifier.radius);
					break;
				case TerrainModifierType::Scale:
					newValue = maxHeight > 1e-9 ? current * modifier.height / maxHeight : current;
					break;
				case TerrainModifierType::Level:
					newValue = modifier.height;
					break;
				case TerrainModifierType::Smooth:
				{
					double total = 0.0;
					int count = 0;
					for (int dy = -1; dy <= 1; ++dy)
					{
						for (int dx = -1; dx <= 1; ++dx)
						{
							const int nx = std::clamp(x + dx, 0, cellsX);
							const int ny = std::clamp(y + dy, 0, cellsY);
							total += source[static_cast<std::size_t>(ny) * static_cast<std::size_t>(cellsX + 1) + static_cast<std::size_t>(nx)];
							++count;
						}
					}
					newValue = total / static_cast<double>(count);
					break;
				}
				case TerrainModifierType::Terrace:
					if (modifier.height > 1e-9)
					{
						newValue = std::round(current / modifier.height) * modifier.height;
					}
					break;
				case TerrainModifierType::Mdf:
					break;
				}
				double value = current;
				applyValue(modifier.mode, value, newValue);
				terrain.setHeight(x, y, value);
			}
		}
		return true;
	}
}
