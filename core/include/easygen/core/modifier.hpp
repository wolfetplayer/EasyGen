#pragma once

#include "easygen/core/terrain.hpp"

#include <memory>
#include <string>

namespace easygen
{
	struct MdfProgram;

	enum class TerrainModifierType
	{
		Hill,
		Sphere,
		Cone,
		Noise,
		Scale,
		Level,
		Smooth,
		Terrace,
		Erosion,
		Mdf
	};

	enum class TerrainModifierMode
	{
		Add,
		Compare,
		Replace
	};

	struct TerrainModifier
	{
		TerrainModifierType type = TerrainModifierType::Hill;
		TerrainModifierMode mode = TerrainModifierMode::Add;
		double              x = 0.0;
		double              y = 0.0;
		double              radius = 512.0;
		double              height = 64.0;
		double              scale = 1.0;
		unsigned            seed = 1;
		int                 iterations = 64;
		bool                enabled = true;
		std::shared_ptr<MdfProgram> program;
	};

	bool applyTerrainModifier(Terrain& terrain, const TerrainModifier& modifier, std::string& error);
}
