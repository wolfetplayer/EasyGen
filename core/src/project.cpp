#include "easygen/core/project.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <utility>
#include <vector>

namespace easygen
{
	namespace
	{
		constexpr char kAppName[8] = { 'E', 'A', 'S', 'Y', 'G', 'E', 'N', '\0' };
	constexpr float kVersion = 8.0f;
	constexpr float kVersion7 = 7.0f;
	constexpr float kVersion6 = 6.0f;
	constexpr float kVersion5 = 5.0f;
	constexpr float kVersion4 = 4.0f;
	constexpr float kVersion3 = 3.0f;
	constexpr float kVersion2 = 2.0f;
		constexpr char kMagic[4] = { 'E', 'G', 'P', '2' };
		constexpr std::size_t kMaxString = 4096;
		constexpr std::uint32_t kMaxVertices = 4u * 1024u * 1024u;

		template <typename T>
		void writePod(std::ostream& out, const T& value)
		{
			out.write(reinterpret_cast<const char*>(&value), sizeof(T));
		}

		template <typename T>
		bool readPod(std::istream& in, T& value)
		{
			in.read(reinterpret_cast<char*>(&value), sizeof(T));
			return static_cast<bool>(in);
		}

		void writeBool(std::ostream& out, bool value)
		{
			const std::uint8_t byte = value ? 1 : 0;
			writePod(out, byte);
		}

		bool readBool(std::istream& in, bool& value)
		{
			std::uint8_t byte = 0;
			if (!readPod(in, byte))
			{
				return false;
			}
			value = byte != 0;
			return true;
		}

		void writeString(std::ostream& out, const std::string& value)
		{
			const std::uint32_t size = static_cast<std::uint32_t>(value.size());
			writePod(out, size);
			if (size != 0)
			{
				out.write(value.data(), static_cast<std::streamsize>(size));
			}
		}

		bool readString(std::istream& in, std::string& value)
		{
			std::uint32_t size = 0;
			if (!readPod(in, size) || size > kMaxString)
			{
				return false;
			}
			value.resize(size);
			if (size != 0)
			{
				in.read(value.data(), static_cast<std::streamsize>(size));
			}
			return static_cast<bool>(in);
		}

		bool finite(double value)
		{
			return std::isfinite(value);
		}

		void writeSettings(std::ostream& out, const ProjectSettings& settings)
		{
			writePod(out, settings.activeLayer);
			writeString(out, settings.referencePath);
			writeString(out, settings.textureRoot);
			writeString(out, settings.terrainTopShader);
			writeString(out, settings.terrainShaderFolder);
			writeString(out, settings.terrainShaderName);
			writeString(out, settings.terrainShaderFile);
			writeString(out, settings.materialOutputRoot);
			writeString(out, settings.terrainAlphamap);
			writeBool(out, settings.writeMaterialFiles);
			writeBool(out, settings.texturedPreview);
			writeBool(out, settings.terrainWireframe);
			writeBool(out, settings.showReference);
			writeBool(out, settings.referenceWireframe);
			writeBool(out, settings.hideUtility);
			writePod(out, settings.referenceOpacity);
			writePod(out, settings.brushRadius);
			writePod(out, settings.brushStrength);
			writePod(out, settings.flySpeed);
			writePod(out, settings.sculptTool);
			writePod(out, settings.textureScale);
			writePod(out, settings.heightmapMin);
			writePod(out, settings.heightmapMax);
			writePod(out, settings.cameraX);
			writePod(out, settings.cameraY);
			writePod(out, settings.cameraZ);
			writePod(out, settings.cameraYaw);
			writePod(out, settings.cameraPitch);
			writePod(out, settings.cameraFov);
		}

		bool readSettings(std::istream& in, ProjectSettings& settings)
		{
			if (!readPod(in, settings.activeLayer) ||
			    !readString(in, settings.referencePath) ||
			    !readString(in, settings.textureRoot) ||
			    !readString(in, settings.terrainTopShader) ||
			    !readString(in, settings.terrainShaderFolder) ||
			    !readString(in, settings.terrainShaderName) ||
			    !readString(in, settings.terrainShaderFile) ||
			    !readString(in, settings.materialOutputRoot) ||
			    !readString(in, settings.terrainAlphamap) ||
			    !readBool(in, settings.writeMaterialFiles) ||
			    !readBool(in, settings.texturedPreview) ||
			    !readBool(in, settings.terrainWireframe) ||
			    !readBool(in, settings.showReference) ||
			    !readBool(in, settings.referenceWireframe) ||
			    !readBool(in, settings.hideUtility) ||
			    !readPod(in, settings.referenceOpacity) ||
			    !readPod(in, settings.brushRadius) ||
			    !readPod(in, settings.brushStrength) ||
			    !readPod(in, settings.flySpeed) ||
			    !readPod(in, settings.sculptTool) ||
			    !readPod(in, settings.textureScale) ||
			    !readPod(in, settings.heightmapMin) ||
			    !readPod(in, settings.heightmapMax) ||
			    !readPod(in, settings.cameraX) ||
			    !readPod(in, settings.cameraY) ||
			    !readPod(in, settings.cameraZ) ||
			    !readPod(in, settings.cameraYaw) ||
			    !readPod(in, settings.cameraPitch) ||
			    !readPod(in, settings.cameraFov))
			{
				return false;
			}
			return finite(settings.referenceOpacity) && finite(settings.brushRadius) &&
			       finite(settings.brushStrength) && finite(settings.flySpeed) &&
			       finite(settings.textureScale) && finite(settings.heightmapMin) &&
			       finite(settings.heightmapMax) && finite(settings.cameraX) &&
			       finite(settings.cameraY) && finite(settings.cameraZ) &&
			       finite(settings.cameraYaw) && finite(settings.cameraPitch) &&
			       finite(settings.cameraFov);
		}

		bool loadLegacyProject(std::istream& in, Project& project, std::string& error)
		{
			bool            haveGrid = false;
			bool            haveMaterial = false;
			int             cellsX = 0;
			int             cellsY = 0;
			float           widthX = 0.0f;
			float           widthY = 0.0f;
			float           originX = 0.0f;
			float           originY = 0.0f;
			float           originZ = 0.0f;
			std::vector<float>   heights;
			std::vector<std::int32_t> alpha;
			std::vector<std::uint8_t> faceFlags;
			TerrainMaterial material;

			while (true)
			{
				char name[32]{};
				std::int32_t blockSize = 0;
				in.read(name, sizeof(name));
				if (in.gcount() == 0)
				{
					break;
				}
				if (!in || in.gcount() != static_cast<std::streamsize>(sizeof(name)) || !readPod(in, blockSize) || blockSize < 0)
				{
					error = "corrupted legacy project";
					return false;
				}
				const std::streampos blockStart = in.tellg();
				if (blockStart < 0)
				{
					error = "corrupted legacy project";
					return false;
				}
				const std::streampos blockEnd = blockStart + static_cast<std::streamoff>(blockSize);
				const std::string blockName(name);

				if (blockName == "GRID")
				{
					if (blockSize < 28 || !readPod(in, cellsX) || !readPod(in, cellsY) ||
					    !readPod(in, widthX) || !readPod(in, widthY) ||
					    !readPod(in, originX) || !readPod(in, originY) || !readPod(in, originZ))
					{
						error = "corrupted legacy terrain block";
						return false;
					}
					if (cellsX < 1 || cellsY < 1 || cellsX > 1024 || cellsY > 1024 ||
					    !finite(widthX) || !finite(widthY) || !finite(originX) || !finite(originY) || !finite(originZ) ||
					    widthX <= 0.0f || widthY <= 0.0f)
					{
						error = "invalid legacy terrain block";
						return false;
					}
					const std::size_t vertexCount = (static_cast<std::size_t>(cellsX) + 1) * (static_cast<std::size_t>(cellsY) + 1);
					if (vertexCount > kMaxVertices ||
					    blockSize < 28 + static_cast<std::int64_t>(vertexCount) * 8)
					{
						error = "invalid legacy terrain size";
						return false;
					}
					heights.resize(vertexCount);
					alpha.resize(vertexCount);
					for (float& height : heights)
					{
						if (!readPod(in, height) || !finite(height))
						{
							error = "invalid legacy terrain heights";
							return false;
						}
					}
					for (std::int32_t& index : alpha)
					{
						if (!readPod(in, index) || index < 0 || index > 255)
						{
							error = "invalid legacy alphamap";
							return false;
						}
					}
					const std::size_t faceCount = static_cast<std::size_t>(cellsX) * static_cast<std::size_t>(cellsY);
					if (vertexCount > kMaxVertices ||
					    blockSize < 28 + static_cast<std::int64_t>(vertexCount) * 8 + static_cast<std::int64_t>(faceCount) * 30)
					{
						error = "invalid legacy terrain face data";
						return false;
					}
					faceFlags.assign(faceCount, 0);
					for (std::size_t i = 0; i < faceCount; ++i)
					{
						char face[28]{};
						if (!in.read(face, sizeof(face)))
						{
							error = "truncated legacy terrain faces";
							return false;
						}
						std::uint32_t flags = 0;
						std::memcpy(&flags, face + 24, sizeof(flags));
						if ((flags & 0x01u) != 0)
						{
							faceFlags[i] |= 0x01u;
						}
					}
					std::vector<std::uint8_t> triProps(faceCount * 2, 0);
					if (!in.read(reinterpret_cast<char*>(triProps.data()), static_cast<std::streamsize>(triProps.size())))
					{
						error = "truncated legacy triangle data";
						return false;
					}
					for (std::size_t i = 0; i < faceCount; ++i)
					{
						if ((triProps[i * 2] & 0x01u) != 0)
						{
							faceFlags[i] |= 0x02u;
						}
						if ((triProps[i * 2 + 1] & 0x01u) != 0)
						{
							faceFlags[i] |= 0x04u;
						}
					}
					haveGrid = true;
				}
				else if (blockName == "ALPHAMAPMAN")
				{
					std::int32_t layerCount = 0;
					if (blockSize < 4 || !readPod(in, layerCount) || layerCount < 1 || layerCount > 256 ||
					    blockSize < 4 + layerCount * 259)
					{
						error = "invalid legacy material block";
						return false;
					}
					material.layers.resize(layerCount);
					for (int i = 0; i < layerCount; ++i)
					{
						std::uint32_t color = 0;
						char          filename[255]{};
						if (!readPod(in, color) || !in.read(filename, sizeof(filename)))
						{
							error = "truncated legacy material block";
							return false;
						}
						TerrainLayer& layer = material.layers[static_cast<std::size_t>(i)];
						layer.name = "Layer " + std::to_string(i);
						layer.color = {
							static_cast<float>(color & 0xFF) / 255.0f,
							static_cast<float>((color >> 8) & 0xFF) / 255.0f,
							static_cast<float>((color >> 16) & 0xFF) / 255.0f
						};
						std::string texture(filename);
						const std::size_t null = texture.find('\0');
						if (null != std::string::npos)
						{
							texture.resize(null);
						}
						std::replace(texture.begin(), texture.end(), '\\', '/');
						layer.texture = texture;
					}
					haveMaterial = true;
				}

				in.seekg(blockEnd);
				if (!in)
				{
					error = "truncated legacy project";
					return false;
				}
			}

			if (!haveGrid)
			{
				error = "legacy project has no terrain block";
				return false;
			}

			int               maxAlpha = 0;
			for (const std::int32_t index : alpha)
			{
				maxAlpha = std::max(maxAlpha, static_cast<int>(index));
			}
			if (!haveMaterial)
			{
				material = defaultTerrainMaterial();
			}
			while (material.layers.size() <= static_cast<std::size_t>(maxAlpha) && material.layers.size() < 256)
			{
				const std::size_t index = material.layers.size();
				TerrainLayer     layer;
				layer.name = "Layer " + std::to_string(index);
				layer.texture = "textures/terrain/terrain_" + std::to_string(index);
				material.layers.push_back(layer);
			}
			if (material.layers.size() <= static_cast<std::size_t>(maxAlpha))
			{
				error = "legacy project uses more than 256 layers";
				return false;
			}
			for (std::size_t i = 0; i < material.layers.size(); ++i)
			{
				if (material.layers[i].texture.empty())
				{
					material.layers[i].texture = "textures/terrain/terrain_" + std::to_string(i);
				}
			}

			Terrain terrain;
			terrain.reset(cellsX, cellsY, originX, originY, originX + widthX, originY + widthY, 0.0);
			for (int y = 0; y <= cellsY; ++y)
			{
				for (int x = 0; x <= cellsX; ++x)
				{
					const std::size_t index = static_cast<std::size_t>(y) * (static_cast<std::size_t>(cellsX) + 1) + static_cast<std::size_t>(x);
					terrain.setHeight(x, y, heights[index]);
					terrain.setLayer(x, y, alpha[index]);
				}
			}
			for (int y = 0; y < cellsY; ++y)
			{
				for (int x = 0; x < cellsX; ++x)
				{
					const std::uint8_t flags = faceFlags[static_cast<std::size_t>(y) * static_cast<std::size_t>(cellsX) + static_cast<std::size_t>(x)];
					if ((flags & 0x01u) != 0)
					{
						terrain.swapDiagonal(x, y);
					}
					if ((flags & 0x02u) != 0)
					{
						terrain.setTriangleExcluded(x, y, 0, true);
					}
					if ((flags & 0x04u) != 0)
					{
						terrain.setTriangleExcluded(x, y, 1, true);
					}
				}
			}
			terrain.clearDirty();
			project.terrain = terrain;
			project.material = material;
			project.settings = ProjectSettings{};
			return true;
		}
	}

	bool saveProject(const Project& project, const std::string& path, std::string& error)
	{
		if (!project.terrain.valid())
		{
			error = "terrain is not initialized";
			return false;
		}
		if (project.material.layers.empty() || project.material.layers.size() > 256)
		{
			error = "project material has an invalid layer count";
			return false;
		}
		if (!std::isfinite(project.material.referenceTextureScale) || project.material.referenceTextureScale <= 0.0f)
		{
			error = "project material has an invalid reference texture scale";
			return false;
		}
		for (const TerrainLayer& layer : project.material.layers)
		{
			if (!std::isfinite(layer.textureScale) || layer.textureScale <= 0.0f)
			{
				error = "project material has an invalid layer texture scale";
				return false;
			}
		}

		std::ofstream out(path, std::ios::binary | std::ios::trunc);
		if (!out)
		{
			error = "cannot open project: " + path;
			return false;
		}

		out.write(kAppName, sizeof(kAppName));
		writePod(out, kVersion);
		out.write(kMagic, sizeof(kMagic));

		const std::int32_t cellsX = project.terrain.cellsX();
		const std::int32_t cellsY = project.terrain.cellsY();
		writePod(out, cellsX);
		writePod(out, cellsY);
		writePod(out, project.terrain.minX());
		writePod(out, project.terrain.minY());
		writePod(out, project.terrain.maxX());
		writePod(out, project.terrain.maxY());

		const std::uint32_t vertexCount = static_cast<std::uint32_t>(project.terrain.verticesX() * project.terrain.verticesY());
		writePod(out, vertexCount);
		for (int y = 0; y <= project.terrain.cellsY(); ++y)
		{
			for (int x = 0; x <= project.terrain.cellsX(); ++x)
			{
				writePod(out, project.terrain.heightAt(x, y));
			}
		}
		writePod(out, vertexCount);
		for (int y = 0; y <= project.terrain.cellsY(); ++y)
		{
			for (int x = 0; x <= project.terrain.cellsX(); ++x)
			{
				const std::int32_t layer = project.terrain.layerAt(x, y);
				writePod(out, layer);
			}
		}
		const std::uint32_t faceCount = static_cast<std::uint32_t>(project.terrain.cellsX() * project.terrain.cellsY());
		writePod(out, faceCount);
		for (int y = 0; y < project.terrain.cellsY(); ++y)
		{
			for (int x = 0; x < project.terrain.cellsX(); ++x)
			{
				std::uint8_t flags = 0;
				if (project.terrain.faceInverted(x, y))
				{
					flags |= 0x01u;
				}
				if (project.terrain.triangleExcluded(x, y, 0))
				{
					flags |= 0x02u;
				}
				if (project.terrain.triangleExcluded(x, y, 1))
				{
					flags |= 0x04u;
				}
				writePod(out, flags);
			}
		}

		const std::uint32_t layerCount = static_cast<std::uint32_t>(project.material.layers.size());
		writePod(out, layerCount);
		for (const TerrainLayer& layer : project.material.layers)
		{
			writeString(out, layer.name);
			writeString(out, layer.texture);
			writePod(out, layer.color[0]);
			writePod(out, layer.color[1]);
			writePod(out, layer.color[2]);
			writePod(out, layer.width);
			writePod(out, layer.height);
			writePod(out, layer.textureScale);
			writeString(out, layer.surfaceSteps);
		}

		ProjectSettings settings = project.settings;
		settings.textureScale = project.material.referenceTextureScale;
		writeSettings(out, settings);
		const std::uint32_t modelCount = static_cast<std::uint32_t>(project.models.size());
		writePod(out, modelCount);
		for (const Project::Model& model : project.models)
		{
			writeString(out, model.path);
			writePod(out, model.origin.x);
			writePod(out, model.origin.y);
			writePod(out, model.origin.z);
			writePod(out, model.yaw);
			writePod(out, model.scale);
			writeString(out, model.sourcePath);
		}
		const std::uint32_t modifierCount = static_cast<std::uint32_t>(project.modifiers.size());
		writePod(out, modifierCount);
		for (const Project::Modifier& modifier : project.modifiers)
		{
			writePod(out, modifier.type);
			writePod(out, modifier.mode);
			writePod(out, modifier.x);
			writePod(out, modifier.y);
			writePod(out, modifier.radius);
			writePod(out, modifier.height);
			writePod(out, modifier.scale);
			writePod(out, modifier.seed);
			writePod(out, modifier.iterations);
			const std::uint8_t enabled = modifier.enabled ? 1u : 0u;
			writePod(out, enabled);
		}
		if (!out)
		{
			error = "failed while writing project: " + path;
			return false;
		}
		return true;
	}

	bool loadProject(Project& project, const std::string& path, std::string& error)
	{
		std::ifstream in(path, std::ios::binary);
		if (!in)
		{
			error = "cannot open project: " + path;
			return false;
		}

		char appName[8]{};
		float version = 0.0f;
		char magic[4]{};
		in.read(appName, sizeof(appName));
		if (!readPod(in, version))
		{
			error = "truncated project file: " + path;
			return false;
		}
		if (std::strncmp(appName, "EASYGEN", 7) != 0)
		{
			error = "not an EasyGen project: " + path;
			return false;
		}
		if (std::fabs(version - 1.4f) < 0.001f)
		{
			Project legacy;
			if (!loadLegacyProject(in, legacy, error))
			{
				return false;
			}
			project = std::move(legacy);
			return true;
		}
		if (std::fabs(version - kVersion) > 0.001f && std::fabs(version - kVersion7) > 0.001f &&
		    std::fabs(version - kVersion6) > 0.001f &&
		    std::fabs(version - kVersion5) > 0.001f &&
		    std::fabs(version - kVersion4) > 0.001f && std::fabs(version - kVersion3) > 0.001f &&
		    std::fabs(version - kVersion2) > 0.001f)
		{
			error = "legacy EasyGen project version " + std::to_string(version) + " is not supported";
			return false;
		}
		if (!in.read(magic, sizeof(magic)))
		{
			error = "truncated project file: " + path;
			return false;
		}
		if (std::memcmp(magic, kMagic, sizeof(kMagic)) != 0)
		{
			error = "invalid project header: " + path;
			return false;
		}

		std::int32_t cellsX = 0;
		std::int32_t cellsY = 0;
		double minX = 0.0;
		double minY = 0.0;
		double maxX = 0.0;
		double maxY = 0.0;
		if (!readPod(in, cellsX) || !readPod(in, cellsY) ||
		    !readPod(in, minX) || !readPod(in, minY) || !readPod(in, maxX) || !readPod(in, maxY))
		{
			error = "truncated project terrain: " + path;
			return false;
		}
		if (cellsX < 1 || cellsY < 1 || cellsX > 1024 || cellsY > 1024 ||
		    !finite(minX) || !finite(minY) || !finite(maxX) || !finite(maxY) || maxX <= minX || maxY <= minY)
		{
			error = "invalid project terrain: " + path;
			return false;
		}

		const std::size_t expected = (static_cast<std::size_t>(cellsX) + 1) * (static_cast<std::size_t>(cellsY) + 1);
		std::uint32_t vertexCount = 0;
		if (!readPod(in, vertexCount) || vertexCount != expected || vertexCount > kMaxVertices)
		{
			error = "invalid project vertex count: " + path;
			return false;
		}
		std::vector<double> heights(vertexCount);
		for (double& height : heights)
		{
			if (!readPod(in, height) || !finite(height))
			{
				error = "invalid project height data: " + path;
				return false;
			}
		}

		std::uint32_t alphaCount = 0;
		if (!readPod(in, alphaCount) || alphaCount != vertexCount)
		{
			error = "invalid project alphamap size: " + path;
			return false;
		}
		std::vector<std::int32_t> alpha(alphaCount);
		for (std::int32_t& index : alpha)
		{
			if (!readPod(in, index) || index < 0 || index > 255)
			{
				error = "invalid project alphamap data: " + path;
				return false;
			}
		}
		std::vector<std::uint8_t> faceFlags;
		if (version >= 2.5f)
		{
			std::uint32_t faceCount = 0;
			const std::size_t expectedFaces = static_cast<std::size_t>(cellsX) * static_cast<std::size_t>(cellsY);
			if (!readPod(in, faceCount) || faceCount != expectedFaces)
			{
				error = "invalid project triangle flags: " + path;
				return false;
			}
			faceFlags.resize(faceCount);
			for (std::uint8_t& flags : faceFlags)
			{
				if (!readPod(in, flags) || (flags & 0xF8u) != 0)
				{
					error = "invalid project triangle flags: " + path;
					return false;
				}
			}
		}

		std::uint32_t layerCount = 0;
		if (!readPod(in, layerCount) || layerCount == 0 || layerCount > 256)
		{
			error = "invalid project material: " + path;
			return false;
		}
		TerrainMaterial material;
		material.layers.resize(layerCount);
		for (TerrainLayer& layer : material.layers)
		{
			if (!readString(in, layer.name) || !readString(in, layer.texture) ||
			    !readPod(in, layer.color[0]) || !readPod(in, layer.color[1]) || !readPod(in, layer.color[2]) ||
			    !readPod(in, layer.width) || !readPod(in, layer.height) ||
			    !finite(layer.color[0]) || !finite(layer.color[1]) || !finite(layer.color[2]) ||
			    layer.width <= 0 || layer.height <= 0)
			{
				error = "invalid project material: " + path;
				return false;
			}
			if (version >= 5.5f)
			{
				if (!readPod(in, layer.textureScale) || !finite(layer.textureScale) || layer.textureScale <= 0.0f)
				{
					error = "invalid project material: " + path;
					return false;
				}
			}
			if (version >= 6.5f)
			{
				if (!readString(in, layer.surfaceSteps))
				{
					error = "invalid project material: " + path;
					return false;
				}
			}
		}
		for (const std::int32_t index : alpha)
		{
			if (index >= static_cast<std::int32_t>(layerCount))
			{
				error = "project alphamap references a missing layer: " + path;
				return false;
			}
		}

		ProjectSettings settings;
		if (!readSettings(in, settings))
		{
			error = "invalid project settings: " + path;
			return false;
		}
		const float referenceTextureScale = settings.textureScale > 0.0f ? settings.textureScale : 256.0f;
		material.referenceTextureScale = referenceTextureScale;
		if (version < 5.5f)
		{
			for (TerrainLayer& layer : material.layers)
			{
				layer.textureScale = referenceTextureScale;
			}
		}
		std::vector<Project::Model> models;
		if (version >= 3.5f)
		{
			std::uint32_t modelCount = 0;
			if (!readPod(in, modelCount) || modelCount > 4096)
			{
				error = "invalid project model list: " + path;
				return false;
			}
			models.resize(modelCount);
			for (Project::Model& model : models)
			{
				if (!readString(in, model.path) || !readPod(in, model.origin.x) || !readPod(in, model.origin.y) ||
				    !readPod(in, model.origin.z) || !readPod(in, model.yaw) || !readPod(in, model.scale) ||
				    !finite(model.origin.x) || !finite(model.origin.y) || !finite(model.origin.z) ||
				    !finite(model.yaw) || !finite(model.scale))
				{
					error = "invalid project model: " + path;
					return false;
				}
				if (version >= 7.5f && !readString(in, model.sourcePath))
				{
					error = "invalid project model: " + path;
					return false;
				}
			}
		}
		std::vector<Project::Modifier> modifiers;
		if (version >= 4.5f)
		{
			std::uint32_t modifierCount = 0;
			if (!readPod(in, modifierCount) || modifierCount > 1024)
			{
				error = "invalid project modifier list: " + path;
				return false;
			}
			modifiers.resize(modifierCount);
			for (Project::Modifier& modifier : modifiers)
			{
				std::uint8_t enabled = 0;
				if (!readPod(in, modifier.type) || !readPod(in, modifier.mode) ||
				    !readPod(in, modifier.x) || !readPod(in, modifier.y) ||
				    !readPod(in, modifier.radius) || !readPod(in, modifier.height) ||
				    !readPod(in, modifier.scale) || !readPod(in, modifier.seed) ||
				    !readPod(in, modifier.iterations) || !readPod(in, enabled) ||
				    modifier.type < 0 || modifier.type > 9 || modifier.mode < 0 || modifier.mode > 2 ||
				    !finite(modifier.x) || !finite(modifier.y) || !finite(modifier.radius) ||
				    !finite(modifier.height) || !finite(modifier.scale) ||
				    modifier.radius <= 0.0 || modifier.scale <= 0.0 ||
				    modifier.iterations < 1 || modifier.iterations > 512 || enabled > 1)
				{
					error = "invalid project modifier: " + path;
					return false;
				}
				modifier.enabled = enabled != 0;
			}
		}

		Terrain terrain;
		terrain.reset(cellsX, cellsY, minX, minY, maxX, maxY, 0.0);
		std::size_t index = 0;
		for (int y = 0; y <= cellsY; ++y)
		{
			for (int x = 0; x <= cellsX; ++x, ++index)
			{
				terrain.setHeight(x, y, heights[index]);
				terrain.setLayer(x, y, alpha[index]);
			}
		}
		if (!faceFlags.empty())
		{
			for (int y = 0; y < cellsY; ++y)
			{
				for (int x = 0; x < cellsX; ++x)
				{
					const std::uint8_t flags = faceFlags[static_cast<std::size_t>(y) * static_cast<std::size_t>(cellsX) + static_cast<std::size_t>(x)];
					if ((flags & 0x01u) != 0)
					{
						terrain.swapDiagonal(x, y);
					}
					if ((flags & 0x02u) != 0)
					{
						terrain.setTriangleExcluded(x, y, 0, true);
					}
					if ((flags & 0x04u) != 0)
					{
						terrain.setTriangleExcluded(x, y, 1, true);
					}
				}
			}
		}
		terrain.clearDirty();

		project.terrain = terrain;
		project.material = material;
		project.settings = settings;
		project.models = std::move(models);
		project.modifiers = std::move(modifiers);
		return true;
	}

	namespace
	{
		bool isRegularFile(const std::filesystem::path& path)
		{
			std::error_code code;
			return std::filesystem::is_regular_file(path, code);
		}

		bool isDirectory(const std::filesystem::path& path)
		{
			std::error_code code;
			return !path.empty() && std::filesystem::is_directory(path, code);
		}
	}

	bool resolveProjectAssetPath(const std::string& projectPath, const std::string& assetPath, std::string& resolved)
	{
		if (assetPath.empty())
		{
			return false;
		}
		const std::filesystem::path asset(assetPath);
		const std::filesystem::path projectFile(projectPath);
		const std::filesystem::path projectDir = projectFile.has_parent_path() ? projectFile.parent_path() : std::filesystem::path(".");

		std::vector<std::filesystem::path> candidates;
		if (asset.is_absolute())
		{
			candidates.push_back(asset);
		}
		else
		{
			candidates.push_back(projectDir / asset);
			candidates.push_back(asset);
		}
		const std::filesystem::path filename = asset.filename();
		if (!filename.empty())
		{
			candidates.push_back(projectDir / filename);
			candidates.push_back(projectDir / "maps" / filename);
			if (projectDir.has_parent_path())
			{
				const std::filesystem::path parent = projectDir.parent_path();
				candidates.push_back(parent / filename);
				candidates.push_back(parent / "maps" / filename);
			}
		}

		for (const std::filesystem::path& candidate : candidates)
		{
			if (!isRegularFile(candidate))
			{
				continue;
			}
			std::error_code code;
			const std::filesystem::path absolute = std::filesystem::absolute(candidate, code);
			resolved = (code ? candidate : absolute).lexically_normal().string();
			return true;
		}
		return false;
	}

	bool resolveProjectPath(const std::string& projectPath, const std::string& storedPath, const std::string& fallbackPath, std::string& resolved, bool requireDirectory)
	{
		const std::filesystem::path projectFile(projectPath);
		const std::filesystem::path projectDir = projectFile.has_parent_path() ? projectFile.parent_path() : std::filesystem::path(".");

		std::vector<std::filesystem::path> candidates;
		auto addCandidate = [&](const std::filesystem::path& candidate) {
			if (candidate.empty())
			{
				return;
			}
			if (candidate.is_absolute())
			{
				candidates.push_back(candidate);
				return;
			}
			candidates.push_back(projectDir / candidate);
			candidates.push_back(candidate);
		};

		// Prefer the stored output folder, then the folder derived from the resolved
		// reference map, and finally the project's own folder. This lets a project
		// saved on another computer find its game root again instead of trying to
		// write to a path that only existed on the old machine.
		addCandidate(storedPath);
		addCandidate(fallbackPath);
		if (projectDir.filename() == "maps" && projectDir.has_parent_path())
		{
			candidates.push_back(projectDir.parent_path());
		}
		candidates.push_back(projectDir);

		for (const std::filesystem::path& candidate : candidates)
		{
			if (requireDirectory ? !isDirectory(candidate) : (!isDirectory(candidate) && !isRegularFile(candidate)))
			{
				continue;
			}
			std::error_code code;
			const std::filesystem::path absolute = std::filesystem::absolute(candidate, code);
			resolved = (code ? candidate : absolute).lexically_normal().string();
			return true;
		}
		return false;
	}
}
