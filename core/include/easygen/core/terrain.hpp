#pragma once

#include "easygen/core/map.hpp"

#include <array>
#include <cstddef>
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
		Flatten
	};

	struct TerrainLayer
	{
		std::string           name;
		std::string           texture;
		std::array<float, 3>  color{ 0.5f, 0.5f, 0.5f };
		int                   width = 256;
		int                   height = 256;
	};

	struct TerrainMaterial
	{
		std::vector<TerrainLayer> layers;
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
		void   removeLayer(int layer);
		void   paintLayer(const Vec3& hit, double radius, int layer);
		bool   raycast(const Ray& ray, Vec3& hit) const;
		void   sculpt(const Vec3& hit, double radius, double strength, SculptTool tool, double deltaSeconds);
		bool   dirty() const { return m_dirty; }
		void   clearDirty() { m_dirty = false; }

	private:
		bool inBounds(double x, double y) const;
		void indexRange(double x, double y, double radius, int& x0, int& x1, int& y0, int& y1) const;

		int                 m_cellsX = 0;
		int                 m_cellsY = 0;
		double              m_minX = 0.0;
		double              m_minY = 0.0;
		double              m_maxX = 0.0;
		double              m_maxY = 0.0;
		std::vector<double> m_heights;
		std::vector<int>    m_alpha;
		bool                m_dirty = false;
	};

	struct TerrainExportOptions
	{
		std::string topShader = "common/terrain";
		std::string shaderBase;
		std::string alphamap;
		int         layers = 1;
	};

	bool exportTerrainMap(const Terrain& terrain, const std::string& path, const TerrainExportOptions& options, std::string& error);
	bool exportAlphamapPcx(const Terrain& terrain, const TerrainMaterial& material, const std::string& path, std::string& error);
	bool exportTerrainMaterial(const Terrain& terrain, const TerrainMaterial& material, const TerrainExportOptions& options, const std::string& materialRoot, const std::string& shaderFile, std::string& error);
}
