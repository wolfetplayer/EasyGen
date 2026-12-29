#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace easygen
{
	struct Vec3
	{
		double x = 0.0;
		double y = 0.0;
		double z = 0.0;
	};

	enum class BrushSyntax
	{
		Classic,
		BrushDef,
		BrushDef2,
		BrushDef3
	};

	struct BrushPlane
	{
		Vec3        points[3];
		std::string texture;
	};

	struct Brush
	{
		BrushSyntax              syntax = BrushSyntax::Classic;
		std::vector<BrushPlane>  planes;
		std::size_t              line = 0;
	};

	enum class PatchSyntax
	{
		PatchDef2,
		PatchDef3
	};

	struct PatchControlPoint
	{
		Vec3   position;
		double u = 0.0;
		double v = 0.0;
	};

	struct Patch
	{
		PatchSyntax                   syntax = PatchSyntax::PatchDef2;
		std::string                   shader;
		int                           width = 0;
		int                           height = 0;
		std::vector<PatchControlPoint> controlPoints;
		std::size_t                   line = 0;
	};

	struct EntityProperty
	{
		std::string key;
		std::string value;
	};

	struct Entity
	{
		std::vector<EntityProperty> properties;
		std::vector<Brush>          brushes;
		std::vector<Patch>          patches;
		std::size_t                 line = 0;

		const std::string *find(std::string_view key) const;
		std::string        classname() const;
	};

	struct Map
	{
		std::vector<Entity>      entities;
		std::vector<std::string> warnings;
	};
}
