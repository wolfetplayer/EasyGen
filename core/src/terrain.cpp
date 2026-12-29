#include "easygen/core/terrain.hpp"

#include "easygen/core/math.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>

namespace easygen
{
	namespace
	{
		double interpolate(double a, double b, double t)
		{
			return a + (b - a) * t;
		}

		void writeNumber(std::ostream& out, double value)
		{
			out << std::fixed << std::setprecision(3) << value;
		}

		void writeFace(std::ostream& out, std::vector<Vec3> face, const Vec3& inside, const std::string& texture)
		{
			if (face.size() < 3)
			{
				return;
			}

			const Vec3 normal = cross(face[2] - face[0], face[1] - face[0]);
			Vec3       center;
			for (const Vec3& point : face)
			{
				center += point;
			}
			center = center / static_cast<double>(face.size());
			if (dot(normal, center - inside) < 0.0)
			{
				std::reverse(face.begin(), face.end());
			}

			out << "( ";
			writeNumber(out, face[0].x);
			out << ' ';
			writeNumber(out, face[0].y);
			out << ' ';
			writeNumber(out, face[0].z);
			out << " ) ( ";
			writeNumber(out, face[1].x);
			out << ' ';
			writeNumber(out, face[1].y);
			out << ' ';
			writeNumber(out, face[1].z);
			out << " ) ( ";
			writeNumber(out, face[2].x);
			out << ' ';
			writeNumber(out, face[2].y);
			out << ' ';
			writeNumber(out, face[2].z);
			out << " ) " << texture << " 0 0 0 0.5 0.5 134217728 0 0\n";
		}

		void writeTriangleBrush(std::ostream& out, const Vec3& a, const Vec3& b, const Vec3& c, double bottom, const std::string& shader, std::size_t index)
		{
			const Vec3 d{ a.x, a.y, bottom };
			const Vec3 e{ b.x, b.y, bottom };
			const Vec3 f{ c.x, c.y, bottom };
			const Vec3 inside = (a + b + c + d + e + f) / 6.0;

			out << "// brush " << index << "\n{\n";
			writeFace(out, { a, b, c }, inside, shader);
			writeFace(out, { d, e, f }, inside, "common/caulk");
			writeFace(out, { a, b, e, d }, inside, "common/caulk");
			writeFace(out, { b, c, f, e }, inside, "common/caulk");
			writeFace(out, { c, a, d, f }, inside, "common/caulk");
			out << "}\n";
		}

		void writeU16(std::ostream& out, std::uint16_t value)
		{
			const char bytes[2] = {
				static_cast<char>(value & 0xFF),
				static_cast<char>((value >> 8) & 0xFF)
			};
			out.write(bytes, 2);
		}

		std::string normalizeTexturePath(const std::string& texture, int index)
		{
			std::string path = texture.empty() ? "textures/terrain/terrain_" + std::to_string(index) : texture;
			std::replace(path.begin(), path.end(), '\\', '/');
			if (path.rfind("textures/", 0) != 0)
			{
				path = "textures/" + path;
			}
			const std::size_t slash = path.find_last_of('/');
			if (path.find('.', slash == std::string::npos ? 0 : slash) == std::string::npos)
			{
				path += ".tga";
			}
			return path;
		}

		std::string stripTexturePrefix(std::string shaderBase)
		{
			std::replace(shaderBase.begin(), shaderBase.end(), '\\', '/');
			if (shaderBase.rfind("textures/", 0) == 0)
			{
				shaderBase.erase(0, 9);
			}
			return shaderBase;
		}

		std::string buildShader(const Terrain& terrain, const TerrainMaterial& material, const std::string& shaderBase)
		{
			const double cellX = std::max(1.0, terrain.cellWidth());
			const double cellY = std::max(1.0, terrain.cellHeight());
			const TerrainLayer& baseLayer = material.layers.front();
			const double scaleX = 0.125 * std::max(1, baseLayer.width) / cellX;
			const double scaleY = 0.125 * std::max(1, baseLayer.height) / cellY;
			std::ostringstream out;
			out << std::fixed << std::setprecision(6);

			for (std::size_t i = 0; i < material.layers.size(); ++i)
			{
				out << "textures/" << shaderBase << '_' << i << "\n";
				out << "{\n";
				out << "\tsurfaceparm nolightmap\n";
				out << "\tq3map_novertexshadows\n";
				out << "\tq3map_forcesunlight\n";
				out << "\t{\n";
				out << "\t\tmap " << normalizeTexturePath(material.layers[i].texture, static_cast<int>(i)) << "\n";
				out << "\t\trgbGen vertex\n";
				out << "\t\ttcmod scale " << scaleX << ' ' << scaleY << "\n";
				out << "\t}\n";
				out << "}\n\n";
			}

			for (std::size_t i = 0; i < material.layers.size(); ++i)
			{
				for (std::size_t j = i + 1; j < material.layers.size(); ++j)
				{
					out << "textures/" << shaderBase << '_' << i << "to" << j << "\n";
					out << "{\n";
					out << "\tsurfaceparm nolightmap\n";
					out << "\tq3map_novertexshadows\n";
					out << "\tq3map_forcesunlight\n";
					out << "\t{\n";
					out << "\t\tmap " << normalizeTexturePath(material.layers[i].texture, static_cast<int>(i)) << "\n";
					out << "\t\trgbGen vertex\n";
					out << "\t\talphaGen vertex\n";
					out << "\t\ttcmod scale " << scaleX << ' ' << scaleY << "\n";
					out << "\t}\n";
					out << "\t{\n";
					out << "\t\tmap " << normalizeTexturePath(material.layers[j].texture, static_cast<int>(j)) << "\n";
					out << "\t\trgbGen vertex\n";
					out << "\t\talphaGen vertex\n";
					out << "\t\ttcmod scale " << scaleX << ' ' << scaleY << "\n";
					out << "\t\tblendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA\n";
					out << "\t}\n";
					out << "}\n\n";
				}
			}

			out << "textures/" << shaderBase << ".vertex\n";
			out << "{\n";
			out << "\tsurfaceparm nolightmap\n";
			out << "\tq3map_novertexshadows\n";
			out << "\tq3map_forcesunlight\n";
			out << "\t{\n";
			out << "\t\tmap " << normalizeTexturePath(baseLayer.texture, 0) << "\n";
			out << "\t\trgbGen vertex\n";
			out << "\t\ttcmod scale " << scaleX << ' ' << scaleY << "\n";
			out << "\t}\n";
			out << "}\n";
			return out.str();
		}
	}

	TerrainMaterial defaultTerrainMaterial()
	{
		TerrainMaterial material;
		material.layers = {
			TerrainLayer{ "Ground", "textures/terrain/terrain_0", { 0.30f, 0.45f, 0.24f }, 256, 256 },
			TerrainLayer{ "Rock", "textures/terrain/terrain_1", { 0.48f, 0.48f, 0.45f }, 256, 256 },
			TerrainLayer{ "Dirt", "textures/terrain/terrain_2", { 0.42f, 0.32f, 0.22f }, 256, 256 },
			TerrainLayer{ "Sand", "textures/terrain/terrain_3", { 0.62f, 0.55f, 0.38f }, 256, 256 }
		};
		return material;
	}

	void Terrain::reset(int cellsX, int cellsY, double minX, double minY, double maxX, double maxY, double baseHeight)
	{
		m_cellsX = std::max(1, cellsX);
		m_cellsY = std::max(1, cellsY);
		m_minX = minX;
		m_minY = minY;
		m_maxX = std::max(maxX, minX + 1.0);
		m_maxY = std::max(maxY, minY + 1.0);
		m_heights.assign(static_cast<std::size_t>(m_cellsX + 1) * static_cast<std::size_t>(m_cellsY + 1), baseHeight);
		m_alpha.assign(m_heights.size(), 0);
		m_dirty = false;
	}

	void Terrain::fitToBounds(const Vec3& minBounds, const Vec3& maxBounds, double baseHeight, int cellsX, int cellsY)
	{
		const double width = maxBounds.x - minBounds.x;
		const double height = maxBounds.y - minBounds.y;
		const double margin = std::max(64.0, std::max(width, height) * 0.05);
		const double minX = std::floor((minBounds.x - margin) / 64.0) * 64.0;
		const double minY = std::floor((minBounds.y - margin) / 64.0) * 64.0;
		const double maxX = std::ceil((maxBounds.x + margin) / 64.0) * 64.0;
		const double maxY = std::ceil((maxBounds.y + margin) / 64.0) * 64.0;
		reset(cellsX, cellsY, minX, minY, maxX, maxY, baseHeight);
	}

	bool Terrain::valid() const
	{
		return m_cellsX > 0 && m_cellsY > 0 &&
		       m_heights.size() == static_cast<std::size_t>(m_cellsX + 1) * static_cast<std::size_t>(m_cellsY + 1);
	}

	double Terrain::cellWidth() const
	{
		return m_cellsX > 0 ? (m_maxX - m_minX) / m_cellsX : 0.0;
	}

	double Terrain::cellHeight() const
	{
		return m_cellsY > 0 ? (m_maxY - m_minY) / m_cellsY : 0.0;
	}

	double Terrain::heightAt(int x, int y) const
	{
		if (!valid())
		{
			return 0.0;
		}
		x = std::max(0, std::min(m_cellsX, x));
		y = std::max(0, std::min(m_cellsY, y));
		return m_heights[static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(x)];
	}

	double Terrain::heightAt(double x, double y) const
	{
		if (!valid())
		{
			return 0.0;
		}
		const double gridX = clamp((x - m_minX) / cellWidth(), 0.0, static_cast<double>(m_cellsX));
		const double gridY = clamp((y - m_minY) / cellHeight(), 0.0, static_cast<double>(m_cellsY));
		const int    x0 = static_cast<int>(std::floor(gridX));
		const int    y0 = static_cast<int>(std::floor(gridY));
		const int    x1 = std::min(m_cellsX, x0 + 1);
		const int    y1 = std::min(m_cellsY, y0 + 1);
		const double fx = gridX - x0;
		const double fy = gridY - y0;
		const double h00 = heightAt(x0, y0);
		const double h10 = heightAt(x1, y0);
		const double h01 = heightAt(x0, y1);
		const double h11 = heightAt(x1, y1);
		return interpolate(interpolate(h00, h10, fx), interpolate(h01, h11, fx), fy);
	}

	double Terrain::minHeight() const
	{
		return m_heights.empty() ? 0.0 : *std::min_element(m_heights.begin(), m_heights.end());
	}

	double Terrain::maxHeight() const
	{
		return m_heights.empty() ? 0.0 : *std::max_element(m_heights.begin(), m_heights.end());
	}

	void Terrain::setHeight(int x, int y, double height)
	{
		if (!valid())
		{
			return;
		}
		x = std::max(0, std::min(m_cellsX, x));
		y = std::max(0, std::min(m_cellsY, y));
		m_heights[static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(x)] = height;
		m_dirty = true;
	}

	void Terrain::setBaseHeight(double height)
	{
		std::fill(m_heights.begin(), m_heights.end(), height);
		m_dirty = true;
	}

	int Terrain::layerAt(int x, int y) const
	{
		if (m_alpha.empty())
		{
			return 0;
		}
		x = std::max(0, std::min(m_cellsX, x));
		y = std::max(0, std::min(m_cellsY, y));
		return m_alpha[static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(x)];
	}

	void Terrain::setLayer(int x, int y, int layer)
	{
		if (m_alpha.empty())
		{
			return;
		}
		x = std::max(0, std::min(m_cellsX, x));
		y = std::max(0, std::min(m_cellsY, y));
		m_alpha[static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(x)] = layer;
		m_dirty = true;
	}

	void Terrain::removeLayer(int layer)
	{
		if (layer < 0 || m_alpha.empty())
		{
			return;
		}
		for (int& index : m_alpha)
		{
			if (index == layer)
			{
				index = 0;
			}
			else if (index > layer)
			{
				--index;
			}
		}
		m_dirty = true;
	}

	void Terrain::paintLayer(const Vec3& hit, double radius, int layer)
	{
		if (!valid() || radius <= 0.0)
		{
			return;
		}
		int x0, x1, y0, y1;
		indexRange(hit.x, hit.y, radius, x0, x1, y0, y1);
		for (int y = y0; y <= y1; ++y)
		{
			for (int x = x0; x <= x1; ++x)
			{
				const double worldX = m_minX + x * cellWidth();
				const double worldY = m_minY + y * cellHeight();
				const double distance = std::sqrt((worldX - hit.x) * (worldX - hit.x) + (worldY - hit.y) * (worldY - hit.y));
				if (distance < radius)
				{
					m_alpha[static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(x)] = layer;
				}
			}
		}
		m_dirty = true;
	}

	bool Terrain::inBounds(double x, double y) const
	{
		return x >= m_minX && x <= m_maxX && y >= m_minY && y <= m_maxY;
	}

	bool Terrain::raycast(const Ray& ray, Vec3& hit) const
	{
		if (!valid() || lengthSquared(ray.direction) < 1e-12)
		{
			return false;
		}

		const Vec3   direction = normalize(ray.direction);
		const double step = std::max(1.0, std::min(cellWidth(), cellHeight()) * 0.5);
		const double maxDistance = std::max(2000.0, length(Vec3{ m_maxX - m_minX, m_maxY - m_minY, maxHeight() - minHeight() }) * 4.0);
		const int    maxSteps = static_cast<int>(maxDistance / step) + 1;

		double previousT = 0.0;
		bool   hasPrevious = false;
		for (int i = 0; i <= maxSteps; ++i)
		{
			const double t = static_cast<double>(i) * step;
			const Vec3   point = ray.origin + direction * t;
			if (inBounds(point.x, point.y))
			{
				const double height = heightAt(point.x, point.y);
				if (point.z <= height)
				{
					if (!hasPrevious)
					{
						hit = point;
						return true;
					}

					double low = previousT;
					double high = t;
					for (int iteration = 0; iteration < 24; ++iteration)
					{
						const double mid = (low + high) * 0.5;
						const Vec3   candidate = ray.origin + direction * mid;
						if (candidate.z <= heightAt(candidate.x, candidate.y))
						{
							high = mid;
						}
						else
						{
							low = mid;
						}
					}
					hit = ray.origin + direction * high;
					return true;
				}
			}
			previousT = t;
			hasPrevious = true;
		}
		return false;
	}

	void Terrain::indexRange(double x, double y, double radius, int& x0, int& x1, int& y0, int& y1) const
	{
		x0 = std::max(0, static_cast<int>(std::floor((x - radius - m_minX) / cellWidth())));
		x1 = std::min(m_cellsX, static_cast<int>(std::ceil((x + radius - m_minX) / cellWidth())));
		y0 = std::max(0, static_cast<int>(std::floor((y - radius - m_minY) / cellHeight())));
		y1 = std::min(m_cellsY, static_cast<int>(std::ceil((y + radius - m_minY) / cellHeight())));
	}

	void Terrain::sculpt(const Vec3& hit, double radius, double strength, SculptTool tool, double deltaSeconds)
	{
		if (!valid() || radius <= 0.0 || strength <= 0.0)
		{
			return;
		}

		const double dt = clamp(deltaSeconds, 0.0, 0.1);
		if (dt <= 0.0)
		{
			return;
		}

		int x0, x1, y0, y1;
		indexRange(hit.x, hit.y, radius, x0, x1, y0, y1);
		if (x0 > x1 || y0 > y1)
		{
			return;
		}

		const std::vector<double> original = m_heights;
		bool                      changed = false;
		for (int y = y0; y <= y1; ++y)
		{
			for (int x = x0; x <= x1; ++x)
			{
				const double worldX = m_minX + x * cellWidth();
				const double worldY = m_minY + y * cellHeight();
				const double distance = std::sqrt((worldX - hit.x) * (worldX - hit.x) + (worldY - hit.y) * (worldY - hit.y));
				if (distance >= radius)
				{
					continue;
				}

				const double falloff = 1.0 - (distance / radius) * (distance / radius);
				const double weight = falloff * falloff;
				const std::size_t index = static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(x);

				if (tool == SculptTool::Raise || tool == SculptTool::Lower)
				{
					const double sign = tool == SculptTool::Raise ? 1.0 : -1.0;
					m_heights[index] += sign * strength * 32.0 * dt * weight;
					changed = true;
					continue;
				}

				double average = 0.0;
				int    neighbors = 0;
				for (int dy = -1; dy <= 1; ++dy)
				{
					for (int dx = -1; dx <= 1; ++dx)
					{
						const int nx = std::max(0, std::min(m_cellsX, x + dx));
						const int ny = std::max(0, std::min(m_cellsY, y + dy));
						const std::size_t neighborIndex = static_cast<std::size_t>(ny) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(nx);
						average += original[neighborIndex];
						++neighbors;
					}
				}
				average /= neighbors;

				const double blend = clamp(strength * dt * weight, 0.0, 1.0);
				const double target = tool == SculptTool::Flatten ? hit.z : average;
				m_heights[index] = original[index] + (target - original[index]) * blend;
				changed = true;
			}
		}

		if (changed)
		{
			m_dirty = true;
		}
	}

	bool exportTerrainMap(const Terrain& terrain, const std::string& path, const TerrainExportOptions& options, std::string& error)
	{
		if (!terrain.valid())
		{
			error = "terrain is not initialized";
			return false;
		}

		std::ofstream out(path, std::ios::binary);
		if (!out)
		{
			error = "cannot open output file: " + path;
			return false;
		}

		const double bottom = terrain.minHeight() - 64.0;
		const std::string shaderBase = options.shaderBase.empty() ? "terrain/easygen_terrain" : stripTexturePrefix(options.shaderBase);
		const std::string topShader = options.topShader.empty() ? "common/terrain" : options.topShader;
		out << "// Generated by EasyGen\n";
		out << "{\n";
		out << "\"classname\" \"worldspawn\"\n";
		out << "\"gridsize\" \"64 64 128\"\n";

		int remapIndex = 0;
		for (int layer = 0; layer < options.layers; ++layer)
		{
			out << "\"vertexremapshader" << remapIndex++ << "\" \"textures/" << shaderBase << '_' << layer
			    << ";textures/" << shaderBase << ".vertex\"\n";
		}
		for (int first = 0; first < options.layers; ++first)
		{
			for (int second = first + 1; second < options.layers; ++second)
			{
				out << "\"vertexremapshader" << remapIndex++ << "\" \"textures/" << shaderBase << '_' << first
				    << "to" << second << ";textures/" << shaderBase << ".vertex\"\n";
			}
		}

		out << "}\n";
		out << "{\n";
		out << "\"classname\" \"func_group\"\n";
		out << "\"terrain\" \"1\"\n";
		out << "\"layers\" \"" << std::max(1, options.layers) << "\"\n";
		out << "\"shader\" \"" << shaderBase << "\"\n";
		if (!options.alphamap.empty())
		{
			out << "\"alphamap\" \"" << options.alphamap << "\"\n";
		}

		std::size_t brushIndex = 0;
		for (int y = 0; y < terrain.cellsY(); ++y)
		{
			const double y0 = terrain.minY() + y * terrain.cellHeight();
			const double y1 = y0 + terrain.cellHeight();
			for (int x = 0; x < terrain.cellsX(); ++x)
			{
				const double x0 = terrain.minX() + x * terrain.cellWidth();
				const double x1 = x0 + terrain.cellWidth();
				const Vec3   v00{ x0, y0, terrain.heightAt(x, y) };
				const Vec3   v10{ x1, y0, terrain.heightAt(x + 1, y) };
				const Vec3   v01{ x0, y1, terrain.heightAt(x, y + 1) };
				const Vec3   v11{ x1, y1, terrain.heightAt(x + 1, y + 1) };

				writeTriangleBrush(out, v00, v10, v11, bottom, topShader, brushIndex++);
				writeTriangleBrush(out, v00, v11, v01, bottom, topShader, brushIndex++);
			}
		}

		out << "}\n";
		if (!out)
		{
			error = "failed while writing output file: " + path;
			return false;
		}
		return true;
	}

	bool exportAlphamapPcx(const Terrain& terrain, const TerrainMaterial& material, const std::string& path, std::string& error)
	{
		if (!terrain.valid())
		{
			error = "terrain is not initialized";
			return false;
		}
		if (material.layers.empty())
		{
			error = "terrain material has no layers";
			return false;
		}

		std::ofstream out(path, std::ios::binary);
		if (!out)
		{
			error = "cannot open alphamap file: " + path;
			return false;
		}

		const std::uint16_t width = static_cast<std::uint16_t>(terrain.verticesX());
		const std::uint16_t height = static_cast<std::uint16_t>(terrain.verticesY());
		const std::uint16_t bytesPerLine = static_cast<std::uint16_t>(width + (width & 1));

		out.put(0x0A);
		out.put(5);
		out.put(1);
		out.put(8);
		writeU16(out, 0);
		writeU16(out, 0);
		writeU16(out, static_cast<std::uint16_t>(width - 1));
		writeU16(out, static_cast<std::uint16_t>(height - 1));
		writeU16(out, 72);
		writeU16(out, 72);
		for (int i = 0; i < 48; ++i)
		{
			out.put(0);
		}
		out.put(0);
		out.put(1);
		writeU16(out, bytesPerLine);
		writeU16(out, 1);
		writeU16(out, 0);
		writeU16(out, 0);
		for (int i = 0; i < 54; ++i)
		{
			out.put(0);
		}

		std::vector<unsigned char> line(bytesPerLine, 0);
		for (int y = terrain.cellsY(); y >= 0; --y)
		{
			std::fill(line.begin(), line.end(), 0);
			for (int x = 0; x <= terrain.cellsX(); ++x)
			{
				line[static_cast<std::size_t>(x)] = static_cast<unsigned char>(std::max(0, std::min(255, terrain.layerAt(x, y))));
			}
			for (std::size_t i = 0; i < line.size();)
			{
				const unsigned char value = line[i];
				std::size_t run = 1;
				while (i + run < line.size() && line[i + run] == value && run < 63)
				{
					++run;
				}
				if (run > 1 || value >= 0xC0)
				{
					out.put(static_cast<char>(0xC0 | run));
					out.put(static_cast<char>(value));
				}
				else
				{
					out.put(static_cast<char>(value));
				}
				i += run;
			}
		}

		out.put(0x0C);
		for (int i = 0; i < 256; ++i)
		{
			if (i < static_cast<int>(material.layers.size()))
			{
				const TerrainLayer& layer = material.layers[static_cast<std::size_t>(i)];
				for (int channel = 0; channel < 3; ++channel)
				{
					out.put(static_cast<char>(clamp(layer.color[channel], 0.0f, 1.0f) * 255.0f + 0.5f));
				}
			}
			else
			{
				out.put(0);
				out.put(0);
				out.put(0);
			}
		}

		if (!out)
		{
			error = "failed while writing alphamap: " + path;
			return false;
		}
		return true;
	}

	bool exportTerrainMaterial(const Terrain& terrain, const TerrainMaterial& material, const TerrainExportOptions& options, const std::string& materialRoot, const std::string& shaderFile, std::string& error)
	{
		if (material.layers.empty())
		{
			error = "terrain material has no layers";
			return false;
		}

		const std::filesystem::path root = materialRoot.empty() ? std::filesystem::path(".") : std::filesystem::path(materialRoot);
		const std::string alphamap = options.alphamap.empty() ? "maps/terrain_alpha.pcx" : options.alphamap;
		const std::filesystem::path alphamapPath = root / alphamap;
		std::error_code code;
		std::filesystem::create_directories(alphamapPath.parent_path(), code);
		if (!exportAlphamapPcx(terrain, material, alphamapPath.string(), error))
		{
			return false;
		}

		const std::string shaderBase = options.shaderBase.empty() ? "terrain/easygen_terrain" : stripTexturePrefix(options.shaderBase);
		const std::filesystem::path shaderPath = root / "scripts" / (shaderFile.empty() ? "terrain.shader" : shaderFile);
		std::filesystem::create_directories(shaderPath.parent_path(), code);
		std::ofstream out(shaderPath, std::ios::binary);
		if (!out)
		{
			error = "cannot open shader file: " + shaderPath.string();
			return false;
		}
		out << buildShader(terrain, material, shaderBase);
		if (!out)
		{
			error = "failed while writing shader file: " + shaderPath.string();
			return false;
		}
		return true;
	}
}
