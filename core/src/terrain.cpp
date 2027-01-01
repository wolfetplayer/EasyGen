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

		double sculptNoise(int x, int y)
		{
			std::uint32_t value = static_cast<std::uint32_t>(x) * 374761393u +
			                      static_cast<std::uint32_t>(y) * 668265263u +
			                      0x9E3779B9u;
			value = (value ^ (value >> 13)) * 1274126177u;
			value ^= value >> 16;
			return static_cast<double>(value & 0xFFFFu) / static_cast<double>(0x7FFFu) - 1.0;
		}

		double interleavedGradientNoise(int x, int y)
		{
			const double value = 52.9829189 * std::fmod(0.06711056 * static_cast<double>(x) + 0.00583715 * static_cast<double>(y), 1.0);
			return value - std::floor(value);
		}

		void writeTriangleBrush(std::ostream& out, const Vec3& a, const Vec3& b, const Vec3& c, double bottom, bool thinMesh, const std::string& shader, const std::string& sideShader, std::size_t index)
		{
			const Vec3 d{ a.x, a.y, thinMesh ? a.z - 16.0 : bottom };
			const Vec3 e{ b.x, b.y, thinMesh ? b.z - 16.0 : bottom };
			const Vec3 f{ c.x, c.y, thinMesh ? c.z - 16.0 : bottom };
			const Vec3 inside = (a + b + c + d + e + f) / 6.0;

			out << "// brush " << index << "\n{\n";
			writeFace(out, { a, b, c }, inside, shader);
			writeFace(out, { d, e, f }, inside, sideShader);
			writeFace(out, { a, b, e, d }, inside, sideShader);
			writeFace(out, { b, c, f, e }, inside, sideShader);
			writeFace(out, { c, a, d, f }, inside, sideShader);
			out << "}\n";
		}

		void writeBoxBrush(std::ostream& out, double x0, double y0, double z0, double x1, double y1, double z1, const std::string& shader, std::size_t index)
		{
			const Vec3 p000{ x0, y0, z0 };
			const Vec3 p100{ x1, y0, z0 };
			const Vec3 p110{ x1, y1, z0 };
			const Vec3 p010{ x0, y1, z0 };
			const Vec3 p001{ x0, y0, z1 };
			const Vec3 p101{ x1, y0, z1 };
			const Vec3 p111{ x1, y1, z1 };
			const Vec3 p011{ x0, y1, z1 };
			const Vec3 inside{ (x0 + x1) * 0.5, (y0 + y1) * 0.5, (z0 + z1) * 0.5 };
			out << "// brush " << index << "\n{\n";
			writeFace(out, { p000, p100, p110, p010 }, inside, shader);
			writeFace(out, { p001, p101, p111, p011 }, inside, shader);
			writeFace(out, { p000, p100, p101, p001 }, inside, shader);
			writeFace(out, { p010, p110, p111, p011 }, inside, shader);
			writeFace(out, { p000, p010, p011, p001 }, inside, shader);
			writeFace(out, { p100, p110, p111, p101 }, inside, shader);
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

		std::string vertexRemapName(const std::string& shaderBase, TerrainExportOptions::ShaderTemplate shaderTemplate)
		{
			return "textures/" + shaderBase + (shaderTemplate == TerrainExportOptions::ShaderTemplate::WolfET ? "_base" : ".vertex");
		}

		std::string buildShader(const Terrain& terrain, const TerrainMaterial& material, const std::string& shaderBase, TerrainExportOptions::ShaderTemplate shaderTemplate)
		{
			const double cellX = std::max(1.0, terrain.cellWidth());
			const double cellY = std::max(1.0, terrain.cellHeight());
			const TerrainLayer& baseLayer = material.layers.front();
			std::ostringstream out;
			out << std::fixed << std::setprecision(6);

			// Terrain brushes use the common/terrain shader, which q3map2 projects
			// with its default 64px image and the 0.5 brush texture scale. The
			// compiled terrain texture coordinates are therefore world / 32 for every
			// layer. Layer shader directives such as q3map_tcGen and
			// q3map_texturesize do not change those terrain UVs, so the tcmod scale
			// must compensate from this fixed base for all templates. The viewport
			// repeats each layer every textureScale world units.
			constexpr double terrainUvBase = 32.0;
			auto writeTcmodScale = [&](const TerrainLayer& layer, double baseS, double baseT) {
				const double tile = std::max(1.0, static_cast<double>(layer.textureScale));
				const double factorS = baseS / tile;
				const double factorT = baseT / tile;
				if (std::fabs(factorS - 1.0) > 1e-6 || std::fabs(factorT - 1.0) > 1e-6)
				{
					out << "\t\ttcmod scale " << factorS << ' ' << factorT << "\n";
				}
			};
			auto resolveSurfaceSteps = [&](const TerrainLayer& layer) -> std::string {
				if (layer.surfaceSteps.empty())
				{
					// Preserve the legacy WolfET template default; other templates had no steps.
					return shaderTemplate == TerrainExportOptions::ShaderTemplate::WolfET ? "grasssteps" : std::string();
				}
				if (layer.surfaceSteps == "none")
				{
					return {};
				}
				static const char* const allowed[] = {
					"metalsteps", "woodsteps", "grasssteps", "gravelsteps",
					"carpetsteps", "snowsteps", "roofsteps", "nosteps"
				};
				for (const char* value : allowed)
				{
					if (layer.surfaceSteps == value)
					{
						return layer.surfaceSteps;
					}
				}
				return shaderTemplate == TerrainExportOptions::ShaderTemplate::WolfET ? "grasssteps" : std::string();
			};
			auto writeSurfaceSteps = [&](const std::string& steps) {
				if (!steps.empty())
				{
					out << "\tsurfaceparm " << steps << "\n";
				}
			};

			if (shaderTemplate == TerrainExportOptions::ShaderTemplate::Q3Map2)
			{
				const int sgen = std::max(1, static_cast<int>(std::lround(cellX)));
				const int tgen = std::max(1, static_cast<int>(std::lround(cellY)));
				for (std::size_t i = 0; i < material.layers.size(); ++i)
				{
					out << "textures/" << shaderBase << '_' << i << "\n";
					out << "{\n";
					writeSurfaceSteps(resolveSurfaceSteps(material.layers[i]));
					out << "\tq3map_lightmapsamplesize 64\n";
					out << "\tq3map_lightmapaxis z\n";
					out << "\tq3map_texturesize " << std::max(1, baseLayer.width) << ' ' << std::max(1, baseLayer.height) << "\n";
					out << "\tq3map_tcGen ivector ( " << sgen << " 0 0 ) ( 0 " << tgen << " 0 )\n";
					out << "\t{\n";
					out << "\t\tmap " << normalizeTexturePath(material.layers[i].texture, static_cast<int>(i)) << "\n";
					writeTcmodScale(material.layers[i], terrainUvBase, terrainUvBase);
					out << "\t}\n";
					out << "\t{\n";
					out << "\t\tmap $lightmap\n";
					out << "\t\tblendFunc GL_DST_COLOR GL_ZERO\n";
					out << "\t\ttcGen lightmap\n";
					out << "\t}\n";
					out << "}\n\n";
				}
				for (std::size_t i = 0; i < material.layers.size(); ++i)
				{
					for (std::size_t j = i + 1; j < material.layers.size(); ++j)
					{
						out << "textures/" << shaderBase << '_' << i << "to" << j << "\n";
						out << "{\n";
						writeSurfaceSteps(resolveSurfaceSteps(material.layers[j]));
						out << "\tq3map_lightmapsamplesize 64\n";
						out << "\tq3map_lightmapaxis z\n";
						out << "\tq3map_texturesize " << std::max(1, baseLayer.width) << ' ' << std::max(1, baseLayer.height) << "\n";
						out << "\tq3map_tcGen ivector ( " << sgen << " 0 0 ) ( 0 " << tgen << " 0 )\n";
						out << "\t{\n";
						out << "\t\tmap " << normalizeTexturePath(material.layers[i].texture, static_cast<int>(i)) << "\n";
						writeTcmodScale(material.layers[i], terrainUvBase, terrainUvBase);
						out << "\t}\n";
						out << "\t{\n";
						out << "\t\tmap " << normalizeTexturePath(material.layers[j].texture, static_cast<int>(j)) << "\n";
						writeTcmodScale(material.layers[j], terrainUvBase, terrainUvBase);
						out << "\t\talphaGen vertex\n";
						out << "\t\tblendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA\n";
						out << "\t}\n";
						out << "\t{\n";
						out << "\t\tmap $lightmap\n";
						out << "\t\tblendFunc GL_DST_COLOR GL_ZERO\n";
						out << "\t\ttcGen lightmap\n";
						out << "\t}\n";
						out << "}\n\n";
					}
				}
				out << "textures/" << shaderBase << ".vertex\n";
				out << "{\n";
				writeSurfaceSteps(resolveSurfaceSteps(baseLayer));
				out << "\t{\n";
				out << "\t\tmap " << normalizeTexturePath(baseLayer.texture, 0) << "\n";
				writeTcmodScale(baseLayer, terrainUvBase, terrainUvBase);
				out << "\t\trgbGen vertex\n";
				out << "\t}\n";
				out << "}\n";
				return out.str();
			}

			if (shaderTemplate == TerrainExportOptions::ShaderTemplate::WolfET)
			{
				out << "textures/" << shaderBase << "_base\n";
				out << "{\n";
				out << "\tnopicmips\n";
				out << "\tq3map_lightmapaxis z\n";
				out << "\tq3map_lightmapmergable\n";
				out << "\tq3map_tcGen ivector ( 512 0 0 ) ( 0 512 0 )\n";
				out << "}\n\n";
				for (std::size_t i = 0; i < material.layers.size(); ++i)
				{
					out << "textures/" << shaderBase << '_' << i << "\n";
					out << "{\n";
					out << "\tq3map_baseshader textures/" << shaderBase << "_base\n";
					out << "\tqer_editorimage " << normalizeTexturePath(material.layers[i].texture, static_cast<int>(i)) << "\n";
					out << "\tsurfaceparm landmine\n";
					writeSurfaceSteps(resolveSurfaceSteps(material.layers[i]));
					out << "\t{\n";
					out << "\t\tmap " << normalizeTexturePath(material.layers[i].texture, static_cast<int>(i)) << "\n";
					writeTcmodScale(material.layers[i], terrainUvBase, terrainUvBase);
					out << "\t}\n";
					out << "\t{\n";
					out << "\t\tmap $lightmap\n";
					out << "\t\tblendFunc GL_DST_COLOR GL_ZERO\n";
					out << "\t}\n";
					out << "}\n\n";
				}
				for (std::size_t i = 0; i < material.layers.size(); ++i)
				{
					for (std::size_t j = i + 1; j < material.layers.size(); ++j)
					{
						out << "textures/" << shaderBase << '_' << i << "to" << j << "\n";
						out << "{\n";
						out << "\tq3map_baseshader textures/" << shaderBase << "_base\n";
						out << "\tqer_editorimage " << normalizeTexturePath(material.layers[i].texture, static_cast<int>(i)) << "\n";
						out << "\tsurfaceparm landmine\n";
						writeSurfaceSteps(resolveSurfaceSteps(material.layers[j]));
						out << "\t{\n";
						out << "\t\tmap " << normalizeTexturePath(material.layers[i].texture, static_cast<int>(i)) << "\n";
						writeTcmodScale(material.layers[i], terrainUvBase, terrainUvBase);
						out << "\t}\n";
						out << "\t{\n";
						out << "\t\tmap " << normalizeTexturePath(material.layers[j].texture, static_cast<int>(j)) << "\n";
						writeTcmodScale(material.layers[j], terrainUvBase, terrainUvBase);
						out << "\t\tblendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA\n";
						out << "\t\talphaGen vertex\n";
						out << "\t}\n";
						out << "\t{\n";
						out << "\t\tmap $lightmap\n";
						out << "\t\tblendFunc GL_DST_COLOR GL_ZERO\n";
						out << "\t}\n";
						out << "}\n\n";
					}
				}
				return out.str();
			}

			for (std::size_t i = 0; i < material.layers.size(); ++i)
			{
				const TerrainLayer& layer = material.layers[i];
				out << "textures/" << shaderBase << '_' << i << "\n";
				out << "{\n";
				writeSurfaceSteps(resolveSurfaceSteps(layer));
				out << "\tsurfaceparm nolightmap\n";
				out << "\tq3map_novertexshadows\n";
				out << "\tq3map_forcesunlight\n";
				out << "\t{\n";
				out << "\t\tmap " << normalizeTexturePath(layer.texture, static_cast<int>(i)) << "\n";
				out << "\t\trgbGen vertex\n";
				writeTcmodScale(layer, terrainUvBase, terrainUvBase);
				out << "\t}\n";
				out << "}\n\n";
			}

			for (std::size_t i = 0; i < material.layers.size(); ++i)
			{
				for (std::size_t j = i + 1; j < material.layers.size(); ++j)
				{
					const TerrainLayer& layerI = material.layers[i];
					const TerrainLayer& layerJ = material.layers[j];
					out << "textures/" << shaderBase << '_' << i << "to" << j << "\n";
					out << "{\n";
					writeSurfaceSteps(resolveSurfaceSteps(layerJ));
					out << "\tsurfaceparm nolightmap\n";
					out << "\tq3map_novertexshadows\n";
					out << "\tq3map_forcesunlight\n";
					out << "\t{\n";
					out << "\t\tmap " << normalizeTexturePath(layerI.texture, static_cast<int>(i)) << "\n";
					out << "\t\trgbGen vertex\n";
					out << "\t\talphaGen vertex\n";
					writeTcmodScale(layerI, terrainUvBase, terrainUvBase);
					out << "\t}\n";
					out << "\t{\n";
					out << "\t\tmap " << normalizeTexturePath(layerJ.texture, static_cast<int>(j)) << "\n";
					out << "\t\trgbGen vertex\n";
					out << "\t\talphaGen vertex\n";
					writeTcmodScale(layerJ, terrainUvBase, terrainUvBase);
					out << "\t\tblendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA\n";
					out << "\t}\n";
					out << "}\n\n";
				}
			}

			out << "textures/" << shaderBase << ".vertex\n";
			out << "{\n";
			writeSurfaceSteps(resolveSurfaceSteps(baseLayer));
			out << "\tsurfaceparm nolightmap\n";
			out << "\tq3map_novertexshadows\n";
			out << "\tq3map_forcesunlight\n";
			out << "\t{\n";
			out << "\t\tmap " << normalizeTexturePath(baseLayer.texture, 0) << "\n";
			out << "\t\trgbGen vertex\n";
			writeTcmodScale(baseLayer, terrainUvBase, terrainUvBase);
			out << "\t}\n";
			out << "}\n";
			return out.str();
		}

		std::string buildRemapKeys(const TerrainExportOptions& options, const std::string& shaderBase)
		{
			std::ostringstream out;
			const std::string vertexShader = vertexRemapName(shaderBase, options.shaderTemplate);
			int index = 0;
			const int layers = std::max(1, options.layers);
			for (int layer = 0; layer < layers; ++layer)
			{
				out << "\"vertexremapshader" << index++ << "\" \"textures/" << shaderBase << '_' << layer
				    << ';' << vertexShader << "\"\n";
			}
			for (int first = 0; first < layers; ++first)
			{
				for (int second = first + 1; second < layers; ++second)
				{
					out << "\"vertexremapshader" << index++ << "\" \"textures/" << shaderBase << '_' << first
					    << "to" << second << ';' << vertexShader << "\"\n";
				}
			}
			return out.str();
		}

		std::string buildTerrainEntity(const Terrain& terrain, const TerrainExportOptions& options, const std::string& shaderBase, const std::string& topShader, const std::string& sideShader)
		{
			std::ostringstream out;
			out << "{\n";
			out << "\"classname\" \"func_group\"\n";
			out << "\"terrain\" \"1\"\n";
			out << "\"layers\" \"" << std::max(1, options.layers) << "\"\n";
			out << "\"shader\" \"" << shaderBase << "\"\n";
			if (!options.alphamap.empty())
			{
				out << "\"alphamap\" \"" << options.alphamap << "\"\n";
			}

			const double bottom = terrain.minHeight() - 64.0;
			std::size_t brushIndex = 0;
			for (int y = 0; y < terrain.cellsY(); ++y)
			{
				const double y0 = terrain.minY() + y * terrain.cellHeight();
				const double y1 = y0 + terrain.cellHeight();
				for (int x = 0; x < terrain.cellsX(); ++x)
				{
					const double x0 = terrain.minX() + x * terrain.cellWidth();
					const double x1 = x0 + terrain.cellWidth();
					const Vec3 v00{ x0, y0, terrain.heightAt(x, y) };
					const Vec3 v10{ x1, y0, terrain.heightAt(x + 1, y) };
					const Vec3 v01{ x0, y1, terrain.heightAt(x, y + 1) };
					const Vec3 v11{ x1, y1, terrain.heightAt(x + 1, y + 1) };
					const bool inverted = terrain.faceInverted(x, y);
					const Vec3 a0 = v00;
					const Vec3 b0 = v10;
					const Vec3 c0 = inverted ? v01 : v11;
					const Vec3 a1 = inverted ? v10 : v00;
					const Vec3 b1 = v11;
					const Vec3 c1 = v01;
					if (options.exportAllTriangles || !terrain.triangleExcluded(x, y, 0))
					{
						writeTriangleBrush(out, a0, b0, c0, bottom, options.thinMesh, topShader, sideShader, brushIndex++);
					}
					if (options.exportAllTriangles || !terrain.triangleExcluded(x, y, 1))
					{
						writeTriangleBrush(out, a1, b1, c1, bottom, options.thinMesh, topShader, sideShader, brushIndex++);
					}
				}
			}
			out << "}\n";
			return out.str();
		}

		std::string buildModelEntities(const TerrainExportOptions& options)
		{
			if (!options.includeModels)
			{
				return {};
			}
			std::ostringstream out;
			for (const TerrainExportOptions::ModelPlacement& placement : options.models)
			{
				if (placement.model.empty())
				{
					continue;
				}
				std::string model = placement.model;
				std::replace(model.begin(), model.end(), '\\', '/');
				out << "{\n";
				out << "\"classname\" \"misc_model\"\n";
				out << "\"model\" \"" << model << "\"\n";
				out << "\"origin\" \"" << placement.origin.x << ' ' << placement.origin.y << ' ' << placement.origin.z << "\"\n";
				if (std::fabs(placement.yaw) > 1e-6)
				{
					out << "\"angles\" \"0 " << placement.yaw << " 0\"\n";
				}
				if (std::fabs(placement.scale - 1.0) > 1e-6)
				{
					out << "\"modelscale\" \"" << placement.scale << "\"\n";
				}
				out << "}\n";
			}
			return out.str();
		}

		std::string buildPlayerStart(const Terrain& terrain)
		{
			const double x = (terrain.minX() + terrain.maxX()) * 0.5;
			const double y = (terrain.minY() + terrain.maxY()) * 0.5;
			const double z = terrain.heightAt(x, y) + 64.0;
			std::ostringstream out;
			out << "{\n";
			out << "\"classname\" \"info_player_start\"\n";
			out << "\"origin\" \"" << x << ' ' << y << ' ' << z << "\"\n";
			out << "}\n";
			return out.str();
		}

		std::string buildSkybox(const Terrain& terrain, const TerrainExportOptions& options)
		{
			if (!options.skybox)
			{
				return {};
			}
			const double x0 = terrain.minX();
			const double x1 = terrain.maxX();
			const double y0 = terrain.minY();
			const double y1 = terrain.maxY();
			const double z0 = terrain.minHeight() - 64.0;
			const double z1 = terrain.maxHeight() + 512.0;
			const double thickness = 32.0;
			const std::string shader = options.skyShader.empty() ? "common/caulk" : options.skyShader;
			std::ostringstream out;
			std::size_t index = 0;
			writeBoxBrush(out, x0, y0 - thickness, z0, x1, y0, z1, shader, index++);
			writeBoxBrush(out, x1, y0, z0, x1 + thickness, y1, z1, shader, index++);
			writeBoxBrush(out, x0, y1, z0, x1, y1 + thickness, z1, shader, index++);
			writeBoxBrush(out, x0 - thickness, y0, z0, x0, y1, z1, shader, index++);
			writeBoxBrush(out, x0, y0, z1, x1, y1, z1 + thickness, shader, index++);
			writeBoxBrush(out, x0, y0, z0 - thickness, x1, y1, z0, shader, index++);
			return out.str();
		}

		bool insertWorldspawnKeys(std::string& text, const std::string& keys, std::string& error)
		{
			if (keys.empty())
			{
				return true;
			}
			const std::string marker = "\"classname\" \"worldspawn\"";
			const std::size_t position = text.find(marker);
			if (position == std::string::npos)
			{
				error = "existing map has no worldspawn entity";
				return false;
			}
			std::size_t lineEnd = text.find('\n', position + marker.size());
			if (lineEnd == std::string::npos)
			{
				lineEnd = text.size();
				text += '\n';
			}
			else
			{
				++lineEnd;
			}
			text.insert(lineEnd, keys);
			return true;
		}

		bool readText(const std::string& path, std::string& text, std::string& error)
		{
			std::ifstream file(path, std::ios::binary);
			if (!file)
			{
				error = "cannot open map: " + path;
				return false;
			}
			std::ostringstream buffer;
			buffer << file.rdbuf();
			text = buffer.str();
			return true;
		}
	}

	TerrainMaterial defaultTerrainMaterial()
	{
		TerrainMaterial material;
		material.layers = {
			TerrainLayer{ "Ground", "textures/terrain/terrain_0", { 0.30f, 0.45f, 0.24f }, 256, 256, 256.0f, "" },
			TerrainLayer{ "Rock", "textures/terrain/terrain_1", { 0.48f, 0.48f, 0.45f }, 256, 256, 256.0f, "" },
			TerrainLayer{ "Dirt", "textures/terrain/terrain_2", { 0.42f, 0.32f, 0.22f }, 256, 256, 256.0f, "" },
			TerrainLayer{ "Sand", "textures/terrain/terrain_3", { 0.62f, 0.55f, 0.38f }, 256, 256, 256.0f, "" }
		};
		return material;
	}

	std::string generateTerrainShader(const Terrain& terrain, const TerrainMaterial& material, const std::string& shaderBase, TerrainExportOptions::ShaderTemplate shaderTemplate)
	{
		if (!terrain.valid() || material.layers.empty())
		{
			return {};
		}
		const std::string base = shaderBase.empty() ? "terrain/easygen_terrain" : stripTexturePrefix(shaderBase);
		return buildShader(terrain, material, base, shaderTemplate);
	}

	bool posterizeTerrain(Terrain& terrain, TerrainMaterial& material, int levels, std::string& error)
	{
		if (!terrain.valid())
		{
			error = "terrain is not initialized";
			return false;
		}
		if (levels < 2 || levels > 256)
		{
			error = "posterize levels must be between 2 and 256";
			return false;
		}
		const double minHeight = terrain.minHeight();
		const double maxHeight = terrain.maxHeight();
		if (maxHeight - minHeight < 1e-9)
		{
			error = "terrain has no height range to posterize";
			return false;
		}
		const std::size_t oldCount = material.layers.size();
		material.layers.resize(static_cast<std::size_t>(levels));
		for (int i = 0; i < levels; ++i)
		{
			TerrainLayer& layer = material.layers[static_cast<std::size_t>(i)];
			if (static_cast<std::size_t>(i) >= oldCount)
			{
				layer.name = "Level " + std::to_string(i);
				layer.texture = "textures/terrain/terrain_" + std::to_string(i);
				const float shade = levels > 1 ? 0.2f + 0.7f * static_cast<float>(i) / static_cast<float>(levels - 1) : 0.5f;
				layer.color = { shade, shade, shade };
				layer.textureScale = material.referenceTextureScale;
			}
		}
		for (int y = 0; y <= terrain.cellsY(); ++y)
		{
			for (int x = 0; x <= terrain.cellsX(); ++x)
			{
				const double t = (terrain.heightAt(x, y) - minHeight) / (maxHeight - minHeight);
				const int index = std::clamp(static_cast<int>(std::floor(t * static_cast<double>(levels))), 0, levels - 1);
				terrain.setLayer(x, y, index);
			}
		}
		return true;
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
		m_faceFlags.assign(static_cast<std::size_t>(m_cellsX) * static_cast<std::size_t>(m_cellsY), 0);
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
		       m_heights.size() == static_cast<std::size_t>(m_cellsX + 1) * static_cast<std::size_t>(m_cellsY + 1) &&
		       m_faceFlags.size() == static_cast<std::size_t>(m_cellsX) * static_cast<std::size_t>(m_cellsY);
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

	void Terrain::triangleVertices(int x, int y, int triangle, int (&vx)[3], int (&vy)[3]) const
	{
		const bool inverted = faceInverted(x, y);
		if (triangle == 0)
		{
			vx[0] = x;     vy[0] = y;
			vx[1] = x + 1; vy[1] = y;
			vx[2] = inverted ? x : x + 1;
			vy[2] = y + 1;
		}
		else
		{
			vx[0] = inverted ? x + 1 : x;
			vy[0] = y;
			vx[1] = x + 1; vy[1] = y + 1;
			vx[2] = x;     vy[2] = y + 1;
		}
	}

	bool Terrain::wouldCreateThreeLayerTriangle(int x, int y, int layer) const
	{
		if (!valid() || x < 0 || x > m_cellsX || y < 0 || y > m_cellsY)
		{
			return false;
		}
		for (int cy = std::max(0, y - 1); cy <= std::min(m_cellsY - 1, y); ++cy)
		{
			for (int cx = std::max(0, x - 1); cx <= std::min(m_cellsX - 1, x); ++cx)
			{
				for (int triangle = 0; triangle < 2; ++triangle)
				{
					if (triangleExcluded(cx, cy, triangle))
					{
						continue;
					}
					int vx[3];
					int vy[3];
					triangleVertices(cx, cy, triangle, vx, vy);
					int  layers[3] = { 0, 0, 0 };
					bool contains = false;
					for (int i = 0; i < 3; ++i)
					{
						if (vx[i] == x && vy[i] == y)
						{
							layers[i] = layer;
							contains = true;
						}
						else
						{
							layers[i] = layerAt(vx[i], vy[i]);
						}
					}
					if (contains && layers[0] != layers[1] && layers[0] != layers[2] && layers[1] != layers[2])
					{
						return true;
					}
				}
			}
		}
		return false;
	}

	int Terrain::countThreeLayerTriangles() const
	{
		if (!valid())
		{
			return 0;
		}
		int count = 0;
		for (int y = 0; y < m_cellsY; ++y)
		{
			for (int x = 0; x < m_cellsX; ++x)
			{
				for (int triangle = 0; triangle < 2; ++triangle)
				{
					if (triangleExcluded(x, y, triangle))
					{
						continue;
					}
					int vx[3];
					int vy[3];
					triangleVertices(x, y, triangle, vx, vy);
					const int a = layerAt(vx[0], vy[0]);
					const int b = layerAt(vx[1], vy[1]);
					const int c = layerAt(vx[2], vy[2]);
					if (a != b && a != c && b != c)
					{
						++count;
					}
				}
			}
		}
		return count;
	}

	int Terrain::repairThreeLayerTriangles()
	{
		if (!valid())
		{
			return 0;
		}
		int changes = 0;
		bool changed = true;
		while (changed)
		{
			changed = false;
			for (int y = 0; y < m_cellsY; ++y)
			{
				for (int x = 0; x < m_cellsX; ++x)
				{
					for (int triangle = 0; triangle < 2; ++triangle)
					{
						if (triangleExcluded(x, y, triangle))
						{
							continue;
						}
						int vx[3];
						int vy[3];
						triangleVertices(x, y, triangle, vx, vy);
						int layers[3] = {
							layerAt(vx[0], vy[0]),
							layerAt(vx[1], vy[1]),
							layerAt(vx[2], vy[2])
						};
						if (layers[0] == layers[1] || layers[0] == layers[2] || layers[1] == layers[2])
						{
							continue;
						}
						int highest = 0;
						if (layers[1] > layers[highest])
						{
							highest = 1;
						}
						if (layers[2] > layers[highest])
						{
							highest = 2;
						}
						const int lowest = std::min({ layers[0], layers[1], layers[2] });
						const int median = layers[0] + layers[1] + layers[2] - lowest - layers[highest];
						setLayer(vx[highest], vy[highest], median);
						++changes;
						changed = true;
					}
				}
			}
		}
		return changes;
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

	void Terrain::paintLayer(const Vec3& hit, double radius, int layer, double softness)
	{
		if (!valid() || radius <= 0.0)
		{
			return;
		}
		const double soft = clamp(softness, 0.0, 1.0);
		const double innerRadius = radius * (1.0 - soft);
		int x0, x1, y0, y1;
		indexRange(hit.x, hit.y, radius, x0, x1, y0, y1);
		struct Candidate
		{
			int x;
			int y;
			int oldLayer;
		};
		std::vector<Candidate> candidates;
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
				if (soft > 0.0 && distance > innerRadius)
				{
					const double t = clamp((radius - distance) / std::max(1e-6, radius - innerRadius), 0.0, 1.0);
					const double probability = t * t * (3.0 - 2.0 * t);
					const double threshold = interleavedGradientNoise(x + layer * 37, y + layer * 17);
					if (threshold >= probability)
					{
						continue;
					}
				}
				const std::size_t index = static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(x);
				if (m_alpha[index] == layer)
				{
					continue;
				}
				candidates.push_back({ x, y, m_alpha[index] });
				m_alpha[index] = layer;
			}
		}
		if (candidates.empty())
		{
			return;
		}
		bool changed = true;
		while (changed)
		{
			changed = false;
			for (const Candidate& candidate : candidates)
			{
				const std::size_t index = static_cast<std::size_t>(candidate.y) * static_cast<std::size_t>(m_cellsX + 1) +
				                          static_cast<std::size_t>(candidate.x);
				if (m_alpha[index] != layer)
				{
					continue;
				}
				if (wouldCreateThreeLayerTriangle(candidate.x, candidate.y, layer))
				{
					m_alpha[index] = candidate.oldLayer;
					changed = true;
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

	void Terrain::sculpt(const Vec3& hit, double radius, double strength, SculptTool tool, double deltaSeconds,
	                     double flattenHeight, bool useFlattenHeight, double falloffPower,
	                     bool useHeightMask, double maskMinHeight, double maskMaxHeight,
	                     double terraceStep, bool useSlopeMask, double maskMinSlope, double maskMaxSlope)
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

		const bool needsOriginal = tool == SculptTool::Smooth || tool == SculptTool::Flatten ||
		                           tool == SculptTool::Erosion || useSlopeMask;
		int        originalX0 = x0;
		int        originalY0 = y0;
		int        originalWidth = 0;
		std::vector<double> original;
		if (needsOriginal)
		{
			const int originalX1 = std::min(m_cellsX, x1 + 1);
			const int originalY1 = std::min(m_cellsY, y1 + 1);
			originalX0 = std::max(0, x0 - 1);
			originalY0 = std::max(0, y0 - 1);
			originalWidth = originalX1 - originalX0 + 1;
			original.resize(static_cast<std::size_t>(originalWidth) * static_cast<std::size_t>(originalY1 - originalY0 + 1));
			for (int y = originalY0; y <= originalY1; ++y)
			{
				for (int x = originalX0; x <= originalX1; ++x)
				{
					const std::size_t index = static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(x);
					original[static_cast<std::size_t>(y - originalY0) * static_cast<std::size_t>(originalWidth) + static_cast<std::size_t>(x - originalX0)] = m_heights[index];
				}
			}
		}
		const auto originalAt = [&](int x, int y) -> double {
			if (needsOriginal)
			{
				return original[static_cast<std::size_t>(y - originalY0) * static_cast<std::size_t>(originalWidth) + static_cast<std::size_t>(x - originalX0)];
			}
			return m_heights[static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(x)];
		};
		const auto slopeAt = [&](int x, int y) -> double {
			const int xm = std::max(0, x - 1);
			const int xp = std::min(m_cellsX, x + 1);
			const int ym = std::max(0, y - 1);
			const int yp = std::min(m_cellsY, y + 1);
			const double dx = (originalAt(xp, y) - originalAt(xm, y)) /
			                  (static_cast<double>(std::max(1, xp - xm)) * cellWidth());
			const double dy = (originalAt(x, yp) - originalAt(x, ym)) /
			                  (static_cast<double>(std::max(1, yp - ym)) * cellHeight());
			return std::atan(std::sqrt(dx * dx + dy * dy)) * 180.0 / 3.14159265358979323846;
		};
		bool changed = false;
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
				const std::size_t index = static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(x);
				if (useHeightMask && (originalAt(x, y) < maskMinHeight || originalAt(x, y) > maskMaxHeight))
				{
					continue;
				}
				if (useSlopeMask)
				{
					const double slope = slopeAt(x, y);
					if (slope < maskMinSlope || slope > maskMaxSlope)
					{
						continue;
					}
				}

				const double falloff = std::max(0.0, 1.0 - (distance / radius) * (distance / radius));
				double weight = std::pow(falloff, std::max(0.01, falloffPower));
				if (tool == SculptTool::Ridge || tool == SculptTool::Carve)
				{
					const double normalized = clamp(distance / radius, 0.0, 1.0);
					weight = std::pow(std::max(0.0, 1.0 - normalized), std::max(0.25, falloffPower) * 1.5);
				}

				if (tool == SculptTool::Raise || tool == SculptTool::Lower)
				{
					const double sign = tool == SculptTool::Raise ? 1.0 : -1.0;
					m_heights[index] += sign * strength * 32.0 * dt * weight;
					changed = true;
					continue;
				}
				if (tool == SculptTool::Noise)
				{
					m_heights[index] += sculptNoise(x, y) * strength * 32.0 * dt * weight;
					changed = true;
					continue;
				}
				if (tool == SculptTool::Inflate || tool == SculptTool::Pinch)
				{
					const double sign = tool == SculptTool::Inflate ? 1.0 : -1.0;
					const double dome = std::pow(falloff, 0.25 * std::max(0.25, falloffPower));
					m_heights[index] += sign * strength * 32.0 * dt * dome;
					changed = true;
					continue;
				}
				if (tool == SculptTool::Ridge || tool == SculptTool::Carve)
				{
					const double sign = tool == SculptTool::Ridge ? 1.0 : -1.0;
					m_heights[index] += sign * strength * 32.0 * dt * weight;
					changed = true;
					continue;
				}
				if (tool == SculptTool::Terrace)
				{
					if (terraceStep <= 1e-6)
					{
						continue;
					}
					const double current = originalAt(x, y);
					const double target = std::round(current / terraceStep) * terraceStep;
					const double blend = clamp(strength * dt * weight, 0.0, 1.0);
					m_heights[index] = current + (target - current) * blend;
					changed = true;
					continue;
				}
				if (tool == SculptTool::SetHeight)
				{
					const double current = originalAt(x, y);
					const double target = useFlattenHeight ? flattenHeight : hit.z;
					const double blend = clamp(strength * weight, 0.0, 1.0);
					m_heights[index] = current + (target - current) * blend;
					changed = true;
					continue;
				}
				if (tool == SculptTool::Erosion)
				{
					const double current = originalAt(x, y);
					double lowest = current;
					int lowestX = x;
					int lowestY = y;
					for (int dy = -1; dy <= 1; ++dy)
					{
						for (int dx = -1; dx <= 1; ++dx)
						{
							if (dx == 0 && dy == 0)
							{
								continue;
							}
							const int nx = std::clamp(x + dx, 0, m_cellsX);
							const int ny = std::clamp(y + dy, 0, m_cellsY);
							const double neighbor = originalAt(nx, ny);
							if (neighbor < lowest)
							{
								lowest = neighbor;
								lowestX = nx;
								lowestY = ny;
							}
						}
					}
					const double drop = current - lowest;
					if (drop > 1e-9 && (lowestX != x || lowestY != y))
					{
						const double amount = drop * clamp(strength * dt * weight, 0.0, 0.5);
						const std::size_t lowestIndex = static_cast<std::size_t>(lowestY) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(lowestX);
						m_heights[index] -= amount;
						m_heights[lowestIndex] += amount;
						changed = true;
					}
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
						average += originalAt(nx, ny);
						++neighbors;
					}
				}
				average /= neighbors;

				const double blend = clamp(strength * dt * weight, 0.0, 1.0);
				const double target = tool == SculptTool::Flatten ? (useFlattenHeight ? flattenHeight : hit.z) : average;
				const double current = originalAt(x, y);
				m_heights[index] = current + (target - current) * blend;
				changed = true;
			}
		}

		if (changed)
		{
			m_dirty = true;
		}
	}

	std::size_t Terrain::cellIndex(int x, int y) const
	{
		return static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX) + static_cast<std::size_t>(x);
	}

	bool Terrain::cellAt(double x, double y, int& cellX, int& cellY) const
	{
		if (!valid() || x < m_minX || x > m_maxX || y < m_minY || y > m_maxY)
		{
			return false;
		}
		cellX = std::clamp(static_cast<int>((x - m_minX) / cellWidth()), 0, m_cellsX - 1);
		cellY = std::clamp(static_cast<int>((y - m_minY) / cellHeight()), 0, m_cellsY - 1);
		return true;
	}

	bool Terrain::faceInverted(int x, int y) const
	{
		if (!valid() || x < 0 || y < 0 || x >= m_cellsX || y >= m_cellsY)
		{
			return false;
		}
		return (m_faceFlags[cellIndex(x, y)] & 0x01u) != 0;
	}

	bool Terrain::triangleExcluded(int x, int y, int triangle) const
	{
		if (!valid() || triangle < 0 || triangle > 1 || x < 0 || y < 0 || x >= m_cellsX || y >= m_cellsY)
		{
			return false;
		}
		return (m_faceFlags[cellIndex(x, y)] & (1u << (triangle + 1))) != 0;
	}

	void Terrain::swapDiagonal(int x, int y)
	{
		if (!valid() || x < 0 || y < 0 || x >= m_cellsX || y >= m_cellsY)
		{
			return;
		}
		m_faceFlags[cellIndex(x, y)] ^= 0x01u;
		m_dirty = true;
	}

	void Terrain::setTriangleExcluded(int x, int y, int triangle, bool excluded)
	{
		if (!valid() || triangle < 0 || triangle > 1 || x < 0 || y < 0 || x >= m_cellsX || y >= m_cellsY)
		{
			return;
		}
		const std::uint8_t mask = static_cast<std::uint8_t>(1u << (triangle + 1));
		if (excluded)
		{
			m_faceFlags[cellIndex(x, y)] |= mask;
		}
		else
		{
			m_faceFlags[cellIndex(x, y)] &= static_cast<std::uint8_t>(~mask);
		}
		m_dirty = true;
	}

	void Terrain::clearExcludedTriangles()
	{
		for (std::uint8_t& flags : m_faceFlags)
		{
			flags &= 0x01u;
		}
		m_dirty = true;
	}

	std::size_t Terrain::brushCount(bool includeExcluded) const
	{
		if (!valid())
		{
			return 0;
		}
		const std::size_t total = static_cast<std::size_t>(m_cellsX) * static_cast<std::size_t>(m_cellsY) * 2;
		if (includeExcluded)
		{
			return total;
		}
		std::size_t excluded = 0;
		for (const std::uint8_t flags : m_faceFlags)
		{
			if ((flags & 0x02u) != 0)
			{
				++excluded;
			}
			if ((flags & 0x04u) != 0)
			{
				++excluded;
			}
		}
		return total - excluded;
	}

	bool Terrain::swapDiagonalAt(const Vec3& hit)
	{
		int cellX = 0;
		int cellY = 0;
		if (!cellAt(hit.x, hit.y, cellX, cellY))
		{
			return false;
		}
		swapDiagonal(cellX, cellY);
		return true;
	}

	bool Terrain::toggleTriangleExcludedAt(const Vec3& hit)
	{
		int cellX = 0;
		int cellY = 0;
		if (!cellAt(hit.x, hit.y, cellX, cellY))
		{
			return false;
		}
		const double u = (hit.x - (m_minX + static_cast<double>(cellX) * cellWidth())) / cellWidth();
		const double v = (hit.y - (m_minY + static_cast<double>(cellY) * cellHeight())) / cellHeight();
		int triangle = 0;
		if (faceInverted(cellX, cellY))
		{
			triangle = u + v <= 1.0 ? 0 : 1;
		}
		else
		{
			triangle = v <= u ? 0 : 1;
		}
		setTriangleExcluded(cellX, cellY, triangle, !triangleExcluded(cellX, cellY, triangle));
		return true;
	}

	void Terrain::flipX()
	{
		if (!valid())
		{
			return;
		}
		for (int y = 0; y <= m_cellsY; ++y)
		{
			for (int x = 0; x <= m_cellsX / 2; ++x)
			{
				const int other = m_cellsX - x;
				if (other == x)
				{
					continue;
				}
				std::swap(m_heights[static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(x)],
				          m_heights[static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(other)]);
				std::swap(m_alpha[static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(x)],
				          m_alpha[static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(other)]);
			}
		}
		std::fill(m_faceFlags.begin(), m_faceFlags.end(), 0);
		m_dirty = true;
	}

	void Terrain::flipY()
	{
		if (!valid())
		{
			return;
		}
		for (int y = 0; y <= m_cellsY / 2; ++y)
		{
			const int other = m_cellsY - y;
			if (other == y)
			{
				continue;
			}
			for (int x = 0; x <= m_cellsX; ++x)
			{
				const std::size_t a = static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(x);
				const std::size_t b = static_cast<std::size_t>(other) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(x);
				std::swap(m_heights[a], m_heights[b]);
				std::swap(m_alpha[a], m_alpha[b]);
			}
		}
		std::fill(m_faceFlags.begin(), m_faceFlags.end(), 0);
		m_dirty = true;
	}

	void Terrain::mirrorX(bool enlarge)
	{
		if (!valid())
		{
			return;
		}
		if (enlarge)
		{
			const int oldCellsX = m_cellsX;
			const int newCellsX = oldCellsX * 2;
			const std::size_t rowSize = static_cast<std::size_t>(newCellsX + 1);
			std::vector<double> heights(rowSize * static_cast<std::size_t>(m_cellsY + 1), 0.0);
			std::vector<int> alpha(rowSize * static_cast<std::size_t>(m_cellsY + 1), 0);
			for (int y = 0; y <= m_cellsY; ++y)
			{
				for (int x = 0; x <= oldCellsX; ++x)
				{
					const double height = heightAt(x, y);
					const int layer = layerAt(x, y);
					heights[static_cast<std::size_t>(y) * rowSize + static_cast<std::size_t>(x)] = height;
					alpha[static_cast<std::size_t>(y) * rowSize + static_cast<std::size_t>(x)] = layer;
					const int mirrorX = newCellsX - x;
					heights[static_cast<std::size_t>(y) * rowSize + static_cast<std::size_t>(mirrorX)] = height;
					alpha[static_cast<std::size_t>(y) * rowSize + static_cast<std::size_t>(mirrorX)] = layer;
				}
			}
			m_maxX += m_maxX - m_minX;
			m_cellsX = newCellsX;
			m_heights = std::move(heights);
			m_alpha = std::move(alpha);
		}
		else
		{
			for (int y = 0; y <= m_cellsY; ++y)
			{
				for (int x = 0; x <= m_cellsX / 2; ++x)
				{
					const int other = m_cellsX - x;
					if (other == x)
					{
						continue;
					}
					const std::size_t a = static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(x);
					const std::size_t b = static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(other);
					m_heights[b] = m_heights[a];
					m_alpha[b] = m_alpha[a];
				}
			}
		}
		m_faceFlags.assign(static_cast<std::size_t>(m_cellsX) * static_cast<std::size_t>(m_cellsY), 0);
		m_dirty = true;
	}

	void Terrain::mirrorY(bool enlarge)
	{
		if (!valid())
		{
			return;
		}
		if (enlarge)
		{
			const int oldCellsY = m_cellsY;
			const int newCellsY = oldCellsY * 2;
			const std::size_t rowSize = static_cast<std::size_t>(m_cellsX + 1);
			std::vector<double> heights(rowSize * static_cast<std::size_t>(newCellsY + 1), 0.0);
			std::vector<int> alpha(rowSize * static_cast<std::size_t>(newCellsY + 1), 0);
			for (int y = 0; y <= oldCellsY; ++y)
			{
				for (int x = 0; x <= m_cellsX; ++x)
				{
					const double height = heightAt(x, y);
					const int layer = layerAt(x, y);
					heights[static_cast<std::size_t>(y) * rowSize + static_cast<std::size_t>(x)] = height;
					alpha[static_cast<std::size_t>(y) * rowSize + static_cast<std::size_t>(x)] = layer;
					const int mirrorY = newCellsY - y;
					heights[static_cast<std::size_t>(mirrorY) * rowSize + static_cast<std::size_t>(x)] = height;
					alpha[static_cast<std::size_t>(mirrorY) * rowSize + static_cast<std::size_t>(x)] = layer;
				}
			}
			m_maxY += m_maxY - m_minY;
			m_cellsY = newCellsY;
			m_heights = std::move(heights);
			m_alpha = std::move(alpha);
		}
		else
		{
			for (int y = 0; y <= m_cellsY / 2; ++y)
			{
				const int other = m_cellsY - y;
				if (other == y)
				{
					continue;
				}
				for (int x = 0; x <= m_cellsX; ++x)
				{
					const std::size_t a = static_cast<std::size_t>(y) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(x);
					const std::size_t b = static_cast<std::size_t>(other) * static_cast<std::size_t>(m_cellsX + 1) + static_cast<std::size_t>(x);
					m_heights[b] = m_heights[a];
					m_alpha[b] = m_alpha[a];
				}
			}
		}
		m_faceFlags.assign(static_cast<std::size_t>(m_cellsX) * static_cast<std::size_t>(m_cellsY), 0);
		m_dirty = true;
	}

	void Terrain::resize(int cellsX, int cellsY, double minX, double minY, double widthX, double widthY, bool lockShape, double baseHeight, int alignX, int alignY, bool preservePainting)
	{
		cellsX = std::max(1, cellsX);
		cellsY = std::max(1, cellsY);
		widthX = std::max(1.0, widthX);
		widthY = std::max(1.0, widthY);
		if (!valid())
		{
			reset(cellsX, cellsY, minX, minY, minX + widthX, minY + widthY, baseHeight);
			return;
		}

		const Terrain old = *this;
		const double oldWidth = old.maxX() - old.minX();
		const double oldHeight = old.maxY() - old.minY();
		double newMinX = old.minX();
		double newMinY = old.minY();
		if (widthX >= oldWidth)
		{
			const double extra = widthX - oldWidth;
			if (alignX == 1)
			{
				newMinX = old.minX() - extra * 0.5;
			}
			else if (alignX == 2)
			{
				newMinX = old.minX() - extra;
			}
		}
		else
		{
			const double removed = oldWidth - widthX;
			if (alignX == 1)
			{
				newMinX = old.minX() + removed * 0.5;
			}
			else if (alignX == 2)
			{
				newMinX = old.minX() + removed;
			}
		}
		if (widthY >= oldHeight)
		{
			const double extra = widthY - oldHeight;
			if (alignY == 1)
			{
				newMinY = old.minY() - extra * 0.5;
			}
			else if (alignY == 2)
			{
				newMinY = old.minY() - extra;
			}
		}
		else
		{
			const double removed = oldHeight - widthY;
			if (alignY == 1)
			{
				newMinY = old.minY() + removed * 0.5;
			}
			else if (alignY == 2)
			{
				newMinY = old.minY() + removed;
			}
		}

		reset(cellsX, cellsY, newMinX, newMinY, newMinX + widthX, newMinY + widthY, baseHeight);
		if (!lockShape && !preservePainting)
		{
			m_dirty = true;
			return;
		}
		for (int y = 0; y <= m_cellsY; ++y)
		{
			for (int x = 0; x <= m_cellsX; ++x)
			{
				const double newX = m_minX + static_cast<double>(x) * cellWidth();
				const double newY = m_minY + static_cast<double>(y) * cellHeight();
				if (newX >= old.minX() && newX <= old.maxX() && newY >= old.minY() && newY <= old.maxY())
				{
					if (lockShape)
					{
						setHeight(x, y, old.heightAt(newX, newY));
					}
					if (preservePainting)
					{
						const int sourceX = std::clamp(static_cast<int>(std::lround((newX - old.minX()) / old.cellWidth())), 0, old.cellsX());
						const int sourceY = std::clamp(static_cast<int>(std::lround((newY - old.minY()) / old.cellHeight())), 0, old.cellsY());
						setLayer(x, y, old.layerAt(sourceX, sourceY));
					}
				}
			}
		}
		m_dirty = true;
	}

	void Terrain::setMaxHeight(double newMaxHeight)
	{
		if (!valid() || newMaxHeight <= 0.0)
		{
			return;
		}
		const double current = maxHeight();
		if (current <= 1e-9)
		{
			return;
		}
		const double scale = newMaxHeight / current;
		for (double& height : m_heights)
		{
			height *= scale;
		}
		m_dirty = true;
	}

	void Terrain::translate(double dx, double dy, double dz)
	{
		if (!valid())
		{
			return;
		}
		m_minX += dx;
		m_maxX += dx;
		m_minY += dy;
		m_maxY += dy;
		for (double& height : m_heights)
		{
			height += dz;
		}
		m_dirty = true;
	}

	bool exportTerrainMap(const Terrain& terrain, const std::string& path, const TerrainExportOptions& options, std::string& error)
	{
		if (!terrain.valid())
		{
			error = "terrain is not initialized";
			return false;
		}

		const std::string shaderBase = options.shaderBase.empty() ? "terrain/easygen_terrain" : stripTexturePrefix(options.shaderBase);
		const std::string topShader = options.topShader.empty() ? "common/terrain" : options.topShader;
		const std::string sideShader = options.sideShader.empty() ? "common/caulk" : options.sideShader;
		const std::string remapKeys = buildRemapKeys(options, shaderBase);
		const std::string terrainEntity = buildTerrainEntity(terrain, options, shaderBase, topShader, sideShader);
		const std::string models = buildModelEntities(options);

		if (options.insertIntoExisting)
		{
			std::string text;
			if (!readText(path, text, error) || !insertWorldspawnKeys(text, remapKeys, error))
			{
				return false;
			}
			if (!text.empty() && text.back() != '\n')
			{
				text += '\n';
			}
			text += terrainEntity;
			text += models;
			std::ofstream out(path, std::ios::binary | std::ios::trunc);
			if (!out)
			{
				error = "cannot open output file: " + path;
				return false;
			}
			out << text;
			if (!out)
			{
				error = "failed while writing output file: " + path;
				return false;
			}
			return true;
		}

		std::ofstream out(path, std::ios::binary);
		if (!out)
		{
			error = "cannot open output file: " + path;
			return false;
		}
		out << "// Generated by EasyGen\n";
		out << "{\n";
		out << "\"classname\" \"worldspawn\"\n";
		if (options.enableBreath)
		{
			out << "\"enableBreath\" \"1\"\n";
		}
		if (options.enableDust)
		{
			out << "\"enableDust\" \"1\"\n";
		}
		if (!options.gridsize.empty())
		{
			out << "\"gridsize\" \"" << options.gridsize << "\"\n";
		}
		out << remapKeys;
		out << buildSkybox(terrain, options);
		out << "}\n";
		if (options.addPlayerStart)
		{
			out << buildPlayerStart(terrain);
		}
		out << terrainEntity;
		out << models;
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

	bool exportTerrainShader(const Terrain& terrain, const TerrainMaterial& material, const TerrainExportOptions& options, const std::string& materialRoot, const std::string& shaderFile, std::string& error)
	{
		if (material.layers.empty())
		{
			error = "terrain material has no layers";
			return false;
		}

		const std::filesystem::path root = materialRoot.empty() ? std::filesystem::path(".") : std::filesystem::path(materialRoot);
		const std::string shaderBase = options.shaderBase.empty() ? "terrain/easygen_terrain" : stripTexturePrefix(options.shaderBase);
		const std::filesystem::path shaderPath = root / "scripts" / (shaderFile.empty() ? "terrain.shader" : shaderFile);
		std::error_code code;
		std::filesystem::create_directories(shaderPath.parent_path(), code);
		if (code)
		{
			error = "cannot create shader folder: " + shaderPath.parent_path().string() + " (" + code.message() + ")";
			return false;
		}
		std::ofstream out(shaderPath, std::ios::binary);
		if (!out)
		{
			error = "cannot open shader file: " + shaderPath.string() +
			        " (check that the material root exists on this computer and is writable)";
			return false;
		}
		out << (options.shaderOverride.empty() ? buildShader(terrain, material, shaderBase, options.shaderTemplate) : options.shaderOverride);
		if (!out)
		{
			error = "failed while writing shader file: " + shaderPath.string();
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

		return exportTerrainShader(terrain, material, options, materialRoot, shaderFile, error);
	}
}
