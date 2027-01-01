#include "easygen/core/model.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <utility>

namespace easygen
{
	std::string normalizeModelExportPath(const std::string& path, const std::string& textureRoot)
	{
		if (path.empty())
		{
			return {};
		}
		const std::filesystem::path modelPath(path);
		const std::filesystem::path normalized = modelPath.lexically_normal();
		const std::string generic = normalized.generic_string();

		std::vector<std::string> parts;
		std::size_t start = 0;
		while (start <= generic.size())
		{
			const std::size_t slash = generic.find('/', start);
			const std::string part = generic.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
			if (!part.empty() && part != ".")
			{
				parts.push_back(part);
			}
			if (slash == std::string::npos)
			{
				break;
			}
			start = slash + 1;
		}

		auto lower = [](std::string value) {
			for (char& c : value)
			{
				if (c >= 'A' && c <= 'Z')
				{
					c = static_cast<char>(c - 'A' + 'a');
				}
			}
			return value;
		};

		// The closest "models" ancestor is the game-relative model root.
		int modelsIndex = -1;
		for (int i = 0; i + 1 < static_cast<int>(parts.size()); ++i)
		{
			if (lower(parts[static_cast<std::size_t>(i)]) == "models")
			{
				modelsIndex = i;
			}
		}
		if (modelsIndex >= 0)
		{
			std::string result = "models";
			for (int i = modelsIndex + 1; i < static_cast<int>(parts.size()); ++i)
			{
				result += '/';
				result += parts[static_cast<std::size_t>(i)];
			}
			return result;
		}

		if (!modelPath.is_absolute() && !modelPath.has_root_name())
		{
			return generic;
		}

		std::error_code code;
		if (!textureRoot.empty() && std::filesystem::is_directory(std::filesystem::path(textureRoot), code))
		{
			const std::filesystem::path relative = std::filesystem::relative(normalized, std::filesystem::path(textureRoot), code);
			if (!code && !relative.empty())
			{
				const std::string relativeGeneric = relative.generic_string();
				if (relativeGeneric.rfind("..", 0) != 0 && relativeGeneric != ".")
				{
					return relativeGeneric;
				}
			}
		}

		static const char* const gameRoots[] = { "main", "etmain", "baseq3", "base", "q3ut4", "missionpack" };
		int rootIndex = -1;
		for (int i = 0; i + 1 < static_cast<int>(parts.size()); ++i)
		{
			const std::string part = lower(parts[static_cast<std::size_t>(i)]);
			for (const char* root : gameRoots)
			{
				if (part == root)
				{
					rootIndex = i;
				}
			}
		}
		if (rootIndex >= 0)
		{
			std::string result;
			for (int i = rootIndex + 1; i < static_cast<int>(parts.size()); ++i)
			{
				if (!result.empty())
				{
					result += '/';
				}
				result += parts[static_cast<std::size_t>(i)];
			}
			return result;
		}

		const std::string filename = normalized.filename().generic_string();
		return filename.empty() ? std::string() : "models/" + filename;
	}

	namespace
	{
		std::int32_t readI32(const std::vector<unsigned char>& data, std::size_t offset)
		{
			return static_cast<std::int32_t>(
				static_cast<std::uint32_t>(data[offset]) |
				(static_cast<std::uint32_t>(data[offset + 1]) << 8) |
				(static_cast<std::uint32_t>(data[offset + 2]) << 16) |
				(static_cast<std::uint32_t>(data[offset + 3]) << 24));
		}

		std::int16_t readI16(const std::vector<unsigned char>& data, std::size_t offset)
		{
			return static_cast<std::int16_t>(data[offset] | (data[offset + 1] << 8));
		}

		std::string readName(const std::vector<unsigned char>& data, std::size_t offset, std::size_t size)
		{
			std::string value;
			for (std::size_t i = 0; i < size && offset + i < data.size(); ++i)
			{
				const unsigned char c = data[offset + i];
				if (c == 0)
				{
					break;
				}
				value.push_back(static_cast<char>(c));
			}
			return value;
		}

		bool inRange(const std::vector<unsigned char>& data, std::size_t offset, std::size_t size)
		{
			return offset <= data.size() && size <= data.size() - offset;
		}
	}

	bool Md3Model::load(const std::string& path, std::string& error)
	{
		std::ifstream file(path, std::ios::binary | std::ios::ate);
		if (!file)
		{
			error = "cannot open model: " + path;
			return false;
		}
		const std::streamoff fileSize = file.tellg();
		if (fileSize < 108 || fileSize > 128 * 1024 * 1024)
		{
			error = "invalid model size: " + path;
			return false;
		}
		file.seekg(0, std::ios::beg);
		std::vector<unsigned char> data(static_cast<std::size_t>(fileSize));
		file.read(reinterpret_cast<char*>(data.data()), fileSize);
		if (!file)
		{
			error = "failed to read model: " + path;
			return false;
		}
		return loadFromMemory(data, path, error);
	}

	bool Md3Model::loadFromMemory(const std::vector<unsigned char>& data, const std::string& label, std::string& error)
	{
		if (data.size() < 108 || data.size() > 128 * 1024 * 1024)
		{
			error = "invalid model size: " + label;
			return false;
		}
		if (data[0] != 'I' || data[1] != 'D' || data[2] != 'P' || data[3] != '3')
		{
			error = "not an MD3 model: " + label;
			return false;
		}
		if (readI32(data, 4) != 15)
		{
			error = "unsupported MD3 version: " + label;
			return false;
		}

		const int numSurfaces = readI32(data, 84);
		const int surfaceOffset = readI32(data, 100);
		if (numSurfaces < 0 || numSurfaces > 4096 || surfaceOffset < 0 || !inRange(data, static_cast<std::size_t>(surfaceOffset), 108))
		{
			error = "invalid MD3 header: " + label;
			return false;
		}

		name = readName(data, 8, 68);
		surfaces.clear();
		minBounds = Vec3{ std::numeric_limits<double>::max(), std::numeric_limits<double>::max(), std::numeric_limits<double>::max() };
		maxBounds = Vec3{ std::numeric_limits<double>::lowest(), std::numeric_limits<double>::lowest(), std::numeric_limits<double>::lowest() };
		std::size_t offset = static_cast<std::size_t>(surfaceOffset);
		for (int surfaceIndex = 0; surfaceIndex < numSurfaces; ++surfaceIndex)
		{
			if (!inRange(data, offset, 108))
			{
				error = "truncated MD3 surface: " + label;
				return false;
			}
			const std::string surfaceName = readName(data, offset + 4, 68);
			const int numFrames = readI32(data, static_cast<std::size_t>(offset) + 72);
			const int numSkins = readI32(data, static_cast<std::size_t>(offset) + 76);
			const int numVertices = readI32(data, static_cast<std::size_t>(offset) + 80);
			const int numTriangles = readI32(data, static_cast<std::size_t>(offset) + 84);
			const int triStart = readI32(data, static_cast<std::size_t>(offset) + 88);
			const int headerSize = readI32(data, static_cast<std::size_t>(offset) + 92);
			const int stStart = readI32(data, static_cast<std::size_t>(offset) + 96);
			const int vertexStart = readI32(data, static_cast<std::size_t>(offset) + 100);
			const int meshSize = readI32(data, static_cast<std::size_t>(offset) + 104);
			if (numFrames < 1 || numSkins < 1 || numVertices < 0 || numTriangles < 0 ||
			    triStart < 0 || headerSize < 108 || stStart < 0 || vertexStart < 0 || meshSize < 108 ||
			    !inRange(data, offset, static_cast<std::size_t>(meshSize)))
			{
				error = "invalid MD3 surface header: " + label;
				return false;
			}

			Md3Surface surface;
			surface.name = surfaceName;
			surface.shader = readName(data, offset + static_cast<std::size_t>(headerSize), 68);
			if (surface.shader.empty())
			{
				surface.shader = "common/caulk";
			}
			if (numTriangles > 0 && !inRange(data, offset + static_cast<std::size_t>(triStart), static_cast<std::size_t>(numTriangles) * 12))
			{
				error = "truncated MD3 triangles: " + label;
				return false;
			}
			if (numVertices > 0 && (!inRange(data, offset + static_cast<std::size_t>(stStart), static_cast<std::size_t>(numVertices) * 8) ||
			                        !inRange(data, offset + static_cast<std::size_t>(vertexStart), static_cast<std::size_t>(numVertices) * 8)))
			{
				error = "truncated MD3 vertices: " + label;
				return false;
			}

			surface.vertices.resize(static_cast<std::size_t>(numVertices));
			for (int i = 0; i < numVertices; ++i)
			{
				const std::size_t vertexOffset = offset + static_cast<std::size_t>(vertexStart) + static_cast<std::size_t>(i) * 8;
				const std::size_t uvOffset = offset + static_cast<std::size_t>(stStart) + static_cast<std::size_t>(i) * 8;
				Md3Vertex& vertex = surface.vertices[static_cast<std::size_t>(i)];
				vertex.x = static_cast<float>(readI16(data, vertexOffset)) / 64.0f;
				vertex.y = static_cast<float>(readI16(data, vertexOffset + 2)) / 64.0f;
				vertex.z = static_cast<float>(readI16(data, vertexOffset + 4)) / 64.0f;
				std::memcpy(&vertex.s, data.data() + uvOffset, 4);
				std::memcpy(&vertex.t, data.data() + uvOffset + 4, 4);
				minBounds.x = std::min(minBounds.x, static_cast<double>(vertex.x));
				minBounds.y = std::min(minBounds.y, static_cast<double>(vertex.y));
				minBounds.z = std::min(minBounds.z, static_cast<double>(vertex.z));
				maxBounds.x = std::max(maxBounds.x, static_cast<double>(vertex.x));
				maxBounds.y = std::max(maxBounds.y, static_cast<double>(vertex.y));
				maxBounds.z = std::max(maxBounds.z, static_cast<double>(vertex.z));
			}
			surface.triangles.resize(static_cast<std::size_t>(numTriangles));
			for (int i = 0; i < numTriangles; ++i)
			{
				const std::size_t triOffset = offset + static_cast<std::size_t>(triStart) + static_cast<std::size_t>(i) * 12;
				surface.triangles[static_cast<std::size_t>(i)] = {
					readI32(data, triOffset),
					readI32(data, triOffset + 4),
					readI32(data, triOffset + 8)
				};
			}
			surfaces.push_back(std::move(surface));
			offset += static_cast<std::size_t>(meshSize);
		}
		return true;
	}
}
