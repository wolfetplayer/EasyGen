#pragma once

#include "easygen/core/terrain.hpp"

#include <string>
#include <vector>

namespace easygen
{
	struct MdfInstruction
	{
		int         op = 0;
		int         dst = -1;
		int         src = -1;
		double      constant = 0.0;
		int         jump = -1;
		int         args[4]{};
		std::string label;
	};

	struct MdfProgram
	{
		std::string                    name;
		std::string                    description;
		bool                           modeAdd = true;
		bool                           modeCompare = true;
		bool                           modeForce = false;
		bool                           squareRadius = false;
		bool                           radius = false;
		bool                           positiveHeight = false;
		std::vector<MdfInstruction>    code;
		int                            variableCount = 0;

		bool loaded() const { return !code.empty(); }
	};

	bool loadMdf(const std::string& path, MdfProgram& program, std::string& error);
	bool applyMdfModifier(Terrain& terrain, const MdfProgram& program, double x, double y, double radius, double height, int mode, std::string& error);
}
