#pragma once

#include "easygen/core/map.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace easygen
{
	struct Ray
	{
		Vec3 origin;
		Vec3 direction;
	};

	enum class SculptTool
	{
		Raise,
		Lower,
		Smooth,
		Flatten,
		Noise,
		Terrace,
		SetHeight,
		Inflate,
		Pinch,
		Erosion,
		Ridge,
		Carve
	};

	struct TerrainLayer
	{
		std::string           name;
		std::string           texture;
		std::array<float, 3>  color{ 0.5f, 0.5f, 0.5f };
		int                   width = 256;
		int                   height = 256;
		// Texture tile size in world units. Larger values stretch the texture.
		// The viewport preview and the exported shaders both use this value, so
		// the in-game tiling matches what is shown in EasyGen.
		float                 textureScale = 256.0f;
		// Surfaceparm used for footstep sounds, e.g. "grasssteps", "snowsteps",
		// "metalsteps", or "nosteps". Empty keeps the template's legacy default.
		std::string           surfaceSteps;
	};

	struct TerrainMaterial
	{
		std::vector<TerrainLayer> layers;
		// Legacy global texture-scale setting. It is only used as the default for
		// newly created layers; exported shaders use each layer's textureScale.
		float                     referenceTextureScale = 256.0f;
	};

	TerrainMaterial defaultTerrainMaterial();

	class Terrain
	{
	public:
		void   reset(int cellsX, int cellsY, double minX, double minY, double maxX, double maxY, double baseHeight);
		void   fitToBounds(const Vec3& minBounds, const Vec3& maxBounds, double baseHeight, int cellsX = 64, int cellsY = 64);
		bool   valid() const;
		int    cellsX() const { return m_cellsX; }
		int    cellsY() const { return m_cellsY; }
		int    verticesX() const { return m_cellsX + 1; }
		int    verticesY() const { return m_cellsY + 1; }
		double minX() const { return m_minX; }
		double minY() const { return m_minY; }
		double maxX() const { return m_maxX; }
		double maxY() const { return m_maxY; }
		double cellWidth() const;
		double cellHeight() const;
		double heightAt(int x, int y) const;
		double heightAt(double x, double y) const;
		double minHeight() const;
		double maxHeight() const;
		void   setHeight(int x, int y, double height);
		void   setBaseHeight(double height);
		int    layerAt(int x, int y) const;
		void   setLayer(int x, int y, int layer);
		bool   wouldCreateThreeLayerTriangle(int x, int y, int layer) const;
		int    countThreeLayerTriangles() const;
		int    repairThreeLayerTriangles();
		void   removeLayer(int layer);
		void   paintLayer(const Vec3& hit, double radius, int layer, double softness = 0.0);
		bool   raycast(const Ray& ray, Vec3& hit) const;
	void   sculpt(const Vec3& hit, double radius, double strength, SculptTool tool, double deltaSeconds,
	              double flattenHeight = 0.0, bool useFlattenHeight = false, double falloffPower = 2.0,
	              bool useHeightMask = false, double maskMinHeight = 0.0, double maskMaxHeight = 0.0,
	              double terraceStep = 32.0, bool useSlopeMask = false, double maskMinSlope = 0.0, double maskMaxSlope = 90.0);
		bool   faceInverted(int x, int y) const;
		bool   triangleExcluded(int x, int y, int triangle) const;
		void   swapDiagonal(int x, int y);
		void   setTriangleExcluded(int x, int y, int triangle, bool excluded);
		void   clearExcludedTriangles();
		std::size_t brushCount(bool includeExcluded = false) const;
		bool   swapDiagonalAt(const Vec3& hit);
		bool   toggleTriangleExcludedAt(const Vec3& hit);
		void   flipX();
		void   flipY();
		void   mirrorX(bool enlarge);
		void   mirrorY(bool enlarge);
		// For a valid terrain, existing world coordinates stay fixed and alignX/alignY
		// decide which side new area is added to or cropped from. minX/minY are only
		// used when creating the first terrain.
		void   resize(int cellsX, int cellsY, double minX, double minY, double widthX, double widthY, bool lockShape, double baseHeight, int alignX, int alignY, bool preservePainting = true);
		void   setMaxHeight(double newMaxHeight);
		void   translate(double dx, double dy, double dz);
		bool   dirty() const { return m_dirty; }
		void   clearDirty() { m_dirty = false; }

	private:
		bool inBounds(double x, double y) const;
		void indexRange(double x, double y, double radius, int& x0, int& x1, int& y0, int& y1) const;
		bool cellAt(double x, double y, int& cellX, int& cellY) const;
		std::size_t cellIndex(int x, int y) const;
		void triangleVertices(int x, int y, int triangle, int (&vx)[3], int (&vy)[3]) const;

		int                 m_cellsX = 0;
		int                 m_cellsY = 0;
		double              m_minX = 0.0;
		double              m_minY = 0.0;
		double              m_maxX = 0.0;
		double              m_maxY = 0.0;
		std::vector<double> m_heights;
		std::vector<int>    m_alpha;
		std::vector<std::uint8_t> m_faceFlags;
		bool                m_dirty = false;
	};

	struct TerrainExportOptions
	{
		enum class ShaderTemplate
		{
			Standard,
			Q3Map2,
			WolfET
		};

		std::string topShader = "common/terrain";
		std::string sideShader = "common/caulk";
		std::string shaderBase;
		std::string shaderOverride;
		std::string alphamap;
		int         layers = 1;
		ShaderTemplate shaderTemplate = ShaderTemplate::Standard;
		bool        thinMesh = false;
		bool        exportAllTriangles = false;
		bool        addPlayerStart = false;
		bool        enableBreath = false;
		bool        enableDust = false;
		std::string gridsize = "64 64 128";
		bool        insertIntoExisting = false;
		bool        skybox = false;
		std::string skyShader = "common/caulk";
		bool        includeModels = false;
		struct ModelPlacement
		{
			std::string model;
			Vec3        origin;
			double      yaw = 0.0;
			double      scale = 1.0;
		};
		std::vector<ModelPlacement> models;
	};

	bool exportTerrainMap(const Terrain& terrain, const std::string& path, const TerrainExportOptions& options, std::string& error);
	bool exportAlphamapPcx(const Terrain& terrain, const TerrainMaterial& material, const std::string& path, std::string& error);
	bool exportTerrainShader(const Terrain& terrain, const TerrainMaterial& material, const TerrainExportOptions& options, const std::string& materialRoot, const std::string& shaderFile, std::string& error);
	bool exportTerrainMaterial(const Terrain& terrain, const TerrainMaterial& material, const TerrainExportOptions& options, const std::string& materialRoot, const std::string& shaderFile, std::string& error);
	std::string generateTerrainShader(const Terrain& terrain, const TerrainMaterial& material, const std::string& shaderBase, TerrainExportOptions::ShaderTemplate shaderTemplate);
	bool posterizeTerrain(Terrain& terrain, TerrainMaterial& material, int levels, std::string& error);
}
