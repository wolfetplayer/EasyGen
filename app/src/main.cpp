#define SDL_MAIN_HANDLED
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN

#include <SDL.h>
#include <SDL_opengl.h>
#include <GL/glu.h>
#include <windows.h>
#include <commdlg.h>

#include <imgui.h>
#include <imgui_impl_opengl2.h>
#include <imgui_impl_sdl2.h>

#include "easygen/core/map_parser.hpp"
#include "easygen/core/map_report.hpp"
#include "easygen/core/math.hpp"
#include "easygen/core/reference_mesh.hpp"
#include "easygen/core/terrain.hpp"
#include "easygen/core/texture_library.hpp"

#include "camera.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>

namespace
{
	struct AppState
	{
		SDL_Window*                       window = nullptr;
		SDL_GLContext                     glContext = nullptr;
		easygen::editor::FlyCamera        camera;
		easygen::Terrain                  terrain;
		easygen::ReferenceMesh            reference;
		easygen::MapReport                referenceReport;
		bool                              hasReference = false;
		std::string                       referencePath;
		std::string                       referenceName;
		bool                              showReference = true;
		bool                              referenceWireframe = false;
		bool                              hideUtility = true;
		float                             referenceOpacity = 0.78f;
		int                               sculptTool = 0;
		float                             brushRadius = 128.0f;
		float                             brushStrength = 2.0f;
		float                             flySpeed = 900.0f;
		easygen::TerrainMaterial          material = easygen::defaultTerrainMaterial();
		int                               activeLayer = 0;
		bool                              texturedPreview = true;
		float                             textureScale = 256.0f;
		easygen::TextureLibrary           textureLibrary;
		std::vector<GLuint>               layerTextures;
		std::array<std::array<char, 256>, 8> layerTextureBuffers{};
		char                              textureRoot[512]{};
		bool                              terrainWireframe = false;
		int                               terrainCellsX = 96;
		int                               terrainCellsY = 96;
		float                             terrainWidthX = 2048.0f;
		float                             terrainWidthY = 2048.0f;
		float                             terrainOriginX = -1024.0f;
		float                             terrainOriginY = -1024.0f;
		float                             terrainOriginZ = 0.0f;
		char                              terrainTopShader[128]{};
		char                              terrainShaderFolder[128]{};
		char                              terrainShaderName[128]{};
		char                              terrainShaderFile[256]{};
		char                              materialOutputRoot[512]{};
		char                              terrainAlphamap[256]{};
		bool                              writeMaterialFiles = true;
		std::string                       status;
		bool                              quit = false;
		double                            modelview[16]{};
		double                            projection[16]{};
		int                               viewport[4]{};
		bool                              matricesValid = false;
	};

	std::size_t countLines(const std::string& text)
	{
		if (text.empty())
		{
			return 0;
		}
		std::size_t lines = static_cast<std::size_t>(std::count(text.begin(), text.end(), '\n'));
		if (text.back() != '\n')
		{
			++lines;
		}
		return lines;
	}

	bool readTextFile(const std::string& path, std::string& text, std::string& error)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
		{
			error = "cannot open file: " + path;
			return false;
		}
		std::ostringstream buffer;
		buffer << file.rdbuf();
		text = buffer.str();
		return true;
	}

	void showError(const AppState& app, const std::string& message)
	{
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "EasyGen", message.c_str(), app.window);
	}

	void includeBounds(easygen::Vec3& minBounds, easygen::Vec3& maxBounds, const easygen::Vec3& minValue, const easygen::Vec3& maxValue)
	{
		minBounds.x = std::min(minBounds.x, minValue.x);
		minBounds.y = std::min(minBounds.y, minValue.y);
		minBounds.z = std::min(minBounds.z, minValue.z);
		maxBounds.x = std::max(maxBounds.x, maxValue.x);
		maxBounds.y = std::max(maxBounds.y, maxValue.y);
		maxBounds.z = std::max(maxBounds.z, maxValue.z);
	}

	easygen::Vec3 referenceGroundMin(const AppState& app)
	{
		return app.reference.hasGroundBounds ? app.reference.groundMinBounds : app.reference.minBounds;
	}

	easygen::Vec3 referenceGroundMax(const AppState& app)
	{
		return app.reference.hasGroundBounds ? app.reference.groundMaxBounds : app.reference.maxBounds;
	}

	void fitCamera(AppState& app)
	{
		easygen::Vec3 minBounds{ -1024.0, -1024.0, -256.0 };
		easygen::Vec3 maxBounds{ 1024.0, 1024.0, 256.0 };
		if (app.terrain.valid())
		{
			minBounds = { app.terrain.minX(), app.terrain.minY(), app.terrain.minHeight() };
			maxBounds = { app.terrain.maxX(), app.terrain.maxY(), app.terrain.maxHeight() };
		}
		if (app.hasReference)
		{
			includeBounds(minBounds, maxBounds, referenceGroundMin(app), referenceGroundMax(app));
		}
		app.camera.fit(minBounds, maxBounds);
	}

	void syncTerrainFields(AppState& app)
	{
		app.terrainCellsX = app.terrain.cellsX();
		app.terrainCellsY = app.terrain.cellsY();
		app.terrainWidthX = static_cast<float>(app.terrain.maxX() - app.terrain.minX());
		app.terrainWidthY = static_cast<float>(app.terrain.maxY() - app.terrain.minY());
		app.terrainOriginX = static_cast<float>(app.terrain.minX());
		app.terrainOriginY = static_cast<float>(app.terrain.minY());
	}

	void syncLayerBuffers(AppState& app)
	{
		for (auto& buffer : app.layerTextureBuffers)
		{
			buffer.fill(0);
		}
		for (std::size_t i = 0; i < app.material.layers.size() && i < app.layerTextureBuffers.size(); ++i)
		{
			std::snprintf(app.layerTextureBuffers[i].data(), app.layerTextureBuffers[i].size(), "%s", app.material.layers[i].texture.c_str());
		}
	}

	void clearLayerTextures(AppState& app)
	{
		for (const GLuint texture : app.layerTextures)
		{
			if (texture != 0)
			{
				glDeleteTextures(1, &texture);
			}
		}
		app.layerTextures.clear();
	}

	void reloadTextures(AppState& app)
	{
		clearLayerTextures(app);
		app.textureLibrary.clear();
		if (app.textureRoot[0] != '\0')
		{
			app.textureLibrary.addSearchRoot(app.textureRoot);
		}
		app.layerTextures.assign(app.material.layers.size(), 0);
		std::size_t loaded = 0;
		for (std::size_t i = 0; i < app.material.layers.size(); ++i)
		{
			easygen::TerrainLayer& layer = app.material.layers[i];
			if (layer.texture.empty())
			{
				continue;
			}
			const auto image = app.textureLibrary.load(layer.texture);
			if (!image)
			{
				continue;
			}
			layer.width = image->width;
			layer.height = image->height;
			if (!image->source.empty())
			{
				layer.texture = image->source;
			}
			GLuint texture = 0;
			glGenTextures(1, &texture);
			glBindTexture(GL_TEXTURE_2D, texture);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
			gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, image->width, image->height, GL_RGBA, GL_UNSIGNED_BYTE, image->rgba.data());
			app.layerTextures[i] = texture;
			++loaded;
		}
		syncLayerBuffers(app);
		app.status = "Loaded " + std::to_string(loaded) + " of " + std::to_string(app.material.layers.size()) + " layer textures";
	}

	void setDefaultExportFields(AppState& app)
	{
		std::string stem = "terrain";
		std::filesystem::path root;
		if (app.hasReference)
		{
			const std::filesystem::path referencePath(app.referencePath);
			if (!referencePath.stem().empty())
			{
				stem = referencePath.stem().string();
			}
			const std::filesystem::path parent = referencePath.parent_path();
			root = parent.filename().string() == "maps" ? parent.parent_path() : parent;
		}
		std::snprintf(app.terrainTopShader, sizeof(app.terrainTopShader), "%s", "common/terrain");
		std::snprintf(app.terrainShaderFolder, sizeof(app.terrainShaderFolder), "%s", stem.c_str());
		std::snprintf(app.terrainShaderName, sizeof(app.terrainShaderName), "%s", "terrain");
		std::snprintf(app.terrainShaderFile, sizeof(app.terrainShaderFile), "%s.shader", stem.c_str());
		std::snprintf(app.terrainAlphamap, sizeof(app.terrainAlphamap), "maps/%s_alpha.pcx", stem.c_str());
		std::snprintf(app.materialOutputRoot, sizeof(app.materialOutputRoot), "%s", root.string().c_str());
		std::snprintf(app.textureRoot, sizeof(app.textureRoot), "%s", root.string().c_str());
	}

	void fitTerrainToReference(AppState& app)
	{
		if (!app.hasReference)
		{
			return;
		}
		app.terrainCellsX = std::clamp(app.terrainCellsX, 2, 512);
		app.terrainCellsY = std::clamp(app.terrainCellsY, 2, 512);
		app.terrainOriginZ = static_cast<float>(app.reference.floorHeight - 4.0);
		app.terrain.fitToBounds(
			referenceGroundMin(app),
			referenceGroundMax(app),
			app.terrainOriginZ,
			app.terrainCellsX,
			app.terrainCellsY);
		syncTerrainFields(app);
	}

	bool loadReference(AppState& app, const std::string& path, std::string& error)
	{
		std::string text;
		if (!readTextFile(path, text, error))
		{
			return false;
		}

		easygen::Map map;
		try
		{
			map = easygen::parseMap(text, path);
		}
		catch (const std::exception& exception)
		{
			error = exception.what();
			return false;
		}

		easygen::ReferenceMesh mesh = easygen::buildReferenceMesh(map);
		if (mesh.triangles.empty())
		{
			error = "map contains no renderable brush or patch geometry";
			return false;
		}

		app.reference = std::move(mesh);
		app.referenceReport = easygen::buildReport(map, path, text.size(), countLines(text));
		app.hasReference = true;
		app.referencePath = path;
		app.referenceName = std::filesystem::path(path).filename().string();
		setDefaultExportFields(app);
		syncLayerBuffers(app);
		reloadTextures(app);

		if (!app.terrain.valid() || !app.terrain.dirty())
		{
			fitTerrainToReference(app);
		}
		fitCamera(app);
		SDL_SetWindowTitle(app.window, ("EasyGen - " + app.referenceName).c_str());

		std::cout << "Loaded " << path << ": " << app.reference.triangles.size() << " triangles, "
		          << app.referenceReport.entities << " entities, " << app.referenceReport.warnings.size() << " warnings\n";
		return true;
	}

	std::string openMapDialog()
	{
		char file[MAX_PATH]{};
		OPENFILENAMEA ofn{};
		ofn.lStructSize = sizeof(ofn);
		ofn.lpstrFilter = "Radiant map (*.map)\0*.map\0All files (*.*)\0*.*\0";
		ofn.nFilterIndex = 1;
		ofn.lpstrFile = file;
		ofn.nMaxFile = MAX_PATH;
		ofn.lpstrTitle = "Open reference map";
		ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
		if (GetOpenFileNameA(&ofn) == TRUE)
		{
			return file;
		}
		return {};
	}

	std::string saveMapDialog(const std::string& suggested)
	{
		char file[MAX_PATH]{};
		std::strncpy(file, suggested.c_str(), MAX_PATH - 1);
		OPENFILENAMEA ofn{};
		ofn.lStructSize = sizeof(ofn);
		ofn.lpstrFilter = "Radiant map (*.map)\0*.map\0All files (*.*)\0*.*\0";
		ofn.nFilterIndex = 1;
		ofn.lpstrFile = file;
		ofn.nMaxFile = MAX_PATH;
		ofn.lpstrTitle = "Export terrain map";
		ofn.lpstrDefExt = "map";
		ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
		if (GetSaveFileNameA(&ofn) == TRUE)
		{
			return file;
		}
		return {};
	}

	void openReference(AppState& app)
	{
		const std::string path = openMapDialog();
		if (path.empty())
		{
			return;
		}
		std::string error;
		if (!loadReference(app, path, error))
		{
			showError(app, error);
			app.status = "Failed to load reference: " + error;
			return;
		}
		app.status = "Loaded reference: " + app.referenceName;
	}

	void exportTerrain(AppState& app)
	{
		if (!app.terrain.valid())
		{
			showError(app, "Terrain is not initialized.");
			return;
		}
		if (app.material.layers.empty())
		{
			showError(app, "Terrain material has no layers.");
			return;
		}

		std::string suggested = "terrain.map";
		if (app.hasReference)
		{
			const std::filesystem::path referencePath(app.referencePath);
			suggested = (referencePath.parent_path() / (referencePath.stem().string() + "_terrain.map")).string();
		}
		const std::string path = saveMapDialog(suggested);
		if (path.empty())
		{
			return;
		}

		easygen::TerrainExportOptions options;
		options.topShader = app.terrainTopShader;
		options.shaderBase = std::string(app.terrainShaderFolder) + "/" + app.terrainShaderName;
		if (options.shaderBase == "/")
		{
			options.shaderBase = "terrain/terrain";
		}
		options.alphamap = app.terrainAlphamap;
		if (options.alphamap.empty())
		{
			options.alphamap = "maps/terrain_alpha.pcx";
		}
		options.layers = static_cast<int>(app.material.layers.size());
		std::string error;
		if (app.writeMaterialFiles)
		{
			if (app.materialOutputRoot[0] == '\0')
			{
				showError(app, "Set a material output root before exporting alphamap and shader files.");
				return;
			}
			if (!easygen::exportTerrainMaterial(app.terrain, app.material, options, app.materialOutputRoot, app.terrainShaderFile, error))
			{
				showError(app, error);
				app.status = "Failed to export terrain material: " + error;
				return;
			}
		}
		if (!easygen::exportTerrainMap(app.terrain, path, options, error))
		{
			showError(app, error);
			app.status = "Failed to export terrain: " + error;
			return;
		}
		app.status = app.writeMaterialFiles
			? "Exported terrain map, alphamap and shader: " + path
			: "Exported terrain-only map: " + path;
		std::cout << "Exported " << path << " (" << app.terrain.cellsX() * app.terrain.cellsY() * 2 << " terrain brushes)\n";
	}

	void applyTerrainSize(AppState& app)
	{
		app.terrainCellsX = std::clamp(app.terrainCellsX, 2, 512);
		app.terrainCellsY = std::clamp(app.terrainCellsY, 2, 512);
		const double widthX = std::max(64.0, static_cast<double>(app.terrainWidthX));
		const double widthY = std::max(64.0, static_cast<double>(app.terrainWidthY));
		app.terrain.reset(
			app.terrainCellsX,
			app.terrainCellsY,
			app.terrainOriginX,
			app.terrainOriginY,
			app.terrainOriginX + widthX,
			app.terrainOriginY + widthY,
			app.terrainOriginZ);
		syncTerrainFields(app);
		fitCamera(app);
		app.status = "Applied terrain size";
	}

	void fitTerrain(AppState& app)
	{
		if (app.hasReference)
		{
			fitTerrainToReference(app);
			fitCamera(app);
			app.status = "Terrain fitted to reference ground bounds";
		}
		else
		{
			applyTerrainSize(app);
			app.status = "Terrain reset";
		}
	}

	void drawTerrain(const AppState& app)
	{
		if (!app.terrain.valid())
		{
			return;
		}

		const easygen::Vec3 light = easygen::normalize(easygen::Vec3{ -0.35, -0.55, 0.75 });
		const double        tile = std::max(1.0, static_cast<double>(app.textureScale));
		bool                anyTexture = false;
		for (const GLuint texture : app.layerTextures)
		{
			if (texture != 0)
			{
				anyTexture = true;
			}
		}
		const bool textured = app.texturedPreview && anyTexture;

		auto textureFor = [&](int layer) -> GLuint {
			if (layer < 0 || layer >= static_cast<int>(app.layerTextures.size()))
			{
				return 0;
			}
			return app.layerTextures[static_cast<std::size_t>(layer)];
		};

		auto layerColor = [&](int layer, float shade, float& red, float& green, float& blue) {
			if (layer >= 0 && layer < static_cast<int>(app.material.layers.size()))
			{
				const auto& color = app.material.layers[static_cast<std::size_t>(layer)].color;
				red = color[0] * shade;
				green = color[1] * shade;
				blue = color[2] * shade;
			}
			else
			{
				red = 0.5f * shade;
				green = 0.5f * shade;
				blue = 0.5f * shade;
			}
		};

		auto drawColoredTriangle = [&](const easygen::Vec3& a, const easygen::Vec3& b, const easygen::Vec3& c, int la, int lb, int lc, float shade) {
			float red, green, blue;
			glDisable(GL_TEXTURE_2D);
			glBegin(GL_TRIANGLES);
			layerColor(la, shade, red, green, blue);
			glColor3f(red, green, blue);
			glVertex3d(a.x, a.y, a.z);
			layerColor(lb, shade, red, green, blue);
			glColor3f(red, green, blue);
			glVertex3d(b.x, b.y, b.z);
			layerColor(lc, shade, red, green, blue);
			glColor3f(red, green, blue);
			glVertex3d(c.x, c.y, c.z);
			glEnd();
		};

		auto drawTexturedTriangle = [&](const easygen::Vec3& a, const easygen::Vec3& b, const easygen::Vec3& c, int la, int lb, int lc, float shade) {
			auto drawPass = [&](GLuint texture, float alphaA, float alphaB, float alphaC, bool blend) {
				glEnable(GL_TEXTURE_2D);
				glBindTexture(GL_TEXTURE_2D, texture);
				if (blend)
				{
					glEnable(GL_BLEND);
					glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
				}
				else
				{
					glDisable(GL_BLEND);
				}
				glBegin(GL_TRIANGLES);
				glColor4f(shade, shade, shade, alphaA);
				glTexCoord2d((a.x - app.terrain.minX()) / tile, (a.y - app.terrain.minY()) / tile);
				glVertex3d(a.x, a.y, a.z);
				glColor4f(shade, shade, shade, alphaB);
				glTexCoord2d((b.x - app.terrain.minX()) / tile, (b.y - app.terrain.minY()) / tile);
				glVertex3d(b.x, b.y, b.z);
				glColor4f(shade, shade, shade, alphaC);
				glTexCoord2d((c.x - app.terrain.minX()) / tile, (c.y - app.terrain.minY()) / tile);
				glVertex3d(c.x, c.y, c.z);
				glEnd();
			};

			const GLuint ta = textureFor(la);
			const GLuint tb = textureFor(lb);
			const GLuint tc = textureFor(lc);
			if (la == lb && lb == lc && ta != 0)
			{
				drawPass(ta, 1.0f, 1.0f, 1.0f, false);
				return;
			}

			const int minLayer = std::min({ la, lb, lc });
			const int maxLayer = std::max({ la, lb, lc });
			const GLuint minTexture = textureFor(minLayer);
			const GLuint maxTexture = textureFor(maxLayer);
			if (minLayer != maxLayer && minTexture != 0 && maxTexture != 0)
			{
				drawPass(minTexture, 1.0f, 1.0f, 1.0f, false);
				drawPass(
					maxTexture,
					la == maxLayer ? 1.0f : 0.0f,
					lb == maxLayer ? 1.0f : 0.0f,
					lc == maxLayer ? 1.0f : 0.0f,
					true);
				glDisable(GL_BLEND);
				return;
			}

			if (ta != 0 && tb != 0 && tc != 0)
			{
				drawPass(ta, 1.0f, 1.0f, 1.0f, false);
				return;
			}

			drawColoredTriangle(a, b, c, la, lb, lc, shade);
		};

		glPolygonMode(GL_FRONT_AND_BACK, app.terrainWireframe ? GL_LINE : GL_FILL);
		glShadeModel(GL_SMOOTH);
		glDisable(GL_BLEND);
		if (textured)
		{
			glEnable(GL_TEXTURE_2D);
			glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
		}
		else
		{
			glDisable(GL_TEXTURE_2D);
		}

		for (int y = 0; y < app.terrain.cellsY(); ++y)
		{
			const double y0 = app.terrain.minY() + y * app.terrain.cellHeight();
			const double y1 = y0 + app.terrain.cellHeight();
			for (int x = 0; x < app.terrain.cellsX(); ++x)
			{
				const double x0 = app.terrain.minX() + x * app.terrain.cellWidth();
				const double x1 = x0 + app.terrain.cellWidth();
				const easygen::Vec3 v00{ x0, y0, app.terrain.heightAt(x, y) };
				const easygen::Vec3 v10{ x1, y0, app.terrain.heightAt(x + 1, y) };
				const easygen::Vec3 v01{ x0, y1, app.terrain.heightAt(x, y + 1) };
				const easygen::Vec3 v11{ x1, y1, app.terrain.heightAt(x + 1, y + 1) };
				const int l00 = app.terrain.layerAt(x, y);
				const int l10 = app.terrain.layerAt(x + 1, y);
				const int l01 = app.terrain.layerAt(x, y + 1);
				const int l11 = app.terrain.layerAt(x + 1, y + 1);

				const easygen::Vec3 triangles[2][3] = {
					{ v00, v10, v11 },
					{ v00, v11, v01 }
				};
				const int layers[2][3] = {
					{ l00, l10, l11 },
					{ l00, l11, l01 }
				};
				for (int index = 0; index < 2; ++index)
				{
					const auto& triangle = triangles[index];
					easygen::Vec3 normal = easygen::normalize(easygen::cross(triangle[1] - triangle[0], triangle[2] - triangle[0]));
					if (normal.z < 0.0)
					{
						normal = -normal;
					}
					const float shade = 0.45f + 0.55f * static_cast<float>(std::max(0.0, easygen::dot(normal, light)));
					if (textured)
					{
						drawTexturedTriangle(triangle[0], triangle[1], triangle[2], layers[index][0], layers[index][1], layers[index][2], shade);
					}
					else
					{
						drawColoredTriangle(triangle[0], triangle[1], triangle[2], layers[index][0], layers[index][1], layers[index][2], shade);
					}
				}
			}
		}
		glDisable(GL_BLEND);
		glDisable(GL_TEXTURE_2D);
		glShadeModel(GL_FLAT);
		glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	}

	void drawReference(const AppState& app)
	{
		if (!app.hasReference || !app.showReference)
		{
			return;
		}

		const easygen::Vec3 light = easygen::normalize(easygen::Vec3{ -0.35, -0.55, 0.75 });
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glPolygonMode(GL_FRONT_AND_BACK, app.referenceWireframe ? GL_LINE : GL_FILL);
		glBegin(GL_TRIANGLES);
		for (const easygen::ReferenceTriangle& triangle : app.reference.triangles)
		{
			if (app.hideUtility && triangle.utility)
			{
				continue;
			}
			const float shade = 0.42f + 0.58f * static_cast<float>(std::max(0.0, easygen::dot(triangle.normal, light)));
			glColor4f(triangle.color[0] * shade, triangle.color[1] * shade, triangle.color[2] * shade, app.referenceOpacity);
			glVertex3d(triangle.a.x, triangle.a.y, triangle.a.z);
			glVertex3d(triangle.b.x, triangle.b.y, triangle.b.z);
			glVertex3d(triangle.c.x, triangle.c.y, triangle.c.z);
		}
		glEnd();
		glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
		glDisable(GL_BLEND);
	}

	void renderScene(AppState& app, int width, int height)
	{
		if (width <= 0 || height <= 0)
		{
			return;
		}

		glViewport(0, 0, width, height);
		glClearColor(0.07f, 0.08f, 0.10f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
		glEnable(GL_DEPTH_TEST);
		glDisable(GL_CULL_FACE);
		glDisable(GL_LIGHTING);
		glDisable(GL_TEXTURE_2D);
		glShadeModel(GL_FLAT);

		glMatrixMode(GL_PROJECTION);
		glLoadIdentity();
		gluPerspective(app.camera.fovY, static_cast<double>(width) / height, app.camera.nearPlane, app.camera.farPlane);
		glMatrixMode(GL_MODELVIEW);
		glLoadIdentity();
		const easygen::Vec3 eye = app.camera.position;
		const easygen::Vec3 target = eye + app.camera.forward();
		gluLookAt(eye.x, eye.y, eye.z, target.x, target.y, target.z, 0.0, 0.0, 1.0);
		glGetDoublev(GL_MODELVIEW_MATRIX, app.modelview);
		glGetDoublev(GL_PROJECTION_MATRIX, app.projection);
		glGetIntegerv(GL_VIEWPORT, app.viewport);
		app.matricesValid = true;

		drawTerrain(app);
		drawReference(app);
	}

	bool computeRay(const AppState& app, const ImGuiIO& io, easygen::Ray& ray)
	{
		if (!app.matricesValid)
		{
			return false;
		}
		const double mouseX = io.MousePos.x * io.DisplayFramebufferScale.x;
		const double mouseY = (io.DisplaySize.y - io.MousePos.y) * io.DisplayFramebufferScale.y;
		double nearX = 0.0, nearY = 0.0, nearZ = 0.0;
		double farX = 0.0, farY = 0.0, farZ = 0.0;
		if (gluUnProject(mouseX, mouseY, 0.0, app.modelview, app.projection, app.viewport, &nearX, &nearY, &nearZ) != GLU_TRUE ||
		    gluUnProject(mouseX, mouseY, 1.0, app.modelview, app.projection, app.viewport, &farX, &farY, &farZ) != GLU_TRUE)
		{
			return false;
		}
		ray.origin = { nearX, nearY, nearZ };
		ray.direction = easygen::normalize(easygen::Vec3{ farX - nearX, farY - nearY, farZ - nearZ });
		return true;
	}

	void handleViewportInput(AppState& app, const ImGuiIO& io)
	{
		const double dt = easygen::clamp(static_cast<double>(io.DeltaTime), 0.0, 0.1);
		if (!io.WantTextInput)
		{
			double forwardInput = 0.0;
			double rightInput = 0.0;
			double upInput = 0.0;
			if (ImGui::IsKeyDown(ImGuiKey_W) || ImGui::IsKeyDown(ImGuiKey_UpArrow))
			{
				forwardInput += 1.0;
			}
			if (ImGui::IsKeyDown(ImGuiKey_S) || ImGui::IsKeyDown(ImGuiKey_DownArrow))
			{
				forwardInput -= 1.0;
			}
			if (ImGui::IsKeyDown(ImGuiKey_D) || ImGui::IsKeyDown(ImGuiKey_RightArrow))
			{
				rightInput += 1.0;
			}
			if (ImGui::IsKeyDown(ImGuiKey_A) || ImGui::IsKeyDown(ImGuiKey_LeftArrow))
			{
				rightInput -= 1.0;
			}
			if (ImGui::IsKeyDown(ImGuiKey_E) || ImGui::IsKeyDown(ImGuiKey_PageUp) || ImGui::IsKeyDown(ImGuiKey_Space))
			{
				upInput += 1.0;
			}
			if (ImGui::IsKeyDown(ImGuiKey_Q) || ImGui::IsKeyDown(ImGuiKey_PageDown))
			{
				upInput -= 1.0;
			}

			double speed = app.flySpeed;
			if (io.KeyShift)
			{
				speed *= 4.0;
			}
			if (io.KeyCtrl)
			{
				speed *= 0.25;
			}
			const double distance = speed * dt;
			if (forwardInput != 0.0)
			{
				app.camera.moveForward(forwardInput * distance);
			}
			if (rightInput != 0.0)
			{
				app.camera.moveRight(rightInput * distance);
			}
			if (upInput != 0.0)
			{
				app.camera.moveUp(upInput * distance);
			}
		}

		if (io.WantCaptureMouse)
		{
			return;
		}
		if (io.MouseDown[1])
		{
			app.camera.look(io.MouseDelta.x, io.MouseDelta.y);
		}
		if (io.MouseDown[2])
		{
			app.camera.pan(io.MouseDelta.x, io.MouseDelta.y, app.flySpeed * 0.0015);
		}
		if (io.MouseWheel != 0.0f)
		{
			double speed = app.flySpeed;
			if (io.KeyShift)
			{
				speed *= 4.0;
			}
			if (io.KeyCtrl)
			{
				speed *= 0.25;
			}
			app.camera.moveForward(io.MouseWheel * speed * 0.15);
		}
		if (io.MouseDown[0] && !io.MouseDown[1] && !io.MouseDown[2] && app.terrain.valid())
		{
			easygen::Ray ray;
			easygen::Vec3 hit;
			if (computeRay(app, io, ray) && app.terrain.raycast(ray, hit))
			{
				if (app.sculptTool == 4)
				{
					app.terrain.paintLayer(hit, app.brushRadius, app.activeLayer);
				}
				else
				{
					app.terrain.sculpt(
						hit,
						app.brushRadius,
						app.brushStrength,
						static_cast<easygen::SculptTool>(app.sculptTool),
						io.DeltaTime);
				}
			}
		}
	}

	void drawUI(AppState& app)
	{
		ImGuiIO& io = ImGui::GetIO();
		if (ImGui::BeginMainMenuBar())
		{
			if (ImGui::BeginMenu("File"))
			{
				if (ImGui::MenuItem("Open Reference Map..."))
				{
					openReference(app);
				}
				if (ImGui::MenuItem("Export Terrain Map...", nullptr, false, app.terrain.valid()))
				{
					exportTerrain(app);
				}
				ImGui::Separator();
				if (ImGui::MenuItem("Quit"))
				{
					app.quit = true;
				}
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("View"))
			{
				if (ImGui::MenuItem("Reset Camera"))
				{
					fitCamera(app);
				}
				ImGui::Separator();
				ImGui::MenuItem("Show Reference", nullptr, &app.showReference);
				ImGui::MenuItem("Reference Wireframe", nullptr, &app.referenceWireframe);
				ImGui::MenuItem("Hide Utility Shaders", nullptr, &app.hideUtility);
				ImGui::MenuItem("Terrain Wireframe", nullptr, &app.terrainWireframe);
				ImGui::EndMenu();
			}
			ImGui::EndMainMenuBar();
		}

		const float menuHeight = ImGui::GetFrameHeight();
		ImGui::SetNextWindowPos(ImVec2(0.0f, menuHeight));
		ImGui::SetNextWindowSize(ImVec2(460.0f, std::max(100.0f, io.DisplaySize.y - menuHeight)));
		ImGui::SetNextWindowBgAlpha(0.93f);
		ImGui::Begin(
			"Scene",
			nullptr,
			ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
			ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysVerticalScrollbar);

		ImGui::SeparatorText("Reference");
		if (app.hasReference)
		{
			ImGui::TextWrapped("%s", app.referenceName.c_str());
			ImGui::Text(
				"Entities: %zu  Brushes: %zu  Patches: %zu",
				app.referenceReport.entities,
				app.referenceReport.classicBrushes + app.referenceReport.brushDefBrushes +
					app.referenceReport.brushDef2Brushes + app.referenceReport.brushDef3Brushes,
				app.referenceReport.patchDef2 + app.referenceReport.patchDef3);
			ImGui::Text("Triangles: %zu  Models: %zu", app.reference.triangles.size(), app.referenceReport.modelEntities);
			ImGui::Text("Floor height: %.1f", app.reference.floorHeight);
			ImGui::Checkbox("Visible", &app.showReference);
			ImGui::SameLine();
			ImGui::Checkbox("Wireframe", &app.referenceWireframe);
			ImGui::Checkbox("Hide utility shaders", &app.hideUtility);
			ImGui::SliderFloat("Opacity", &app.referenceOpacity, 0.1f, 1.0f, "%.2f");
			if (app.referenceReport.modelEntities > 0)
			{
				ImGui::TextWrapped("Models are counted but not rendered yet.");
			}
		}
		else
		{
			ImGui::TextUnformatted("No reference map loaded.");
			if (ImGui::Button("Open Reference Map..."))
			{
				openReference(app);
			}
		}

		ImGui::SeparatorText("Terrain");
		ImGui::Text("Grid: %d x %d  Height: %.1f .. %.1f", app.terrain.cellsX(), app.terrain.cellsY(), app.terrain.minHeight(), app.terrain.maxHeight());
		ImGui::Text("Cell size: %.1f x %.1f", app.terrain.cellWidth(), app.terrain.cellHeight());
		ImGui::SeparatorText("Terrain size");
		ImGui::InputFloat("Width X", &app.terrainWidthX, 64.0f, 256.0f, "%.0f");
		ImGui::InputFloat("Width Y", &app.terrainWidthY, 64.0f, 256.0f, "%.0f");
		ImGui::InputFloat("Origin X", &app.terrainOriginX, 64.0f, 256.0f, "%.0f");
		ImGui::InputFloat("Origin Y", &app.terrainOriginY, 64.0f, 256.0f, "%.0f");
		ImGui::InputFloat("Origin Z", &app.terrainOriginZ, 16.0f, 64.0f, "%.1f");
		ImGui::InputInt("Cells X", &app.terrainCellsX, 1, 8);
		ImGui::InputInt("Cells Y", &app.terrainCellsY, 1, 8);
		if (ImGui::Button("Apply Size"))
		{
			applyTerrainSize(app);
		}
		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Resets heights to Origin Z");
		}
		ImGui::SameLine();
		ImGui::BeginDisabled(!app.hasReference);
		if (ImGui::Button("Fit to Reference"))
		{
			fitTerrain(app);
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button("Reset"))
		{
			applyTerrainSize(app);
		}

		ImGui::SeparatorText("Sculpt / Paint");
		ImGui::Combo("Tool", &app.sculptTool, "Raise\0Lower\0Smooth\0Flatten\0Paint Layer\0");
		ImGui::SliderFloat("Radius", &app.brushRadius, 16.0f, 1024.0f, "%.0f");
		if (app.sculptTool != 4)
		{
			ImGui::SliderFloat("Strength", &app.brushStrength, 0.1f, 8.0f, "%.1f");
		}
		ImGui::Checkbox("Terrain wireframe", &app.terrainWireframe);

		ImGui::SeparatorText("Layers");
		for (int i = 0; i < static_cast<int>(app.material.layers.size()); ++i)
		{
			easygen::TerrainLayer& layer = app.material.layers[static_cast<std::size_t>(i)];
			ImGui::PushID(i);
			if (ImGui::Selectable(layer.name.c_str(), app.activeLayer == i))
			{
				app.activeLayer = i;
			}
			ImGui::SameLine();
			ImGui::ColorEdit3("##color", layer.color.data(), ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);
			if (ImGui::InputText("Texture", app.layerTextureBuffers[static_cast<std::size_t>(i)].data(), app.layerTextureBuffers[static_cast<std::size_t>(i)].size()))
			{
				layer.texture = app.layerTextureBuffers[static_cast<std::size_t>(i)].data();
			}
			ImGui::PopID();
		}
		if (ImGui::Button("Add Layer") && app.material.layers.size() < app.layerTextureBuffers.size())
		{
			easygen::TerrainLayer layer;
			layer.name = "Layer " + std::to_string(app.material.layers.size());
			layer.texture = "textures/terrain/terrain_" + std::to_string(app.material.layers.size());
			layer.color = { 0.5f, 0.5f, 0.5f };
			app.material.layers.push_back(layer);
			app.activeLayer = static_cast<int>(app.material.layers.size()) - 1;
			syncLayerBuffers(app);
			reloadTextures(app);
		}
		ImGui::SameLine();
		ImGui::BeginDisabled(app.material.layers.size() <= 1);
		if (ImGui::Button("Remove Layer"))
		{
			app.material.layers.erase(app.material.layers.begin() + app.activeLayer);
			app.activeLayer = std::max(0, std::min(app.activeLayer, static_cast<int>(app.material.layers.size()) - 1));
			syncLayerBuffers(app);
			reloadTextures(app);
		}
		ImGui::EndDisabled();
		ImGui::InputText("Texture root", app.textureRoot, sizeof(app.textureRoot));
		if (ImGui::Button("Reload Textures"))
		{
			reloadTextures(app);
		}
		ImGui::SameLine();
		ImGui::Checkbox("Textured preview", &app.texturedPreview);
		ImGui::SliderFloat("Texture scale", &app.textureScale, 32.0f, 1024.0f, "%.0f");
		int loadedTextures = 0;
		for (const GLuint texture : app.layerTextures)
		{
			if (texture != 0)
			{
				++loadedTextures;
			}
		}
		ImGui::Text("Loaded textures: %d / %zu", loadedTextures, app.material.layers.size());

		ImGui::SeparatorText("Terrain material export");
		ImGui::InputText("Top shader", app.terrainTopShader, sizeof(app.terrainTopShader));
		ImGui::InputText("Material root", app.materialOutputRoot, sizeof(app.materialOutputRoot));
		ImGui::InputText("Shader folder", app.terrainShaderFolder, sizeof(app.terrainShaderFolder));
		ImGui::InputText("Shader name", app.terrainShaderName, sizeof(app.terrainShaderName));
		ImGui::InputText("Shader file", app.terrainShaderFile, sizeof(app.terrainShaderFile));
		ImGui::InputText("Alphamap", app.terrainAlphamap, sizeof(app.terrainAlphamap));
		ImGui::Checkbox("Write alphamap + shader", &app.writeMaterialFiles);
		if (ImGui::Button("Export Terrain Map..."))
		{
			exportTerrain(app);
		}

		ImGui::SeparatorText("Import report");
		if (app.hasReference)
		{
			if (app.referenceReport.warnings.empty())
			{
				ImGui::TextUnformatted("No import warnings.");
			}
			else
			{
				ImGui::TextColored(ImVec4(1.0f, 0.72f, 0.32f, 1.0f), "Warnings: %zu", app.referenceReport.warnings.size());
			}
			ImGui::Text("Skipped brushes: %zu  patches: %zu", app.reference.skippedBrushes, app.reference.skippedPatches);
		}
		else
		{
			ImGui::TextUnformatted("Open a map to see its import report.");
		}

		ImGui::SeparatorText("Controls");
		ImGui::SliderFloat("Fly speed", &app.flySpeed, 100.0f, 4000.0f, "%.0f");
		ImGui::TextWrapped("WASD / arrows: fly\nQ/E or PageUp/PageDown: down/up\nRight-drag: look\nMiddle-drag: pan\nWheel: forward/back\nShift: faster, Ctrl: slower\nLeft-drag: sculpt / paint layer");
		ImGui::Separator();
		ImGui::TextWrapped("%s", app.status.c_str());
		ImGui::End();
	}

	void printUsage()
	{
		std::cout << "Usage: easygen [--map <reference.map>] [--texture-root <dir>] [--layer-textures <a,b,c,d>]\n";
	}
}

int main(int argc, char** argv)
{
	SDL_SetMainReady();
	if (SDL_Init(SDL_INIT_VIDEO) != 0)
	{
		std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
		return 1;
	}

	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
	SDL_Window* window = SDL_CreateWindow(
		"EasyGen",
		SDL_WINDOWPOS_CENTERED,
		SDL_WINDOWPOS_CENTERED,
		1440,
		900,
		SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
	if (!window)
	{
		std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << '\n';
		SDL_Quit();
		return 1;
	}

	SDL_GLContext glContext = SDL_GL_CreateContext(window);
	if (!glContext)
	{
		std::cerr << "SDL_GL_CreateContext failed: " << SDL_GetError() << '\n';
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 1;
	}
	SDL_GL_SetSwapInterval(1);

	AppState app;
	app.window = window;
	app.glContext = glContext;
	setDefaultExportFields(app);
	syncLayerBuffers(app);
	app.terrain.reset(96, 96, -1024.0, -1024.0, 1024.0, 1024.0, 0.0);
	syncTerrainFields(app);
	app.terrainOriginZ = 0.0f;
	reloadTextures(app);
	app.status = "Ready. Open a reference map to begin.";
	fitCamera(app);

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = nullptr;
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
	ImGui::StyleColorsDark();
	ImGui_ImplSDL2_InitForOpenGL(window, glContext);
	ImGui_ImplOpenGL2_Init();

	std::string mapArgument;
	std::string textureRootArgument;
	std::string layerTexturesArgument;
	for (int i = 1; i < argc; ++i)
	{
		const std::string argument = argv[i];
		if (argument == "--help" || argument == "-h")
		{
			printUsage();
			ImGui_ImplOpenGL2_Shutdown();
			ImGui_ImplSDL2_Shutdown();
			ImGui::DestroyContext();
			SDL_GL_DeleteContext(glContext);
			SDL_DestroyWindow(window);
			SDL_Quit();
			return 0;
		}
		if (argument == "--map" && i + 1 < argc)
		{
			mapArgument = argv[++i];
		}
		else if (argument == "--texture-root" && i + 1 < argc)
		{
			textureRootArgument = argv[++i];
		}
		else if (argument == "--layer-textures" && i + 1 < argc)
		{
			layerTexturesArgument = argv[++i];
		}
		else if (mapArgument.empty())
		{
			mapArgument = argument;
		}
	}

	if (!mapArgument.empty())
	{
		std::string error;
		if (!loadReference(app, mapArgument, error))
		{
			std::cerr << "Failed to load reference: " << error << '\n';
			app.status = "Failed to load reference: " + error;
		}
		else
		{
			app.status = "Loaded reference: " + app.referenceName;
		}
	}

	if (!textureRootArgument.empty())
	{
		std::snprintf(app.textureRoot, sizeof(app.textureRoot), "%s", textureRootArgument.c_str());
	}
	if (!layerTexturesArgument.empty())
	{
		std::istringstream list(layerTexturesArgument);
		std::string        texture;
		std::size_t        index = 0;
		while (std::getline(list, texture, ',') && index < app.material.layers.size())
		{
			app.material.layers[index].texture = texture;
			++index;
		}
		syncLayerBuffers(app);
	}
	if (!textureRootArgument.empty() || !layerTexturesArgument.empty())
	{
		reloadTextures(app);
	}

	while (!app.quit)
	{
		SDL_Event event;
		while (SDL_PollEvent(&event))
		{
			ImGui_ImplSDL2_ProcessEvent(&event);
			if (event.type == SDL_QUIT ||
			    (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_CLOSE))
			{
				app.quit = true;
			}
		}

		ImGui_ImplOpenGL2_NewFrame();
		ImGui_ImplSDL2_NewFrame();
		ImGui::NewFrame();

		drawUI(app);
		handleViewportInput(app, io);

		int width = 0;
		int height = 0;
		SDL_GL_GetDrawableSize(window, &width, &height);
		renderScene(app, width, height);

		ImGui::Render();
		ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
		SDL_GL_SwapWindow(window);
	}

	ImGui_ImplOpenGL2_Shutdown();
	ImGui_ImplSDL2_Shutdown();
	ImGui::DestroyContext();
	SDL_GL_DeleteContext(glContext);
	SDL_DestroyWindow(window);
	SDL_Quit();
	return 0;
}
