#pragma once

#include "easygen/core/terrain.hpp"

#include <string>

namespace easygen
{
	struct ProjectSettings
	{
		int         activeLayer = 0;
		std::string referencePath;
		std::string textureRoot;
		std::string terrainTopShader = "common/terrain";
		std::string terrainShaderFolder;
		std::string terrainShaderName;
		std::string terrainShaderFile;
		std::string materialOutputRoot;
		std::string terrainAlphamap;
		bool        writeMaterialFiles = true;
		bool        texturedPreview = true;
		bool        terrainWireframe = false;
		bool        showReference = true;
		bool        referenceWireframe = false;
		bool        hideUtility = true;
		float       referenceOpacity = 0.78f;
		float       brushRadius = 128.0f;
		float       brushStrength = 2.0f;
		float       flySpeed = 900.0f;
		int         sculptTool = 0;
		float       textureScale = 256.0f;
		float       heightmapMin = 0.0f;
		float       heightmapMax = 1024.0f;
		double      cameraX = 0.0;
		double      cameraY = 0.0;
		double      cameraZ = 0.0;
		double      cameraYaw = 2.30;
		double      cameraPitch = -0.55;
		double      cameraFov = 50.0;
	};

	struct Project
	{
		Terrain         terrain;
		TerrainMaterial material;
		ProjectSettings settings;
		struct Model
		{
			std::string path;
			Vec3        origin;
			double      yaw = 0.0;
			double      scale = 1.0;
			// Original file or archive path used to load the model. path remains the
			// game-relative path written to misc_model entities.
			std::string sourcePath;
		};
		std::vector<Model> models;
		struct Modifier
		{
			int      type = 0;
			int      mode = 0;
			double   x = 0.0;
			double   y = 0.0;
			double   radius = 512.0;
			double   height = 64.0;
			double   scale = 1.0;
			unsigned seed = 1;
			int      iterations = 64;
			bool     enabled = true;
		};
		std::vector<Modifier> modifiers;
	};

	bool saveProject(const Project& project, const std::string& path, std::string& error);
	bool loadProject(Project& project, const std::string& path, std::string& error);
	bool resolveProjectAssetPath(const std::string& projectPath, const std::string& assetPath, std::string& resolved);
	bool resolveProjectPath(const std::string& projectPath, const std::string& storedPath, const std::string& fallbackPath, std::string& resolved, bool requireDirectory = true);
}
