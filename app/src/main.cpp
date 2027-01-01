#define SDL_MAIN_HANDLED
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN

#include <SDL.h>
#include <SDL_opengl.h>
#include <SDL_syswm.h>
#include <GL/glu.h>
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>

#include <imgui.h>
#include <imgui_impl_opengl2.h>
#include <imgui_impl_sdl2.h>

#include "easygen/core/map_parser.hpp"
#include "easygen/core/map_report.hpp"
#include "easygen/core/math.hpp"
#include "easygen/core/image_io.hpp"
#include "easygen/core/mdf.hpp"
#include "easygen/core/modifier.hpp"
#include "easygen/core/model.hpp"
#include "easygen/core/project.hpp"
#include "easygen/core/reference_mesh.hpp"
#include "easygen/core/terrain.hpp"
#include "easygen/core/terrain_import.hpp"
#include "easygen/core/texture_library.hpp"

#include "camera.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace
{
	constexpr const char* kEasyGenVersion = "2.0.5";

	struct ModelInstance
	{
		int          assetIndex = -1;
		easygen::Vec3 origin;
		double       yaw = 0.0;
		double       scale = 1.0;
	};

	struct UndoState
	{
		easygen::Terrain             terrain;
		easygen::TerrainMaterial     material;
		int                          activeLayer = 0;
		std::vector<ModelInstance>   modelInstances;
		int                          selectedModelInstance = -1;
	};

	struct HeightmapImportState
	{
		bool        active = false;
		std::string path;
		float       minHeight = 0.0f;
		float       maxHeight = 1024.0f;
		float       verticalScale = 1.0f;
		float       clipMin = 0.0f;
		float       clipMax = 1.0f;
		int         smoothingPasses = 0;
		int         targetCellsX = 0;
		int         targetCellsY = 0;
		bool        resize = false;
	};

	struct ModelAsset
	{
		std::string          path;
		std::string          sourcePath;
		std::string          name;
		easygen::Md3Model    model;
	};

	struct ReferenceModelInfo
	{
		std::string  path;
		easygen::Vec3 origin;
		double       yaw = 0.0;
		double       scale = 1.0;
	};

	struct TextureBrowserState
	{
		bool                     open = false;
		bool                     openRequested = false;
		bool                     scanRequested = false;
		char                     filter[128]{};
		std::vector<std::string> entries;
		std::unordered_map<std::string, GLuint> thumbnails;
		std::unordered_map<std::string, int> thumbnailLastUsed;
		std::unordered_set<std::string> missingThumbnails;
	};

	struct ModelBrowserState
	{
		bool                     open = false;
		bool                     openRequested = false;
		bool                     scanRequested = false;
		char                     filter[128]{};
		std::vector<std::string> entries;
		std::unordered_set<std::string> selected;
		std::unordered_map<std::string, GLuint> thumbnails;
		std::unordered_map<std::string, int> thumbnailLastUsed;
		std::unordered_set<std::string> missingThumbnails;
	};

	enum BrushToolIndex
	{
		BrushRaise = 0,
		BrushLower = 1,
		BrushSmooth = 2,
		BrushFlatten = 3,
		BrushPaint = 4,
		BrushSwapDiagonal = 5,
		BrushExcludeTriangle = 6,
		BrushNoise = 7,
		BrushTerrace = 8,
		BrushSetHeight = 9,
		BrushInflatePinch = 10,
		BrushErosion = 11,
		BrushRidgeCarve = 12
	};

	struct AppState
	{
		SDL_Window*                       window = nullptr;
		SDL_GLContext                     glContext = nullptr;
		ImFont*                           xpFont = nullptr;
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
		float                             brushFalloff = 2.0f;
		bool                              brushInvert = false;
		bool                              flattenUseCursorHeight = true;
		float                             flattenHeight = 0.0f;
		int                               brushSymmetry = 0;
		bool                              brushMaskHeight = false;
		float                             brushMaskMin = 0.0f;
		float                             brushMaskMax = 1024.0f;
		bool                              brushMaskSlope = false;
		float                             brushSlopeMin = 0.0f;
		float                             brushSlopeMax = 90.0f;
		float                             brushTerraceStep = 32.0f;
		float                             paintSoftness = 0.35f;
		float                             brushStabilizer = 0.0f;
		int                               brushPresetIndex = 0;
		easygen::Vec3                     lastBrushHit;
		bool                              hasLastBrushHit = false;
		easygen::Vec3                     brushSmoothHit;
		bool                              hasBrushSmoothHit = false;
		float                             flySpeed = 900.0f;
		easygen::TerrainMaterial          material = easygen::defaultTerrainMaterial();
		int                               activeLayer = 0;
		bool                              texturedPreview = true;
		easygen::TextureLibrary           textureLibrary;
		std::vector<GLuint>               layerTextures;
		std::array<std::array<char, 256>, 256> layerTextureBuffers{};
		char                              textureRoot[512]{};
		bool                              terrainWireframe = false;
		int                               terrainCellsX = 96;
		int                               terrainCellsY = 96;
		float                             terrainWidthX = 2048.0f;
		float                             terrainWidthY = 2048.0f;
		float                             terrainOriginX = -1024.0f;
		float                             terrainOriginY = -1024.0f;
		float                             terrainOriginZ = 0.0f;
		bool                              terrainFieldEditActive = false;
		unsigned int                      terrainFieldEditId = 0;
		bool                              terrainFieldEditDirty = false;
		easygen::Terrain                  terrainFieldEditBase;
		float                             terrainFieldEditBaseOriginZ = 0.0f;
		char                              terrainTopShader[128]{};
		char                              terrainShaderFolder[128]{};
		char                              terrainShaderName[128]{};
		char                              terrainShaderFile[256]{};
		char                              materialOutputRoot[512]{};
		char                              terrainAlphamap[256]{};
		bool                              writeMaterialFiles = true;
		std::string                       status;
		bool                              quit = false;
		std::string                       projectPath;
		bool                              terrainFromProject = false;
		bool                              projectHasSavedModels = false;
		bool                              dirty = false;
		bool                              strokeActive = false;
		double                            autosaveTimer = 0.0;
		float                             heightmapMin = 0.0f;
		float                             heightmapMax = 1024.0f;
		HeightmapImportState              heightmapImport;
		std::vector<UndoState>            undoStack;
		std::vector<UndoState>            redoStack;
		bool                              openHeightmapImportPopup = false;
		std::string                       windowTitle;
		bool                              terrainLockShape = true;
		bool                              terrainPreservePainting = true;
		int                               terrainAlignX = 0;
		int                               terrainAlignY = 0;
		float                             terrainMaxHeight = 0.0f;
		int                               posterizeLevels = 8;
		bool                              mirrorEnlarge = false;
		bool                              showExcludedTriangles = false;
		int                               terrainViewMode = 0;
		bool                              terrainUnlit = false;
		bool                              terrainQuadFrame = false;
		bool                              terrainTriFrame = false;
		bool                              viewCulling = false;
		bool                              terrainSmoothShading = true;
		bool                              showAxes = true;
		bool                              showSteepTriangles = false;
		float                             slopeThreshold = 45.0f;
		bool                              playerCamera = false;
		float                             playerHeight = 64.0f;
		int                               undoLimit = 32;
		float                             undoHoldTimer = 0.0f;
		float                             undoRepeatTimer = 0.0f;
		float                             redoHoldTimer = 0.0f;
		float                             redoRepeatTimer = 0.0f;
		bool                              undoRepeatIsRedo = false;
		bool                              openPreferences = false;
		TextureBrowserState               textureBrowser;
		ModelBrowserState                 modelBrowser;
		int                               activeTool = 0;
		bool                              openHelp = false;
		bool                              openAbout = false;
		bool                              cursorTerrainValid = false;
		easygen::Vec3                     cursorTerrainHit;
		bool                              showGrid = true;
		float                             gridStep = 128.0f;
		std::array<float, 3>              gridColor{ 0.22f, 0.27f, 0.32f };
		int                               theme = 0;
		float                             uiScale = 1.0f;
		easygen::TerrainModifier          modifier;
		std::vector<easygen::TerrainModifier> modifierStack;
		int                               selectedModifier = -1;
		bool                              modifierPreview = false;
		bool                              modifierPreviewDirty = false;
		easygen::Terrain                  previewTerrain;
		std::vector<ModelAsset>           modelAssets;
		std::vector<ModelInstance>        modelInstances;
		std::vector<ReferenceModelInfo>   referenceModels;
		int                               selectedModelInstance = -1;
		bool                              planterMode = false;
		std::vector<int>                  planterAssets;
		int                               planterScaleMode = 0;
		float                             planterScaleSingle = 1.0f;
		float                             planterScaleMin = 0.8f;
		float                             planterScaleMax = 1.3f;
		bool                              planterRandomYaw = true;
		float                             planterRadius = 256.0f;
		float                             planterDensity = 6.0f;
		float                             planterSpacing = 128.0f;
		float                             planterMaxSlope = 45.0f;
		double                            planterAccumulator = 0.0;
		bool                              planterStrokeActive = false;
		std::mt19937                      planterRng{ 1337u };
		std::unordered_map<std::string, GLuint> modelTextures;
		std::unordered_map<int, GLuint>   modelThumbnails;
		bool                              exportInsertExisting = false;
		bool                              exportSkybox = false;
		bool                              exportIncludeModels = true;
		bool                              exportThinMesh = false;
		bool                              exportAllTriangles = false;
		bool                              exportAddPlayerStart = false;
		bool                              exportEnableBreath = false;
		bool                              exportEnableDust = false;
		int                               exportShaderTemplate = 0;
		char                              exportSideShader[128]{};
		char                              exportGridsize[64]{};
		char                              exportSkyShader[128]{};
		bool                              openExportPopup = false;
		bool                              openShaderOnlyPopup = false;
		bool                              openShaderPreview = false;
		std::string                       shaderPreviewText;
		std::vector<char>                 shaderPreviewBuffer;
		bool                              useCustomShader = false;
		std::string                       customShaderText;
		std::vector<std::string>          recentProjects;
		double                            modelview[16]{};
		double                            projection[16]{};
		int                               viewport[4]{};
		bool                              matricesValid = false;
	};

	const char* const kSurfaceStepItems =
		"Default\0None\0No Steps\0Metal Steps\0Wood Steps\0Grass Steps\0"
		"Gravel Steps\0Carpet Steps\0Snow Steps\0Roof Steps\0";
	const char* const kSurfaceStepValues[] = {
		"", "none", "nosteps", "metalsteps", "woodsteps",
		"grasssteps", "gravelsteps", "carpetsteps", "snowsteps", "roofsteps"
	};

	int surfaceStepIndex(const std::string& value)
	{
		for (int i = 0; i < static_cast<int>(sizeof(kSurfaceStepValues) / sizeof(kSurfaceStepValues[0])); ++i)
		{
			if (value == kSurfaceStepValues[i])
			{
				return i;
			}
		}
		return 0;
	}

	int  addModelAsset(AppState& app, const std::string& path, std::string& error);
	void loadReferenceModels(AppState& app);
	bool planterAssetSelected(const AppState& app, int index);
	void setPlanterAssetSelected(AppState& app, int index, bool selected);
	bool openProjectAtPath(AppState& app, const std::string& path);
	void clearTextureBrowserThumbnails(AppState& app);
	void syncModifierToStack(AppState& app);
	void modifierEdited(AppState& app);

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

	std::string trimString(const std::string& value)
	{
		const std::size_t start = value.find_first_not_of(" \t\r\n");
		if (start == std::string::npos)
		{
			return {};
		}
		const std::size_t end = value.find_last_not_of(" \t\r\n");
		return value.substr(start, end - start + 1);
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

	std::filesystem::path gameRootForPath(const std::filesystem::path& path)
	{
		if (path.empty())
		{
			return {};
		}
		const std::filesystem::path parent = path.parent_path();
		if (parent.empty())
		{
			return {};
		}
		return parent.filename().string() == "maps" ? parent.parent_path() : parent;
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
		app.terrainMaxHeight = static_cast<float>(app.terrain.maxHeight());
		app.modifierPreviewDirty = true;
	}

	int repairTerrainThreeLayerTriangles(easygen::Terrain& terrain)
	{
		const int count = terrain.countThreeLayerTriangles();
		if (count > 0)
		{
			terrain.repairThreeLayerTriangles();
		}
		return count;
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

	void clearModelTextures(AppState& app)
	{
		for (auto& entry : app.modelTextures)
		{
			if (entry.second != 0)
			{
				glDeleteTextures(1, &entry.second);
			}
		}
		app.modelTextures.clear();
		for (auto& entry : app.modelThumbnails)
		{
			if (entry.second != 0)
			{
				glDeleteTextures(1, &entry.second);
			}
		}
		app.modelThumbnails.clear();
		for (auto& entry : app.modelBrowser.thumbnails)
		{
			if (entry.second != 0)
			{
				glDeleteTextures(1, &entry.second);
			}
		}
		app.modelBrowser.thumbnails.clear();
		app.modelBrowser.thumbnailLastUsed.clear();
		app.modelBrowser.missingThumbnails.clear();
	}

	void reloadTextures(AppState& app)
	{
		clearLayerTextures(app);
		clearModelTextures(app);
		clearTextureBrowserThumbnails(app);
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
		std::size_t missing = 0;
		for (std::size_t i = 0; i < app.material.layers.size(); ++i)
		{
			if (!app.material.layers[i].texture.empty() && (i >= app.layerTextures.size() || app.layerTextures[i] == 0))
			{
				++missing;
			}
		}
		app.status = "Loaded " + std::to_string(loaded) + " of " + std::to_string(app.material.layers.size()) + " layer textures";
		if (missing > 0)
		{
			app.status += " (" + std::to_string(missing) + " missing)";
		}
	}

	void updateWindowTitle(AppState& app)
	{
		std::string title = std::string("EasyGen ") + kEasyGenVersion;
		if (!app.projectPath.empty())
		{
			title += " - " + std::filesystem::path(app.projectPath).filename().string();
		}
		else if (app.hasReference)
		{
			title += " - " + app.referenceName;
		}
		if (app.dirty)
		{
			title += " *";
		}
		if (title != app.windowTitle)
		{
			app.windowTitle = title;
			SDL_SetWindowTitle(app.window, title.c_str());
		}
	}

	void pushUndoState(AppState& app, UndoState state)
	{
		app.undoStack.push_back(std::move(state));
		if (app.undoStack.size() > static_cast<std::size_t>(std::clamp(app.undoLimit, 1, 256)))
		{
			app.undoStack.erase(app.undoStack.begin());
		}
		app.redoStack.clear();
	}

	void applyTextureRoot(AppState& app, const std::string& root)
	{
		std::snprintf(app.textureRoot, sizeof(app.textureRoot), "%s", root.c_str());
		reloadTextures(app);
		app.textureBrowser.scanRequested = true;
		app.modelBrowser.scanRequested = true;
		app.dirty = true;
		updateWindowTitle(app);
	}

	void pushUndo(AppState& app)
	{
		pushUndoState(app, UndoState{ app.terrain, app.material, app.activeLayer, app.modelInstances, app.selectedModelInstance });
	}

	void restoreUndoState(AppState& app, UndoState state)
	{
		app.terrain = std::move(state.terrain);
		app.material = std::move(state.material);
		app.activeLayer = state.activeLayer;
		app.modelInstances = std::move(state.modelInstances);
		app.selectedModelInstance = std::clamp(state.selectedModelInstance, -1, static_cast<int>(app.modelInstances.size()) - 1);
		app.strokeActive = false;
		app.planterStrokeActive = false;
		app.planterAccumulator = 0.0;
		syncTerrainFields(app);
		reloadTextures(app);
	}

	void undo(AppState& app)
	{
		if (app.undoStack.empty())
		{
			return;
		}
		app.redoStack.push_back(UndoState{ app.terrain, app.material, app.activeLayer, app.modelInstances, app.selectedModelInstance });
		UndoState state = std::move(app.undoStack.back());
		app.undoStack.pop_back();
		restoreUndoState(app, std::move(state));
		app.dirty = true;
		app.status = "Undo";
		updateWindowTitle(app);
	}

	void redo(AppState& app)
	{
		if (app.redoStack.empty())
		{
			return;
		}
		app.undoStack.push_back(UndoState{ app.terrain, app.material, app.activeLayer, app.modelInstances, app.selectedModelInstance });
		UndoState state = std::move(app.redoStack.back());
		app.redoStack.pop_back();
		restoreUndoState(app, std::move(state));
		app.dirty = true;
		app.status = "Redo";
		updateWindowTitle(app);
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
			root = gameRootForPath(referencePath);
		}
		std::snprintf(app.terrainTopShader, sizeof(app.terrainTopShader), "%s", "common/terrain");
		std::snprintf(app.terrainShaderFolder, sizeof(app.terrainShaderFolder), "%s", stem.c_str());
		std::snprintf(app.terrainShaderName, sizeof(app.terrainShaderName), "%s", "terrain");
		std::snprintf(app.terrainShaderFile, sizeof(app.terrainShaderFile), "%s.shader", stem.c_str());
		std::snprintf(app.terrainAlphamap, sizeof(app.terrainAlphamap), "maps/%s_alpha.pcx", stem.c_str());
		std::snprintf(app.materialOutputRoot, sizeof(app.materialOutputRoot), "%s", root.string().c_str());
		std::snprintf(app.textureRoot, sizeof(app.textureRoot), "%s", root.string().c_str());
		std::snprintf(app.exportSideShader, sizeof(app.exportSideShader), "%s", "common/caulk");
		std::snprintf(app.exportGridsize, sizeof(app.exportGridsize), "%s", "64 64 128");
		std::snprintf(app.exportSkyShader, sizeof(app.exportSkyShader), "%s", "common/caulk");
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

	bool loadReferenceGeometry(AppState& app, const std::string& path, std::string& error)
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
		app.referenceModels.clear();
		for (const easygen::Entity& entity : map.entities)
		{
			const std::string classname = entity.classname();
			if (classname != "misc_model" && classname != "misc_gamemodel")
			{
				continue;
			}
			const std::string* model = entity.find("model");
			if (model == nullptr || model->empty())
			{
				continue;
			}
			ReferenceModelInfo info;
			info.path = *model;
			std::replace(info.path.begin(), info.path.end(), '\\', '/');
			const auto parse3 = [&](const char* key, double values[3]) {
				const std::string* property = entity.find(key);
				if (property == nullptr)
				{
					return;
				}
				std::istringstream stream(*property);
				stream >> values[0] >> values[1] >> values[2];
			};
			double origin[3] = { 0.0, 0.0, 0.0 };
			parse3("origin", origin);
			info.origin = { origin[0], origin[1], origin[2] };
			double angles[3] = { 0.0, 0.0, 0.0 };
			parse3("angles", angles);
			info.yaw = angles[1];
			const std::string* scale = entity.find("modelscale");
			if (scale == nullptr)
			{
				scale = entity.find("scale");
			}
			if (scale != nullptr)
			{
				info.scale = std::atof(scale->c_str());
			}
			app.referenceModels.push_back(info);
		}
		return true;
	}

	bool loadReference(AppState& app, const std::string& path, std::string& error, bool initializeScene = true, bool preserveProjectModels = false)
	{
		if (!loadReferenceGeometry(app, path, error))
		{
			return false;
		}

		if (initializeScene)
		{
			setDefaultExportFields(app);
			syncLayerBuffers(app);
			reloadTextures(app);
			loadReferenceModels(app);
			if (!app.terrain.valid() || !app.terrain.dirty())
			{
				fitTerrainToReference(app);
			}
			fitCamera(app);
		}
		else if (!preserveProjectModels)
		{
			loadReferenceModels(app);
		}
		updateWindowTitle(app);

		std::cout << "Loaded " << path << ": " << app.reference.triangles.size() << " triangles, "
		          << app.referenceReport.entities << " entities, " << app.referenceReport.warnings.size() << " warnings\n";
		return true;
	}

	std::filesystem::path resolveModelFile(const AppState& app, const std::string& path)
	{
		std::filesystem::path modelPath(path);
		if (modelPath.extension().empty())
		{
			modelPath += ".md3";
		}
		if (!modelPath.is_absolute() && app.textureRoot[0] != '\0')
		{
			std::error_code code;
			const std::filesystem::path root(app.textureRoot);
			const std::filesystem::path direct = root / modelPath;
			if (std::filesystem::is_regular_file(direct, code))
			{
				return direct;
			}
			const std::string normalized = easygen::normalizeModelExportPath(modelPath.generic_string(), app.textureRoot);
			if (!normalized.empty())
			{
				const std::filesystem::path normalizedPath = root / normalized;
				if (std::filesystem::is_regular_file(normalizedPath, code))
				{
					return normalizedPath;
				}
			}
			if (modelPath.generic_string().rfind("models/", 0) != 0)
			{
				const std::filesystem::path prefixed = root / "models" / modelPath;
				if (std::filesystem::is_regular_file(prefixed, code))
				{
					return prefixed;
				}
			}
			return direct;
		}
		return modelPath;
	}

	void loadReferenceModels(AppState& app)
	{
		app.modelInstances.clear();
		app.selectedModelInstance = -1;
		for (const ReferenceModelInfo& info : app.referenceModels)
		{
			const std::filesystem::path candidate = resolveModelFile(app, info.path);
			std::error_code code;
			if (!std::filesystem::is_regular_file(candidate, code))
			{
				continue;
			}
			std::string error;
			const int assetIndex = addModelAsset(app, candidate.string(), error);
			if (assetIndex < 0)
			{
				continue;
			}
			ModelInstance instance;
			instance.assetIndex = assetIndex;
			instance.origin = info.origin;
			instance.yaw = info.yaw;
			instance.scale = info.scale;
			app.modelInstances.push_back(instance);
		}
	}

	void loadSavedModels(AppState& app, const std::vector<easygen::Project::Model>& models)
	{
		app.modelInstances.clear();
		app.selectedModelInstance = -1;
		int missing = 0;
		for (const easygen::Project::Model& model : models)
		{
			std::string error;
			int assetIndex = -1;
			const auto tryFile = [&](const std::string& candidatePath) -> int {
				if (candidatePath.empty())
				{
					return -1;
				}
				const std::filesystem::path candidate = resolveModelFile(app, candidatePath);
				std::error_code code;
				if (!std::filesystem::is_regular_file(candidate, code))
				{
					return -1;
				}
				return addModelAsset(app, candidate.string(), error);
			};
			if (!model.sourcePath.empty())
			{
				assetIndex = tryFile(model.sourcePath);
			}
			if (assetIndex < 0)
			{
				assetIndex = tryFile(model.path);
			}
			if (assetIndex < 0)
			{
				std::vector<unsigned char> data;
				if (app.textureLibrary.loadModelData(model.path, data))
				{
					easygen::Md3Model md3;
					if (md3.loadFromMemory(data, model.path, error))
					{
						ModelAsset asset;
						asset.path = easygen::normalizeModelExportPath(model.path, app.textureRoot);
						asset.sourcePath = model.path;
						asset.name = std::filesystem::path(model.path).filename().string();
						asset.model = std::move(md3);
						for (std::size_t i = 0; i < app.modelAssets.size(); ++i)
						{
							if (app.modelAssets[i].path == asset.path)
							{
								assetIndex = static_cast<int>(i);
								break;
							}
						}
						if (assetIndex < 0)
						{
							app.modelAssets.push_back(std::move(asset));
							assetIndex = static_cast<int>(app.modelAssets.size()) - 1;
						}
					}
				}
			}
			if (assetIndex < 0)
			{
				// Keep the instance alive even if the model file cannot be found.
				// Loading the same game-relative model later will relink it.
				ModelAsset placeholder;
				placeholder.path = model.path;
				placeholder.sourcePath = model.sourcePath;
				placeholder.name = std::filesystem::path(model.path).filename().string();
				for (std::size_t i = 0; i < app.modelAssets.size(); ++i)
				{
					if (app.modelAssets[i].path == placeholder.path)
					{
						assetIndex = static_cast<int>(i);
						break;
					}
				}
				if (assetIndex < 0)
				{
					app.modelAssets.push_back(std::move(placeholder));
					assetIndex = static_cast<int>(app.modelAssets.size()) - 1;
				}
				++missing;
			}
			ModelInstance instance;
			instance.assetIndex = assetIndex;
			instance.origin = model.origin;
			instance.yaw = model.yaw;
			instance.scale = model.scale;
			app.modelInstances.push_back(instance);
		}
		if (missing > 0)
		{
			app.status += " (" + std::to_string(missing) + " model instance" + (missing == 1 ? "" : "s") +
			              " missing; load the model file again to relink)";
		}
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

	std::string openFileDialog(const char* title, const char* filter, const char* extension)
	{
		char file[MAX_PATH]{};
		OPENFILENAMEA ofn{};
		ofn.lStructSize = sizeof(ofn);
		ofn.lpstrFilter = filter;
		ofn.nFilterIndex = 1;
		ofn.lpstrFile = file;
		ofn.nMaxFile = MAX_PATH;
		ofn.lpstrTitle = title;
		ofn.lpstrDefExt = extension;
		ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
		if (GetOpenFileNameA(&ofn) == TRUE)
		{
			return file;
		}
		return {};
	}

	std::string browseFolderDialog(const char* title)
	{
		const HRESULT comResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
		char path[MAX_PATH]{};
		BROWSEINFOA info{};
		info.hwndOwner = GetActiveWindow();
		info.lpszTitle = title;
		info.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_EDITBOX;
		PIDLIST_ABSOLUTE pidl = SHBrowseForFolderA(&info);
		std::string result;
		if (pidl != nullptr)
		{
			if (SHGetPathFromIDListA(pidl, path))
			{
				result = path;
			}
			CoTaskMemFree(pidl);
		}
		if (SUCCEEDED(comResult))
		{
			CoUninitialize();
		}
		return result;
	}

	bool textureRootEditor(AppState& app, const char* browseLabel)
	{
		const ImGuiStyle& style = ImGui::GetStyle();
		const float labelWidth = ImGui::CalcTextSize("Texture root").x + style.ItemInnerSpacing.x;
		const float buttonWidth = ImGui::CalcTextSize("Browse...").x + style.FramePadding.x * 2.0f;
		const float inputWidth = std::max(
			80.0f,
			ImGui::GetContentRegionAvail().x - labelWidth - buttonWidth - style.ItemSpacing.x);
		ImGui::SetNextItemWidth(inputWidth);
		bool changed = ImGui::InputText("Texture root", app.textureRoot, sizeof(app.textureRoot));
		if (changed)
		{
			applyTextureRoot(app, std::string(app.textureRoot));
		}
		ImGui::SameLine();
		if (ImGui::Button(browseLabel))
		{
			const std::string root = browseFolderDialog("Select texture root");
			if (!root.empty())
			{
				applyTextureRoot(app, root);
				changed = true;
			}
		}
		return changed;
	}

	bool materialRootEditor(AppState& app, const char* browseLabel)
	{
		const ImGuiStyle& style = ImGui::GetStyle();
		const float labelWidth = ImGui::CalcTextSize("Material root").x + style.ItemInnerSpacing.x;
		const float buttonWidth = ImGui::CalcTextSize("Browse...").x + style.FramePadding.x * 2.0f;
		const float inputWidth = std::max(
			80.0f,
			ImGui::GetContentRegionAvail().x - labelWidth - buttonWidth - style.ItemSpacing.x);
		ImGui::SetNextItemWidth(inputWidth);
		bool changed = ImGui::InputText("Material root", app.materialOutputRoot, sizeof(app.materialOutputRoot));
		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Game/mod folder. The shader is written to <Material root>/scripts/<Shader file>.");
		}
		ImGui::SameLine();
		if (ImGui::Button(browseLabel))
		{
			const std::string root = browseFolderDialog("Select material output root");
			if (!root.empty())
			{
				std::snprintf(app.materialOutputRoot, sizeof(app.materialOutputRoot), "%s", root.c_str());
				changed = true;
			}
		}
		return changed;
	}

	std::string saveFileDialog(const char* title, const char* filter, const std::string& suggested, const char* extension)
	{
		char file[MAX_PATH]{};
		std::strncpy(file, suggested.c_str(), MAX_PATH - 1);
		OPENFILENAMEA ofn{};
		ofn.lStructSize = sizeof(ofn);
		ofn.lpstrFilter = filter;
		ofn.nFilterIndex = 1;
		ofn.lpstrFile = file;
		ofn.nMaxFile = MAX_PATH;
		ofn.lpstrTitle = title;
		ofn.lpstrDefExt = extension;
		ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
		if (GetSaveFileNameA(&ofn) == TRUE)
		{
			return file;
		}
		return {};
	}

	std::string projectDialogPath(const AppState& app, const char* extension)
	{
		std::string stem = "terrain";
		if (!app.projectPath.empty())
		{
			stem = std::filesystem::path(app.projectPath).stem().string();
		}
		else if (!app.referencePath.empty())
		{
			stem = std::filesystem::path(app.referencePath).stem().string();
		}
		return stem + extension;
	}

	int showSavePrompt(const AppState& app)
	{
		const SDL_MessageBoxButtonData buttons[] = {
			{ SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 0, "Save" },
			{ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 1, "Discard" },
			{ 0, 2, "Cancel" }
		};
		const SDL_MessageBoxData data{
			SDL_MESSAGEBOX_WARNING,
			app.window,
			"Unsaved changes",
			"Save changes to the current project?",
			3,
			buttons,
			nullptr
		};
		int button = -1;
		if (SDL_ShowMessageBox(&data, &button) != 0)
		{
			return 2;
		}
		return button;
	}

	int showRestorePrompt(const AppState& app)
	{
		const SDL_MessageBoxButtonData buttons[] = {
			{ SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 0, "Restore" },
			{ SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 1, "Discard" }
		};
		const SDL_MessageBoxData data{
			SDL_MESSAGEBOX_INFORMATION,
			app.window,
			"Recover autosave",
			"An EasyGen autosave was found. Restore it?",
			2,
			buttons,
			nullptr
		};
		int button = -1;
		if (SDL_ShowMessageBox(&data, &button) != 0)
		{
			return 1;
		}
		return button;
	}

	easygen::Project makeProject(const AppState& app)
	{
		easygen::Project project;
		project.terrain = app.terrain;
		project.material = app.material;
		easygen::ProjectSettings& settings = project.settings;
		settings.activeLayer = app.activeLayer;
		settings.referencePath = app.referencePath;
		settings.textureRoot = app.textureRoot;
		settings.terrainTopShader = app.terrainTopShader;
		settings.terrainShaderFolder = app.terrainShaderFolder;
		settings.terrainShaderName = app.terrainShaderName;
		settings.terrainShaderFile = app.terrainShaderFile;
		settings.materialOutputRoot = app.materialOutputRoot;
		settings.terrainAlphamap = app.terrainAlphamap;
		settings.writeMaterialFiles = app.writeMaterialFiles;
		settings.texturedPreview = app.texturedPreview;
		settings.terrainWireframe = app.terrainWireframe;
		settings.showReference = app.showReference;
		settings.referenceWireframe = app.referenceWireframe;
		settings.hideUtility = app.hideUtility;
		settings.referenceOpacity = app.referenceOpacity;
		settings.brushRadius = app.brushRadius;
		settings.brushStrength = app.brushStrength;
		settings.flySpeed = app.flySpeed;
		settings.sculptTool = app.sculptTool;
		settings.textureScale = app.material.referenceTextureScale;
		settings.heightmapMin = app.heightmapMin;
		settings.heightmapMax = app.heightmapMax;
		settings.cameraX = app.camera.position.x;
		settings.cameraY = app.camera.position.y;
		settings.cameraZ = app.camera.position.z;
		settings.cameraYaw = app.camera.yaw;
		settings.cameraPitch = app.camera.pitch;
		settings.cameraFov = app.camera.fovY;
		for (const ModelInstance& instance : app.modelInstances)
		{
			if (instance.assetIndex < 0 || instance.assetIndex >= static_cast<int>(app.modelAssets.size()))
			{
				continue;
			}
			project.models.push_back({
				app.modelAssets[static_cast<std::size_t>(instance.assetIndex)].path,
				instance.origin,
				instance.yaw,
				instance.scale,
				app.modelAssets[static_cast<std::size_t>(instance.assetIndex)].sourcePath
			});
		}
		for (const easygen::TerrainModifier& modifier : app.modifierStack)
		{
			if (modifier.type == easygen::TerrainModifierType::Mdf)
			{
				continue;
			}
			project.modifiers.push_back({
				static_cast<int>(modifier.type),
				static_cast<int>(modifier.mode),
				modifier.x,
				modifier.y,
				modifier.radius,
				modifier.height,
				modifier.scale,
				modifier.seed,
				modifier.iterations,
				modifier.enabled
			});
		}
		return project;
	}

	void addRecentProject(AppState& app, const std::string& path)
	{
		if (path.empty())
		{
			return;
		}
		std::error_code code;
		const std::string normalized = std::filesystem::absolute(path, code).lexically_normal().string();
		app.recentProjects.erase(std::remove(app.recentProjects.begin(), app.recentProjects.end(), normalized), app.recentProjects.end());
		app.recentProjects.insert(app.recentProjects.begin(), normalized);
		if (app.recentProjects.size() > 10)
		{
			app.recentProjects.resize(10);
		}
	}

	void applyProject(AppState& app, const easygen::Project& project, const std::string& path, bool recovered)
	{
		app.terrain = project.terrain;
		const int repairedThreeLayerTriangles = app.terrain.countThreeLayerTriangles();
		easygen::Terrain originalTerrain;
		if (repairedThreeLayerTriangles > 0)
		{
			originalTerrain = app.terrain;
			app.terrain.repairThreeLayerTriangles();
		}
		app.material = project.material;
		app.terrainFromProject = true;
		app.projectHasSavedModels = !project.models.empty();
		const easygen::ProjectSettings& settings = project.settings;
		app.activeLayer = std::clamp(settings.activeLayer, 0, std::max(0, static_cast<int>(app.material.layers.size()) - 1));
		std::snprintf(app.textureRoot, sizeof(app.textureRoot), "%s", settings.textureRoot.c_str());
		std::snprintf(app.terrainTopShader, sizeof(app.terrainTopShader), "%s", settings.terrainTopShader.c_str());
		std::snprintf(app.terrainShaderFolder, sizeof(app.terrainShaderFolder), "%s", settings.terrainShaderFolder.c_str());
		std::snprintf(app.terrainShaderName, sizeof(app.terrainShaderName), "%s", settings.terrainShaderName.c_str());
		std::snprintf(app.terrainShaderFile, sizeof(app.terrainShaderFile), "%s", settings.terrainShaderFile.c_str());
		std::snprintf(app.materialOutputRoot, sizeof(app.materialOutputRoot), "%s", settings.materialOutputRoot.c_str());
		std::snprintf(app.terrainAlphamap, sizeof(app.terrainAlphamap), "%s", settings.terrainAlphamap.c_str());
		app.writeMaterialFiles = settings.writeMaterialFiles;
		app.texturedPreview = settings.texturedPreview;
		app.terrainWireframe = settings.terrainWireframe;
		app.terrainViewMode = app.terrainWireframe ? 3 : (app.texturedPreview ? 0 : 1);
		app.terrainUnlit = app.terrainViewMode >= 2;
		app.showReference = settings.showReference;
		app.referenceWireframe = settings.referenceWireframe;
		app.hideUtility = settings.hideUtility;
		app.referenceOpacity = settings.referenceOpacity;
		app.brushRadius = std::clamp(settings.brushRadius, 16.0f, 8192.0f);
		app.brushStrength = std::clamp(settings.brushStrength, 0.1f, 8.0f);
		app.brushPresetIndex = 0;
		app.flySpeed = settings.flySpeed;
		app.sculptTool = std::clamp(settings.sculptTool, 0, 12);
		app.material.referenceTextureScale = settings.textureScale > 0.0f ? settings.textureScale : 256.0f;
		app.heightmapMin = settings.heightmapMin;
		app.heightmapMax = settings.heightmapMax;
		app.camera.position = { settings.cameraX, settings.cameraY, settings.cameraZ };
		app.camera.yaw = settings.cameraYaw;
		app.camera.pitch = settings.cameraPitch;
		app.camera.fovY = settings.cameraFov;
		app.strokeActive = false;
		app.hasLastBrushHit = false;
		app.hasBrushSmoothHit = false;
		app.modifierStack.clear();
		for (const easygen::Project::Modifier& stored : project.modifiers)
		{
			if (stored.type < 0 || stored.type > 8)
			{
				continue;
			}
			easygen::TerrainModifier modifier;
			modifier.type = static_cast<easygen::TerrainModifierType>(stored.type);
			modifier.mode = static_cast<easygen::TerrainModifierMode>(stored.mode);
			modifier.x = stored.x;
			modifier.y = stored.y;
			modifier.radius = stored.radius;
			modifier.height = stored.height;
			modifier.scale = stored.scale;
			modifier.seed = stored.seed;
			modifier.iterations = stored.iterations;
			modifier.enabled = stored.enabled;
			app.modifierStack.push_back(modifier);
		}
		app.selectedModifier = app.modifierStack.empty() ? -1 : 0;
		if (app.selectedModifier >= 0)
		{
			app.modifier = app.modifierStack.front();
		}
		app.modifierPreview = false;
		app.previewTerrain = easygen::Terrain{};
		app.modifierPreviewDirty = true;
		app.useCustomShader = false;
		app.customShaderText.clear();
		app.modelAssets.clear();
		app.modelInstances.clear();
		app.planterAssets.clear();
		app.planterStrokeActive = false;
		app.planterAccumulator = 0.0;
		app.referenceModels.clear();
		app.selectedModelInstance = -1;
		clearModelTextures(app);
		app.undoStack.clear();
		app.redoStack.clear();
		app.reference = easygen::ReferenceMesh{};
		app.referenceReport = easygen::MapReport{};
		app.hasReference = false;
		app.referencePath = settings.referencePath;
		std::string resolvedReferencePath;
		if (!settings.referencePath.empty() &&
		    easygen::resolveProjectAssetPath(path, settings.referencePath, resolvedReferencePath))
		{
			app.referencePath = resolvedReferencePath;
		}
		// Material and texture roots are stored as absolute paths. When the project
		// is opened on another computer those paths may no longer exist, so relocate
		// them to the folder of the resolved reference map or the project itself.
		const std::string fallbackRoot = app.referencePath.empty() ? std::string() : gameRootForPath(app.referencePath).string();
		std::string resolvedRoot;
		bool materialRootMoved = false;
		bool textureRootMoved = false;
		if (easygen::resolveProjectPath(path, settings.materialOutputRoot, fallbackRoot, resolvedRoot))
		{
			materialRootMoved = resolvedRoot != settings.materialOutputRoot;
			std::snprintf(app.materialOutputRoot, sizeof(app.materialOutputRoot), "%s", resolvedRoot.c_str());
		}
		if (easygen::resolveProjectPath(path, settings.textureRoot, fallbackRoot, resolvedRoot, false))
		{
			textureRootMoved = resolvedRoot != settings.textureRoot;
			std::snprintf(app.textureRoot, sizeof(app.textureRoot), "%s", resolvedRoot.c_str());
		}
		app.referenceName = std::filesystem::path(app.referencePath).filename().string();
		syncTerrainFields(app);
		reloadTextures(app);
		app.modifier = easygen::TerrainModifier{};
		app.modifier.x = (app.terrain.minX() + app.terrain.maxX()) * 0.5;
		app.modifier.y = (app.terrain.minY() + app.terrain.maxY()) * 0.5;

		std::string referenceError;
		if (!app.referencePath.empty() && !loadReferenceGeometry(app, app.referencePath, referenceError))
		{
			app.status = "Project opened; reference map not loaded (terrain preserved): " + referenceError;
		}
		else
		{
			app.status = recovered ? "Recovered autosave" : "Opened project: " + std::filesystem::path(path).filename().string();
		}
		if (materialRootMoved)
		{
			app.status += " (material root relocated to " + std::string(app.materialOutputRoot) + ")";
		}
		else if (textureRootMoved)
		{
			app.status += " (texture root relocated to " + std::string(app.textureRoot) + ")";
		}
		if (project.models.empty())
		{
			loadReferenceModels(app);
		}
		else
		{
			loadSavedModels(app, project.models);
		}
		if (repairedThreeLayerTriangles > 0)
		{
			app.status += " (repaired " + std::to_string(repairedThreeLayerTriangles) + " three-layer triangle" +
			              (repairedThreeLayerTriangles == 1 ? "" : "s") + "; Ctrl+Z to undo)";
			pushUndoState(app, UndoState{ std::move(originalTerrain), app.material, app.activeLayer, app.modelInstances, app.selectedModelInstance });
		}
		app.projectPath = recovered ? std::string() : path;
		app.dirty = recovered || repairedThreeLayerTriangles > 0 || materialRootMoved || textureRootMoved;
		app.autosaveTimer = 0.0;
		if (!recovered)
		{
			addRecentProject(app, path);
		}
		updateWindowTitle(app);
	}

	std::filesystem::path autosavePath()
	{
		return std::filesystem::temp_directory_path() / "easygen_autosave.egn";
	}

	void clearAutosave()
	{
		std::error_code code;
		std::filesystem::remove(autosavePath(), code);
	}

	bool openProjectFile(AppState& app, const std::string& path, bool recovered, std::string& error)
	{
		easygen::Project project;
		if (!easygen::loadProject(project, path, error))
		{
			return false;
		}
		if (project.material.layers.size() > app.layerTextureBuffers.size())
		{
			error = "project has more than " + std::to_string(app.layerTextureBuffers.size()) + " terrain layers";
			return false;
		}
		applyProject(app, project, path, recovered);
		if (!recovered)
		{
			clearAutosave();
		}
		return true;
	}

	bool saveProjectFile(AppState& app, const std::string& path, std::string& error)
	{
		const easygen::Project project = makeProject(app);
		if (!easygen::saveProject(project, path, error))
		{
			return false;
		}
		app.projectPath = path;
		addRecentProject(app, path);
		app.dirty = false;
		app.autosaveTimer = 0.0;
		clearAutosave();
		updateWindowTitle(app);
		return true;
	}

	bool saveProjectInteractive(AppState& app)
	{
		std::string path = app.projectPath;
		if (path.empty())
		{
			path = saveFileDialog(
				"Save EasyGen project",
				"EasyGen project (*.egn)\0*.egn\0All files (*.*)\0*.*\0",
				projectDialogPath(app, ".egn"),
				"egn");
			if (path.empty())
			{
				return false;
			}
		}
		std::string error;
		if (!saveProjectFile(app, path, error))
		{
			showError(app, error);
			app.status = "Failed to save project: " + error;
			return false;
		}
		app.status = "Saved project: " + path;
		return true;
	}

	bool saveProjectAs(AppState& app)
	{
		const std::string path = saveFileDialog(
			"Save EasyGen project as",
			"EasyGen project (*.egn)\0*.egn\0All files (*.*)\0*.*\0",
			projectDialogPath(app, ".egn"),
			"egn");
		if (path.empty())
		{
			return false;
		}
		std::string error;
		if (!saveProjectFile(app, path, error))
		{
			showError(app, error);
			app.status = "Failed to save project: " + error;
			return false;
		}
		app.status = "Saved project: " + path;
		return true;
	}

	bool confirmSaveChanges(AppState& app)
	{
		if (!app.dirty)
		{
			return true;
		}
		const int choice = showSavePrompt(app);
		if (choice == 0)
		{
			return saveProjectInteractive(app);
		}
		return choice == 1;
	}

	void newProject(AppState& app)
	{
		app.terrain.reset(96, 96, -1024.0, -1024.0, 1024.0, 1024.0, 0.0);
		app.material = easygen::defaultTerrainMaterial();
		app.activeLayer = 0;
		app.terrainCellsX = 96;
		app.terrainCellsY = 96;
		app.terrainWidthX = 2048.0f;
		app.terrainWidthY = 2048.0f;
		app.terrainOriginX = -1024.0f;
		app.terrainOriginY = -1024.0f;
		app.terrainOriginZ = 0.0f;
		app.heightmapMin = 0.0f;
		app.heightmapMax = 1024.0f;
		app.reference = easygen::ReferenceMesh{};
		app.referenceReport = easygen::MapReport{};
		app.hasReference = false;
		app.referencePath.clear();
		app.referenceName.clear();
		app.projectPath.clear();
		app.terrainFromProject = false;
		app.projectHasSavedModels = false;
		app.dirty = false;
		app.strokeActive = false;
		app.hasLastBrushHit = false;
		app.hasBrushSmoothHit = false;
		app.autosaveTimer = 0.0;
		app.undoStack.clear();
		app.redoStack.clear();
		app.flySpeed = 900.0f;
		app.texturedPreview = true;
		app.terrainWireframe = false;
		app.terrainViewMode = 0;
		app.terrainUnlit = false;
		app.terrainQuadFrame = false;
		app.terrainTriFrame = false;
		app.viewCulling = false;
		app.terrainSmoothShading = true;
		app.showAxes = true;
		app.showSteepTriangles = false;
		app.playerCamera = false;
		app.showReference = true;
		app.referenceWireframe = false;
		app.hideUtility = true;
		app.referenceOpacity = 0.78f;
		app.writeMaterialFiles = true;
		app.terrainLockShape = true;
		app.terrainPreservePainting = true;
		app.terrainAlignX = 0;
		app.terrainAlignY = 0;
		app.terrainMaxHeight = 0.0f;
		app.modifierPreview = false;
		app.modifierPreviewDirty = false;
		app.previewTerrain = easygen::Terrain{};
		app.modifier = easygen::TerrainModifier{};
		app.modifierStack.clear();
		app.selectedModifier = -1;
		app.modelAssets.clear();
		app.modelInstances.clear();
		app.planterAssets.clear();
		app.planterStrokeActive = false;
		app.planterAccumulator = 0.0;
		app.referenceModels.clear();
		app.selectedModelInstance = -1;
		clearModelTextures(app);
		app.exportInsertExisting = false;
		app.exportSkybox = false;
		app.exportThinMesh = false;
		app.exportAllTriangles = false;
		app.exportAddPlayerStart = false;
		app.exportEnableBreath = false;
		app.exportEnableDust = false;
		app.exportIncludeModels = true;
		app.exportShaderTemplate = 0;
		app.mirrorEnlarge = false;
		app.showExcludedTriangles = false;
		app.useCustomShader = false;
		app.customShaderText.clear();
		setDefaultExportFields(app);
		syncTerrainFields(app);
		reloadTextures(app);
		fitCamera(app);
		app.modifier.x = (app.terrain.minX() + app.terrain.maxX()) * 0.5;
		app.modifier.y = (app.terrain.minY() + app.terrain.maxY()) * 0.5;
		clearAutosave();
		updateWindowTitle(app);
		app.status = "New project";
	}

	void openProject(AppState& app)
	{
		const std::string path = openFileDialog(
			"Open EasyGen project",
			"EasyGen project (*.egn)\0*.egn\0All files (*.*)\0*.*\0",
			"egn");
		if (path.empty())
		{
			return;
		}
		openProjectAtPath(app, path);
	}

	bool openProjectAtPath(AppState& app, const std::string& path)
	{
		if (!confirmSaveChanges(app))
		{
			return false;
		}
		std::string error;
		if (!openProjectFile(app, path, false, error))
		{
			showError(app, error);
			app.status = "Failed to open project: " + error;
			return false;
		}
		return true;
	}

	void maybeAutosave(AppState& app, double deltaSeconds)
	{
		if (!app.dirty)
		{
			app.autosaveTimer = 0.0;
			return;
		}
		app.autosaveTimer += deltaSeconds;
		if (app.autosaveTimer < 30.0)
		{
			return;
		}
		app.autosaveTimer = 0.0;
		std::string error;
		const easygen::Project project = makeProject(app);
		if (!easygen::saveProject(project, autosavePath().string(), error))
		{
			app.status = "Autosave failed: " + error;
		}
	}

	void recoverAutosave(AppState& app)
	{
		std::error_code code;
		if (!std::filesystem::exists(autosavePath(), code))
		{
			return;
		}
		if (showRestorePrompt(app) != 0)
		{
			clearAutosave();
			return;
		}
		std::string error;
		if (!openProjectFile(app, autosavePath().string(), true, error))
		{
			showError(app, "Failed to restore autosave: " + error);
			clearAutosave();
		}
	}

	bool requestQuit(AppState& app)
	{
		if (!confirmSaveChanges(app))
		{
			return false;
		}
		clearAutosave();
		app.quit = true;
		return true;
	}

	void importHeightmap(AppState& app)
	{
		const std::string path = openFileDialog(
			"Import heightmap",
			"BMP image (*.bmp)\0*.bmp\0All files (*.*)\0*.*\0",
			"bmp");
		if (path.empty())
		{
			return;
		}
		app.heightmapImport.active = true;
		app.heightmapImport.path = path;
		app.heightmapImport.minHeight = app.heightmapMin;
		app.heightmapImport.maxHeight = app.heightmapMax;
		app.heightmapImport.verticalScale = 1.0f;
		app.heightmapImport.clipMin = 0.0f;
		app.heightmapImport.clipMax = 1.0f;
		app.heightmapImport.smoothingPasses = 0;
		app.heightmapImport.targetCellsX = 0;
		app.heightmapImport.targetCellsY = 0;
		app.heightmapImport.resize = false;
		app.openHeightmapImportPopup = true;
	}

	bool applyHeightmapImport(AppState& app, const HeightmapImportState& state, std::string& error)
	{
		easygen::HeightmapImportOptions options;
		options.minHeight = state.minHeight;
		options.maxHeight = state.maxHeight;
		options.verticalScale = state.verticalScale;
		options.clipMin = state.clipMin;
		options.clipMax = state.clipMax;
		options.smoothingPasses = state.smoothingPasses;
		options.targetCellsX = state.targetCellsX;
		options.targetCellsY = state.targetCellsY;
		options.resizeToImage = state.resize;
		easygen::Terrain terrain = app.terrain;
		if (!easygen::importHeightmapBmp(terrain, state.path, options, error))
		{
			return false;
		}
		pushUndo(app);
		app.terrain = std::move(terrain);
		app.heightmapMin = state.minHeight;
		app.heightmapMax = state.maxHeight;
		syncTerrainFields(app);
		fitCamera(app);
		app.dirty = true;
		updateWindowTitle(app);
		app.status = "Imported heightmap: " + std::filesystem::path(state.path).filename().string();
		return true;
	}

	void exportHeightmap(AppState& app)
	{
		if (!app.terrain.valid())
		{
			showError(app, "Terrain is not initialized.");
			return;
		}
		const std::string path = saveFileDialog(
			"Export heightmap",
			"BMP image (*.bmp)\0*.bmp\0All files (*.*)\0*.*\0",
			projectDialogPath(app, "_height.bmp"),
			"bmp");
		if (path.empty())
		{
			return;
		}
		const double minHeight = app.terrain.minHeight();
		const double maxHeight = app.terrain.maxHeight() > minHeight ? app.terrain.maxHeight() : minHeight + 1.0;
		std::string error;
		if (!easygen::exportHeightmapBmp(app.terrain, path, minHeight, maxHeight, error))
		{
			showError(app, error);
			app.status = "Failed to export heightmap: " + error;
			return;
		}
		app.heightmapMin = static_cast<float>(minHeight);
		app.heightmapMax = static_cast<float>(maxHeight);
		app.status = "Exported heightmap: " + path;
	}

	void importAlphamap(AppState& app)
	{
		const std::string path = openFileDialog(
			"Import alphamap",
			"PCX image (*.pcx)\0*.pcx\0All files (*.*)\0*.*\0",
			"pcx");
		if (path.empty())
		{
			return;
		}
		easygen::Terrain terrain = app.terrain;
		easygen::TerrainMaterial material = app.material;
		std::string error;
		if (!easygen::importAlphamapPcx(terrain, material, path, static_cast<int>(app.layerTextureBuffers.size()), error))
		{
			showError(app, error);
			app.status = "Failed to import alphamap: " + error;
			return;
		}
		const int repairedThreeLayerTriangles = repairTerrainThreeLayerTriangles(terrain);
		pushUndo(app);
		app.terrain = std::move(terrain);
		app.material = std::move(material);
		app.activeLayer = std::clamp(app.activeLayer, 0, static_cast<int>(app.material.layers.size()) - 1);
		reloadTextures(app);
		app.dirty = true;
		updateWindowTitle(app);
		app.status = "Imported alphamap: " + path;
		if (repairedThreeLayerTriangles > 0)
		{
			app.status += " (repaired " + std::to_string(repairedThreeLayerTriangles) + " three-layer triangle" +
			              (repairedThreeLayerTriangles == 1 ? "" : "s") + ")";
		}
	}

	void importExistingTerrain(AppState& app)
	{
		const std::string path = openFileDialog(
			"Import terrain from map",
			"Radiant map (*.map)\0*.map\0All files (*.*)\0*.*\0",
			"map");
		if (path.empty())
		{
			return;
		}
		std::string text;
		std::string error;
		if (!readTextFile(path, text, error))
		{
			showError(app, error);
			return;
		}
		easygen::Map map;
		try
		{
			map = easygen::parseMap(text, path);
		}
		catch (const std::exception& exception)
		{
			showError(app, exception.what());
			return;
		}
		std::filesystem::path gameRoot;
		if (app.materialOutputRoot[0] != '\0')
		{
			gameRoot = app.materialOutputRoot;
		}
		else
		{
			const std::filesystem::path mapPath(path);
			gameRoot = mapPath.parent_path().filename().string() == "maps" ? mapPath.parent_path().parent_path() : mapPath.parent_path();
		}
		easygen::TerrainMapImport imported;
		if (!easygen::importTerrainFromMap(map, path, gameRoot, imported, error))
		{
			showError(app, error);
			app.status = "Failed to import terrain: " + error;
			return;
		}
		const int repairedThreeLayerTriangles = repairTerrainThreeLayerTriangles(imported.terrain);
		if (imported.material.layers.size() > app.layerTextureBuffers.size())
		{
			showError(app, "terrain uses more than " + std::to_string(app.layerTextureBuffers.size()) + " layers");
			return;
		}
		pushUndo(app);
		app.terrain = std::move(imported.terrain);
		app.material = std::move(imported.material);
		app.activeLayer = 0;
		if (app.textureRoot[0] == '\0')
		{
			std::snprintf(app.textureRoot, sizeof(app.textureRoot), "%s", gameRoot.string().c_str());
		}
		if (app.materialOutputRoot[0] == '\0')
		{
			std::snprintf(app.materialOutputRoot, sizeof(app.materialOutputRoot), "%s", gameRoot.string().c_str());
		}
		if (!imported.shaderName.empty())
		{
			const std::size_t slash = imported.shaderName.find_last_of('/');
			const std::string folder = slash == std::string::npos ? std::string() : imported.shaderName.substr(0, slash);
			const std::string name = slash == std::string::npos ? imported.shaderName : imported.shaderName.substr(slash + 1);
			std::snprintf(app.terrainShaderFolder, sizeof(app.terrainShaderFolder), "%s", folder.c_str());
			std::snprintf(app.terrainShaderName, sizeof(app.terrainShaderName), "%s", name.c_str());
		}
		if (!imported.alphamapPath.empty())
		{
			std::snprintf(app.terrainAlphamap, sizeof(app.terrainAlphamap), "%s", imported.alphamapPath.c_str());
		}
		app.modifierPreview = false;
		app.previewTerrain = easygen::Terrain{};
		app.heightmapMin = static_cast<float>(app.terrain.minHeight());
		app.heightmapMax = static_cast<float>(app.terrain.maxHeight());
		syncTerrainFields(app);
		reloadTextures(app);
		app.modifier.x = (app.terrain.minX() + app.terrain.maxX()) * 0.5;
		app.modifier.y = (app.terrain.minY() + app.terrain.maxY()) * 0.5;
		fitCamera(app);
		app.dirty = true;
		updateWindowTitle(app);
		app.status = "Imported terrain from " + std::filesystem::path(path).filename().string();
		if (!imported.warnings.empty())
		{
			app.status += " (" + std::to_string(imported.warnings.size()) + " warnings)";
		}
		if (repairedThreeLayerTriangles > 0)
		{
			app.status += " (repaired " + std::to_string(repairedThreeLayerTriangles) + " three-layer triangle" +
			              (repairedThreeLayerTriangles == 1 ? "" : "s") + ")";
		}
	}

	void exportAlphamap(AppState& app)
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
		const std::string path = saveFileDialog(
			"Export alphamap",
			"PCX image (*.pcx)\0*.pcx\0All files (*.*)\0*.*\0",
			projectDialogPath(app, "_alpha.pcx"),
			"pcx");
		if (path.empty())
		{
			return;
		}
		std::string error;
		if (!easygen::exportAlphamapPcx(app.terrain, app.material, path, error))
		{
			showError(app, error);
			app.status = "Failed to export alphamap: " + error;
			return;
		}
		app.status = "Exported alphamap: " + path;
	}

	void openReference(AppState& app)
	{
		const std::string path = openMapDialog();
		if (path.empty())
		{
			return;
		}
		std::string error;
		const bool initializeScene = !app.terrainFromProject;
		const bool preserveProjectModels = app.terrainFromProject && app.projectHasSavedModels;
		if (!loadReference(app, path, error, initializeScene, preserveProjectModels))
		{
			showError(app, error);
			app.status = "Failed to load reference: " + error;
			return;
		}
		app.dirty = true;
		updateWindowTitle(app);
		app.status = "Loaded reference: " + app.referenceName;
	}

	easygen::TerrainExportOptions makeExportOptions(const AppState& app)
	{
		easygen::TerrainExportOptions options;
		options.topShader = app.terrainTopShader;
		options.sideShader = app.exportSideShader;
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
		options.shaderOverride = app.useCustomShader ? app.customShaderText : std::string();
		options.shaderTemplate = static_cast<easygen::TerrainExportOptions::ShaderTemplate>(std::clamp(app.exportShaderTemplate, 0, 2));
		options.thinMesh = app.exportThinMesh;
		options.exportAllTriangles = app.exportAllTriangles;
		options.addPlayerStart = app.exportAddPlayerStart;
		options.enableBreath = app.exportEnableBreath;
		options.enableDust = app.exportEnableDust;
		options.gridsize = app.exportGridsize;
		options.insertIntoExisting = app.exportInsertExisting;
		options.skybox = app.exportSkybox;
		options.skyShader = app.exportSkyShader;
		options.includeModels = app.exportIncludeModels;
		for (const ModelInstance& instance : app.modelInstances)
		{
			if (instance.assetIndex < 0 || instance.assetIndex >= static_cast<int>(app.modelAssets.size()))
			{
				continue;
			}
			options.models.push_back({ app.modelAssets[static_cast<std::size_t>(instance.assetIndex)].path, instance.origin, instance.yaw, instance.scale });
		}
		return options;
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
		const std::string path = app.exportInsertExisting
			? openFileDialog("Insert terrain into existing map", "Radiant map (*.map)\0*.map\0All files (*.*)\0*.*\0", "map")
			: saveMapDialog(suggested);
		if (path.empty())
		{
			return;
		}

		easygen::TerrainExportOptions options = makeExportOptions(app);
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
		std::cout << "Exported " << path << " (" << app.terrain.brushCount(app.exportAllTriangles) << " terrain brushes)\n";
	}

	void exportShaderOnly(AppState& app)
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
		if (app.materialOutputRoot[0] == '\0')
		{
			showError(app, "Set a material output root before exporting the shader.");
			return;
		}

		easygen::TerrainExportOptions options = makeExportOptions(app);
		std::string error;
		if (!easygen::exportTerrainShader(app.terrain, app.material, options, app.materialOutputRoot, app.terrainShaderFile, error))
		{
			showError(app, error);
			app.status = "Failed to export shader: " + error;
			return;
		}
		const std::string shaderFile = app.terrainShaderFile[0] == '\0' ? "terrain.shader" : app.terrainShaderFile;
		const std::string shaderPath = (std::filesystem::path(app.materialOutputRoot) / "scripts" / shaderFile).string();
		app.status = "Exported shader: " + shaderPath;
		std::cout << "Exported shader " << shaderPath << "\n";
	}

	void applyTerrainSize(AppState& app)
	{
		pushUndo(app);
		app.terrainCellsX = std::clamp(app.terrainCellsX, 2, 512);
		app.terrainCellsY = std::clamp(app.terrainCellsY, 2, 512);
		const double widthX = std::max(64.0, static_cast<double>(app.terrainWidthX));
		const double widthY = std::max(64.0, static_cast<double>(app.terrainWidthY));
		app.terrain.resize(
			app.terrainCellsX,
			app.terrainCellsY,
			app.terrainOriginX,
			app.terrainOriginY,
			widthX,
			widthY,
			app.terrainLockShape,
			app.terrainOriginZ,
			app.terrainAlignX,
			app.terrainAlignY,
			app.terrainPreservePainting);
		const int repairedThreeLayerTriangles = repairTerrainThreeLayerTriangles(app.terrain);
		syncTerrainFields(app);
		app.dirty = true;
		updateWindowTitle(app);
		app.status = app.terrainLockShape ? "Applied terrain size with preserved shape" : "Applied terrain size (heights reset to Origin Z)";
		if (repairedThreeLayerTriangles > 0)
		{
			app.status += " (repaired " + std::to_string(repairedThreeLayerTriangles) + " three-layer triangle" +
			              (repairedThreeLayerTriangles == 1 ? "" : "s") + ")";
		}
	}

	void beginTerrainFieldEdit(AppState& app)
	{
		const ImGuiID id = ImGui::GetItemID();
		if (app.terrainFieldEditActive && app.terrainFieldEditId != id)
		{
			app.terrainFieldEditActive = false;
		}
		if (!app.terrainFieldEditActive)
		{
			app.terrainFieldEditActive = true;
			app.terrainFieldEditId = id;
			app.terrainFieldEditDirty = false;
			app.terrainFieldEditBase = app.terrain;
			app.terrainFieldEditBaseOriginZ = app.terrainOriginZ;
		}
	}

	void applyTerrainFieldEdit(AppState& app)
	{
		if (!app.terrainFieldEditActive)
		{
			return;
		}
		const easygen::Terrain& base = app.terrainFieldEditBase;
		const int    cellsX = std::clamp(app.terrainCellsX, 2, 512);
		const int    cellsY = std::clamp(app.terrainCellsY, 2, 512);
		const double widthX = std::max(64.0, static_cast<double>(app.terrainWidthX));
		const double widthY = std::max(64.0, static_cast<double>(app.terrainWidthY));
		const double originX = static_cast<double>(app.terrainOriginX);
		const double originY = static_cast<double>(app.terrainOriginY);
		const double originZ = static_cast<double>(app.terrainOriginZ);
		const double baseWidthX = base.maxX() - base.minX();
		const double baseWidthY = base.maxY() - base.minY();
		const bool   sizeChanged = cellsX != base.cellsX() || cellsY != base.cellsY() ||
		                           std::fabs(widthX - baseWidthX) > 1e-6 || std::fabs(widthY - baseWidthY) > 1e-6;
		if (!app.terrainFieldEditDirty)
		{
			const bool originChanged = std::fabs(originX - base.minX()) > 1e-6 ||
			                           std::fabs(originY - base.minY()) > 1e-6 ||
			                           std::fabs(originZ - static_cast<double>(app.terrainFieldEditBaseOriginZ)) > 1e-6;
			if (!sizeChanged && !originChanged)
			{
				return;
			}
			UndoState state{ base, app.material, app.activeLayer, app.modelInstances, app.selectedModelInstance };
			pushUndoState(app, std::move(state));
			app.terrainFieldEditDirty = true;
		}
		const bool   lockShape = app.terrainLockShape;
		const double baseHeight = lockShape ? static_cast<double>(app.terrainFieldEditBaseOriginZ) : originZ;
		app.terrain = base;
		if (sizeChanged)
		{
			app.terrain.resize(
				cellsX,
				cellsY,
				base.minX(),
				base.minY(),
				widthX,
				widthY,
				lockShape,
				baseHeight,
				app.terrainAlignX,
				app.terrainAlignY,
				app.terrainPreservePainting);
		}
		app.terrain.translate(originX - base.minX(), originY - base.minY(), 0.0);
		if (!sizeChanged || lockShape)
		{
			app.terrain.translate(0.0, 0.0, originZ - static_cast<double>(app.terrainFieldEditBaseOriginZ));
		}
		app.terrainOriginZ = static_cast<float>(originZ);
		app.modifierPreviewDirty = true;
		app.dirty = true;
		updateWindowTitle(app);
	}

	void endTerrainFieldEdit(AppState& app)
	{
		if (!app.terrainFieldEditActive || app.terrainFieldEditId != ImGui::GetItemID())
		{
			return;
		}
		const bool edited = app.terrainFieldEditDirty;
		app.terrainFieldEditActive = false;
		app.terrainFieldEditId = 0;
		app.terrainFieldEditDirty = false;
		if (edited)
		{
			const int repairedThreeLayerTriangles = repairTerrainThreeLayerTriangles(app.terrain);
			syncTerrainFields(app);
			app.status = "Updated terrain grid";
			if (repairedThreeLayerTriangles > 0)
			{
				app.status += " (repaired " + std::to_string(repairedThreeLayerTriangles) + " three-layer triangle" +
				              (repairedThreeLayerTriangles == 1 ? "" : "s") + ")";
			}
		}
	}

	void fitTerrain(AppState& app)
	{
		if (app.hasReference)
		{
			pushUndo(app);
			fitTerrainToReference(app);
			const int repairedThreeLayerTriangles = repairTerrainThreeLayerTriangles(app.terrain);
			fitCamera(app);
			app.dirty = true;
			updateWindowTitle(app);
			app.status = "Terrain fitted to reference ground bounds";
			if (repairedThreeLayerTriangles > 0)
			{
				app.status += " (repaired " + std::to_string(repairedThreeLayerTriangles) + " three-layer triangle" +
				              (repairedThreeLayerTriangles == 1 ? "" : "s") + ")";
			}
		}
		else
		{
			applyTerrainSize(app);
			fitCamera(app);
			app.status = "Terrain reset";
		}
	}

	void applyTerrainMaxHeight(AppState& app)
	{
		pushUndo(app);
		app.terrain.setMaxHeight(app.terrainMaxHeight);
		syncTerrainFields(app);
		app.modifierPreviewDirty = true;
		app.dirty = true;
		updateWindowTitle(app);
		app.status = "Applied maximum terrain height";
	}

	void flipTerrainX(AppState& app)
	{
		pushUndo(app);
		app.terrain.flipX();
		app.modifierPreviewDirty = true;
		app.dirty = true;
		updateWindowTitle(app);
		app.status = "Flipped terrain on X";
	}

	void flipTerrainY(AppState& app)
	{
		pushUndo(app);
		app.terrain.flipY();
		app.modifierPreviewDirty = true;
		app.dirty = true;
		updateWindowTitle(app);
		app.status = "Flipped terrain on Y";
	}

	void mirrorTerrainX(AppState& app, bool enlarge)
	{
		pushUndo(app);
		app.terrain.mirrorX(enlarge);
		const int repairedThreeLayerTriangles = repairTerrainThreeLayerTriangles(app.terrain);
		syncTerrainFields(app);
		app.modifierPreviewDirty = true;
		app.dirty = true;
		updateWindowTitle(app);
		app.status = enlarge ? "Mirrored terrain on X and enlarged" : "Mirrored terrain on X";
		if (repairedThreeLayerTriangles > 0)
		{
			app.status += " (repaired " + std::to_string(repairedThreeLayerTriangles) + " three-layer triangle" +
			              (repairedThreeLayerTriangles == 1 ? "" : "s") + ")";
		}
	}

	void mirrorTerrainY(AppState& app, bool enlarge)
	{
		pushUndo(app);
		app.terrain.mirrorY(enlarge);
		const int repairedThreeLayerTriangles = repairTerrainThreeLayerTriangles(app.terrain);
		syncTerrainFields(app);
		app.modifierPreviewDirty = true;
		app.dirty = true;
		updateWindowTitle(app);
		app.status = enlarge ? "Mirrored terrain on Y and enlarged" : "Mirrored terrain on Y";
		if (repairedThreeLayerTriangles > 0)
		{
			app.status += " (repaired " + std::to_string(repairedThreeLayerTriangles) + " three-layer triangle" +
			              (repairedThreeLayerTriangles == 1 ? "" : "s") + ")";
		}
	}

	void clearExcludedTriangles(AppState& app)
	{
		pushUndo(app);
		app.terrain.clearExcludedTriangles();
		app.dirty = true;
		updateWindowTitle(app);
		app.status = "Cleared excluded triangles";
	}

	void applyTerrainViewMode(AppState& app)
	{
		if (app.terrainViewMode == 0)
		{
			app.texturedPreview = true;
			app.terrainWireframe = false;
			app.terrainUnlit = false;
		}
		else if (app.terrainViewMode == 1)
		{
			app.texturedPreview = false;
			app.terrainWireframe = false;
			app.terrainUnlit = false;
		}
		else if (app.terrainViewMode == 2)
		{
			app.texturedPreview = false;
			app.terrainWireframe = false;
			app.terrainUnlit = true;
		}
		else
		{
			app.texturedPreview = false;
			app.terrainWireframe = true;
			app.terrainUnlit = true;
		}
	}

	std::vector<std::filesystem::path> preferencesPaths()
	{
		std::vector<std::filesystem::path> paths;
		const char* appData = std::getenv("APPDATA");
		if (appData != nullptr && appData[0] != '\0')
		{
			paths.push_back(std::filesystem::path(appData) / "EasyGen" / "preferences.txt");
		}
		const char* localAppData = std::getenv("LOCALAPPDATA");
		if (localAppData != nullptr && localAppData[0] != '\0')
		{
			paths.push_back(std::filesystem::path(localAppData) / "EasyGen" / "preferences.txt");
		}
		char* basePath = SDL_GetBasePath();
		if (basePath != nullptr)
		{
			paths.push_back(std::filesystem::path(basePath) / "easygen_preferences.txt");
			SDL_free(basePath);
		}
		paths.push_back(std::filesystem::current_path() / "easygen_preferences.txt");
		return paths;
	}

	void loadPreferences(AppState& app)
	{
		std::ifstream file;
		for (const std::filesystem::path& path : preferencesPaths())
		{
			file.open(path);
			if (file)
			{
				break;
			}
			file.clear();
		}
		if (!file)
		{
			return;
		}
		std::string line;
		while (std::getline(file, line))
		{
			const std::size_t equals = line.find('=');
			if (equals == std::string::npos)
			{
				continue;
			}
			const std::string key = trimString(line.substr(0, equals));
			const std::string value = trimString(line.substr(equals + 1));
			if (key == "flySpeed") app.flySpeed = static_cast<float>(std::atof(value.c_str()));
			else if (key == "playerHeight") app.playerHeight = static_cast<float>(std::atof(value.c_str()));
			else if (key == "slopeThreshold") app.slopeThreshold = static_cast<float>(std::atof(value.c_str()));
			else if (key == "undoLimit") app.undoLimit = std::clamp(std::atoi(value.c_str()), 1, 256);
			else if (key == "viewMode") app.terrainViewMode = std::clamp(std::atoi(value.c_str()), 0, 3);
			else if (key == "culling") app.viewCulling = std::atoi(value.c_str()) != 0;
			else if (key == "smooth") app.terrainSmoothShading = std::atoi(value.c_str()) != 0;
			else if (key == "axes") app.showAxes = std::atoi(value.c_str()) != 0;
			else if (key == "grid") app.showGrid = std::atoi(value.c_str()) != 0;
			else if (key == "gridStep") app.gridStep = std::clamp(static_cast<float>(std::atof(value.c_str())), 1.0f, 8192.0f);
			else if (key == "gridColor")
			{
				float red = 0.0f, green = 0.0f, blue = 0.0f;
				if (std::sscanf(value.c_str(), "%f,%f,%f", &red, &green, &blue) == 3)
				{
					app.gridColor = { std::clamp(red, 0.0f, 1.0f), std::clamp(green, 0.0f, 1.0f), std::clamp(blue, 0.0f, 1.0f) };
				}
			}
			else if (key == "steep") app.showSteepTriangles = std::atoi(value.c_str()) != 0;
			else if (key == "excluded") app.showExcludedTriangles = std::atoi(value.c_str()) != 0;
			else if (key == "quadFrame") app.terrainQuadFrame = std::atoi(value.c_str()) != 0;
			else if (key == "triFrame") app.terrainTriFrame = std::atoi(value.c_str()) != 0;
			else if (key == "playerCamera") app.playerCamera = std::atoi(value.c_str()) != 0;
			else if (key == "recent") app.recentProjects.push_back(value);
			else if (key == "theme") app.theme = std::clamp(std::atoi(value.c_str()), 0, 4);
			else if (key == "uiScale") app.uiScale = std::clamp(static_cast<float>(std::atof(value.c_str())), 0.75f, 2.0f);
			else if (key == "sculptTool") app.sculptTool = std::clamp(std::atoi(value.c_str()), 0, 12);
			else if (key == "brushRadius") app.brushRadius = std::clamp(static_cast<float>(std::atof(value.c_str())), 16.0f, 8192.0f);
			else if (key == "brushStrength") app.brushStrength = std::clamp(static_cast<float>(std::atof(value.c_str())), 0.1f, 8.0f);
			else if (key == "brushFalloff") app.brushFalloff = std::clamp(static_cast<float>(std::atof(value.c_str())), 0.25f, 4.0f);
			else if (key == "brushInvert") app.brushInvert = std::atoi(value.c_str()) != 0;
			else if (key == "flattenUseCursorHeight") app.flattenUseCursorHeight = std::atoi(value.c_str()) != 0;
			else if (key == "flattenHeight") app.flattenHeight = static_cast<float>(std::atof(value.c_str()));
			else if (key == "brushSymmetry") app.brushSymmetry = std::clamp(std::atoi(value.c_str()), 0, 3);
			else if (key == "brushMaskHeight") app.brushMaskHeight = std::atoi(value.c_str()) != 0;
			else if (key == "brushMaskMin") app.brushMaskMin = std::clamp(static_cast<float>(std::atof(value.c_str())), -65536.0f, 65536.0f);
			else if (key == "brushMaskMax") app.brushMaskMax = std::clamp(static_cast<float>(std::atof(value.c_str())), -65536.0f, 65536.0f);
			else if (key == "brushMaskSlope") app.brushMaskSlope = std::atoi(value.c_str()) != 0;
			else if (key == "brushSlopeMin") app.brushSlopeMin = std::clamp(static_cast<float>(std::atof(value.c_str())), 0.0f, 90.0f);
			else if (key == "brushSlopeMax") app.brushSlopeMax = std::clamp(static_cast<float>(std::atof(value.c_str())), 0.0f, 90.0f);
			else if (key == "brushTerraceStep") app.brushTerraceStep = std::clamp(static_cast<float>(std::atof(value.c_str())), 1.0f, 2048.0f);
			else if (key == "paintSoftness") app.paintSoftness = std::clamp(static_cast<float>(std::atof(value.c_str())), 0.0f, 1.0f);
			else if (key == "brushStabilizer") app.brushStabilizer = std::clamp(static_cast<float>(std::atof(value.c_str())), 0.0f, 0.95f);
			else if (key == "brushPreset") app.brushPresetIndex = std::clamp(std::atoi(value.c_str()), 0, 5);
			else if (key == "planterScaleMode") app.planterScaleMode = std::clamp(std::atoi(value.c_str()), 0, 1);
			else if (key == "planterScaleSingle") app.planterScaleSingle = std::clamp(static_cast<float>(std::atof(value.c_str())), 0.05f, 10.0f);
			else if (key == "planterScaleMin") app.planterScaleMin = std::clamp(static_cast<float>(std::atof(value.c_str())), 0.05f, 10.0f);
			else if (key == "planterScaleMax") app.planterScaleMax = std::clamp(static_cast<float>(std::atof(value.c_str())), 0.05f, 10.0f);
			else if (key == "planterRandomYaw") app.planterRandomYaw = std::atoi(value.c_str()) != 0;
			else if (key == "planterRadius") app.planterRadius = std::clamp(static_cast<float>(std::atof(value.c_str())), 32.0f, 4096.0f);
			else if (key == "planterDensity") app.planterDensity = std::clamp(static_cast<float>(std::atof(value.c_str())), 1.0f, 100.0f);
			else if (key == "planterSpacing") app.planterSpacing = std::clamp(static_cast<float>(std::atof(value.c_str())), 0.0f, 2048.0f);
			else if (key == "planterMaxSlope") app.planterMaxSlope = std::clamp(static_cast<float>(std::atof(value.c_str())), 0.0f, 90.0f);
		}
		if (app.recentProjects.size() > 10)
		{
			app.recentProjects.resize(10);
		}
		applyTerrainViewMode(app);
	}

	void savePreferences(const AppState& app)
	{
		std::ofstream file;
		for (const std::filesystem::path& path : preferencesPaths())
		{
			std::error_code code;
			std::filesystem::create_directories(path.parent_path(), code);
			file.open(path, std::ios::binary | std::ios::trunc);
			if (file)
			{
				break;
			}
			file.clear();
		}
		if (!file)
		{
			return;
		}
		file << "flySpeed=" << app.flySpeed << '\n';
		file << "playerHeight=" << app.playerHeight << '\n';
		file << "slopeThreshold=" << app.slopeThreshold << '\n';
		file << "undoLimit=" << app.undoLimit << '\n';
		file << "viewMode=" << app.terrainViewMode << '\n';
		file << "culling=" << (app.viewCulling ? 1 : 0) << '\n';
		file << "smooth=" << (app.terrainSmoothShading ? 1 : 0) << '\n';
		file << "axes=" << (app.showAxes ? 1 : 0) << '\n';
		file << "grid=" << (app.showGrid ? 1 : 0) << '\n';
		file << "gridStep=" << app.gridStep << '\n';
		file << "gridColor=" << app.gridColor[0] << ',' << app.gridColor[1] << ',' << app.gridColor[2] << '\n';
		file << "steep=" << (app.showSteepTriangles ? 1 : 0) << '\n';
		file << "excluded=" << (app.showExcludedTriangles ? 1 : 0) << '\n';
		file << "quadFrame=" << (app.terrainQuadFrame ? 1 : 0) << '\n';
		file << "triFrame=" << (app.terrainTriFrame ? 1 : 0) << '\n';
		file << "playerCamera=" << (app.playerCamera ? 1 : 0) << '\n';
		for (const std::string& recent : app.recentProjects)
		{
			file << "recent=" << recent << '\n';
		}
		file << "theme=" << app.theme << '\n';
		file << "uiScale=" << app.uiScale << '\n';
		file << "sculptTool=" << app.sculptTool << '\n';
		file << "brushRadius=" << app.brushRadius << '\n';
		file << "brushStrength=" << app.brushStrength << '\n';
		file << "brushFalloff=" << app.brushFalloff << '\n';
		file << "brushInvert=" << (app.brushInvert ? 1 : 0) << '\n';
		file << "flattenUseCursorHeight=" << (app.flattenUseCursorHeight ? 1 : 0) << '\n';
		file << "flattenHeight=" << app.flattenHeight << '\n';
		file << "brushSymmetry=" << app.brushSymmetry << '\n';
		file << "brushMaskHeight=" << (app.brushMaskHeight ? 1 : 0) << '\n';
		file << "brushMaskMin=" << app.brushMaskMin << '\n';
		file << "brushMaskMax=" << app.brushMaskMax << '\n';
		file << "brushMaskSlope=" << (app.brushMaskSlope ? 1 : 0) << '\n';
		file << "brushSlopeMin=" << app.brushSlopeMin << '\n';
		file << "brushSlopeMax=" << app.brushSlopeMax << '\n';
		file << "brushTerraceStep=" << app.brushTerraceStep << '\n';
		file << "paintSoftness=" << app.paintSoftness << '\n';
		file << "brushStabilizer=" << app.brushStabilizer << '\n';
		file << "brushPreset=" << app.brushPresetIndex << '\n';
		file << "planterScaleMode=" << app.planterScaleMode << '\n';
		file << "planterScaleSingle=" << app.planterScaleSingle << '\n';
		file << "planterScaleMin=" << app.planterScaleMin << '\n';
		file << "planterScaleMax=" << app.planterScaleMax << '\n';
		file << "planterRandomYaw=" << (app.planterRandomYaw ? 1 : 0) << '\n';
		file << "planterRadius=" << app.planterRadius << '\n';
		file << "planterDensity=" << app.planterDensity << '\n';
		file << "planterSpacing=" << app.planterSpacing << '\n';
		file << "planterMaxSlope=" << app.planterMaxSlope << '\n';
	}

	void applyTheme(AppState& app)
	{
		ImGuiStyle& style = ImGui::GetStyle();
		if (app.theme == 1 || app.theme == 4)
		{
			ImGui::StyleColorsLight();
		}
		else
		{
			ImGui::StyleColorsDark();
		}
		style.WindowRounding = 6.0f;
		style.FrameRounding = 4.0f;
		style.GrabRounding = 4.0f;
		style.TabRounding = 4.0f;
		style.WindowBorderSize = 1.0f;
		style.ChildBorderSize = 1.0f;
		style.PopupBorderSize = 1.0f;
		style.FrameBorderSize = 0.0f;
		if (app.theme == 2)
		{
			style.Colors[ImGuiCol_WindowBg] = ImVec4(0.05f, 0.08f, 0.13f, 0.98f);
			style.Colors[ImGuiCol_ChildBg] = ImVec4(0.06f, 0.09f, 0.15f, 0.96f);
			style.Colors[ImGuiCol_PopupBg] = ImVec4(0.07f, 0.10f, 0.17f, 0.98f);
			style.Colors[ImGuiCol_Header] = ImVec4(0.14f, 0.24f, 0.39f, 1.0f);
			style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.20f, 0.34f, 0.53f, 1.0f);
			style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.24f, 0.42f, 0.66f, 1.0f);
			style.Colors[ImGuiCol_Button] = ImVec4(0.12f, 0.21f, 0.34f, 1.0f);
			style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.18f, 0.31f, 0.49f, 1.0f);
			style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.24f, 0.41f, 0.64f, 1.0f);
			style.Colors[ImGuiCol_FrameBg] = ImVec4(0.08f, 0.12f, 0.20f, 1.0f);
			style.Colors[ImGuiCol_Tab] = ImVec4(0.10f, 0.16f, 0.27f, 1.0f);
			style.Colors[ImGuiCol_TabHovered] = ImVec4(0.18f, 0.31f, 0.49f, 1.0f);
			style.Colors[ImGuiCol_TabSelected] = ImVec4(0.16f, 0.27f, 0.43f, 1.0f);
		}
		else if (app.theme == 3)
		{
			style.Colors[ImGuiCol_WindowBg] = ImVec4(0.11f, 0.08f, 0.06f, 0.98f);
			style.Colors[ImGuiCol_ChildBg] = ImVec4(0.14f, 0.10f, 0.07f, 0.96f);
			style.Colors[ImGuiCol_PopupBg] = ImVec4(0.15f, 0.11f, 0.08f, 0.98f);
			style.Colors[ImGuiCol_Text] = ImVec4(0.96f, 0.92f, 0.86f, 1.0f);
			style.Colors[ImGuiCol_Header] = ImVec4(0.34f, 0.22f, 0.12f, 1.0f);
			style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.46f, 0.30f, 0.16f, 1.0f);
			style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.58f, 0.38f, 0.20f, 1.0f);
			style.Colors[ImGuiCol_Button] = ImVec4(0.27f, 0.18f, 0.10f, 1.0f);
			style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.39f, 0.26f, 0.14f, 1.0f);
			style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.50f, 0.33f, 0.17f, 1.0f);
			style.Colors[ImGuiCol_FrameBg] = ImVec4(0.18f, 0.13f, 0.09f, 1.0f);
			style.Colors[ImGuiCol_Tab] = ImVec4(0.20f, 0.14f, 0.09f, 1.0f);
			style.Colors[ImGuiCol_TabHovered] = ImVec4(0.36f, 0.24f, 0.13f, 1.0f);
			style.Colors[ImGuiCol_TabSelected] = ImVec4(0.29f, 0.20f, 0.11f, 1.0f);
		}
		else if (app.theme == 4)
		{
			// Windows XP Luna-inspired palette.
			const ImVec4 lunaBlue(0.0f, 0.329f, 0.890f, 1.0f);
			const ImVec4 lunaMidBlue(0.227f, 0.431f, 0.647f, 1.0f);
			const ImVec4 beige(0.925f, 0.914f, 0.847f, 1.0f);
			const ImVec4 beigeLight(0.969f, 0.961f, 0.933f, 1.0f);
			const ImVec4 beigeDark(0.839f, 0.827f, 0.773f, 1.0f);

			style.WindowRounding = 4.0f;
			style.FrameRounding = 2.0f;
			style.GrabRounding = 2.0f;
			style.TabRounding = 2.0f;
			style.FrameBorderSize = 1.0f;

			style.Colors[ImGuiCol_Text] = ImVec4(0.0f, 0.0f, 0.0f, 1.0f);
			style.Colors[ImGuiCol_TextDisabled] = ImVec4(0.50f, 0.50f, 0.50f, 1.0f);
			style.Colors[ImGuiCol_WindowBg] = beige;
			style.Colors[ImGuiCol_ChildBg] = beigeLight;
			style.Colors[ImGuiCol_PopupBg] = beigeLight;
			style.Colors[ImGuiCol_Border] = ImVec4(0.55f, 0.54f, 0.50f, 1.0f);
			style.Colors[ImGuiCol_BorderShadow] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
			style.Colors[ImGuiCol_FrameBg] = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
			style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(1.0f, 1.0f, 0.88f, 1.0f);
			style.Colors[ImGuiCol_FrameBgActive] = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
			style.Colors[ImGuiCol_TitleBg] = ImVec4(0.70f, 0.81f, 0.94f, 1.0f);
			style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.55f, 0.72f, 0.93f, 1.0f);
			style.Colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.75f, 0.84f, 0.94f, 1.0f);
			style.Colors[ImGuiCol_MenuBarBg] = beige;
			style.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0.94f, 0.93f, 0.88f, 1.0f);
			style.Colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.78f, 0.76f, 0.70f, 1.0f);
			style.Colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.68f, 0.66f, 0.60f, 1.0f);
			style.Colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.58f, 0.56f, 0.50f, 1.0f);
			style.Colors[ImGuiCol_CheckMark] = ImVec4(0.0f, 0.25f, 0.70f, 1.0f);
			style.Colors[ImGuiCol_SliderGrab] = lunaMidBlue;
			style.Colors[ImGuiCol_SliderGrabActive] = lunaBlue;
			style.Colors[ImGuiCol_Button] = ImVec4(0.93f, 0.92f, 0.86f, 1.0f);
			style.Colors[ImGuiCol_ButtonHovered] = ImVec4(1.0f, 0.98f, 0.88f, 1.0f);
			style.Colors[ImGuiCol_ButtonActive] = beigeDark;
			style.Colors[ImGuiCol_Header] = ImVec4(0.72f, 0.83f, 0.96f, 1.0f);
			style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.82f, 0.90f, 0.98f, 1.0f);
			style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.62f, 0.76f, 0.93f, 1.0f);
			style.Colors[ImGuiCol_Separator] = ImVec4(0.65f, 0.64f, 0.59f, 1.0f);
			style.Colors[ImGuiCol_SeparatorHovered] = lunaMidBlue;
			style.Colors[ImGuiCol_SeparatorActive] = lunaBlue;
			style.Colors[ImGuiCol_ResizeGrip] = ImVec4(0.72f, 0.83f, 0.96f, 0.50f);
			style.Colors[ImGuiCol_ResizeGripHovered] = lunaMidBlue;
			style.Colors[ImGuiCol_ResizeGripActive] = lunaBlue;
			style.Colors[ImGuiCol_Tab] = ImVec4(0.89f, 0.88f, 0.82f, 1.0f);
			style.Colors[ImGuiCol_TabHovered] = ImVec4(1.0f, 0.96f, 0.85f, 1.0f);
			style.Colors[ImGuiCol_TabSelected] = ImVec4(1.0f, 0.99f, 0.94f, 1.0f);
			style.Colors[ImGuiCol_TabSelectedOverline] = lunaBlue;
			style.Colors[ImGuiCol_TabDimmed] = ImVec4(0.85f, 0.84f, 0.78f, 1.0f);
			style.Colors[ImGuiCol_TabDimmedSelected] = ImVec4(0.95f, 0.94f, 0.89f, 1.0f);
			style.Colors[ImGuiCol_TabDimmedSelectedOverline] = lunaMidBlue;
			style.Colors[ImGuiCol_PlotLines] = lunaMidBlue;
			style.Colors[ImGuiCol_PlotLinesHovered] = lunaBlue;
			style.Colors[ImGuiCol_PlotHistogram] = lunaMidBlue;
			style.Colors[ImGuiCol_PlotHistogramHovered] = lunaBlue;
			style.Colors[ImGuiCol_TextSelectedBg] = ImVec4(0.19f, 0.42f, 0.77f, 0.35f);
			style.Colors[ImGuiCol_DragDropTarget] = ImVec4(1.0f, 0.60f, 0.0f, 1.0f);
			style.Colors[ImGuiCol_NavCursor] = lunaBlue;
			style.Colors[ImGuiCol_NavWindowingHighlight] = ImVec4(1.0f, 1.0f, 1.0f, 0.70f);
			style.Colors[ImGuiCol_NavWindowingDimBg] = ImVec4(0.80f, 0.80f, 0.80f, 0.20f);
			style.Colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.35f);
			style.Colors[ImGuiCol_TableHeaderBg] = ImVec4(0.88f, 0.87f, 0.80f, 1.0f);
			style.Colors[ImGuiCol_TableBorderStrong] = ImVec4(0.65f, 0.64f, 0.59f, 1.0f);
			style.Colors[ImGuiCol_TableBorderLight] = ImVec4(0.82f, 0.81f, 0.75f, 1.0f);
			style.Colors[ImGuiCol_TableRowBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
			style.Colors[ImGuiCol_TableRowBgAlt] = ImVec4(0.0f, 0.0f, 0.0f, 0.03f);
		}
		ImGui::GetIO().FontDefault = app.theme == 4 ? app.xpFont : nullptr;
	}

	void applyUiScale(AppState& app)
	{
		app.uiScale = std::clamp(app.uiScale, 0.75f, 2.0f);
		ImGui::GetStyle().FontScaleMain = app.uiScale;
	}

	void posterizeHeights(AppState& app)
	{
		app.posterizeLevels = std::clamp(app.posterizeLevels, 2, 256);
		pushUndo(app);
		std::string error;
		if (!easygen::posterizeTerrain(app.terrain, app.material, app.posterizeLevels, error))
		{
			app.undoStack.pop_back();
			showError(app, error);
			app.status = "Posterize failed: " + error;
			return;
		}
		const int repairedThreeLayerTriangles = repairTerrainThreeLayerTriangles(app.terrain);
		app.activeLayer = std::clamp(app.activeLayer, 0, static_cast<int>(app.material.layers.size()) - 1);
		app.modifierPreview = false;
		app.previewTerrain = easygen::Terrain{};
		syncLayerBuffers(app);
		reloadTextures(app);
		app.dirty = true;
		updateWindowTitle(app);
		app.status = "Posterized terrain into " + std::to_string(app.posterizeLevels) + " height levels";
		if (repairedThreeLayerTriangles > 0)
		{
			app.status += " (repaired " + std::to_string(repairedThreeLayerTriangles) + " three-layer triangle" +
			              (repairedThreeLayerTriangles == 1 ? "" : "s") + ")";
		}
	}

	std::string modelExportPath(const AppState& app, const std::string& path)
	{
		return easygen::normalizeModelExportPath(path, app.textureRoot);
	}

	int addModelAsset(AppState& app, const std::string& path, std::string& error)
	{
		const std::string exportPath = modelExportPath(app, path);
		for (std::size_t i = 0; i < app.modelAssets.size(); ++i)
		{
			if (app.modelAssets[i].path == exportPath)
			{
				// A model that was missing when a project was opened is kept as a
				// placeholder. Loading the same export path again relinks it.
				if (!app.modelAssets[i].model.surfaces.empty())
				{
					return static_cast<int>(i);
				}
				if (!app.modelAssets[i].model.load(path, error))
				{
					return -1;
				}
				app.modelAssets[i].sourcePath = path;
				app.modelAssets[i].name = std::filesystem::path(path).filename().string();
				return static_cast<int>(i);
			}
		}
		ModelAsset asset;
		asset.path = exportPath;
		asset.sourcePath = path;
		asset.name = std::filesystem::path(path).filename().string();
		if (!asset.model.load(path, error))
		{
			return -1;
		}
		app.modelAssets.push_back(std::move(asset));
		return static_cast<int>(app.modelAssets.size()) - 1;
	}

	void addModelInstance(AppState& app, int assetIndex)
	{
		if (assetIndex < 0 || assetIndex >= static_cast<int>(app.modelAssets.size()))
		{
			return;
		}
		ModelInstance instance;
		instance.assetIndex = assetIndex;
		const double x = (app.terrain.minX() + app.terrain.maxX()) * 0.5;
		const double y = (app.terrain.minY() + app.terrain.maxY()) * 0.5;
		instance.origin = { x, y, app.terrain.heightAt(x, y) };
		pushUndo(app);
		app.modelInstances.push_back(instance);
		app.selectedModelInstance = static_cast<int>(app.modelInstances.size()) - 1;
		app.dirty = true;
		updateWindowTitle(app);
	}

	void loadModelInteractive(AppState& app)
	{
		const std::string path = openFileDialog(
			"Load MD3 model",
			"MD3 model (*.md3)\0*.md3\0All files (*.*)\0*.*\0",
			"md3");
		if (path.empty())
		{
			return;
		}
		bool wasPlaceholder = false;
		{
			const std::string exportPath = modelExportPath(app, path);
			for (const ModelAsset& asset : app.modelAssets)
			{
				if (asset.path == exportPath && asset.model.surfaces.empty())
				{
					wasPlaceholder = true;
					break;
				}
			}
		}
		std::string error;
		const int assetIndex = addModelAsset(app, path, error);
		if (assetIndex < 0)
		{
			showError(app, error);
			app.status = "Failed to load model: " + error;
			return;
		}
		if (!app.planterMode && !wasPlaceholder)
		{
			addModelInstance(app, assetIndex);
		}
		setPlanterAssetSelected(app, assetIndex, true);
		app.status = "Loaded model: " + app.modelAssets[static_cast<std::size_t>(assetIndex)].name;
	}

	void loadMdfInteractive(AppState& app)
	{
		const std::string path = openFileDialog(
			"Load EasyGen modifier",
			"EasyGen modifier (*.mdf)\0*.mdf\0All files (*.*)\0*.*\0",
			"mdf");
		if (path.empty())
		{
			return;
		}
		auto program = std::make_shared<easygen::MdfProgram>();
		std::string error;
		if (!easygen::loadMdf(path, *program, error))
		{
			showError(app, error);
			app.status = "Failed to load MDF: " + error;
			return;
		}
		app.modifier.program = std::move(program);
		app.modifier.type = easygen::TerrainModifierType::Mdf;
		app.modifier.mode = app.modifier.program->modeAdd
			? easygen::TerrainModifierMode::Add
			: (app.modifier.program->modeCompare ? easygen::TerrainModifierMode::Compare : easygen::TerrainModifierMode::Replace);
		if (app.modifier.radius <= 0.0)
		{
			app.modifier.radius = 512.0;
		}
		modifierEdited(app);
		app.status = "Loaded MDF: " + app.modifier.program->name;
	}

	std::string lowerString(std::string value)
	{
		for (char& c : value)
		{
			if (c >= 'A' && c <= 'Z')
			{
				c = static_cast<char>(c - 'A' + 'a');
			}
		}
		return value;
	}

	void clearTextureBrowserThumbnails(AppState& app)
	{
		for (auto& thumbnail : app.textureBrowser.thumbnails)
		{
			if (thumbnail.second != 0)
			{
				glDeleteTextures(1, &thumbnail.second);
			}
		}
		app.textureBrowser.thumbnails.clear();
		app.textureBrowser.thumbnailLastUsed.clear();
		app.textureBrowser.missingThumbnails.clear();
	}

	GLuint textureBrowserThumbnail(AppState& app, const std::string& name)
	{
		const auto cached = app.textureBrowser.thumbnails.find(name);
		if (cached != app.textureBrowser.thumbnails.end())
		{
			app.textureBrowser.thumbnailLastUsed[name] = ImGui::GetFrameCount();
			return cached->second;
		}
		if (app.textureBrowser.missingThumbnails.find(name) != app.textureBrowser.missingThumbnails.end())
		{
			return 0;
		}
		const int currentFrame = ImGui::GetFrameCount();
		if (app.textureBrowser.thumbnails.size() >= 512)
		{
			auto oldest = app.textureBrowser.thumbnails.end();
			int oldestFrame = std::numeric_limits<int>::max();
			for (auto it = app.textureBrowser.thumbnails.begin(); it != app.textureBrowser.thumbnails.end(); ++it)
			{
				const auto used = app.textureBrowser.thumbnailLastUsed.find(it->first);
				const int frame = used != app.textureBrowser.thumbnailLastUsed.end() ? used->second : 0;
				if (frame < oldestFrame)
				{
					oldestFrame = frame;
					oldest = it;
				}
			}
			if (oldest == app.textureBrowser.thumbnails.end() || oldestFrame >= currentFrame)
			{
				return 0;
			}
			if (oldest->second != 0)
			{
				glDeleteTextures(1, &oldest->second);
			}
			app.textureBrowser.thumbnailLastUsed.erase(oldest->first);
			app.textureBrowser.thumbnails.erase(oldest);
		}
		const auto image = app.textureLibrary.load(name);
		if (!image)
		{
			app.textureBrowser.missingThumbnails.insert(name);
			return 0;
		}
		constexpr int thumbnailSize = 128;
		std::vector<unsigned char> pixels(static_cast<std::size_t>(thumbnailSize) * static_cast<std::size_t>(thumbnailSize) * 4);
		for (int y = 0; y < thumbnailSize; ++y)
		{
			const int sourceY = std::min(image->height - 1, y * image->height / thumbnailSize);
			for (int x = 0; x < thumbnailSize; ++x)
			{
				const int sourceX = std::min(image->width - 1, x * image->width / thumbnailSize);
				const std::size_t source = (static_cast<std::size_t>(sourceY) * static_cast<std::size_t>(image->width) + static_cast<std::size_t>(sourceX)) * 4;
				const std::size_t target = (static_cast<std::size_t>(y) * static_cast<std::size_t>(thumbnailSize) + static_cast<std::size_t>(x)) * 4;
				pixels[target + 0] = image->rgba[source + 0];
				pixels[target + 1] = image->rgba[source + 1];
				pixels[target + 2] = image->rgba[source + 2];
				pixels[target + 3] = image->rgba[source + 3];
			}
		}
		GLuint texture = 0;
		glGenTextures(1, &texture);
		glBindTexture(GL_TEXTURE_2D, texture);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, thumbnailSize, thumbnailSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
		glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
		app.textureBrowser.thumbnails.emplace(name, texture);
		app.textureBrowser.thumbnailLastUsed[name] = currentFrame;
		return texture;
	}

	std::vector<unsigned char> renderModelThumbnail(AppState& app, const easygen::Md3Model& model)
	{
		constexpr int size = 128;
		std::vector<unsigned char> pixels(static_cast<std::size_t>(size) * static_cast<std::size_t>(size) * 4);
		for (std::size_t i = 0; i < pixels.size(); i += 4)
		{
			pixels[i + 0] = 28;
			pixels[i + 1] = 32;
			pixels[i + 2] = 38;
			pixels[i + 3] = 255;
		}
		if (model.surfaces.empty())
		{
			return {};
		}
		constexpr double pi = 3.14159265358979323846;
		const double yaw = 35.0 * pi / 180.0;
		const double pitch = 22.0 * pi / 180.0;
		const double cy = std::cos(yaw);
		const double sy = std::sin(yaw);
		const double cp = std::cos(pitch);
		const double sp = std::sin(pitch);
		auto transform = [&](const easygen::Md3Vertex& vertex, double& x, double& y, double& z) {
			const double x1 = vertex.x * cy - vertex.y * sy;
			const double y1 = vertex.x * sy + vertex.y * cy;
			const double z1 = vertex.z;
			x = x1;
			y = y1 * cp + z1 * sp;
			z = -y1 * sp + z1 * cp;
		};
		double minX = std::numeric_limits<double>::max();
		double maxX = std::numeric_limits<double>::lowest();
		double minY = std::numeric_limits<double>::max();
		double maxY = std::numeric_limits<double>::lowest();
		bool anyVertex = false;
		for (const easygen::Md3Surface& surface : model.surfaces)
		{
			for (const easygen::Md3Vertex& vertex : surface.vertices)
			{
				double x = 0.0;
				double y = 0.0;
				double z = 0.0;
				transform(vertex, x, y, z);
				minX = std::min(minX, x);
				maxX = std::max(maxX, x);
				minY = std::min(minY, y);
				maxY = std::max(maxY, y);
				anyVertex = true;
			}
		}
		if (!anyVertex)
		{
			return {};
		}
		const double extent = std::max(maxX - minX, maxY - minY);
		const double scale = extent > 1e-9 ? 0.82 * static_cast<double>(size) / extent : 1.0;
		const double centerX = (minX + maxX) * 0.5;
		const double centerY = (minY + maxY) * 0.5;
		std::vector<float> depthBuffer(static_cast<std::size_t>(size) * static_cast<std::size_t>(size), -1.0e30f);
		for (const easygen::Md3Surface& surface : model.surfaces)
		{
			const auto texture = app.textureLibrary.load(surface.shader);
			for (const easygen::Md3Triangle& triangle : surface.triangles)
			{
				const int indices[3] = { triangle.a, triangle.b, triangle.c };
				bool valid = true;
				for (const int index : indices)
				{
					if (index < 0 || index >= static_cast<int>(surface.vertices.size()))
					{
						valid = false;
					}
				}
				if (!valid)
				{
					continue;
				}
				const easygen::Md3Vertex* vertices[3] = {
					&surface.vertices[static_cast<std::size_t>(indices[0])],
					&surface.vertices[static_cast<std::size_t>(indices[1])],
					&surface.vertices[static_cast<std::size_t>(indices[2])]
				};
				double px[3];
				double py[3];
				double pz[3];
				double u[3];
				double v[3];
				for (int i = 0; i < 3; ++i)
				{
					double x = 0.0;
					double y = 0.0;
					double z = 0.0;
					transform(*vertices[i], x, y, z);
					px[i] = (x - centerX) * scale + static_cast<double>(size) * 0.5;
					py[i] = static_cast<double>(size) * 0.5 - (y - centerY) * scale;
					pz[i] = z;
					u[i] = vertices[i]->s;
					v[i] = vertices[i]->t;
				}
				const double ax = px[1] - px[0];
				const double ay = py[1] - py[0];
				const double az = pz[1] - pz[0];
				const double bx = px[2] - px[0];
				const double by = py[2] - py[0];
				const double bz = pz[2] - pz[0];
				double nx = ay * bz - az * by;
				double ny = az * bx - ax * bz;
				double nz = ax * by - ay * bx;
				const double normalLength = std::sqrt(nx * nx + ny * ny + nz * nz);
				if (normalLength < 1e-12)
				{
					continue;
				}
				nx /= normalLength;
				ny /= normalLength;
				nz /= normalLength;
				const double shade = 0.45 + 0.55 * std::fabs(nx * -0.352 + ny * 0.553 + nz * 0.755);
				const int minPixelX = std::max(0, static_cast<int>(std::floor(std::min({ px[0], px[1], px[2] }))));
				const int maxPixelX = std::min(size - 1, static_cast<int>(std::ceil(std::max({ px[0], px[1], px[2] }))));
				const int minPixelY = std::max(0, static_cast<int>(std::floor(std::min({ py[0], py[1], py[2] }))));
				const int maxPixelY = std::min(size - 1, static_cast<int>(std::ceil(std::max({ py[0], py[1], py[2] }))));
				const double denominator = (py[1] - py[2]) * (px[0] - px[2]) + (px[2] - px[1]) * (py[0] - py[2]);
				if (std::fabs(denominator) < 1e-12)
				{
					continue;
				}
				for (int y = minPixelY; y <= maxPixelY; ++y)
				{
					for (int x = minPixelX; x <= maxPixelX; ++x)
					{
						const double sampleX = static_cast<double>(x) + 0.5;
						const double sampleY = static_cast<double>(y) + 0.5;
						const double w0 = ((py[1] - py[2]) * (sampleX - px[2]) + (px[2] - px[1]) * (sampleY - py[2])) / denominator;
						const double w1 = ((py[2] - py[0]) * (sampleX - px[2]) + (px[0] - px[2]) * (sampleY - py[2])) / denominator;
						const double w2 = 1.0 - w0 - w1;
						if (w0 < -1e-6 || w1 < -1e-6 || w2 < -1e-6)
						{
							continue;
						}
						const double depth = w0 * pz[0] + w1 * pz[1] + w2 * pz[2];
						const std::size_t pixelIndex = static_cast<std::size_t>(y) * static_cast<std::size_t>(size) + static_cast<std::size_t>(x);
						if (depth <= depthBuffer[pixelIndex])
						{
							continue;
						}
						double red = 180.0;
						double green = 180.0;
						double blue = 180.0;
						double alpha = 1.0;
						if (texture && texture->width > 0 && texture->height > 0)
						{
							const double uu = std::clamp(w0 * u[0] + w1 * u[1] + w2 * u[2], 0.0, 1.0);
							const double tt = std::clamp(w0 * v[0] + w1 * v[1] + w2 * v[2], 0.0, 1.0);
							const double vv = 1.0 - tt;
							const int tx = std::clamp(static_cast<int>(uu * static_cast<double>(texture->width)), 0, texture->width - 1);
							const int ty = std::clamp(static_cast<int>(vv * static_cast<double>(texture->height)), 0, texture->height - 1);
							const std::size_t textureIndex = (static_cast<std::size_t>(ty) * static_cast<std::size_t>(texture->width) + static_cast<std::size_t>(tx)) * 4;
							red = texture->rgba[textureIndex + 0];
							green = texture->rgba[textureIndex + 1];
							blue = texture->rgba[textureIndex + 2];
							alpha = static_cast<double>(texture->rgba[textureIndex + 3]) / 255.0;
						}
						if (alpha <= 0.01)
						{
							continue;
						}
						depthBuffer[pixelIndex] = static_cast<float>(depth);
						const std::size_t outputIndex = pixelIndex * 4;
						pixels[outputIndex + 0] = static_cast<unsigned char>(std::clamp(red * shade * alpha + pixels[outputIndex + 0] * (1.0 - alpha), 0.0, 255.0));
						pixels[outputIndex + 1] = static_cast<unsigned char>(std::clamp(green * shade * alpha + pixels[outputIndex + 1] * (1.0 - alpha), 0.0, 255.0));
						pixels[outputIndex + 2] = static_cast<unsigned char>(std::clamp(blue * shade * alpha + pixels[outputIndex + 2] * (1.0 - alpha), 0.0, 255.0));
						pixels[outputIndex + 3] = 255;
					}
				}
			}
		}
		return pixels;
	}

	GLuint uploadModelThumbnail(const std::vector<unsigned char>& pixels)
	{
		if (pixels.empty())
		{
			return 0;
		}
		constexpr int size = 128;
		GLuint texture = 0;
		glGenTextures(1, &texture);
		glBindTexture(GL_TEXTURE_2D, texture);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
		glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
		return texture;
	}

	GLuint modelThumbnail(AppState& app, int assetIndex)
	{
		if (assetIndex < 0 || assetIndex >= static_cast<int>(app.modelAssets.size()))
		{
			return 0;
		}
		const auto cached = app.modelThumbnails.find(assetIndex);
		if (cached != app.modelThumbnails.end())
		{
			return cached->second;
		}
		const easygen::Md3Model& model = app.modelAssets[static_cast<std::size_t>(assetIndex)].model;
		const std::vector<unsigned char> pixels = renderModelThumbnail(app, model);
		const GLuint texture = uploadModelThumbnail(pixels);
		app.modelThumbnails.emplace(assetIndex, texture);
		return texture;
	}

	GLuint modelBrowserThumbnail(AppState& app, const std::string& name)
	{
		const auto cached = app.modelBrowser.thumbnails.find(name);
		if (cached != app.modelBrowser.thumbnails.end())
		{
			app.modelBrowser.thumbnailLastUsed[name] = ImGui::GetFrameCount();
			return cached->second;
		}
		if (app.modelBrowser.missingThumbnails.find(name) != app.modelBrowser.missingThumbnails.end())
		{
			return 0;
		}
		const int currentFrame = ImGui::GetFrameCount();
		if (app.modelBrowser.thumbnails.size() >= 256)
		{
			auto oldest = app.modelBrowser.thumbnails.end();
			int oldestFrame = std::numeric_limits<int>::max();
			for (auto it = app.modelBrowser.thumbnails.begin(); it != app.modelBrowser.thumbnails.end(); ++it)
			{
				const auto used = app.modelBrowser.thumbnailLastUsed.find(it->first);
				const int frame = used != app.modelBrowser.thumbnailLastUsed.end() ? used->second : 0;
				if (frame < oldestFrame)
				{
					oldestFrame = frame;
					oldest = it;
				}
			}
			if (oldest == app.modelBrowser.thumbnails.end() || oldestFrame >= currentFrame)
			{
				return 0;
			}
			if (oldest->second != 0)
			{
				glDeleteTextures(1, &oldest->second);
			}
			app.modelBrowser.thumbnailLastUsed.erase(oldest->first);
			app.modelBrowser.thumbnails.erase(oldest);
		}
		std::vector<unsigned char> data;
		if (!app.textureLibrary.loadModelData(name, data))
		{
			app.modelBrowser.missingThumbnails.insert(name);
			return 0;
		}
		easygen::Md3Model model;
		std::string error;
		if (!model.loadFromMemory(data, name, error))
		{
			app.modelBrowser.missingThumbnails.insert(name);
			return 0;
		}
		const GLuint texture = uploadModelThumbnail(renderModelThumbnail(app, model));
		app.modelBrowser.thumbnails.emplace(name, texture);
		app.modelBrowser.thumbnailLastUsed[name] = currentFrame;
		return texture;
	}

	void assignTextureToActiveLayer(AppState& app, const std::string& texture)
	{
		if (app.activeLayer < 0 || app.activeLayer >= static_cast<int>(app.material.layers.size()))
		{
			return;
		}
		app.material.layers[static_cast<std::size_t>(app.activeLayer)].texture = texture;
		syncLayerBuffers(app);
		reloadTextures(app);
		app.dirty = true;
		updateWindowTitle(app);
		app.status = "Selected texture: " + texture;
	}

	void scanTextures(AppState& app)
	{
		clearTextureBrowserThumbnails(app);
		app.textureBrowser.entries = app.textureLibrary.listTextures();
	}

	void openTextureBrowser(AppState& app)
	{
		app.textureBrowser.open = true;
		app.textureBrowser.openRequested = true;
		app.textureBrowser.scanRequested = true;
	}

	void clearModelBrowserThumbnails(AppState& app)
	{
		for (auto& entry : app.modelBrowser.thumbnails)
		{
			if (entry.second != 0)
			{
				glDeleteTextures(1, &entry.second);
			}
		}
		app.modelBrowser.thumbnails.clear();
		app.modelBrowser.thumbnailLastUsed.clear();
		app.modelBrowser.missingThumbnails.clear();
	}

	void scanModels(AppState& app)
	{
		clearModelBrowserThumbnails(app);
		app.modelBrowser.entries = app.textureLibrary.listModels();
		app.modelBrowser.selected.clear();
	}

	void openModelBrowser(AppState& app)
	{
		app.modelBrowser.open = true;
		app.modelBrowser.openRequested = true;
		app.modelBrowser.scanRequested = true;
	}

	int loadModelFromBrowserEntry(AppState& app, const std::string& name, std::string& error, bool placeInstance)
	{
		const std::string exportPath = modelExportPath(app, name);
		int existing = -1;
		for (std::size_t i = 0; i < app.modelAssets.size(); ++i)
		{
			if (app.modelAssets[i].path == exportPath)
			{
				existing = static_cast<int>(i);
				break;
			}
		}
		if (existing >= 0 && !app.modelAssets[static_cast<std::size_t>(existing)].model.surfaces.empty())
		{
			setPlanterAssetSelected(app, existing, true);
			if (placeInstance)
			{
				addModelInstance(app, existing);
			}
			return existing;
		}
		const bool wasPlaceholder = existing >= 0;
		std::vector<unsigned char> data;
		if (!app.textureLibrary.loadModelData(name, data))
		{
			error = "cannot read model: " + name;
			return -1;
		}
		easygen::Md3Model model;
		if (!model.loadFromMemory(data, name, error))
		{
			return -1;
		}
		if (existing >= 0)
		{
			ModelAsset& asset = app.modelAssets[static_cast<std::size_t>(existing)];
			asset.model = std::move(model);
			asset.sourcePath = name;
			asset.name = std::filesystem::path(name).filename().string();
			setPlanterAssetSelected(app, existing, true);
			if (placeInstance && !wasPlaceholder)
			{
				addModelInstance(app, existing);
			}
			return existing;
		}
		ModelAsset asset;
		asset.path = exportPath;
		asset.sourcePath = name;
		asset.name = std::filesystem::path(name).filename().string();
		asset.model = std::move(model);
		app.modelAssets.push_back(std::move(asset));
		const int assetIndex = static_cast<int>(app.modelAssets.size()) - 1;
		setPlanterAssetSelected(app, assetIndex, true);
		if (placeInstance)
		{
			addModelInstance(app, assetIndex);
		}
		return assetIndex;
	}

	int loadSelectedModels(AppState& app)
	{
		int loaded = 0;
		std::string lastError;
		for (const std::string& name : app.modelBrowser.entries)
		{
			if (app.modelBrowser.selected.find(name) == app.modelBrowser.selected.end())
			{
				continue;
			}
			std::string error;
			const bool placeInstance = !app.planterMode && loaded == 0;
			if (loadModelFromBrowserEntry(app, name, error, placeInstance) >= 0)
			{
				++loaded;
			}
			else
			{
				lastError = error;
			}
		}
		if (loaded > 0)
		{
			app.modelBrowser.selected.clear();
			app.dirty = true;
			updateWindowTitle(app);
			app.status = "Loaded " + std::to_string(loaded) + " model" + (loaded == 1 ? "" : "s");
		}
		else if (!lastError.empty())
		{
			app.status = "Failed to load model: " + lastError;
		}
		return loaded;
	}

	void placeModelAtView(AppState& app, int index)
	{
		if (index < 0 || index >= static_cast<int>(app.modelInstances.size()))
		{
			return;
		}
		easygen::Ray ray{ app.camera.position, app.camera.forward() };
		easygen::Vec3 hit;
		if (app.terrain.raycast(ray, hit))
		{
			pushUndo(app);
			app.modelInstances[static_cast<std::size_t>(index)].origin = hit;
			app.dirty = true;
			updateWindowTitle(app);
			app.status = "Placed model at view center";
		}
	}

	void removeModelInstance(AppState& app)
	{
		if (app.selectedModelInstance < 0 || app.selectedModelInstance >= static_cast<int>(app.modelInstances.size()))
		{
			return;
		}
		pushUndo(app);
		app.modelInstances.erase(app.modelInstances.begin() + app.selectedModelInstance);
		app.selectedModelInstance = std::min(app.selectedModelInstance, static_cast<int>(app.modelInstances.size()) - 1);
		app.dirty = true;
		updateWindowTitle(app);
		app.status = "Removed model";
	}

	bool planterAssetSelected(const AppState& app, int index)
	{
		return std::find(app.planterAssets.begin(), app.planterAssets.end(), index) != app.planterAssets.end();
	}

	void setPlanterAssetSelected(AppState& app, int index, bool selected)
	{
		const auto it = std::find(app.planterAssets.begin(), app.planterAssets.end(), index);
		if (selected && it == app.planterAssets.end())
		{
			app.planterAssets.push_back(index);
		}
		else if (!selected && it != app.planterAssets.end())
		{
			app.planterAssets.erase(it);
		}
	}

	double planterRandom(AppState& app)
	{
		return std::uniform_real_distribution<double>(0.0, 1.0)(app.planterRng);
	}

	bool tryPlantRandom(AppState& app, const easygen::Vec3& center)
	{
		if (app.planterAssets.empty() || !app.terrain.valid())
		{
			return false;
		}
		const double radius = std::max(1.0, static_cast<double>(app.planterRadius));
		const double angle = planterRandom(app) * 6.28318530717958647692;
		const double distance = radius * std::sqrt(planterRandom(app));
		const double x = center.x + std::cos(angle) * distance;
		const double y = center.y + std::sin(angle) * distance;
		if (x < app.terrain.minX() || x > app.terrain.maxX() || y < app.terrain.minY() || y > app.terrain.maxY())
		{
			return false;
		}
		const double spacing = std::max(0.0, static_cast<double>(app.planterSpacing));
		if (spacing > 0.0)
		{
			const double spacingSquared = spacing * spacing;
			for (const ModelInstance& instance : app.modelInstances)
			{
				const double dx = instance.origin.x - x;
				const double dy = instance.origin.y - y;
				if (dx * dx + dy * dy < spacingSquared)
				{
					return false;
				}
			}
		}
		const double sample = std::max(16.0, std::max(app.terrain.cellWidth(), app.terrain.cellHeight()));
		const double dx = app.terrain.heightAt(x + sample, y) - app.terrain.heightAt(x - sample, y);
		const double dy = app.terrain.heightAt(x, y + sample) - app.terrain.heightAt(x, y - sample);
		const double slope = std::atan(std::sqrt(dx * dx + dy * dy) / (2.0 * sample)) * 180.0 / 3.14159265358979323846;
		if (slope > static_cast<double>(app.planterMaxSlope))
		{
			return false;
		}
		const int assetCount = static_cast<int>(app.planterAssets.size());
		const int assetChoice = std::min(assetCount - 1, static_cast<int>(planterRandom(app) * static_cast<double>(assetCount)));
		const int assetIndex = app.planterAssets[static_cast<std::size_t>(assetChoice)];
		if (assetIndex < 0 || assetIndex >= static_cast<int>(app.modelAssets.size()))
		{
			return false;
		}
		const easygen::Md3Model& model = app.modelAssets[static_cast<std::size_t>(assetIndex)].model;
		double scale = static_cast<double>(app.planterScaleSingle);
		if (app.planterScaleMode == 1)
		{
			const double low = std::min(static_cast<double>(app.planterScaleMin), static_cast<double>(app.planterScaleMax));
			const double high = std::max(static_cast<double>(app.planterScaleMin), static_cast<double>(app.planterScaleMax));
			scale = low + (high - low) * planterRandom(app);
		}
		scale = std::max(0.01, scale);
		ModelInstance instance;
		instance.assetIndex = assetIndex;
		instance.origin = { x, y, app.terrain.heightAt(x, y) - model.minBounds.z * scale };
		instance.yaw = app.planterRandomYaw ? planterRandom(app) * 360.0 : 0.0;
		instance.scale = scale;
		app.modelInstances.push_back(instance);
		return true;
	}

	void updateModifierPreview(AppState& app)
	{
		if (!app.modifierPreview || !app.terrain.valid())
		{
			app.modifierPreviewDirty = false;
			return;
		}
		app.previewTerrain = app.terrain;
		std::string error;
		for (const easygen::TerrainModifier& modifier : app.modifierStack)
		{
			if (!modifier.enabled)
			{
				continue;
			}
			if (!easygen::applyTerrainModifier(app.previewTerrain, modifier, error))
			{
				app.modifierPreview = false;
				app.previewTerrain = easygen::Terrain{};
				app.status = "Modifier preview failed: " + error;
				break;
			}
		}
		app.modifierPreviewDirty = false;
	}

	void applyModifier(AppState& app)
	{
		if (app.modifierStack.empty())
		{
			app.status = "Modifier stack is empty";
			return;
		}
		easygen::Terrain result = app.terrain;
		if (!(app.modifierPreview && app.previewTerrain.valid() && !app.modifierPreviewDirty))
		{
			std::string error;
			for (const easygen::TerrainModifier& modifier : app.modifierStack)
			{
				if (!modifier.enabled)
				{
					continue;
				}
				if (!easygen::applyTerrainModifier(result, modifier, error))
				{
					showError(app, error);
					app.status = "Failed to apply modifier stack: " + error;
					return;
				}
			}
		}
		else
		{
			result = app.previewTerrain;
		}
		pushUndo(app);
		app.terrain = std::move(result);
		app.modifierStack.clear();
		app.selectedModifier = -1;
		app.modifierPreview = false;
		app.previewTerrain = easygen::Terrain{};
		syncTerrainFields(app);
		app.dirty = true;
		updateWindowTitle(app);
		app.status = "Applied modifier stack";
	}

	void syncModifierToStack(AppState& app)
	{
		if (app.selectedModifier >= 0 && app.selectedModifier < static_cast<int>(app.modifierStack.size()))
		{
			app.modifierStack[static_cast<std::size_t>(app.selectedModifier)] = app.modifier;
		}
	}

	void modifierEdited(AppState& app)
	{
		app.modifier.radius = std::max(1.0, app.modifier.radius);
		app.modifier.iterations = std::clamp(app.modifier.iterations, 1, 512);
		syncModifierToStack(app);
		app.modifierPreviewDirty = true;
		if (!app.modifierStack.empty())
		{
			app.modifierPreview = true;
		}
	}

	void addModifierToStack(AppState& app)
	{
		app.modifierStack.push_back(app.modifier);
		app.selectedModifier = static_cast<int>(app.modifierStack.size()) - 1;
		app.modifierPreview = true;
		app.modifierPreviewDirty = true;
	}

	void removeSelectedModifier(AppState& app)
	{
		if (app.selectedModifier < 0 || app.selectedModifier >= static_cast<int>(app.modifierStack.size()))
		{
			return;
		}
		app.modifierStack.erase(app.modifierStack.begin() + app.selectedModifier);
		app.selectedModifier = std::min(app.selectedModifier, static_cast<int>(app.modifierStack.size()) - 1);
		if (app.selectedModifier >= 0)
		{
			app.modifier = app.modifierStack[static_cast<std::size_t>(app.selectedModifier)];
		}
		else
		{
			app.modifierPreview = false;
			app.previewTerrain = easygen::Terrain{};
		}
		modifierEdited(app);
	}

	void moveSelectedModifier(AppState& app, int direction)
	{
		if (app.selectedModifier < 0 || app.selectedModifier >= static_cast<int>(app.modifierStack.size()))
		{
			return;
		}
		const int target = app.selectedModifier + direction;
		if (target < 0 || target >= static_cast<int>(app.modifierStack.size()))
		{
			return;
		}
		std::swap(app.modifierStack[static_cast<std::size_t>(app.selectedModifier)], app.modifierStack[static_cast<std::size_t>(target)]);
		app.selectedModifier = target;
		modifierEdited(app);
	}

	const char* modifierTypeName(easygen::TerrainModifierType type)
	{
		switch (type)
		{
		case easygen::TerrainModifierType::Hill: return "Hill";
		case easygen::TerrainModifierType::Sphere: return "Sphere";
		case easygen::TerrainModifierType::Cone: return "Cone";
		case easygen::TerrainModifierType::Noise: return "Noise";
		case easygen::TerrainModifierType::Scale: return "Scale";
		case easygen::TerrainModifierType::Level: return "Level";
		case easygen::TerrainModifierType::Smooth: return "Smooth";
		case easygen::TerrainModifierType::Terrace: return "Terrace";
		case easygen::TerrainModifierType::Erosion: return "Erosion";
		case easygen::TerrainModifierType::Mdf: return "MDF";
		}
		return "Modifier";
	}

	void placeModifierAtView(AppState& app)
	{
		easygen::Ray ray{ app.camera.position, app.camera.forward() };
		easygen::Vec3 hit;
		if (app.terrain.raycast(ray, hit))
		{
			app.modifier.x = hit.x;
			app.modifier.y = hit.y;
			modifierEdited(app);
			app.status = "Placed modifier at view center";
		}
	}

	void drawTerrain(const AppState& app, const easygen::Terrain& terrain)
	{
		if (!terrain.valid())
		{
			return;
		}
		GLint previousDepthFunc = GL_LESS;
		glGetIntegerv(GL_DEPTH_FUNC, &previousDepthFunc);
		glDepthFunc(GL_LEQUAL);

		const easygen::Vec3 light = easygen::normalize(easygen::Vec3{ -0.35, -0.55, 0.75 });
		bool                anyTexture = false;
		for (const GLuint texture : app.layerTextures)
		{
			if (texture != 0)
			{
				anyTexture = true;
			}
		}
		const bool textured = app.texturedPreview && anyTexture && !app.terrainUnlit;

		auto textureFor = [&](int layer) -> GLuint {
			if (layer < 0 || layer >= static_cast<int>(app.layerTextures.size()))
			{
				return 0;
			}
			return app.layerTextures[static_cast<std::size_t>(layer)];
		};
		auto tileFor = [&](int layer) -> double {
			if (layer >= 0 && layer < static_cast<int>(app.material.layers.size()))
			{
				return std::max(1.0, static_cast<double>(app.material.layers[static_cast<std::size_t>(layer)].textureScale));
			}
			return std::max(1.0, static_cast<double>(app.material.referenceTextureScale));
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
			auto drawPass = [&](GLuint texture, double tile, float alphaA, float alphaB, float alphaC, bool blend) {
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
				glTexCoord2d((a.x - terrain.minX()) / tile, (a.y - terrain.minY()) / tile);
				glVertex3d(a.x, a.y, a.z);
				glColor4f(shade, shade, shade, alphaB);
				glTexCoord2d((b.x - terrain.minX()) / tile, (b.y - terrain.minY()) / tile);
				glVertex3d(b.x, b.y, b.z);
				glColor4f(shade, shade, shade, alphaC);
				glTexCoord2d((c.x - terrain.minX()) / tile, (c.y - terrain.minY()) / tile);
				glVertex3d(c.x, c.y, c.z);
				glEnd();
			};

			const GLuint ta = textureFor(la);
			const GLuint tb = textureFor(lb);
			const GLuint tc = textureFor(lc);
			if (la == lb && lb == lc && ta != 0)
			{
				drawPass(ta, tileFor(la), 1.0f, 1.0f, 1.0f, false);
				return;
			}

			const int minLayer = std::min({ la, lb, lc });
			const int maxLayer = std::max({ la, lb, lc });
			const GLuint minTexture = textureFor(minLayer);
			const GLuint maxTexture = textureFor(maxLayer);
			if (minLayer != maxLayer && minTexture != 0 && maxTexture != 0)
			{
				drawPass(minTexture, tileFor(minLayer), 1.0f, 1.0f, 1.0f, false);
				drawPass(
					maxTexture,
					tileFor(maxLayer),
					la == maxLayer ? 1.0f : 0.0f,
					lb == maxLayer ? 1.0f : 0.0f,
					lc == maxLayer ? 1.0f : 0.0f,
					true);
				glDisable(GL_BLEND);
				return;
			}

			if (ta != 0 && tb != 0 && tc != 0)
			{
				drawPass(ta, tileFor(la), 1.0f, 1.0f, 1.0f, false);
				return;
			}

			drawColoredTriangle(a, b, c, la, lb, lc, shade);
		};

		glPolygonMode(GL_FRONT_AND_BACK, app.terrainWireframe ? GL_LINE : GL_FILL);
		glShadeModel(app.terrainSmoothShading ? GL_SMOOTH : GL_FLAT);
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

		for (int y = 0; y < terrain.cellsY(); ++y)
		{
			const double y0 = terrain.minY() + y * terrain.cellHeight();
			const double y1 = y0 + terrain.cellHeight();
			for (int x = 0; x < terrain.cellsX(); ++x)
			{
				const double x0 = terrain.minX() + x * terrain.cellWidth();
				const double x1 = x0 + terrain.cellWidth();
				const easygen::Vec3 v00{ x0, y0, terrain.heightAt(x, y) };
				const easygen::Vec3 v10{ x1, y0, terrain.heightAt(x + 1, y) };
				const easygen::Vec3 v01{ x0, y1, terrain.heightAt(x, y + 1) };
				const easygen::Vec3 v11{ x1, y1, terrain.heightAt(x + 1, y + 1) };
				const int l00 = terrain.layerAt(x, y);
				const int l10 = terrain.layerAt(x + 1, y);
				const int l01 = terrain.layerAt(x, y + 1);
				const int l11 = terrain.layerAt(x + 1, y + 1);
				const bool inverted = terrain.faceInverted(x, y);

				const easygen::Vec3 triangles[2][3] = {
					{ v00, v10, inverted ? v01 : v11 },
					{ inverted ? v10 : v00, v11, v01 }
				};
				const int layers[2][3] = {
					{ l00, l10, inverted ? l01 : l11 },
					{ inverted ? l10 : l00, l11, l01 }
				};
				for (int index = 0; index < 2; ++index)
				{
					if (terrain.triangleExcluded(x, y, index))
					{
						continue;
					}
					const auto& triangle = triangles[index];
					easygen::Vec3 normal = easygen::normalize(easygen::cross(triangle[1] - triangle[0], triangle[2] - triangle[0]));
					if (normal.z < 0.0)
					{
						normal = -normal;
					}
					const float shade = app.terrainUnlit ? 1.0f : 0.45f + 0.55f * static_cast<float>(std::max(0.0, easygen::dot(normal, light)));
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
		if (app.showExcludedTriangles)
		{
			glDisable(GL_TEXTURE_2D);
			glDisable(GL_BLEND);
			glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
			glColor3f(1.0f, 0.15f, 0.15f);
			for (int y = 0; y < terrain.cellsY(); ++y)
			{
				const double y0 = terrain.minY() + y * terrain.cellHeight();
				const double y1 = y0 + terrain.cellHeight();
				for (int x = 0; x < terrain.cellsX(); ++x)
				{
					if (!terrain.triangleExcluded(x, y, 0) && !terrain.triangleExcluded(x, y, 1))
					{
						continue;
					}
					const double x0 = terrain.minX() + x * terrain.cellWidth();
					const double x1 = x0 + terrain.cellWidth();
					const easygen::Vec3 v00{ x0, y0, terrain.heightAt(x, y) };
					const easygen::Vec3 v10{ x1, y0, terrain.heightAt(x + 1, y) };
					const easygen::Vec3 v01{ x0, y1, terrain.heightAt(x, y + 1) };
					const easygen::Vec3 v11{ x1, y1, terrain.heightAt(x + 1, y + 1) };
					const bool inverted = terrain.faceInverted(x, y);
					const easygen::Vec3 triangles[2][3] = {
						{ v00, v10, inverted ? v01 : v11 },
						{ inverted ? v10 : v00, v11, v01 }
					};
					for (int index = 0; index < 2; ++index)
					{
						if (!terrain.triangleExcluded(x, y, index))
						{
							continue;
						}
						glBegin(GL_TRIANGLES);
						for (const easygen::Vec3& vertex : triangles[index])
						{
							glVertex3d(vertex.x, vertex.y, vertex.z);
						}
						glEnd();
					}
				}
			}
			glPolygonMode(GL_FRONT_AND_BACK, app.terrainWireframe ? GL_LINE : GL_FILL);
		}
		if (app.showSteepTriangles)
		{
			constexpr double pi = 3.14159265358979323846;
			glDisable(GL_TEXTURE_2D);
			glDisable(GL_BLEND);
			glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
			glColor3f(1.0f, 0.55f, 0.1f);
			for (int y = 0; y < terrain.cellsY(); ++y)
			{
				const double y0 = terrain.minY() + y * terrain.cellHeight();
				const double y1 = y0 + terrain.cellHeight();
				for (int x = 0; x < terrain.cellsX(); ++x)
				{
					const double x0 = terrain.minX() + x * terrain.cellWidth();
					const double x1 = x0 + terrain.cellWidth();
					const easygen::Vec3 v00{ x0, y0, terrain.heightAt(x, y) };
					const easygen::Vec3 v10{ x1, y0, terrain.heightAt(x + 1, y) };
					const easygen::Vec3 v01{ x0, y1, terrain.heightAt(x, y + 1) };
					const easygen::Vec3 v11{ x1, y1, terrain.heightAt(x + 1, y + 1) };
					const bool inverted = terrain.faceInverted(x, y);
					const easygen::Vec3 triangles[2][3] = {
						{ v00, v10, inverted ? v01 : v11 },
						{ inverted ? v10 : v00, v11, v01 }
					};
					for (const auto& triangle : triangles)
					{
						easygen::Vec3 normal = easygen::normalize(easygen::cross(triangle[1] - triangle[0], triangle[2] - triangle[0]));
						if (normal.z < 0.0)
						{
							normal = -normal;
						}
						const double slope = std::acos(std::clamp(normal.z, -1.0, 1.0)) * 180.0 / pi;
						if (slope >= static_cast<double>(app.slopeThreshold))
						{
							glBegin(GL_TRIANGLES);
							for (const easygen::Vec3& vertex : triangle)
							{
								glVertex3d(vertex.x, vertex.y, vertex.z);
							}
							glEnd();
						}
					}
				}
			}
			glPolygonMode(GL_FRONT_AND_BACK, app.terrainWireframe ? GL_LINE : GL_FILL);
		}
		glDisable(GL_BLEND);
		glDisable(GL_TEXTURE_2D);
		glShadeModel(GL_FLAT);
		glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
		glDepthFunc(static_cast<GLenum>(previousDepthFunc));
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

	GLuint modelTexture(AppState& app, const std::string& shader)
	{
		if (shader.empty())
		{
			return 0;
		}
		const auto cached = app.modelTextures.find(shader);
		if (cached != app.modelTextures.end())
		{
			return cached->second;
		}
		const auto image = app.textureLibrary.load(shader);
		if (!image)
		{
			app.modelTextures.emplace(shader, 0);
			return 0;
		}
		GLuint texture = 0;
		glGenTextures(1, &texture);
		glBindTexture(GL_TEXTURE_2D, texture);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
		gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGBA, image->width, image->height, GL_RGBA, GL_UNSIGNED_BYTE, image->rgba.data());
		app.modelTextures.emplace(shader, texture);
		return texture;
	}

	void drawModels(AppState& app)
	{
		if (app.modelInstances.empty())
		{
			return;
		}
		glEnable(GL_DEPTH_TEST);
		glDisable(GL_BLEND);
		glShadeModel(GL_FLAT);
		for (const ModelInstance& instance : app.modelInstances)
		{
			if (instance.assetIndex < 0 || instance.assetIndex >= static_cast<int>(app.modelAssets.size()))
			{
				continue;
			}
			const easygen::Md3Model& model = app.modelAssets[static_cast<std::size_t>(instance.assetIndex)].model;
			glPushMatrix();
			glTranslated(instance.origin.x, instance.origin.y, instance.origin.z);
			glRotated(instance.yaw, 0.0, 0.0, 1.0);
			glScaled(instance.scale, instance.scale, instance.scale);
			for (const easygen::Md3Surface& surface : model.surfaces)
			{
				const GLuint texture = modelTexture(app, surface.shader);
				if (texture != 0)
				{
					glEnable(GL_TEXTURE_2D);
					glBindTexture(GL_TEXTURE_2D, texture);
					glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
					glColor3f(1.0f, 1.0f, 1.0f);
				}
				else
				{
					glDisable(GL_TEXTURE_2D);
					glColor3f(0.72f, 0.72f, 0.72f);
				}
				glBegin(GL_TRIANGLES);
				for (const easygen::Md3Triangle& triangle : surface.triangles)
				{
					const int indices[3] = { triangle.a, triangle.b, triangle.c };
					for (const int index : indices)
					{
						if (index < 0 || index >= static_cast<int>(surface.vertices.size()))
						{
							continue;
						}
						const easygen::Md3Vertex& vertex = surface.vertices[static_cast<std::size_t>(index)];
						glTexCoord2f(vertex.s, 1.0f - vertex.t);
						glVertex3f(vertex.x, vertex.y, vertex.z);
					}
				}
				glEnd();
			}
			glPopMatrix();
		}
		glDisable(GL_TEXTURE_2D);
	}

	void drawModelSelection(const AppState& app)
	{
		if (app.activeTool != 6 || app.selectedModelInstance < 0 || app.selectedModelInstance >= static_cast<int>(app.modelInstances.size()))
		{
			return;
		}
		const ModelInstance& instance = app.modelInstances[static_cast<std::size_t>(app.selectedModelInstance)];
		if (instance.assetIndex < 0 || instance.assetIndex >= static_cast<int>(app.modelAssets.size()))
		{
			return;
		}
		const easygen::Md3Model& model = app.modelAssets[static_cast<std::size_t>(instance.assetIndex)].model;
		const easygen::Vec3 corners[8] = {
			{ model.minBounds.x, model.minBounds.y, model.minBounds.z },
			{ model.maxBounds.x, model.minBounds.y, model.minBounds.z },
			{ model.maxBounds.x, model.maxBounds.y, model.minBounds.z },
			{ model.minBounds.x, model.maxBounds.y, model.minBounds.z },
			{ model.minBounds.x, model.minBounds.y, model.maxBounds.z },
			{ model.maxBounds.x, model.minBounds.y, model.maxBounds.z },
			{ model.maxBounds.x, model.maxBounds.y, model.maxBounds.z },
			{ model.minBounds.x, model.maxBounds.y, model.maxBounds.z }
		};
		static const int edges[12][2] = {
			{ 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 },
			{ 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 },
			{ 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }
		};
		glPushMatrix();
		glTranslated(instance.origin.x, instance.origin.y, instance.origin.z);
		glRotated(instance.yaw, 0.0, 0.0, 1.0);
		glScaled(instance.scale, instance.scale, instance.scale);
		glDisable(GL_TEXTURE_2D);
		glDisable(GL_BLEND);
		glColor3f(1.0f, 0.85f, 0.2f);
		glBegin(GL_LINES);
		for (const auto& edge : edges)
		{
			glVertex3d(corners[edge[0]].x, corners[edge[0]].y, corners[edge[0]].z);
			glVertex3d(corners[edge[1]].x, corners[edge[1]].y, corners[edge[1]].z);
		}
		glEnd();
		glPopMatrix();
	}

	void drawTerrainFrames(const AppState& app, const easygen::Terrain& terrain)
	{
		if ((!app.terrainQuadFrame && !app.terrainTriFrame) || !terrain.valid())
		{
			return;
		}
		glDisable(GL_TEXTURE_2D);
		glDisable(GL_BLEND);
		glColor3f(0.82f, 0.82f, 0.82f);
		if (app.terrainQuadFrame)
		{
			glBegin(GL_LINES);
			for (int y = 0; y < terrain.cellsY(); ++y)
			{
				const double y0 = terrain.minY() + y * terrain.cellHeight();
				const double y1 = y0 + terrain.cellHeight();
				for (int x = 0; x < terrain.cellsX(); ++x)
				{
					const double x0 = terrain.minX() + x * terrain.cellWidth();
					const double x1 = x0 + terrain.cellWidth();
					const easygen::Vec3 v00{ x0, y0, terrain.heightAt(x, y) };
					const easygen::Vec3 v10{ x1, y0, terrain.heightAt(x + 1, y) };
					const easygen::Vec3 v01{ x0, y1, terrain.heightAt(x, y + 1) };
					const easygen::Vec3 v11{ x1, y1, terrain.heightAt(x + 1, y + 1) };
					glVertex3d(v00.x, v00.y, v00.z);
					glVertex3d(v10.x, v10.y, v10.z);
					glVertex3d(v10.x, v10.y, v10.z);
					glVertex3d(v11.x, v11.y, v11.z);
					glVertex3d(v11.x, v11.y, v11.z);
					glVertex3d(v01.x, v01.y, v01.z);
					glVertex3d(v01.x, v01.y, v01.z);
					glVertex3d(v00.x, v00.y, v00.z);
				}
			}
			glEnd();
		}
		if (app.terrainTriFrame)
		{
			glBegin(GL_LINES);
			for (int y = 0; y < terrain.cellsY(); ++y)
			{
				const double y0 = terrain.minY() + y * terrain.cellHeight();
				const double y1 = y0 + terrain.cellHeight();
				for (int x = 0; x < terrain.cellsX(); ++x)
				{
					const double x0 = terrain.minX() + x * terrain.cellWidth();
					const double x1 = x0 + terrain.cellWidth();
					const easygen::Vec3 v00{ x0, y0, terrain.heightAt(x, y) };
					const easygen::Vec3 v10{ x1, y0, terrain.heightAt(x + 1, y) };
					const easygen::Vec3 v01{ x0, y1, terrain.heightAt(x, y + 1) };
					const easygen::Vec3 v11{ x1, y1, terrain.heightAt(x + 1, y + 1) };
					const bool inverted = terrain.faceInverted(x, y);
					const easygen::Vec3 triangles[2][3] = {
						{ v00, v10, inverted ? v01 : v11 },
						{ inverted ? v10 : v00, v11, v01 }
					};
					for (const auto& triangle : triangles)
					{
						for (int i = 0; i < 3; ++i)
						{
							glVertex3d(triangle[i].x, triangle[i].y, triangle[i].z);
							glVertex3d(triangle[(i + 1) % 3].x, triangle[(i + 1) % 3].y, triangle[(i + 1) % 3].z);
						}
					}
				}
			}
			glEnd();
		}
	}

	void drawAxes(const AppState& app)
	{
		if (!app.showAxes)
		{
			return;
		}
		glDisable(GL_TEXTURE_2D);
		glDisable(GL_BLEND);
		glBegin(GL_LINES);
		glColor3f(1.0f, 0.2f, 0.2f);
		glVertex3d(0.0, 0.0, 0.0);
		glVertex3d(256.0, 0.0, 0.0);
		glColor3f(0.2f, 1.0f, 0.2f);
		glVertex3d(0.0, 0.0, 0.0);
		glVertex3d(0.0, 256.0, 0.0);
		glColor3f(0.2f, 0.4f, 1.0f);
		glVertex3d(0.0, 0.0, 0.0);
		glVertex3d(0.0, 0.0, 256.0);
		glEnd();
		glColor3f(1.0f, 1.0f, 1.0f);
	}

	void drawGrid(const AppState& app)
	{
		if (!app.showGrid || !app.terrain.valid())
		{
			return;
		}
		const double step = std::max(1.0, static_cast<double>(app.gridStep));
		const double x0 = std::floor(app.terrain.minX() / step) * step;
		const double y0 = std::floor(app.terrain.minY() / step) * step;
		const double x1 = std::ceil(app.terrain.maxX() / step) * step;
		const double y1 = std::ceil(app.terrain.maxY() / step) * step;
		const double z = static_cast<double>(app.terrainOriginZ);
		glDisable(GL_TEXTURE_2D);
		glDisable(GL_BLEND);
		glColor3f(app.gridColor[0], app.gridColor[1], app.gridColor[2]);
		glBegin(GL_LINES);
		for (double x = x0; x <= x1 + 1e-6; x += step)
		{
			glVertex3d(x, y0, z);
			glVertex3d(x, y1, z);
		}
		for (double y = y0; y <= y1 + 1e-6; y += step)
		{
			glVertex3d(x0, y, z);
			glVertex3d(x1, y, z);
		}
		glEnd();
		glColor3f(1.0f, 1.0f, 1.0f);
	}

	bool isSculptBrush(int tool)
	{
		return tool != BrushSwapDiagonal && tool != BrushExcludeTriangle;
	}

	bool toolSupportsInvert(int tool)
	{
		return tool == BrushRaise || tool == BrushLower || tool == BrushInflatePinch || tool == BrushRidgeCarve;
	}

	easygen::SculptTool sculptToolFromIndex(int index, bool invert)
	{
		switch (index)
		{
		case BrushRaise: return invert ? easygen::SculptTool::Lower : easygen::SculptTool::Raise;
		case BrushLower: return invert ? easygen::SculptTool::Raise : easygen::SculptTool::Lower;
		case BrushSmooth: return easygen::SculptTool::Smooth;
		case BrushFlatten: return easygen::SculptTool::Flatten;
		case BrushNoise: return easygen::SculptTool::Noise;
		case BrushTerrace: return easygen::SculptTool::Terrace;
		case BrushSetHeight: return easygen::SculptTool::SetHeight;
		case BrushInflatePinch: return invert ? easygen::SculptTool::Pinch : easygen::SculptTool::Inflate;
		case BrushErosion: return easygen::SculptTool::Erosion;
		case BrushRidgeCarve: return invert ? easygen::SculptTool::Carve : easygen::SculptTool::Ridge;
		default: return easygen::SculptTool::Raise;
		}
	}

	struct BrushPreset
	{
		float radius;
		float strength;
		float falloff;
	};

	const BrushPreset kBrushPresets[] = {
		{ 64.0f, 1.5f, 2.0f },
		{ 256.0f, 2.0f, 2.0f },
		{ 1024.0f, 2.0f, 1.5f },
		{ 512.0f, 1.0f, 3.0f },
		{ 128.0f, 4.0f, 0.75f }
	};

	void applyBrushAt(AppState& app, const easygen::Vec3& hit, double dt, bool temporaryInvert = false)
	{
		easygen::Vec3 hits[4];
		int hitCount = 1;
		hits[0] = hit;
		const double centerX = (app.terrain.minX() + app.terrain.maxX()) * 0.5;
		const double centerY = (app.terrain.minY() + app.terrain.maxY()) * 0.5;
		auto addHit = [&](const easygen::Vec3& candidate) {
			for (int i = 0; i < hitCount; ++i)
			{
				if (std::fabs(hits[i].x - candidate.x) < 1e-6 && std::fabs(hits[i].y - candidate.y) < 1e-6)
				{
					return;
				}
			}
			if (hitCount < 4)
			{
				hits[hitCount++] = candidate;
			}
		};
		if ((app.brushSymmetry & 1) != 0)
		{
			addHit({ 2.0 * centerX - hit.x, hit.y, hit.z });
		}
		if ((app.brushSymmetry & 2) != 0)
		{
			addHit({ hit.x, 2.0 * centerY - hit.y, hit.z });
		}
		if ((app.brushSymmetry & 3) == 3)
		{
			addHit({ 2.0 * centerX - hit.x, 2.0 * centerY - hit.y, hit.z });
		}
		for (int i = 0; i < hitCount; ++i)
		{
			if (app.sculptTool == BrushPaint)
			{
				app.terrain.paintLayer(hits[i], app.brushRadius, app.activeLayer, app.paintSoftness);
				continue;
			}
			app.terrain.sculpt(
				hits[i],
				app.brushRadius,
				app.brushStrength,
				sculptToolFromIndex(app.sculptTool, app.brushInvert != temporaryInvert),
				dt,
				app.flattenHeight,
				!app.flattenUseCursorHeight,
				app.brushFalloff,
				app.brushMaskHeight,
				app.brushMaskMin,
				app.brushMaskMax,
				app.brushTerraceStep,
				app.brushMaskSlope,
				app.brushSlopeMin,
				app.brushSlopeMax);
		}
	}

	void drawBrushCursor(const AppState& app)
	{
		if (!app.cursorTerrainValid || (app.activeTool != 1 && app.activeTool != 2) ||
		    app.sculptTool == BrushSwapDiagonal || app.sculptTool == BrushExcludeTriangle)
		{
			return;
		}
		if (app.sculptTool == BrushPaint)
		{
			if (app.activeLayer >= 0 && app.activeLayer < static_cast<int>(app.material.layers.size()))
			{
				const auto& color = app.material.layers[static_cast<std::size_t>(app.activeLayer)].color;
				glColor3f(color[0], color[1], color[2]);
			}
			else
			{
				glColor3f(1.0f, 1.0f, 1.0f);
			}
		}
		else
		{
			glColor3f(1.0f, 1.0f, 1.0f);
		}
		glDisable(GL_TEXTURE_2D);
		glDisable(GL_BLEND);
		easygen::Vec3 hits[4];
		int hitCount = 1;
		hits[0] = app.cursorTerrainHit;
		const double centerX = (app.terrain.minX() + app.terrain.maxX()) * 0.5;
		const double centerY = (app.terrain.minY() + app.terrain.maxY()) * 0.5;
		auto addHit = [&](const easygen::Vec3& candidate) {
			for (int i = 0; i < hitCount; ++i)
			{
				if (std::fabs(hits[i].x - candidate.x) < 1e-6 && std::fabs(hits[i].y - candidate.y) < 1e-6)
				{
					return;
				}
			}
			if (hitCount < 4)
			{
				hits[hitCount++] = candidate;
			}
		};
		if ((app.brushSymmetry & 1) != 0)
		{
			addHit({ 2.0 * centerX - app.cursorTerrainHit.x, app.cursorTerrainHit.y, app.cursorTerrainHit.z });
		}
		if ((app.brushSymmetry & 2) != 0)
		{
			addHit({ app.cursorTerrainHit.x, 2.0 * centerY - app.cursorTerrainHit.y, app.cursorTerrainHit.z });
		}
		if ((app.brushSymmetry & 3) == 3)
		{
			addHit({ 2.0 * centerX - app.cursorTerrainHit.x, 2.0 * centerY - app.cursorTerrainHit.y, app.cursorTerrainHit.z });
		}
		const double innerFactor = app.brushFalloff > 0.0f
			? std::sqrt(std::max(0.0, 1.0 - std::pow(0.5, 1.0 / app.brushFalloff)))
			: 0.5;
		glLineWidth(2.0f);
		const int segments = 64;
		for (int hitIndex = 0; hitIndex < hitCount; ++hitIndex)
		{
			glBegin(GL_LINE_LOOP);
			for (int i = 0; i < segments; ++i)
			{
				const double angle = static_cast<double>(i) / static_cast<double>(segments) * 3.14159265358979323846 * 2.0;
				glVertex3d(
					hits[hitIndex].x + std::cos(angle) * app.brushRadius,
					hits[hitIndex].y + std::sin(angle) * app.brushRadius,
					hits[hitIndex].z);
			}
			glEnd();
		}
		if (isSculptBrush(app.sculptTool) && app.sculptTool != BrushPaint)
		{
			glLineWidth(1.0f);
			for (int hitIndex = 0; hitIndex < hitCount; ++hitIndex)
			{
				glBegin(GL_LINE_LOOP);
				for (int i = 0; i < segments; ++i)
				{
					const double angle = static_cast<double>(i) / static_cast<double>(segments) * 3.14159265358979323846 * 2.0;
					const double radius = app.brushRadius * innerFactor;
					glVertex3d(
						hits[hitIndex].x + std::cos(angle) * radius,
						hits[hitIndex].y + std::sin(angle) * radius,
						hits[hitIndex].z);
				}
				glEnd();
			}
		}
		glLineWidth(1.0f);
	}

	void drawModifierBrush(const AppState& app, const easygen::Terrain& terrain)
	{
		if (app.activeTool != 3 || !terrain.valid() || app.modifier.radius <= 0.0)
		{
			return;
		}
		glDisable(GL_TEXTURE_2D);
		glDisable(GL_BLEND);
		glColor3f(1.0f, 0.7f, 0.15f);
		glLineWidth(2.0f);
		constexpr int segments = 64;
		glBegin(GL_LINE_LOOP);
		for (int i = 0; i < segments; ++i)
		{
			const double angle = static_cast<double>(i) / static_cast<double>(segments) * 3.14159265358979323846 * 2.0;
			const double x = app.modifier.x + std::cos(angle) * app.modifier.radius;
			const double y = app.modifier.y + std::sin(angle) * app.modifier.radius;
			glVertex3d(x, y, terrain.heightAt(x, y) + 2.0);
		}
		glEnd();
		const double centerZ = terrain.heightAt(app.modifier.x, app.modifier.y) + 2.0;
		const double cross = std::max(4.0, std::min(app.modifier.radius * 0.1, 32.0));
		glBegin(GL_LINES);
		glVertex3d(app.modifier.x - cross, app.modifier.y, centerZ);
		glVertex3d(app.modifier.x + cross, app.modifier.y, centerZ);
		glVertex3d(app.modifier.x, app.modifier.y - cross, centerZ);
		glVertex3d(app.modifier.x, app.modifier.y + cross, centerZ);
		glEnd();
		glLineWidth(1.0f);
		glColor3f(1.0f, 1.0f, 1.0f);
	}

	void drawPlanterBrush(const AppState& app)
	{
		if (app.activeTool != 6 || !app.planterMode || !app.cursorTerrainValid || !app.terrain.valid())
		{
			return;
		}
		glDisable(GL_TEXTURE_2D);
		glDisable(GL_BLEND);
		glColor3f(0.35f, 0.9f, 0.45f);
		glLineWidth(2.0f);
		constexpr int segments = 64;
		glBegin(GL_LINE_LOOP);
		for (int i = 0; i < segments; ++i)
		{
			const double angle = static_cast<double>(i) / static_cast<double>(segments) * 6.28318530717958647692;
			const double x = app.cursorTerrainHit.x + std::cos(angle) * app.planterRadius;
			const double y = app.cursorTerrainHit.y + std::sin(angle) * app.planterRadius;
			glVertex3d(x, y, app.terrain.heightAt(x, y) + 2.0);
		}
		glEnd();
		glLineWidth(1.0f);
		glColor3f(1.0f, 1.0f, 1.0f);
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
		if (app.viewCulling)
		{
			glEnable(GL_CULL_FACE);
		}
		else
		{
			glDisable(GL_CULL_FACE);
		}
		glDisable(GL_LIGHTING);
		glDisable(GL_TEXTURE_2D);
		glShadeModel(app.terrainSmoothShading ? GL_SMOOTH : GL_FLAT);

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

		if (app.modifierPreview && app.modifierPreviewDirty)
		{
			updateModifierPreview(app);
		}
		const easygen::Terrain& terrain = app.modifierPreview && app.previewTerrain.valid() ? app.previewTerrain : app.terrain;
		drawGrid(app);
		drawTerrain(app, terrain);
		drawReference(app);
		drawModels(app);
		drawModelSelection(app);
		drawTerrainFrames(app, terrain);
		drawBrushCursor(app);
		drawModifierBrush(app, terrain);
		drawPlanterBrush(app);
		drawAxes(app);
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
		if (!io.WantCaptureMouse)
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
		if (app.playerCamera && app.terrain.valid())
		{
			app.camera.position.z = app.terrain.heightAt(app.camera.position.x, app.camera.position.y) + app.playerHeight;
		}

		app.cursorTerrainValid = false;
		if (!io.WantCaptureMouse && app.terrain.valid())
		{
			easygen::Ray ray;
			easygen::Vec3 hit;
			if (computeRay(app, io, ray) && app.terrain.raycast(ray, hit))
			{
				app.cursorTerrainValid = true;
				app.cursorTerrainHit = hit;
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
			if ((app.activeTool == 1 || app.activeTool == 2) && io.KeyShift)
			{
				app.brushRadius = std::clamp(
					app.brushRadius * static_cast<float>(std::pow(1.15, static_cast<double>(io.MouseWheel))),
					16.0f,
					8192.0f);
				app.brushPresetIndex = 0;
			}
			else if (app.activeTool == 1 && io.KeyCtrl)
			{
				app.brushStrength = std::clamp(app.brushStrength + io.MouseWheel * 0.25f, 0.1f, 8.0f);
				app.brushPresetIndex = 0;
			}
			else if (app.activeTool == 3 && io.KeyShift)
			{
				app.modifier.radius = std::max(1.0, app.modifier.radius + io.MouseWheel * std::max(8.0, app.modifier.radius * 0.1));
				modifierEdited(app);
			}
			else if (app.activeTool == 3 && io.KeyCtrl)
			{
				app.modifier.height += io.MouseWheel * 8.0;
				modifierEdited(app);
			}
			else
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
		}
		if (io.MouseDown[0] && !io.MouseDown[1] && !io.MouseDown[2] && app.terrain.valid() && !app.modifierPreview &&
		    (app.activeTool == 1 || app.activeTool == 2))
		{
			easygen::Ray ray;
			easygen::Vec3 hit;
			if (computeRay(app, io, ray) && app.terrain.raycast(ray, hit))
			{
				if (app.sculptTool == BrushSwapDiagonal || app.sculptTool == BrushExcludeTriangle)
				{
					app.hasLastBrushHit = false;
					app.hasBrushSmoothHit = false;
					if (io.MouseClicked[0])
					{
						pushUndo(app);
						if (app.sculptTool == BrushSwapDiagonal)
						{
							app.terrain.swapDiagonalAt(hit);
						}
						else
						{
							app.terrain.toggleTriangleExcludedAt(hit);
						}
						app.modifierPreviewDirty = true;
						app.dirty = true;
						updateWindowTitle(app);
					}
				}
				else
				{
					if (!app.strokeActive)
					{
						pushUndo(app);
						app.strokeActive = true;
						app.brushSmoothHit = hit;
						app.hasBrushSmoothHit = true;
						app.lastBrushHit = hit;
						app.hasLastBrushHit = true;
						applyBrushAt(app, hit, dt, io.KeyCtrl);
					}
					else
					{
						easygen::Vec3 target = hit;
						if (app.brushStabilizer > 0.0f && app.hasBrushSmoothHit)
						{
							const double factor = 1.0 - std::clamp(static_cast<double>(app.brushStabilizer), 0.0, 0.95);
							app.brushSmoothHit.x += (hit.x - app.brushSmoothHit.x) * factor;
							app.brushSmoothHit.y += (hit.y - app.brushSmoothHit.y) * factor;
							app.brushSmoothHit.z += (hit.z - app.brushSmoothHit.z) * factor;
							target = app.brushSmoothHit;
						}
						else
						{
							app.brushSmoothHit = hit;
							app.hasBrushSmoothHit = true;
						}
						int steps = 1;
						if (app.hasLastBrushHit)
						{
							const double dx = target.x - app.lastBrushHit.x;
							const double dy = target.y - app.lastBrushHit.y;
							const double dz = target.z - app.lastBrushHit.z;
							const double distance = std::sqrt(dx * dx + dy * dy + dz * dz);
							const double spacing = std::max(1.0, static_cast<double>(app.brushRadius) * 0.25);
							steps = std::clamp(static_cast<int>(std::ceil(distance / spacing)), 1, 64);
						}
						const easygen::Vec3 start = app.hasLastBrushHit ? app.lastBrushHit : target;
						for (int step = 1; step <= steps; ++step)
						{
							const double t = static_cast<double>(step) / static_cast<double>(steps);
							const easygen::Vec3 point{
								start.x + (target.x - start.x) * t,
								start.y + (target.y - start.y) * t,
								start.z + (target.z - start.z) * t
							};
							applyBrushAt(app, point, dt / static_cast<double>(steps), io.KeyCtrl);
						}
						app.lastBrushHit = target;
						app.hasLastBrushHit = true;
					}
					app.modifierPreviewDirty = true;
					app.dirty = true;
					updateWindowTitle(app);
				}
			}
			else if (app.strokeActive)
			{
				app.hasLastBrushHit = false;
				app.hasBrushSmoothHit = false;
			}
		}
		if (io.MouseDown[0] && !io.MouseDown[1] && !io.MouseDown[2] && app.activeTool == 3 && app.terrain.valid())
		{
			easygen::Ray ray;
			easygen::Vec3 hit;
			if (computeRay(app, io, ray) && app.terrain.raycast(ray, hit))
			{
				if (std::fabs(app.modifier.x - hit.x) > 1e-6 || std::fabs(app.modifier.y - hit.y) > 1e-6)
				{
					app.modifier.x = hit.x;
					app.modifier.y = hit.y;
					modifierEdited(app);
				}
			}
		}
		if (io.MouseDown[0] && !io.MouseDown[1] && !io.MouseDown[2] && app.activeTool == 6 && app.planterMode && app.terrain.valid())
		{
			easygen::Ray ray;
			easygen::Vec3 hit;
			if (computeRay(app, io, ray) && app.terrain.raycast(ray, hit))
			{
				if (!app.planterStrokeActive)
				{
					pushUndo(app);
					app.planterStrokeActive = true;
					app.planterAccumulator = 0.0;
				}
				app.planterAccumulator += dt * static_cast<double>(app.planterDensity);
				const int attempts = std::min(8, static_cast<int>(app.planterAccumulator));
				app.planterAccumulator -= static_cast<double>(attempts);
				bool planted = false;
				for (int i = 0; i < attempts; ++i)
				{
					planted = tryPlantRandom(app, hit) || planted;
				}
				if (planted)
				{
					app.dirty = true;
					updateWindowTitle(app);
				}
			}
		}
		if (!io.MouseDown[0])
		{
			app.strokeActive = false;
			app.hasLastBrushHit = false;
			app.hasBrushSmoothHit = false;
			app.planterStrokeActive = false;
			app.planterAccumulator = 0.0;
		}
	}

	void resetShortcutRepeat(AppState& app)
	{
		app.undoHoldTimer = 0.0f;
		app.undoRepeatTimer = 0.0f;
		app.redoHoldTimer = 0.0f;
		app.redoRepeatTimer = 0.0f;
	}

	bool shortcutKeyRepeated(ImGuiKey key, float deltaSeconds, float& holdTimer, float& repeatTimer)
	{
		if (ImGui::IsKeyPressed(key, false))
		{
			holdTimer = 0.0f;
			repeatTimer = 0.0f;
			return true;
		}
		if (!ImGui::IsKeyDown(key))
		{
			holdTimer = 0.0f;
			repeatTimer = 0.0f;
			return false;
		}
		holdTimer += deltaSeconds;
		if (holdTimer < 0.35f)
		{
			return false;
		}
		repeatTimer += deltaSeconds;
		if (repeatTimer < 0.06f)
		{
			return false;
		}
		repeatTimer -= 0.06f;
		return true;
	}

	void handleShortcuts(AppState& app, const ImGuiIO& io)
	{
		if (io.WantTextInput || ImGui::IsAnyItemActive() || io.MouseDown[0])
		{
			resetShortcutRepeat(app);
			return;
		}
		if (ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel))
		{
			resetShortcutRepeat(app);
			return;
		}
		if (ImGui::IsKeyPressed(ImGuiKey_F1, false))
		{
			resetShortcutRepeat(app);
			app.openHelp = true;
			return;
		}
		if (app.activeTool == 1 && toolSupportsInvert(app.sculptTool) && ImGui::IsKeyPressed(ImGuiKey_X, false))
		{
			app.brushInvert = !app.brushInvert;
			app.status = app.brushInvert ? "Brush invert on" : "Brush invert off";
			return;
		}
		if (!io.KeyCtrl)
		{
			resetShortcutRepeat(app);
			return;
		}
		if (ImGui::IsKeyPressed(ImGuiKey_N, false))
		{
			if (confirmSaveChanges(app))
			{
				newProject(app);
			}
			resetShortcutRepeat(app);
			return;
		}
		else if (ImGui::IsKeyPressed(ImGuiKey_O, false))
		{
			openProject(app);
			resetShortcutRepeat(app);
			return;
		}
		else if (ImGui::IsKeyPressed(ImGuiKey_S, false))
		{
			if (io.KeyShift)
			{
				saveProjectAs(app);
			}
			else
			{
				saveProjectInteractive(app);
			}
			resetShortcutRepeat(app);
			return;
		}
		const float dt = std::clamp(io.DeltaTime, 0.0f, 0.1f);
		const bool undoPressed = ImGui::IsKeyPressed(ImGuiKey_Z, false);
		if (shortcutKeyRepeated(ImGuiKey_Z, dt, app.undoHoldTimer, app.undoRepeatTimer))
		{
			if (undoPressed)
			{
				app.undoRepeatIsRedo = io.KeyShift;
			}
			if (app.undoRepeatIsRedo)
			{
				redo(app);
			}
			else
			{
				undo(app);
			}
		}
		if (shortcutKeyRepeated(ImGuiKey_Y, dt, app.redoHoldTimer, app.redoRepeatTimer))
		{
			redo(app);
		}
	}

	void drawUI(AppState& app)
	{
		ImGuiIO& io = ImGui::GetIO();
		maybeAutosave(app, static_cast<double>(io.DeltaTime));
		updateWindowTitle(app);
		if (ImGui::BeginMainMenuBar())
		{
			if (ImGui::BeginMenu("File"))
			{
				if (ImGui::MenuItem("New Project", "Ctrl+N"))
				{
					if (confirmSaveChanges(app))
					{
						newProject(app);
					}
				}
				if (ImGui::MenuItem("Open Project...", "Ctrl+O"))
				{
					openProject(app);
				}
				if (ImGui::MenuItem("Save Project", "Ctrl+S"))
				{
					saveProjectInteractive(app);
				}
				if (ImGui::MenuItem("Save Project As..."))
				{
					saveProjectAs(app);
				}
				if (ImGui::BeginMenu("Recent Projects", !app.recentProjects.empty()))
				{
					for (int i = 0; i < static_cast<int>(app.recentProjects.size()); ++i)
					{
						ImGui::PushID(i);
						const std::string label = std::filesystem::path(app.recentProjects[static_cast<std::size_t>(i)]).filename().string();
						if (ImGui::MenuItem(label.c_str()))
						{
							openProjectAtPath(app, app.recentProjects[static_cast<std::size_t>(i)]);
						}
						ImGui::PopID();
					}
					ImGui::Separator();
					if (ImGui::MenuItem("Clear Recent"))
					{
						app.recentProjects.clear();
					}
					ImGui::EndMenu();
				}
				ImGui::Separator();
				if (ImGui::MenuItem("Open Reference Map..."))
				{
					openReference(app);
				}
				if (ImGui::BeginMenu("Import"))
				{
					if (ImGui::MenuItem("Existing Terrain (Map)..."))
					{
						importExistingTerrain(app);
					}
					if (ImGui::MenuItem("Heightmap (BMP)...", nullptr, false, app.terrain.valid()))
					{
						importHeightmap(app);
					}
					if (ImGui::MenuItem("Alphamap (PCX)...", nullptr, false, app.terrain.valid()))
					{
						importAlphamap(app);
					}
					ImGui::EndMenu();
				}
				if (ImGui::BeginMenu("Export"))
				{
					if (ImGui::MenuItem("Terrain Map...", nullptr, false, app.terrain.valid()))
					{
						app.openExportPopup = true;
					}
					if (ImGui::MenuItem("Shader Only", nullptr, false, app.terrain.valid()))
					{
						app.openShaderOnlyPopup = true;
					}
					if (ImGui::MenuItem("Heightmap (BMP)...", nullptr, false, app.terrain.valid()))
					{
						exportHeightmap(app);
					}
					if (ImGui::MenuItem("Alphamap (PCX)...", nullptr, false, app.terrain.valid()))
					{
						exportAlphamap(app);
					}
					ImGui::EndMenu();
				}
				ImGui::Separator();
				if (ImGui::MenuItem("Quit"))
				{
					requestQuit(app);
				}
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("Edit"))
			{
				if (ImGui::MenuItem("Undo", "Ctrl+Z", false, !app.undoStack.empty()))
				{
					undo(app);
				}
				if (ImGui::MenuItem("Redo", "Ctrl+Y", false, !app.redoStack.empty()))
				{
					redo(app);
				}
				ImGui::Separator();
				if (ImGui::MenuItem("Clear Excluded Triangles"))
				{
					clearExcludedTriangles(app);
				}
				ImGui::Separator();
				if (ImGui::MenuItem("Preferences..."))
				{
					app.openPreferences = true;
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
				if (ImGui::MenuItem("Texture", nullptr, app.terrainViewMode == 0))
				{
					app.terrainViewMode = 0;
					applyTerrainViewMode(app);
				}
				if (ImGui::MenuItem("Flat", nullptr, app.terrainViewMode == 1))
				{
					app.terrainViewMode = 1;
					applyTerrainViewMode(app);
				}
				if (ImGui::MenuItem("Alphamap", nullptr, app.terrainViewMode == 2))
				{
					app.terrainViewMode = 2;
					applyTerrainViewMode(app);
				}
				if (ImGui::MenuItem("Wireframe", nullptr, app.terrainViewMode == 3))
				{
					app.terrainViewMode = 3;
					applyTerrainViewMode(app);
				}
				ImGui::Separator();
				ImGui::MenuItem("Show Reference", nullptr, &app.showReference);
				ImGui::MenuItem("Reference Wireframe", nullptr, &app.referenceWireframe);
				ImGui::MenuItem("Hide Utility Shaders", nullptr, &app.hideUtility);
				ImGui::Separator();
				ImGui::MenuItem("Quad Frame", nullptr, &app.terrainQuadFrame);
				ImGui::MenuItem("Tri Frame", nullptr, &app.terrainTriFrame);
				ImGui::MenuItem("Culling", nullptr, &app.viewCulling);
				ImGui::MenuItem("Smooth Shading", nullptr, &app.terrainSmoothShading);
				ImGui::MenuItem("Axes", nullptr, &app.showAxes);
				ImGui::MenuItem("Grid", nullptr, &app.showGrid);
				ImGui::MenuItem("Show Excluded Triangles", nullptr, &app.showExcludedTriangles);
				ImGui::MenuItem("Steep Triangles", nullptr, &app.showSteepTriangles);
				ImGui::Separator();
				ImGui::MenuItem("Player Camera", nullptr, &app.playerCamera);
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("Help"))
			{
				if (ImGui::MenuItem("Controls", "F1"))
				{
					app.openHelp = true;
				}
				ImGui::Separator();
				if (ImGui::MenuItem("About EasyGen"))
				{
					app.openAbout = true;
				}
				ImGui::EndMenu();
			}
			ImGui::EndMainMenuBar();
		}

		if (app.openHeightmapImportPopup)
		{
			ImGui::OpenPopup("Import Heightmap");
			app.openHeightmapImportPopup = false;
		}
		if (ImGui::BeginPopupModal("Import Heightmap", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			ImGui::TextWrapped("%s", std::filesystem::path(app.heightmapImport.path).filename().string().c_str());
			ImGui::InputFloat("Min height", &app.heightmapImport.minHeight, 16.0f, 128.0f, "%.1f");
			ImGui::InputFloat("Max height", &app.heightmapImport.maxHeight, 16.0f, 128.0f, "%.1f");
			ImGui::InputFloat("Vertical scale", &app.heightmapImport.verticalScale, 0.1f, 0.5f, "%.2f");
			ImGui::InputFloat("Clip min", &app.heightmapImport.clipMin, 0.05f, 0.1f, "%.2f");
			ImGui::InputFloat("Clip max", &app.heightmapImport.clipMax, 0.05f, 0.1f, "%.2f");
			ImGui::InputInt("Smoothing passes", &app.heightmapImport.smoothingPasses, 1, 4);
			ImGui::BeginDisabled(app.heightmapImport.resize);
			ImGui::InputInt("Target cells X", &app.heightmapImport.targetCellsX, 1, 16);
			ImGui::InputInt("Target cells Y", &app.heightmapImport.targetCellsY, 1, 16);
			ImGui::EndDisabled();
			ImGui::Checkbox("Resize grid to image", &app.heightmapImport.resize);
			if (ImGui::Button("Import"))
			{
				std::string error;
				if (applyHeightmapImport(app, app.heightmapImport, error))
				{
					app.heightmapImport.active = false;
					ImGui::CloseCurrentPopup();
				}
				else
				{
					showError(app, error);
				}
			}
			ImGui::SameLine();
			if (ImGui::Button("Cancel"))
			{
				app.heightmapImport.active = false;
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}

		if (app.openShaderOnlyPopup)
		{
			ImGui::OpenPopup("Export Shader Only");
			app.openShaderOnlyPopup = false;
		}
		if (ImGui::BeginPopupModal("Export Shader Only", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			ImGui::TextUnformatted("Choose the shader template to export:");
			ImGui::RadioButton("Standard", &app.exportShaderTemplate, 0);
			ImGui::RadioButton("Q3Map2", &app.exportShaderTemplate, 1);
			ImGui::RadioButton("WolfET", &app.exportShaderTemplate, 2);
			ImGui::Separator();
			const std::string shaderFile = app.terrainShaderFile[0] == '\0' ? "terrain.shader" : app.terrainShaderFile;
			const std::filesystem::path target = std::filesystem::path(app.materialOutputRoot) / "scripts" / shaderFile;
			ImGui::TextDisabled("Target: %s", target.string().c_str());
			if (app.useCustomShader)
			{
				ImGui::TextDisabled("Custom shader override is enabled; the selected template will not be used.");
			}
			if (app.materialOutputRoot[0] == '\0')
			{
				ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "Set a Material root in the export dialog first.");
			}
			ImGui::Separator();
			ImGui::BeginDisabled(app.materialOutputRoot[0] == '\0');
			if (ImGui::Button("Export"))
			{
				ImGui::CloseCurrentPopup();
				exportShaderOnly(app);
			}
			ImGui::EndDisabled();
			ImGui::SameLine();
			if (ImGui::Button("Cancel"))
			{
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}
		if (app.openExportPopup)
		{
			ImGui::OpenPopup("Export Terrain");
			app.openExportPopup = false;
		}
		if (ImGui::BeginPopupModal("Export Terrain", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			if (ImGui::BeginTabBar("##export-tabs"))
			{
				if (ImGui::BeginTabItem("Map"))
				{
					ImGui::Checkbox("Thin mesh", &app.exportThinMesh);
					ImGui::SameLine();
					ImGui::Checkbox("Export all triangles", &app.exportAllTriangles);
					ImGui::Checkbox("Add info_player_start", &app.exportAddPlayerStart);
					ImGui::SameLine();
					ImGui::Checkbox("Include models", &app.exportIncludeModels);
					ImGui::Checkbox("Insert into existing map", &app.exportInsertExisting);
					ImGui::SameLine();
					ImGui::Checkbox("Insert into skybox", &app.exportSkybox);
					ImGui::Checkbox("Enable breath (Q3TA)", &app.exportEnableBreath);
					ImGui::SameLine();
					ImGui::Checkbox("Enable dust (Q3TA)", &app.exportEnableDust);
					const std::size_t totalBrushes = app.terrain.brushCount(true);
					const std::size_t exportedBrushes = app.terrain.brushCount(app.exportAllTriangles);
					ImGui::Text("Terrain brushes: %zu", exportedBrushes);
					if (exportedBrushes != totalBrushes)
					{
						ImGui::SameLine();
						ImGui::TextDisabled("(%zu total, %zu excluded)", totalBrushes, totalBrushes - exportedBrushes);
					}
					ImGui::InputText("Side shader", app.exportSideShader, sizeof(app.exportSideShader));
					ImGui::InputText("Grid size", app.exportGridsize, sizeof(app.exportGridsize));
					ImGui::InputText("Sky shader", app.exportSkyShader, sizeof(app.exportSkyShader));
					ImGui::EndTabItem();
				}
				if (ImGui::BeginTabItem("Material"))
				{
					ImGui::Checkbox("Write alphamap + shader", &app.writeMaterialFiles);
					ImGui::InputText("Top shader", app.terrainTopShader, sizeof(app.terrainTopShader));
					materialRootEditor(app, "Browse...##material-root");
					ImGui::InputText("Shader folder", app.terrainShaderFolder, sizeof(app.terrainShaderFolder));
					ImGui::InputText("Shader name", app.terrainShaderName, sizeof(app.terrainShaderName));
					ImGui::InputText("Shader file name", app.terrainShaderFile, sizeof(app.terrainShaderFile));
					if (ImGui::IsItemHovered())
					{
						ImGui::SetTooltip("File name written to <Material root>/scripts. The file is created automatically if it does not exist.");
					}
					ImGui::InputText("Alphamap", app.terrainAlphamap, sizeof(app.terrainAlphamap));
					ImGui::EndTabItem();
				}
				if (ImGui::BeginTabItem("Shader"))
				{
					ImGui::Combo("Shader template", &app.exportShaderTemplate, "Standard\0Q3Map2\0WolfET\0");
					if (ImGui::Button("Preview / Edit Shader"))
					{
						const easygen::TerrainExportOptions options = makeExportOptions(app);
						app.shaderPreviewText = easygen::generateTerrainShader(app.terrain, app.material, options.shaderBase, options.shaderTemplate);
						app.shaderPreviewBuffer.assign(65536, 0);
						std::strncpy(app.shaderPreviewBuffer.data(), app.shaderPreviewText.c_str(), app.shaderPreviewBuffer.size() - 1);
						app.openShaderPreview = true;
						ImGui::CloseCurrentPopup();
					}
					ImGui::EndTabItem();
				}
				ImGui::EndTabBar();
			}
			ImGui::Separator();
			if (ImGui::Button("Export"))
			{
				ImGui::CloseCurrentPopup();
				exportTerrain(app);
			}
			ImGui::SameLine();
			if (ImGui::Button("Export Shader Only"))
			{
				ImGui::CloseCurrentPopup();
				app.openShaderOnlyPopup = true;
			}
			ImGui::SameLine();
			if (ImGui::Button("Cancel"))
			{
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}
		if (app.openShaderPreview)
		{
			ImGui::OpenPopup("Shader Preview");
			app.openShaderPreview = false;
		}
		if (ImGui::BeginPopupModal("Shader Preview", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			ImGui::Checkbox("Use custom shader for export", &app.useCustomShader);
			if (!app.shaderPreviewBuffer.empty())
			{
				const float shaderScale = std::clamp(app.uiScale, 0.75f, 2.0f);
				ImGui::InputTextMultiline("##shader-edit", app.shaderPreviewBuffer.data(), app.shaderPreviewBuffer.size(), ImVec2(720.0f * shaderScale, 480.0f * shaderScale), ImGuiInputTextFlags_AllowTabInput);
				if (app.useCustomShader)
				{
					app.customShaderText = app.shaderPreviewBuffer.data();
				}
			}
			if (ImGui::Button("Close"))
			{
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}

		if (app.openPreferences)
		{
			ImGui::OpenPopup("Preferences");
			app.openPreferences = false;
		}
		if (ImGui::BeginPopupModal("Preferences", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			bool projectSettingsChanged = false;
			if (ImGui::Combo("Theme", &app.theme, "Dark\0Light\0Midnight\0Warm\0Windows XP\0"))
			{
				app.theme = std::clamp(app.theme, 0, 4);
				applyTheme(app);
				savePreferences(app);
			}
			if (ImGui::SliderFloat("UI scale", &app.uiScale, 0.75f, 2.0f, "%.2f"))
			{
				applyUiScale(app);
				savePreferences(app);
			}
			ImGui::SameLine();
			if (ImGui::Button("Reset"))
			{
				app.uiScale = 1.0f;
				applyUiScale(app);
				savePreferences(app);
			}
			if (textureRootEditor(app, "Browse...##texture-root-prefs"))
			{
				projectSettingsChanged = true;
			}
			projectSettingsChanged |= materialRootEditor(app, "Browse...##material-root-prefs");
			projectSettingsChanged |= ImGui::SliderFloat("Fly speed", &app.flySpeed, 100.0f, 4000.0f, "%.0f");
			ImGui::SliderFloat("Player height", &app.playerHeight, 16.0f, 256.0f, "%.0f");
			ImGui::SliderFloat("Slope threshold", &app.slopeThreshold, 1.0f, 89.0f, "%.0f");
			ImGui::InputInt("Undo levels", &app.undoLimit);
			app.undoLimit = std::clamp(app.undoLimit, 1, 256);
			if (projectSettingsChanged)
			{
				app.textureBrowser.scanRequested = true;
				app.dirty = true;
				updateWindowTitle(app);
			}
			if (ImGui::Button("Close"))
			{
				savePreferences(app);
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}

		if (app.openHelp)
		{
			ImGui::OpenPopup("Controls");
			app.openHelp = false;
		}
		if (ImGui::BeginPopupModal("Controls", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			ImGui::TextUnformatted(
				"Viewport\n"
				"  WASD / arrows: fly (cursor over viewport)\n"
				"  Q / E or PageUp / PageDown: down / up\n"
				"  Right-drag: look\n"
				"  Middle-drag: pan\n"
				"  Wheel: forward / back\n"
				"  Shift: faster, Ctrl: slower\n"
				"  Left-drag: sculpt or paint\n"
				"  Hold Ctrl while sculpting: temporarily invert\n"
				"  X: toggle brush invert\n"
				"  Shift+Wheel: brush radius\n"
				"  Ctrl+Wheel: brush strength (Sculpt)\n"
				"  Height/Slope mask: restrict brush to matching terrain\n\n"
				"Modifiers\n"
				"  Left-click/drag on terrain: place active modifier\n"
				"  Shift+Wheel: radius\n"
				"  Ctrl+Wheel: height\n\n"
				"Session\n"
				"  Ctrl+Z / Ctrl+Y: undo / redo (hold to repeat)\n"
				"  Ctrl+S: save project\n"
				"  Ctrl+O: open project\n"
				"  Ctrl+N: new project\n"
				"  F1: controls");
			if (ImGui::Button("Close"))
			{
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}

		if (app.openAbout)
		{
			ImGui::OpenPopup("About EasyGen");
			app.openAbout = false;
		}
		if (ImGui::BeginPopupModal("About EasyGen", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			ImGui::Text("EasyGen %s", kEasyGenVersion);
			ImGui::Separator();
			ImGui::TextUnformatted("Terrain generator and editor for Quake III engine games.");
			ImGui::Text("Current version: %s", kEasyGenVersion);
			ImGui::TextUnformatted("Original version: EasyGen 1.42");
			ImGui::TextUnformatted("Original author: Francesco Bancalà");
			ImGui::TextUnformatted("Portable rewrite using SDL2, Dear ImGui, zlib and stb_image.");
			ImGui::TextUnformatted("Project format: .egn v5");
			ImGui::TextUnformatted("Original source and notes are preserved under legacy/.");
			ImGui::TextLinkOpenURL("Original website", "http://www.webalice.it/bancala/");
			if (ImGui::Button("Close"))
			{
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}

		if (app.textureBrowser.openRequested)
		{
			ImGui::OpenPopup("Texture Browser");
			app.textureBrowser.openRequested = false;
		}
		if (app.textureBrowser.scanRequested)
		{
			scanTextures(app);
			app.textureBrowser.scanRequested = false;
		}
		if (ImGui::BeginPopupModal("Texture Browser", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			const float browserScale = std::clamp(app.uiScale, 0.75f, 2.0f);
			const std::string activeLayerName = app.activeLayer >= 0 && app.activeLayer < static_cast<int>(app.material.layers.size())
				? app.material.layers[static_cast<std::size_t>(app.activeLayer)].name
				: "None";
			ImGui::Button(("Drop a texture here to assign it to: " + activeLayerName + "##texture-drop").c_str(), ImVec2(-1.0f, 30.0f * browserScale));
			if (ImGui::BeginDragDropTarget())
			{
				if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("EASYGEN_TEXTURE"))
				{
					assignTextureToActiveLayer(app, static_cast<const char*>(payload->Data));
				}
				ImGui::EndDragDropTarget();
			}
			ImGui::InputText("Filter", app.textureBrowser.filter, sizeof(app.textureBrowser.filter));
			ImGui::Text("%zu textures", app.textureBrowser.entries.size());
			const std::string filter = lowerString(app.textureBrowser.filter);
			if (ImGui::BeginChild("##texture-browser-list", ImVec2(560.0f * browserScale, 420.0f * browserScale), true))
			{
				for (int i = 0; i < static_cast<int>(app.textureBrowser.entries.size()); ++i)
				{
					const std::string& entry = app.textureBrowser.entries[static_cast<std::size_t>(i)];
					if (!filter.empty() && lowerString(entry).find(filter) == std::string::npos)
					{
						continue;
					}
					ImGui::PushID(i);
					const float thumbnailExtent = 64.0f * browserScale;
					const GLuint thumbnail = ImGui::IsRectVisible(ImVec2(thumbnailExtent, thumbnailExtent))
						? textureBrowserThumbnail(app, entry)
						: 0;
					if (thumbnail != 0)
					{
						ImGui::Image(static_cast<ImTextureID>(thumbnail), ImVec2(thumbnailExtent, thumbnailExtent), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
					}
					else
					{
						ImGui::Dummy(ImVec2(thumbnailExtent, thumbnailExtent));
					}
					ImGui::SameLine();
					if (ImGui::Selectable(entry.c_str(), false, 0, ImVec2(0.0f, thumbnailExtent)))
					{
						assignTextureToActiveLayer(app, entry);
						app.textureBrowser.open = false;
						ImGui::CloseCurrentPopup();
					}
					if (ImGui::BeginDragDropSource())
					{
						ImGui::SetDragDropPayload("EASYGEN_TEXTURE", entry.c_str(), entry.size() + 1);
						ImGui::TextUnformatted(entry.c_str());
						ImGui::EndDragDropSource();
					}
					ImGui::PopID();
				}
			}
			ImGui::EndChild();
			if (ImGui::Button("Rescan"))
			{
				app.textureBrowser.scanRequested = true;
			}
			ImGui::SameLine();
			if (ImGui::Button("Close"))
			{
				app.textureBrowser.open = false;
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}

		if (app.modelBrowser.openRequested)
		{
			ImGui::OpenPopup("Model Browser");
			app.modelBrowser.openRequested = false;
		}
		if (app.modelBrowser.scanRequested)
		{
			scanModels(app);
			app.modelBrowser.scanRequested = false;
		}
		if (ImGui::BeginPopupModal("Model Browser", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			const float browserScale = std::clamp(app.uiScale, 0.75f, 2.0f);
			ImGui::InputText("Filter", app.modelBrowser.filter, sizeof(app.modelBrowser.filter));
			ImGui::Text("%zu models", app.modelBrowser.entries.size());
			ImGui::TextDisabled("Texture root: %s", app.textureRoot[0] != '\0' ? app.textureRoot : "(not set)");
			if (app.modelBrowser.entries.empty())
			{
				ImGui::TextWrapped("No MD3 models found. Set Texture root to the game folder containing .pk3 files (for example etmain or baseq3), or its textures folder.");
			}
			const std::string filter = lowerString(app.modelBrowser.filter);
			if (ImGui::BeginChild("##model-browser-list", ImVec2(560.0f * browserScale, 420.0f * browserScale), true))
			{
				for (int i = 0; i < static_cast<int>(app.modelBrowser.entries.size()); ++i)
				{
					const std::string& entry = app.modelBrowser.entries[static_cast<std::size_t>(i)];
					if (!filter.empty() && lowerString(entry).find(filter) == std::string::npos)
					{
						continue;
					}
					ImGui::PushID(i);
					const float rowStartY = ImGui::GetCursorPosY();
					const float thumbnailExtent = 64.0f * browserScale;
					const GLuint thumbnail = ImGui::IsRectVisible(ImVec2(thumbnailExtent, thumbnailExtent))
						? modelBrowserThumbnail(app, entry)
						: 0;
					if (thumbnail != 0)
					{
						ImGui::Image(static_cast<ImTextureID>(thumbnail), ImVec2(thumbnailExtent, thumbnailExtent), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
					}
					else
					{
						ImGui::Dummy(ImVec2(thumbnailExtent, thumbnailExtent));
					}
					ImGui::SameLine();
					ImGui::SetCursorPosY(rowStartY + (thumbnailExtent - ImGui::GetFrameHeight()) * 0.5f);
					bool selected = app.modelBrowser.selected.find(entry) != app.modelBrowser.selected.end();
					if (ImGui::Checkbox(entry.c_str(), &selected))
					{
						if (selected)
						{
							app.modelBrowser.selected.insert(entry);
						}
						else
						{
							app.modelBrowser.selected.erase(entry);
						}
					}
					ImGui::PopID();
				}
			}
			ImGui::EndChild();
			ImGui::Text("%zu selected", app.modelBrowser.selected.size());
			ImGui::BeginDisabled(app.modelBrowser.selected.empty());
			if (ImGui::Button("Load Selected"))
			{
				if (loadSelectedModels(app) > 0)
				{
					app.modelBrowser.open = false;
					ImGui::CloseCurrentPopup();
				}
			}
			ImGui::EndDisabled();
			ImGui::SameLine();
			if (ImGui::Button("Rescan"))
			{
				app.modelBrowser.scanRequested = true;
			}
			ImGui::SameLine();
			if (ImGui::Button("Close"))
			{
				app.modelBrowser.open = false;
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}

		const float menuHeight = ImGui::GetFrameHeight();
		const float uiScale = std::clamp(app.uiScale, 0.75f, 2.0f);
		const float toolbarHeight = 34.0f * uiScale;
		const float statusHeight = 26.0f * uiScale;
		const float leftWidth = 84.0f * uiScale;
		const float inspectorWidth = 380.0f * uiScale;
		const float contentTop = menuHeight + toolbarHeight;
		const float contentHeight = std::max(100.0f, io.DisplaySize.y - contentTop - statusHeight);

		ImGui::SetNextWindowPos(ImVec2(0.0f, menuHeight));
		ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, toolbarHeight));
		ImGui::SetNextWindowBgAlpha(0.96f);
		ImGui::Begin(
			"##toolbar",
			nullptr,
			ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
			ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar |
			ImGuiWindowFlags_NoScrollWithMouse);
		if (ImGui::Button("New"))
		{
			if (confirmSaveChanges(app))
			{
				newProject(app);
			}
		}
		ImGui::SameLine();
		if (ImGui::Button("Open"))
		{
			openProject(app);
		}
		ImGui::SameLine();
		if (ImGui::Button("Save"))
		{
			saveProjectInteractive(app);
		}
		ImGui::SameLine();
		if (ImGui::Button("Undo") && !app.undoStack.empty())
		{
			undo(app);
		}
		ImGui::SameLine();
		if (ImGui::Button("Redo") && !app.redoStack.empty())
		{
			redo(app);
		}
		ImGui::SameLine();
		if (ImGui::Button("Export"))
		{
			app.openExportPopup = true;
		}
		ImGui::SameLine();
		if (ImGui::Button("Help"))
		{
			app.openHelp = true;
		}
		ImGui::SameLine(0.0f, 16.0f);
		ImGui::Text("Terrain: %zu brushes", app.terrain.brushCount(true));
		if (ImGui::IsItemHovered())
		{
			const std::size_t total = app.terrain.brushCount(true);
			const std::size_t exported = app.terrain.brushCount(false);
			if (exported != total)
			{
				ImGui::SetTooltip("%zu triangles total, %zu excluded, %zu exported", total, total - exported, exported);
			}
			else
			{
				ImGui::SetTooltip("%zu triangles (2 per cell), 1 brush each on export", total);
			}
		}
		ImGui::End();

		ImGui::SetNextWindowPos(ImVec2(0.0f, contentTop));
		ImGui::SetNextWindowSize(ImVec2(leftWidth, contentHeight));
		ImGui::SetNextWindowBgAlpha(0.96f);
		ImGui::Begin(
			"##toolrail",
			nullptr,
			ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
			ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar |
			ImGuiWindowFlags_NoScrollWithMouse);
		const char* toolNames[] = { "Reference", "Sculpt", "Paint", "Modifiers", "Size", "Layers", "Models", "View", "Export" };
		for (int i = 0; i < static_cast<int>(sizeof(toolNames) / sizeof(toolNames[0])); ++i)
		{
			if (ImGui::Selectable(toolNames[i], app.activeTool == i, 0, ImVec2(0.0f, 28.0f * uiScale)))
			{
				app.activeTool = i;
				if (i == 1 && app.sculptTool == BrushPaint)
				{
					app.sculptTool = 0;
				}
				if (i == 2)
				{
					app.sculptTool = BrushPaint;
				}
			}
		}
		ImGui::Separator();
		if (ImGui::Button("Help", ImVec2(-1.0f, 0.0f)))
		{
			app.openHelp = true;
		}
		ImGui::End();

		ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - inspectorWidth, contentTop));
		ImGui::SetNextWindowSize(ImVec2(inspectorWidth, contentHeight));
		ImGui::SetNextWindowBgAlpha(0.95f);
		ImGui::Begin(
			"Inspector",
			nullptr,
			ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
			ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysVerticalScrollbar);
		ImGui::TextUnformatted(toolNames[std::clamp(app.activeTool, 0, 8)]);
		ImGui::Separator();

		if (app.activeTool == 0)
		{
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
				ImGui::Text("Reference models: %zu", app.referenceModels.size());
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
			if (ImGui::Button("Import Existing Terrain..."))
			{
				importExistingTerrain(app);
			}
		}

		if (app.activeTool == 4)
		{
		ImGui::SeparatorText("Terrain");
		ImGui::Text("Grid: %d x %d  Height: %.1f .. %.1f", app.terrain.cellsX(), app.terrain.cellsY(), app.terrain.minHeight(), app.terrain.maxHeight());
		ImGui::Text("Cell size: %.1f x %.1f", app.terrain.cellWidth(), app.terrain.cellHeight());
		const std::size_t totalBrushes = app.terrain.brushCount(true);
		const std::size_t excludedBrushes = totalBrushes - app.terrain.brushCount(false);
		if (excludedBrushes > 0)
		{
			ImGui::Text("Brushes: %zu total (%zu excluded, %zu exported)", totalBrushes, excludedBrushes, totalBrushes - excludedBrushes);
		}
		else
		{
			ImGui::Text("Brushes: %zu", totalBrushes);
		}
		ImGui::SeparatorText("Terrain size");
		ImGui::TextDisabled("Ctrl+Click a slider to type an exact value.");
		const auto terrainFloatSlider = [&](const char* label, float* value, float minValue, float maxValue, const char* format, ImGuiSliderFlags flags = 0) {
			const bool changed = ImGui::SliderFloat(label, value, minValue, maxValue, format, flags);
			if (ImGui::IsItemActivated())
			{
				beginTerrainFieldEdit(app);
			}
			if (changed)
			{
				applyTerrainFieldEdit(app);
			}
			if (ImGui::IsItemDeactivated())
			{
				endTerrainFieldEdit(app);
			}
		};
		const auto terrainIntSlider = [&](const char* label, int* value, int minValue, int maxValue) {
			const bool changed = ImGui::SliderInt(label, value, minValue, maxValue);
			if (ImGui::IsItemActivated())
			{
				beginTerrainFieldEdit(app);
			}
			if (changed)
			{
				applyTerrainFieldEdit(app);
			}
			if (ImGui::IsItemDeactivated())
			{
				endTerrainFieldEdit(app);
			}
		};
		ImGui::Checkbox("Preserve terrain shape", &app.terrainLockShape);
		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip(
				"Keep existing heights when resizing.\n"
				"New area created by extending is filled with Origin Z.\n"
				"Uncheck to reset all heights to Origin Z.");
		}
		if (!app.terrainLockShape)
		{
			ImGui::TextColored(ImVec4(1.0f, 0.72f, 0.32f, 1.0f), "Resizing will reset all heights to Origin Z.");
		}
		ImGui::Checkbox("Preserve painting", &app.terrainPreservePainting);
		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip(
				"Keep existing layer painting at the same position when resizing.\n"
				"Uncheck to clear all layer painting to layer 0.");
		}
		if (!app.terrainPreservePainting)
		{
			ImGui::TextColored(ImVec4(1.0f, 0.72f, 0.32f, 1.0f), "Resizing will reset layer painting to layer 0.");
		}
		ImGui::Combo("X align", &app.terrainAlignX, "Left\0Center\0Right\0");
		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip(
				"Which side new area is added to or cropped from when resizing in X.\n"
				"Existing terrain stays at the same world position.");
		}
		ImGui::Combo("Y align", &app.terrainAlignY, "Bottom\0Center\0Top\0");
		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip(
				"Which side new area is added to or cropped from when resizing in Y.\n"
				"Existing terrain stays at the same world position.");
		}
		terrainFloatSlider("Width X", &app.terrainWidthX, 64.0f, 65536.0f, "%.0f", ImGuiSliderFlags_Logarithmic);
		terrainFloatSlider("Width Y", &app.terrainWidthY, 64.0f, 65536.0f, "%.0f", ImGuiSliderFlags_Logarithmic);
		terrainFloatSlider("Origin X", &app.terrainOriginX, -65536.0f, 65536.0f, "%.0f");
		terrainFloatSlider("Origin Y", &app.terrainOriginY, -65536.0f, 65536.0f, "%.0f");
		terrainFloatSlider("Origin Z", &app.terrainOriginZ, -16384.0f, 16384.0f, "%.1f");
		terrainIntSlider("Cells X", &app.terrainCellsX, 2, 512);
		terrainIntSlider("Cells Y", &app.terrainCellsY, 2, 512);
		ImGui::TextWrapped("Cells X/Y = quads per axis (2..512). Each quad is 2 triangles and exports as 2 brushes.");
		if (ImGui::Button("Apply Size"))
		{
			applyTerrainSize(app);
		}
		if (ImGui::IsItemHovered())
		{
			ImGui::SetTooltip("Apply the width, height, and cell-count changes.");
		}
		ImGui::SameLine();
		ImGui::BeginDisabled(!app.hasReference);
		if (ImGui::Button("Fit to Reference"))
		{
			fitTerrain(app);
		}
		ImGui::EndDisabled();
		ImGui::InputFloat("Max height", &app.terrainMaxHeight, 16.0f, 64.0f, "%.1f");
		if (ImGui::Button("Apply Max Height"))
		{
			applyTerrainMaxHeight(app);
		}
		ImGui::SameLine();
		ImGui::Checkbox("Enlarge mirror", &app.mirrorEnlarge);
		if (ImGui::Button("Flip X"))
		{
			flipTerrainX(app);
		}
		ImGui::SameLine();
		if (ImGui::Button("Flip Y"))
		{
			flipTerrainY(app);
		}
		ImGui::SameLine();
		if (ImGui::Button("Mirror X"))
		{
			mirrorTerrainX(app, app.mirrorEnlarge);
		}
		ImGui::SameLine();
		if (ImGui::Button("Mirror Y"))
		{
			mirrorTerrainY(app, app.mirrorEnlarge);
		}
		if (ImGui::Button("Get Origin From Reference") && app.hasReference)
		{
			const float originX = static_cast<float>(referenceGroundMin(app).x);
			const float originY = static_cast<float>(referenceGroundMin(app).y);
			const float originZ = static_cast<float>(app.reference.floorHeight - 4.0);
			pushUndo(app);
			app.terrain.translate(
				static_cast<double>(originX) - app.terrain.minX(),
				static_cast<double>(originY) - app.terrain.minY(),
				static_cast<double>(originZ) - static_cast<double>(app.terrainOriginZ));
			app.terrainOriginX = originX;
			app.terrainOriginY = originY;
			app.terrainOriginZ = originZ;
			app.modifierPreviewDirty = true;
			app.dirty = true;
			updateWindowTitle(app);
			app.status = "Moved terrain origin to reference";
		}
		ImGui::Checkbox("Show excluded triangles", &app.showExcludedTriangles);
		}

		if (app.activeTool == 1 || app.activeTool == 2)
		{
		ImGui::SeparatorText(app.activeTool == 1 ? "Sculpt" : "Paint");
		if (app.activeTool == 1)
		{
			ImGui::Combo("Tool", &app.sculptTool, "Raise\0Lower\0Smooth\0Flatten\0Paint Layer\0Swap Diagonal\0Exclude Triangle\0Noise\0Terrace\0Set Height\0Inflate/Pinch\0Erosion\0Ridge/Carve\0");
			if (app.sculptTool == BrushPaint)
			{
				app.activeTool = 2;
			}
		}
		else
		{
			app.sculptTool = BrushPaint;
			ImGui::TextUnformatted("Paint Layer");
		}
		if (app.sculptTool != BrushSwapDiagonal && app.sculptTool != BrushExcludeTriangle)
		{
			if (ImGui::Combo("Preset", &app.brushPresetIndex, "Custom\0Fine Detail\0Medium\0Broad\0Soft\0Sharp\0"))
			{
				const int presetCount = static_cast<int>(sizeof(kBrushPresets) / sizeof(kBrushPresets[0]));
				if (app.brushPresetIndex > 0 && app.brushPresetIndex <= presetCount)
				{
					const BrushPreset& preset = kBrushPresets[app.brushPresetIndex - 1];
					app.brushRadius = preset.radius;
					app.brushStrength = preset.strength;
					app.brushFalloff = preset.falloff;
				}
			}
			if (ImGui::SliderFloat("Radius", &app.brushRadius, 16.0f, 8192.0f, "%.0f", ImGuiSliderFlags_Logarithmic))
			{
				app.brushPresetIndex = 0;
			}
			ImGui::SliderFloat("Stabilizer", &app.brushStabilizer, 0.0f, 0.95f, "%.2f");
		}
		if (isSculptBrush(app.sculptTool) && app.sculptTool != BrushPaint)
		{
			if (ImGui::SliderFloat("Strength", &app.brushStrength, 0.1f, 8.0f, "%.1f"))
			{
				app.brushPresetIndex = 0;
			}
			if (ImGui::SliderFloat("Falloff", &app.brushFalloff, 0.25f, 4.0f, "%.2f"))
			{
				app.brushPresetIndex = 0;
			}
			if (app.sculptTool == BrushRaise || app.sculptTool == BrushLower || app.sculptTool == BrushRidgeCarve)
			{
				ImGui::Checkbox(app.sculptTool == BrushRidgeCarve ? "Carve (X)" : "Invert raise/lower (X)", &app.brushInvert);
			}
			if (app.sculptTool == BrushInflatePinch)
			{
				ImGui::Checkbox("Pinch instead of inflate (X)", &app.brushInvert);
			}
			if (toolSupportsInvert(app.sculptTool))
			{
				ImGui::TextDisabled("Hold Ctrl to temporarily invert");
			}
			if (app.sculptTool == BrushFlatten || app.sculptTool == BrushSetHeight)
			{
				ImGui::Checkbox("Use cursor height", &app.flattenUseCursorHeight);
				ImGui::BeginDisabled(app.flattenUseCursorHeight);
				ImGui::InputFloat(app.sculptTool == BrushSetHeight ? "Target height" : "Flatten height", &app.flattenHeight, 8.0f, 32.0f, "%.1f");
				ImGui::EndDisabled();
				if (ImGui::Button("Pick from Cursor") && app.cursorTerrainValid)
				{
					app.flattenHeight = static_cast<float>(app.cursorTerrainHit.z);
					app.flattenUseCursorHeight = false;
				}
			}
			if (app.sculptTool == BrushTerrace)
			{
				ImGui::SliderFloat("Terrace step", &app.brushTerraceStep, 1.0f, 2048.0f, "%.0f", ImGuiSliderFlags_Logarithmic);
			}
			ImGui::Checkbox("Height mask", &app.brushMaskHeight);
			if (app.brushMaskHeight)
			{
				ImGui::SliderFloat("Mask min", &app.brushMaskMin, -2048.0f, 4096.0f, "%.0f");
				ImGui::SliderFloat("Mask max", &app.brushMaskMax, -2048.0f, 4096.0f, "%.0f");
			}
			ImGui::Checkbox("Slope mask", &app.brushMaskSlope);
			if (app.brushMaskSlope)
			{
				ImGui::SliderFloat("Min slope", &app.brushSlopeMin, 0.0f, 90.0f, "%.0f deg");
				ImGui::SliderFloat("Max slope", &app.brushSlopeMax, 0.0f, 90.0f, "%.0f deg");
			}
		}
		if (app.sculptTool == BrushPaint)
		{
			ImGui::SliderFloat("Soft edge", &app.paintSoftness, 0.0f, 1.0f, "%.2f");
		}
		ImGui::Combo("Symmetry", &app.brushSymmetry, "None\0X\0Y\0X + Y\0");
		}
		if (app.activeTool == 3)
		{
		ImGui::SeparatorText("Modifiers");
		ImGui::TextWrapped("Add a modifier, then click/drag on the terrain to place it. Shift+Wheel = radius, Ctrl+Wheel = height. Preview shows the stack; Apply Stack bakes it.");
		if (app.modifierStack.empty())
		{
			ImGui::TextUnformatted("No modifiers in the stack.");
		}
		else if (ImGui::BeginChild("##modifier-stack", ImVec2(0.0f, 110.0f * uiScale), true))
		{
			for (int i = 0; i < static_cast<int>(app.modifierStack.size()); ++i)
			{
				easygen::TerrainModifier& item = app.modifierStack[static_cast<std::size_t>(i)];
				ImGui::PushID(i);
				bool enabled = item.enabled;
				if (ImGui::Checkbox("##enabled", &enabled))
				{
					item.enabled = enabled;
					app.modifierPreviewDirty = true;
				}
				ImGui::SameLine();
				const std::string label = std::string(modifierTypeName(item.type)) + "##stack-item";
				if (ImGui::Selectable(label.c_str(), app.selectedModifier == i))
				{
					app.selectedModifier = i;
					app.modifier = item;
					app.modifierPreviewDirty = true;
				}
				ImGui::PopID();
			}
		}
		if (!app.modifierStack.empty())
		{
			ImGui::EndChild();
		}
		if (ImGui::Button("Add Modifier"))
		{
			addModifierToStack(app);
		}
		ImGui::SameLine();
		ImGui::BeginDisabled(app.selectedModifier < 0);
		if (ImGui::Button("Remove"))
		{
			removeSelectedModifier(app);
		}
		ImGui::SameLine();
		if (ImGui::Button("Up"))
		{
			moveSelectedModifier(app, -1);
		}
		ImGui::SameLine();
		if (ImGui::Button("Down"))
		{
			moveSelectedModifier(app, 1);
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		if (ImGui::Button("Clear"))
		{
			app.modifierStack.clear();
			app.selectedModifier = -1;
			app.modifierPreview = false;
			app.previewTerrain = easygen::Terrain{};
			app.modifierPreviewDirty = true;
		}
		ImGui::SeparatorText(app.selectedModifier >= 0 ? "Selected Modifier" : "New Modifier");
		bool modifierChanged = false;
		int modifierType = static_cast<int>(app.modifier.type);
		if (ImGui::Combo("Type", &modifierType, "Hill\0Sphere\0Cone\0Noise\0Scale\0Level\0Smooth\0Terrace\0Erosion\0MDF Script\0"))
		{
			app.modifier.type = static_cast<easygen::TerrainModifierType>(modifierType);
			modifierChanged = true;
		}
		const char* modifierHelp = "";
		switch (app.modifier.type)
		{
		case easygen::TerrainModifierType::Hill: modifierHelp = "Rounded hill: Radius = falloff distance, Height = peak height."; break;
		case easygen::TerrainModifierType::Sphere: modifierHelp = "Spherical dome: Radius = sphere radius, Height = base offset."; break;
		case easygen::TerrainModifierType::Cone: modifierHelp = "Cone: Radius = base radius, Height = peak height."; break;
		case easygen::TerrainModifierType::Noise: modifierHelp = "Random noise inside Radius, amplitude = Height."; break;
		case easygen::TerrainModifierType::Scale: modifierHelp = "Scales the whole terrain so its maximum height becomes Height."; break;
		case easygen::TerrainModifierType::Level: modifierHelp = "Sets heights inside Radius to Height."; break;
		case easygen::TerrainModifierType::Smooth: modifierHelp = "Smooths heights inside Radius."; break;
		case easygen::TerrainModifierType::Terrace: modifierHelp = "Snaps heights inside Radius to multiples of Height."; break;
		case easygen::TerrainModifierType::Erosion: modifierHelp = "Erosion inside Radius; Height = strength, Iterations = passes."; break;
		case easygen::TerrainModifierType::Mdf: modifierHelp = "Legacy .mdf script modifier."; break;
		}
		ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
		ImGui::TextWrapped("%s", modifierHelp);
		ImGui::PopStyleColor();
		if (ImGui::Button("Load MDF..."))
		{
			loadMdfInteractive(app);
		}
		if (app.modifier.type == easygen::TerrainModifierType::Mdf)
		{
			if (app.modifier.program)
			{
				ImGui::TextWrapped("%s", app.modifier.program->name.c_str());
				if (!app.modifier.program->description.empty())
				{
					ImGui::TextWrapped("%s", app.modifier.program->description.c_str());
				}
			}
			else
			{
				ImGui::TextUnformatted("No MDF script loaded.");
			}
		}
		int modifierMode = static_cast<int>(app.modifier.mode);
		if (ImGui::Combo("Mode", &modifierMode, "Add\0Compare\0Replace\0"))
		{
			app.modifier.mode = static_cast<easygen::TerrainModifierMode>(modifierMode);
			modifierChanged = true;
		}
		modifierChanged |= ImGui::InputDouble("Modifier X", &app.modifier.x, 16.0, 128.0, "%.1f");
		modifierChanged |= ImGui::InputDouble("Modifier Y", &app.modifier.y, 16.0, 128.0, "%.1f");
		modifierChanged |= ImGui::InputDouble("Radius", &app.modifier.radius, 16.0, 128.0, "%.1f");
		modifierChanged |= ImGui::InputDouble("Height", &app.modifier.height, 8.0, 64.0, "%.1f");
		if (app.modifier.type == easygen::TerrainModifierType::Erosion)
		{
			modifierChanged |= ImGui::InputInt("Iterations", &app.modifier.iterations, 1, 16);
			app.modifier.iterations = std::clamp(app.modifier.iterations, 1, 512);
		}
		int seed = static_cast<int>(app.modifier.seed);
		if (ImGui::InputInt("Seed", &seed))
		{
			app.modifier.seed = static_cast<unsigned>(std::max(0, seed));
			modifierChanged = true;
		}
		if (ImGui::Button("Place at View Center"))
		{
			placeModifierAtView(app);
			modifierChanged = true;
		}
		ImGui::SameLine();
		if (ImGui::Button("Center"))
		{
			app.modifier.x = (app.terrain.minX() + app.terrain.maxX()) * 0.5;
			app.modifier.y = (app.terrain.minY() + app.terrain.maxY()) * 0.5;
			modifierChanged = true;
		}
		if (ImGui::Checkbox("Preview", &app.modifierPreview))
		{
			app.modifierPreviewDirty = true;
			if (!app.modifierPreview)
			{
				app.previewTerrain = easygen::Terrain{};
			}
		}
		ImGui::SameLine();
		ImGui::BeginDisabled(app.modifierStack.empty());
		if (ImGui::Button("Apply Stack"))
		{
			applyModifier(app);
		}
		ImGui::EndDisabled();
		if (modifierChanged)
		{
			modifierEdited(app);
		}
		if (app.modifierPreview)
		{
			ImGui::TextUnformatted("Preview active. Apply Stack bakes it; uncheck Preview to discard.");
		}
		}

		if (app.activeTool == 6)
		{
		ImGui::SeparatorText("Models");
		if (ImGui::Button("Load Model..."))
		{
			openModelBrowser(app);
		}
		ImGui::SameLine();
		if (ImGui::Button("Load Model File..."))
		{
			loadModelInteractive(app);
		}
		ImGui::TextDisabled("Asset root: %s", app.textureRoot[0] != '\0' ? app.textureRoot : "(not set)");
		ImGui::SeparatorText("Tree Planter");
		ImGui::Checkbox("Enable planter brush", &app.planterMode);
		if (app.modelAssets.empty())
		{
			ImGui::TextWrapped("Load MD3 models, then select them below to plant.");
		}
		else
		{
			if (ImGui::Button("Select All"))
			{
				for (int i = 0; i < static_cast<int>(app.modelAssets.size()); ++i)
				{
					setPlanterAssetSelected(app, i, true);
				}
			}
			ImGui::SameLine();
			if (ImGui::Button("Clear Selection"))
			{
				app.planterAssets.clear();
			}
			if (ImGui::BeginChild("##planter-models", ImVec2(0.0f, 160.0f * uiScale), true))
			{
				for (int i = 0; i < static_cast<int>(app.modelAssets.size()); ++i)
				{
					ImGui::PushID(i);
					const float rowStartY = ImGui::GetCursorPosY();
					const float thumbnailExtent = 48.0f * uiScale;
					const GLuint thumbnail = ImGui::IsRectVisible(ImVec2(thumbnailExtent, thumbnailExtent))
						? modelThumbnail(app, i)
						: 0;
					if (thumbnail != 0)
					{
						ImGui::Image(static_cast<ImTextureID>(thumbnail), ImVec2(thumbnailExtent, thumbnailExtent), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
					}
					else
					{
						ImGui::Dummy(ImVec2(thumbnailExtent, thumbnailExtent));
					}
					ImGui::SameLine();
					ImGui::SetCursorPosY(rowStartY + (thumbnailExtent - ImGui::GetFrameHeight()) * 0.5f);
					bool selected = planterAssetSelected(app, i);
					if (ImGui::Checkbox(app.modelAssets[static_cast<std::size_t>(i)].name.c_str(), &selected))
					{
						setPlanterAssetSelected(app, i, selected);
					}
					ImGui::PopID();
				}
			}
			ImGui::EndChild();
		}
		ImGui::SliderFloat("Plant radius", &app.planterRadius, 32.0f, 2048.0f, "%.0f", ImGuiSliderFlags_Logarithmic);
		ImGui::SliderFloat("Spacing", &app.planterSpacing, 0.0f, 512.0f, "%.0f");
		ImGui::SliderFloat("Density", &app.planterDensity, 1.0f, 50.0f, "%.0f/s");
		ImGui::SliderFloat("Max slope", &app.planterMaxSlope, 0.0f, 90.0f, "%.0f deg");
		ImGui::Checkbox("Random yaw", &app.planterRandomYaw);
		ImGui::Combo("Scale mode", &app.planterScaleMode, "Single\0Range\0");
		if (app.planterScaleMode == 0)
		{
			ImGui::SliderFloat("Scale", &app.planterScaleSingle, 0.1f, 5.0f, "%.2f");
		}
		else
		{
			ImGui::SliderFloat("Min scale", &app.planterScaleMin, 0.1f, 5.0f, "%.2f");
			ImGui::SliderFloat("Max scale", &app.planterScaleMax, 0.1f, 5.0f, "%.2f");
		}
		ImGui::TextDisabled("Model bases snap to terrain; steep slopes are skipped.");
		ImGui::SeparatorText("Placed Models");
		if (!app.modelInstances.empty())
		{
			if (ImGui::BeginChild("##model-instances", ImVec2(0.0f, 110.0f * uiScale), true))
			{
				for (int i = 0; i < static_cast<int>(app.modelInstances.size()); ++i)
				{
					const ModelInstance& instance = app.modelInstances[static_cast<std::size_t>(i)];
					const std::string label = instance.assetIndex >= 0 && instance.assetIndex < static_cast<int>(app.modelAssets.size())
						? app.modelAssets[static_cast<std::size_t>(instance.assetIndex)].name + "##" + std::to_string(i)
						: "Missing model##" + std::to_string(i);
					if (ImGui::Selectable(label.c_str(), app.selectedModelInstance == i))
					{
						app.selectedModelInstance = i;
					}
				}
			}
			ImGui::EndChild();
		}
		if (app.selectedModelInstance >= 0 && app.selectedModelInstance < static_cast<int>(app.modelInstances.size()))
		{
			ModelInstance& instance = app.modelInstances[static_cast<std::size_t>(app.selectedModelInstance)];
			if (instance.assetIndex >= 0 && instance.assetIndex < static_cast<int>(app.modelAssets.size()))
			{
				const GLuint thumbnail = modelThumbnail(app, instance.assetIndex);
				if (thumbnail != 0)
				{
					ImGui::Image(static_cast<ImTextureID>(thumbnail), ImVec2(128.0f * uiScale, 128.0f * uiScale), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
				}
			}
			float origin[3] = { static_cast<float>(instance.origin.x), static_cast<float>(instance.origin.y), static_cast<float>(instance.origin.z) };
			const easygen::Vec3 originBefore = instance.origin;
			if (ImGui::InputFloat3("Origin", origin))
			{
				instance.origin = { origin[0], origin[1], origin[2] };
				app.dirty = true;
				updateWindowTitle(app);
			}
			if (ImGui::IsItemActivated())
			{
				UndoState state{ app.terrain, app.material, app.activeLayer, app.modelInstances, app.selectedModelInstance };
				state.modelInstances[static_cast<std::size_t>(app.selectedModelInstance)].origin = originBefore;
				pushUndoState(app, std::move(state));
			}
			const double yawBefore = instance.yaw;
			if (ImGui::InputDouble("Yaw", &instance.yaw, 5.0, 45.0, "%.1f"))
			{
				app.dirty = true;
				updateWindowTitle(app);
			}
			if (ImGui::IsItemActivated())
			{
				UndoState state{ app.terrain, app.material, app.activeLayer, app.modelInstances, app.selectedModelInstance };
				state.modelInstances[static_cast<std::size_t>(app.selectedModelInstance)].yaw = yawBefore;
				pushUndoState(app, std::move(state));
			}
			const double scaleBefore = instance.scale;
			if (ImGui::InputDouble("Model scale", &instance.scale, 0.05, 0.5, "%.2f"))
			{
				app.dirty = true;
				updateWindowTitle(app);
			}
			if (ImGui::IsItemActivated())
			{
				UndoState state{ app.terrain, app.material, app.activeLayer, app.modelInstances, app.selectedModelInstance };
				state.modelInstances[static_cast<std::size_t>(app.selectedModelInstance)].scale = scaleBefore;
				pushUndoState(app, std::move(state));
			}
			if (ImGui::Button("Place at View Center"))
			{
				placeModelAtView(app, app.selectedModelInstance);
			}
			ImGui::SameLine();
			if (ImGui::Button("Remove Model"))
			{
				removeModelInstance(app);
			}
		}
		}

		if (app.activeTool == 5 || app.activeTool == 2)
		{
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
			const std::array<float, 3> colorBefore = layer.color;
			if (ImGui::ColorEdit3("##color", layer.color.data(), ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel))
			{
				app.dirty = true;
				updateWindowTitle(app);
			}
			if (ImGui::IsItemActivated())
			{
				UndoState state{ app.terrain, app.material, app.activeLayer, app.modelInstances, app.selectedModelInstance };
				state.material.layers[static_cast<std::size_t>(i)].color = colorBefore;
				pushUndoState(app, std::move(state));
			}
			const std::string textureBefore = layer.texture;
			if (ImGui::InputText("Texture", app.layerTextureBuffers[static_cast<std::size_t>(i)].data(), app.layerTextureBuffers[static_cast<std::size_t>(i)].size()))
			{
				layer.texture = app.layerTextureBuffers[static_cast<std::size_t>(i)].data();
				app.dirty = true;
				updateWindowTitle(app);
			}
			if (ImGui::IsItemActivated())
			{
				UndoState state{ app.terrain, app.material, app.activeLayer, app.modelInstances, app.selectedModelInstance };
				state.material.layers[static_cast<std::size_t>(i)].texture = textureBefore;
				pushUndoState(app, std::move(state));
			}
			if (!layer.texture.empty() && (static_cast<std::size_t>(i) >= app.layerTextures.size() || app.layerTextures[static_cast<std::size_t>(i)] == 0))
			{
				ImGui::SameLine();
				ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "Missing");
			}
			const float scaleBefore = layer.textureScale;
			ImGui::TextUnformatted("Scale");
			ImGui::SameLine();
			ImGui::SetNextItemWidth(std::max(60.0f, ImGui::GetContentRegionAvail().x - 56.0f));
			if (ImGui::SliderFloat("##scale", &layer.textureScale, 8.0f, 16384.0f, "%.0f", ImGuiSliderFlags_Logarithmic))
			{
				layer.textureScale = std::clamp(layer.textureScale, 1.0f, 65536.0f);
				app.dirty = true;
				updateWindowTitle(app);
			}
			if (ImGui::IsItemActivated())
			{
				UndoState state{ app.terrain, app.material, app.activeLayer, app.modelInstances, app.selectedModelInstance };
				state.material.layers[static_cast<std::size_t>(i)].textureScale = scaleBefore;
				pushUndoState(app, std::move(state));
			}
			ImGui::SameLine();
			if (ImGui::Button("Fit##scale"))
			{
				pushUndo(app);
				layer.textureScale = static_cast<float>(std::max(1, layer.width));
				app.dirty = true;
				updateWindowTitle(app);
			}
			const std::string stepsBefore = layer.surfaceSteps;
			int stepsIndex = surfaceStepIndex(layer.surfaceSteps);
			ImGui::TextUnformatted("Surface steps");
			ImGui::SameLine();
			ImGui::SetNextItemWidth(std::max(60.0f, ImGui::GetContentRegionAvail().x));
			if (ImGui::Combo("##surface-steps", &stepsIndex, kSurfaceStepItems))
			{
				const int count = static_cast<int>(sizeof(kSurfaceStepValues) / sizeof(kSurfaceStepValues[0]));
				layer.surfaceSteps = kSurfaceStepValues[std::clamp(stepsIndex, 0, count - 1)];
				app.dirty = true;
				updateWindowTitle(app);
			}
			const bool stepsActivated = ImGui::IsItemActivated();
			if (ImGui::IsItemHovered())
			{
				ImGui::SetTooltip(
					"Surfaceparm steps used for footstep sounds.\n"
					"Default keeps the template's legacy behavior (grass for WolfET, none for other templates).\n"
					"Blend shaders use the higher layer's steps.");
			}
			if (stepsActivated)
			{
				UndoState state{ app.terrain, app.material, app.activeLayer, app.modelInstances, app.selectedModelInstance };
				state.material.layers[static_cast<std::size_t>(i)].surfaceSteps = stepsBefore;
				pushUndoState(app, std::move(state));
			}
			ImGui::PopID();
		}
		if (ImGui::Button("Add Layer") && app.material.layers.size() < app.layerTextureBuffers.size())
		{
			pushUndo(app);
			easygen::TerrainLayer layer;
			layer.name = "Layer " + std::to_string(app.material.layers.size());
			layer.texture = "textures/terrain/terrain_" + std::to_string(app.material.layers.size());
			layer.color = { 0.5f, 0.5f, 0.5f };
			layer.textureScale = app.material.referenceTextureScale;
			app.material.layers.push_back(layer);
			app.activeLayer = static_cast<int>(app.material.layers.size()) - 1;
			syncLayerBuffers(app);
			reloadTextures(app);
			app.dirty = true;
			updateWindowTitle(app);
		}
		ImGui::SameLine();
		ImGui::BeginDisabled(app.material.layers.size() <= 1);
		if (ImGui::Button("Remove Layer"))
		{
			pushUndo(app);
			app.terrain.removeLayer(app.activeLayer);
			app.material.layers.erase(app.material.layers.begin() + app.activeLayer);
			app.activeLayer = std::max(0, std::min(app.activeLayer, static_cast<int>(app.material.layers.size()) - 1));
			syncLayerBuffers(app);
			reloadTextures(app);
			app.dirty = true;
			updateWindowTitle(app);
		}
		ImGui::EndDisabled();
		ImGui::InputInt("Posterize levels", &app.posterizeLevels, 1, 8);
		if (ImGui::Button("Posterize Heights"))
		{
			posterizeHeights(app);
		}
		if (app.material.layers.size() > 8)
		{
			ImGui::TextWrapped("More than 8 layers generate many shader combinations; export may take longer.");
		}
		textureRootEditor(app, "Browse...##texture-root");
		if (ImGui::Button("Reload Textures"))
		{
			reloadTextures(app);
		}
		ImGui::SameLine();
		if (ImGui::Button("Browse Textures..."))
		{
			openTextureBrowser(app);
		}
		int loadedTextures = 0;
		for (const GLuint texture : app.layerTextures)
		{
			if (texture != 0)
			{
				++loadedTextures;
			}
		}
		ImGui::Text("Loaded textures: %d / %zu", loadedTextures, app.material.layers.size());
		int missingTextures = 0;
		for (std::size_t i = 0; i < app.material.layers.size(); ++i)
		{
			if (!app.material.layers[i].texture.empty() && (i >= app.layerTextures.size() || app.layerTextures[i] == 0))
			{
				++missingTextures;
			}
		}
		if (missingTextures > 0)
		{
			ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "Missing textures: %d", missingTextures);
		}
		}

		if (app.activeTool == 7)
		{
			ImGui::SeparatorText("View");
			if (ImGui::Combo("View mode", &app.terrainViewMode, "Texture\0Flat\0Alphamap\0Wireframe\0"))
			{
				applyTerrainViewMode(app);
			}
			ImGui::Checkbox("Quad frame", &app.terrainQuadFrame);
			ImGui::SameLine();
			ImGui::Checkbox("Tri frame", &app.terrainTriFrame);
			ImGui::Checkbox("Culling", &app.viewCulling);
			ImGui::SameLine();
			ImGui::Checkbox("Smooth shading", &app.terrainSmoothShading);
			ImGui::Checkbox("Axes", &app.showAxes);
			ImGui::SameLine();
			ImGui::Checkbox("Grid", &app.showGrid);
			if (app.showGrid)
			{
				ImGui::SliderFloat("Grid step", &app.gridStep, 8.0f, 2048.0f, "%.0f", ImGuiSliderFlags_Logarithmic);
				ImGui::ColorEdit3("Grid color", app.gridColor.data(), ImGuiColorEditFlags_NoInputs);
			}
			ImGui::Checkbox("Excluded triangles", &app.showExcludedTriangles);
			ImGui::SameLine();
			ImGui::Checkbox("Steep triangles", &app.showSteepTriangles);
			ImGui::SliderFloat("Slope threshold", &app.slopeThreshold, 1.0f, 89.0f, "%.0f");
			ImGui::Checkbox("Player camera", &app.playerCamera);
			ImGui::SameLine();
			ImGui::SliderFloat("Player height", &app.playerHeight, 16.0f, 256.0f, "%.0f");
			ImGui::SeparatorText("Reference");
			ImGui::Checkbox("Visible", &app.showReference);
			ImGui::SameLine();
			ImGui::Checkbox("Wireframe", &app.referenceWireframe);
			ImGui::Checkbox("Hide utility shaders", &app.hideUtility);
			ImGui::SliderFloat("Opacity", &app.referenceOpacity, 0.1f, 1.0f, "%.2f");
		}

		if (app.activeTool == 8)
		{
		ImGui::SeparatorText("Export");
		ImGui::TextWrapped("Map, material and shader settings live in the export dialog.");
		if (ImGui::Button("Export Terrain Map..."))
		{
			app.openExportPopup = true;
		}
		ImGui::SameLine();
		if (ImGui::Button("Export Heightmap..."))
		{
			exportHeightmap(app);
		}
		ImGui::SameLine();
		if (ImGui::Button("Export Alphamap..."))
		{
			exportAlphamap(app);
		}
		if (ImGui::Button("Export Shader Only"))
		{
			app.openShaderOnlyPopup = true;
		}
		}

		if (app.activeTool == 0)
		{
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
		}

		ImGui::End();

		ImGui::SetNextWindowPos(ImVec2(0.0f, io.DisplaySize.y - statusHeight));
		ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, statusHeight));
		ImGui::SetNextWindowBgAlpha(0.96f);
		ImGui::Begin(
			"##statusbar",
			nullptr,
			ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
			ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar |
			ImGuiWindowFlags_NoScrollWithMouse);
		ImGui::TextUnformatted(app.status.c_str());
		ImGui::SameLine(std::max(0.0f, io.DisplaySize.x - 780.0f * uiScale));
		const std::string layerName = app.activeLayer >= 0 && app.activeLayer < static_cast<int>(app.material.layers.size())
			? app.material.layers[static_cast<std::size_t>(app.activeLayer)].name
			: "None";
		char brushInfo[160]{};
		if (app.activeTool == 1)
		{
			std::snprintf(
				brushInfo,
				sizeof(brushInfo),
				"  |  R: %.0f  S: %.1f  F: %.2f%s%s",
				app.brushRadius,
				app.brushStrength,
				app.brushFalloff,
				app.brushInvert ? "  Inv" : "",
				app.brushMaskHeight ? "  Mask" : "");
		}
		else if (app.activeTool == 2)
		{
			std::snprintf(brushInfo, sizeof(brushInfo), "  |  Paint R: %.0f", app.brushRadius);
		}
		else if (app.activeTool == 3)
		{
			std::snprintf(brushInfo, sizeof(brushInfo), "  |  Modifier R: %.0f  H: %.1f", app.modifier.radius, app.modifier.height);
		}
		if (app.cursorTerrainValid)
		{
			ImGui::Text(
				"X: %.1f  Y: %.1f  H: %.1f  |  Layer: %s  |  %s  |  %.0f FPS%s",
				app.cursorTerrainHit.x,
				app.cursorTerrainHit.y,
				app.cursorTerrainHit.z,
				layerName.c_str(),
				app.dirty ? "Unsaved" : "Saved",
				io.Framerate,
				brushInfo);
		}
		else
		{
			ImGui::Text(
				"X: --  |  Layer: %s  |  %s  |  %.0f FPS%s",
				layerName.c_str(),
				app.dirty ? "Unsaved" : "Saved",
				io.Framerate,
				brushInfo);
		}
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

#ifdef _WIN32
	SDL_SysWMinfo wmInfo;
	SDL_VERSION(&wmInfo.version);
	if (SDL_GetWindowWMInfo(window, &wmInfo) && wmInfo.subsystem == SDL_SYSWM_WINDOWS)
	{
		HICON icon = static_cast<HICON>(LoadImage(
			GetModuleHandle(nullptr),
			MAKEINTRESOURCE(101),
			IMAGE_ICON,
			0,
			0,
			LR_DEFAULTSIZE));
		if (icon != nullptr)
		{
			SendMessage(wmInfo.info.win.window, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
			SendMessage(wmInfo.info.win.window, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon));
		}
	}
#endif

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
	app.modifier.x = 0.0;
	app.modifier.y = 0.0;
	reloadTextures(app);
	app.status = "Ready. Open a reference map to begin.";
	fitCamera(app);
	loadPreferences(app);
	updateWindowTitle(app);

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = nullptr;
	io.Fonts->AddFontDefault();
	{
		std::filesystem::path tahomaPath;
		const char* windowsDir = std::getenv("WINDIR");
		if (windowsDir != nullptr && windowsDir[0] != '\0')
		{
			tahomaPath = std::filesystem::path(windowsDir) / "Fonts" / "tahoma.ttf";
		}
		else
		{
			tahomaPath = "C:/Windows/Fonts/tahoma.ttf";
		}
		std::error_code fontError;
		if (std::filesystem::is_regular_file(tahomaPath, fontError))
		{
			ImFontConfig fontConfig;
			fontConfig.OversampleH = 2;
			fontConfig.OversampleV = 1;
			app.xpFont = io.Fonts->AddFontFromFileTTF(tahomaPath.string().c_str(), 15.0f, &fontConfig);
		}
	}
	applyTheme(app);
	applyUiScale(app);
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

	if (mapArgument.empty())
	{
		recoverAutosave(app);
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
		if (!textureRootArgument.empty())
		{
			loadReferenceModels(app);
		}
	}

	while (!app.quit)
	{
		SDL_Event event;
		while (SDL_PollEvent(&event))
		{
			ImGui_ImplSDL2_ProcessEvent(&event);
			if (!app.quit &&
			    (event.type == SDL_QUIT ||
			     (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_CLOSE)))
			{
				requestQuit(app);
			}
		}

		ImGui_ImplOpenGL2_NewFrame();
		ImGui_ImplSDL2_NewFrame();
		ImGui::NewFrame();
		if (!io.WantCaptureMouse &&
		    (io.MouseWheel != 0.0f || io.MouseClicked[0] || io.MouseClicked[1] || io.MouseClicked[2] ||
		     ImGui::IsKeyDown(ImGuiKey_W) || ImGui::IsKeyDown(ImGuiKey_A) ||
		     ImGui::IsKeyDown(ImGuiKey_S) || ImGui::IsKeyDown(ImGuiKey_D) ||
		     ImGui::IsKeyDown(ImGuiKey_UpArrow) || ImGui::IsKeyDown(ImGuiKey_DownArrow) ||
		     ImGui::IsKeyDown(ImGuiKey_LeftArrow) || ImGui::IsKeyDown(ImGuiKey_RightArrow) ||
		     ImGui::IsKeyDown(ImGuiKey_Q) || ImGui::IsKeyDown(ImGuiKey_E) ||
		     ImGui::IsKeyDown(ImGuiKey_PageUp) || ImGui::IsKeyDown(ImGuiKey_PageDown) ||
		     ImGui::IsKeyDown(ImGuiKey_Space)))
		{
			ImGui::SetWindowFocus(nullptr);
		}

		handleShortcuts(app, io);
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

	savePreferences(app);
	ImGui_ImplOpenGL2_Shutdown();
	ImGui_ImplSDL2_Shutdown();
	ImGui::DestroyContext();
	SDL_GL_DeleteContext(glContext);
	SDL_DestroyWindow(window);
	SDL_Quit();
	return 0;
}
