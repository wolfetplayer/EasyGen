#include "easygen/core/image_io.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <vector>

namespace easygen
{
	namespace
	{
		constexpr int kMaxHeightmapCells = 512;

		std::uint16_t readU16(const std::vector<unsigned char>& data, std::size_t offset)
		{
			return static_cast<std::uint16_t>(data[offset] | (data[offset + 1] << 8));
		}

		std::uint32_t readU32(const std::vector<unsigned char>& data, std::size_t offset)
		{
			return static_cast<std::uint32_t>(data[offset]) |
			       (static_cast<std::uint32_t>(data[offset + 1]) << 8) |
			       (static_cast<std::uint32_t>(data[offset + 2]) << 16) |
			       (static_cast<std::uint32_t>(data[offset + 3]) << 24);
		}

		void writeU16(std::ostream& out, std::uint16_t value)
		{
			const char bytes[2] = { static_cast<char>(value & 0xFF), static_cast<char>((value >> 8) & 0xFF) };
			out.write(bytes, 2);
		}

		void writeU32(std::ostream& out, std::uint32_t value)
		{
			const char bytes[4] = {
				static_cast<char>(value & 0xFF),
				static_cast<char>((value >> 8) & 0xFF),
				static_cast<char>((value >> 16) & 0xFF),
				static_cast<char>((value >> 24) & 0xFF)
			};
			out.write(bytes, 4);
		}

		unsigned char luma(unsigned char red, unsigned char green, unsigned char blue)
		{
			return static_cast<unsigned char>((77 * red + 150 * green + 29 * blue + 128) >> 8);
		}

		bool readFile(const std::string& path, std::vector<unsigned char>& data, std::string& error)
		{
			std::ifstream file(path, std::ios::binary | std::ios::ate);
			if (!file)
			{
				error = "cannot open image: " + path;
				return false;
			}
			const std::streamoff size = file.tellg();
			if (size <= 0 || size > 256 * 1024 * 1024)
			{
				error = "invalid image size: " + path;
				return false;
			}
			file.seekg(0, std::ios::beg);
			data.resize(static_cast<std::size_t>(size));
			file.read(reinterpret_cast<char*>(data.data()), size);
			if (!file)
			{
				error = "cannot read image: " + path;
				return false;
			}
			return true;
		}

		bool readBmpGray(const std::string& path, int& width, int& height, std::vector<unsigned char>& gray, std::string& error)
		{
			std::vector<unsigned char> data;
			if (!readFile(path, data, error))
			{
				return false;
			}
			if (data.size() < 54 || data[0] != 'B' || data[1] != 'M')
			{
				error = "not a BMP image: " + path;
				return false;
			}

			const std::uint32_t dibSize = readU32(data, 14);
			if (dibSize < 40 || 14 + dibSize > data.size())
			{
				error = "unsupported BMP header: " + path;
				return false;
			}

			const std::int32_t rawWidth = static_cast<std::int32_t>(readU32(data, 18));
			const std::int32_t rawHeight = static_cast<std::int32_t>(readU32(data, 22));
			const std::uint16_t bpp = readU16(data, 28);
			const std::uint32_t compression = readU32(data, 30);
			const std::uint32_t pixelOffset = readU32(data, 10);
			if (rawWidth <= 0 || rawHeight == 0 || rawWidth > 16384 || std::abs(rawHeight) > 16384)
			{
				error = "invalid BMP dimensions: " + path;
				return false;
			}
			if (compression != 0 || (bpp != 8 && bpp != 24 && bpp != 32))
			{
				error = "unsupported BMP format: " + path;
				return false;
			}

			width = rawWidth;
			height = std::abs(rawHeight);
			const bool topDown = rawHeight < 0;
			const std::size_t paletteOffset = 14 + dibSize;
			std::uint32_t paletteCount = 0;
			if (bpp == 8)
			{
				paletteCount = readU32(data, 46);
				if (paletteCount == 0)
				{
					paletteCount = 256;
				}
				paletteCount = std::min<std::uint32_t>(paletteCount, 256);
				if (paletteOffset + static_cast<std::size_t>(paletteCount) * 4 > data.size())
				{
					error = "truncated BMP palette: " + path;
					return false;
				}
			}

			const std::size_t rowStride = ((static_cast<std::size_t>(width) * bpp + 31) / 32) * 4;
			if (pixelOffset > data.size() || rowStride * static_cast<std::size_t>(height) > data.size() - pixelOffset)
			{
				error = "truncated BMP pixels: " + path;
				return false;
			}

			gray.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0);
			for (int fileRow = 0; fileRow < height; ++fileRow)
			{
				const int destRow = topDown ? fileRow : height - 1 - fileRow;
				const std::size_t rowOffset = pixelOffset + static_cast<std::size_t>(fileRow) * rowStride;
				for (int x = 0; x < width; ++x)
				{
					unsigned char value = 0;
					if (bpp == 8)
					{
						const unsigned char index = data[rowOffset + static_cast<std::size_t>(x)];
						if (index < paletteCount)
						{
							const std::size_t entry = paletteOffset + static_cast<std::size_t>(index) * 4;
							value = luma(data[entry + 2], data[entry + 1], data[entry]);
						}
						else
						{
							value = index;
						}
					}
					else if (bpp == 24)
					{
						const std::size_t entry = rowOffset + static_cast<std::size_t>(x) * 3;
						value = luma(data[entry + 2], data[entry + 1], data[entry]);
					}
					else
					{
						const std::size_t entry = rowOffset + static_cast<std::size_t>(x) * 4;
						value = luma(data[entry + 2], data[entry + 1], data[entry]);
					}
					gray[static_cast<std::size_t>(destRow) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)] = value;
				}
			}
			return true;
		}

		struct PcxImage
		{
			int                        width = 0;
			int                        height = 0;
			std::vector<unsigned char> indices;
			bool                       hasPalette = false;
			unsigned char              palette[256][3]{};
		};

		bool readPcx(const std::string& path, PcxImage& image, std::string& error)
		{
			std::vector<unsigned char> data;
			if (!readFile(path, data, error))
			{
				return false;
			}
			if (data.size() < 128 || data[0] != 0x0A || data[3] != 8 || data[65] != 1)
			{
				error = "unsupported PCX image: " + path;
				return false;
			}
			const unsigned char encoding = data[2];
			if (encoding > 1)
			{
				error = "unsupported PCX encoding: " + path;
				return false;
			}

			const int xMin = readU16(data, 4);
			const int yMin = readU16(data, 6);
			const int xMax = readU16(data, 8);
			const int yMax = readU16(data, 10);
			image.width = xMax - xMin + 1;
			image.height = yMax - yMin + 1;
			const int bytesPerLine = readU16(data, 66);
			if (image.width <= 0 || image.height <= 0 || image.width > 16384 || image.height > 16384 ||
			    bytesPerLine < image.width || image.width > 65535 || image.height > 65535)
			{
				error = "invalid PCX dimensions: " + path;
				return false;
			}

			const std::size_t expected = static_cast<std::size_t>(bytesPerLine) * static_cast<std::size_t>(image.height);
			std::vector<unsigned char> raw;
			raw.reserve(expected);
			std::size_t offset = 128;
			while (raw.size() < expected && offset < data.size())
			{
				const unsigned char value = data[offset++];
				if (encoding == 1 && (value & 0xC0) == 0xC0)
				{
					if (offset >= data.size())
					{
						error = "truncated PCX data: " + path;
						return false;
					}
					std::size_t run = value & 0x3F;
					const unsigned char pixel = data[offset++];
					run = std::min(run, expected - raw.size());
					raw.insert(raw.end(), run, pixel);
				}
				else
				{
					raw.push_back(value);
				}
			}
			if (raw.size() < expected)
			{
				error = "truncated PCX data: " + path;
				return false;
			}

			image.indices.resize(static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height));
			for (int y = 0; y < image.height; ++y)
			{
				for (int x = 0; x < image.width; ++x)
				{
					image.indices[static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) + static_cast<std::size_t>(x)] =
						raw[static_cast<std::size_t>(y) * static_cast<std::size_t>(bytesPerLine) + static_cast<std::size_t>(x)];
				}
			}

			if (data.size() >= 769 && data[data.size() - 769] == 0x0C)
			{
				image.hasPalette = true;
				const std::size_t paletteOffset = data.size() - 768;
				for (int i = 0; i < 256; ++i)
				{
					image.palette[i][0] = data[paletteOffset + static_cast<std::size_t>(i) * 3];
					image.palette[i][1] = data[paletteOffset + static_cast<std::size_t>(i) * 3 + 1];
					image.palette[i][2] = data[paletteOffset + static_cast<std::size_t>(i) * 3 + 2];
				}
			}
			return true;
		}
	}

	bool importHeightmapBmp(Terrain& terrain, const std::string& path, const HeightmapImportOptions& options, std::string& error)
	{
		if (!std::isfinite(options.minHeight) || !std::isfinite(options.maxHeight) || options.maxHeight <= options.minHeight)
		{
			error = "heightmap range must have maxHeight greater than minHeight";
			return false;
		}
		if (!std::isfinite(options.verticalScale) || options.verticalScale <= 0.0)
		{
			error = "heightmap vertical scale must be positive";
			return false;
		}
		if (!std::isfinite(options.clipMin) || !std::isfinite(options.clipMax) || options.clipMin < 0.0 || options.clipMax > 1.0 || options.clipMax <= options.clipMin)
		{
			error = "heightmap clip range must be within 0..1";
			return false;
		}
		if (options.smoothingPasses < 0)
		{
			error = "heightmap smoothing passes cannot be negative";
			return false;
		}

		int width = 0;
		int height = 0;
		std::vector<unsigned char> gray;
		if (!readBmpGray(path, width, height, gray, error))
		{
			return false;
		}

		if (options.targetCellsX > 0 && options.targetCellsY > 0)
		{
			terrain.reset(
				std::clamp(options.targetCellsX, 1, kMaxHeightmapCells),
				std::clamp(options.targetCellsY, 1, kMaxHeightmapCells),
				terrain.minX(),
				terrain.minY(),
				terrain.maxX(),
				terrain.maxY(),
				0.0);
		}
		else if (options.resizeToImage)
		{
			const int cellsX = std::clamp(width - 1, 1, kMaxHeightmapCells);
			const int cellsY = std::clamp(height - 1, 1, kMaxHeightmapCells);
			terrain.reset(cellsX, cellsY, terrain.minX(), terrain.minY(), terrain.maxX(), terrain.maxY(), 0.0);
		}
		if (!terrain.valid())
		{
			error = "terrain is not initialized";
			return false;
		}

		const int cellsX = terrain.cellsX();
		const int cellsY = terrain.cellsY();
		const double range = (options.maxHeight - options.minHeight) * options.verticalScale;
		auto sample = [&](double x, double y) {
			const int x0 = std::clamp(static_cast<int>(std::floor(x)), 0, width - 1);
			const int x1 = std::min(width - 1, x0 + 1);
			const int y0 = std::clamp(static_cast<int>(std::floor(y)), 0, height - 1);
			const int y1 = std::min(height - 1, y0 + 1);
			const double tx = x - x0;
			const double ty = y - y0;
			const auto at = [&](int px, int py) {
				return static_cast<double>(gray[static_cast<std::size_t>(py) * static_cast<std::size_t>(width) + static_cast<std::size_t>(px)]);
			};
			const double top = at(x0, y0) + (at(x1, y0) - at(x0, y0)) * tx;
			const double bottom = at(x0, y1) + (at(x1, y1) - at(x0, y1)) * tx;
			return top + (bottom - top) * ty;
		};

		for (int y = 0; y <= cellsY; ++y)
		{
			for (int x = 0; x <= cellsX; ++x)
			{
				const double imageX = static_cast<double>(x) / static_cast<double>(cellsX) * static_cast<double>(width - 1);
				const double imageY = (1.0 - static_cast<double>(y) / static_cast<double>(cellsY)) * static_cast<double>(height - 1);
				const double value = sample(imageX, imageY);
				const double normalized = std::clamp(value / 255.0, options.clipMin, options.clipMax);
				terrain.setHeight(x, y, options.minHeight + normalized * range);
			}
		}
		for (int pass = 0; pass < options.smoothingPasses; ++pass)
		{
			const int verticesX = terrain.verticesX();
			const int verticesY = terrain.verticesY();
			std::vector<double> previous(static_cast<std::size_t>(verticesX) * static_cast<std::size_t>(verticesY));
			for (int y = 0; y < verticesY; ++y)
			{
				for (int x = 0; x < verticesX; ++x)
				{
					previous[static_cast<std::size_t>(y) * static_cast<std::size_t>(verticesX) + static_cast<std::size_t>(x)] = terrain.heightAt(x, y);
				}
			}
			for (int y = 0; y < verticesY; ++y)
			{
				for (int x = 0; x < verticesX; ++x)
				{
					double sum = 0.0;
					int count = 0;
					for (int dy = -1; dy <= 1; ++dy)
					{
						for (int dx = -1; dx <= 1; ++dx)
						{
							const int nx = std::clamp(x + dx, 0, verticesX - 1);
							const int ny = std::clamp(y + dy, 0, verticesY - 1);
							sum += previous[static_cast<std::size_t>(ny) * static_cast<std::size_t>(verticesX) + static_cast<std::size_t>(nx)];
							++count;
						}
					}
					terrain.setHeight(x, y, sum / count);
				}
			}
		}
		return true;
	}

	bool exportHeightmapBmp(const Terrain& terrain, const std::string& path, double minHeight, double maxHeight, std::string& error)
	{
		if (!terrain.valid())
		{
			error = "terrain is not initialized";
			return false;
		}
		const int width = terrain.verticesX();
		const int height = terrain.verticesY();
		if (width > 16384 || height > 16384)
		{
			error = "terrain is too large for an 8-bit BMP heightmap";
			return false;
		}

		std::error_code code;
		const std::filesystem::path parent = std::filesystem::path(path).parent_path();
		if (!parent.empty())
		{
			std::filesystem::create_directories(parent, code);
		}

		const std::uint32_t rowStride = (static_cast<std::uint32_t>(width) + 3u) & ~3u;
		const std::uint32_t imageSize = rowStride * static_cast<std::uint32_t>(height);
		const std::uint32_t paletteOffset = 14u + 40u;
		const std::uint32_t pixelOffset = paletteOffset + 1024u;
		std::ofstream out(path, std::ios::binary);
		if (!out)
		{
			error = "cannot open heightmap: " + path;
			return false;
		}

		out.write("BM", 2);
		writeU32(out, pixelOffset + imageSize);
		writeU16(out, 0);
		writeU16(out, 0);
		writeU32(out, pixelOffset);
		writeU32(out, 40);
		writeU32(out, static_cast<std::uint32_t>(width));
		writeU32(out, static_cast<std::uint32_t>(height));
		writeU16(out, 1);
		writeU16(out, 8);
		writeU32(out, 0);
		writeU32(out, imageSize);
		writeU32(out, 2835);
		writeU32(out, 2835);
		writeU32(out, 256);
		writeU32(out, 256);
		for (int i = 0; i < 256; ++i)
		{
			const char entry[4] = { static_cast<char>(i), static_cast<char>(i), static_cast<char>(i), 0 };
			out.write(entry, 4);
		}

		const double range = maxHeight - minHeight;
		std::vector<unsigned char> row(rowStride, 0);
		for (int y = 0; y < height; ++y)
		{
			std::fill(row.begin(), row.end(), 0);
			for (int x = 0; x < width; ++x)
			{
				double t = 0.0;
				if (range > 0.0)
				{
					t = std::clamp((terrain.heightAt(x, y) - minHeight) / range, 0.0, 1.0);
				}
				row[static_cast<std::size_t>(x)] = static_cast<unsigned char>(std::lround(t * 255.0));
			}
			out.write(reinterpret_cast<const char*>(row.data()), static_cast<std::streamsize>(row.size()));
		}
		if (!out)
		{
			error = "failed while writing heightmap: " + path;
			return false;
		}
		return true;
	}

	bool importAlphamapPcx(Terrain& terrain, TerrainMaterial& material, const std::string& path, int maxLayers, std::string& error)
	{
		if (!terrain.valid())
		{
			error = "terrain is not initialized";
			return false;
		}
		maxLayers = std::clamp(maxLayers, 1, 256);

		PcxImage image;
		if (!readPcx(path, image, error))
		{
			return false;
		}
		if (image.width != terrain.verticesX() || image.height != terrain.verticesY())
		{
			error = "alphamap dimensions do not match the terrain";
			return false;
		}

		int maxIndex = 0;
		for (const unsigned char index : image.indices)
		{
			maxIndex = std::max(maxIndex, static_cast<int>(index));
		}
		if (maxIndex >= maxLayers)
		{
			error = "alphamap uses " + std::to_string(maxIndex + 1) + " layers; the editor supports " + std::to_string(maxLayers);
			return false;
		}

		const std::size_t required = static_cast<std::size_t>(maxIndex + 1);
		while (material.layers.size() < required)
		{
			const std::size_t index = material.layers.size();
			TerrainLayer layer;
			layer.name = "Layer " + std::to_string(index);
			layer.texture = "textures/terrain/terrain_" + std::to_string(index);
			layer.textureScale = material.referenceTextureScale;
			if (image.hasPalette && index < 256)
			{
				layer.color = {
					static_cast<float>(image.palette[index][0]) / 255.0f,
					static_cast<float>(image.palette[index][1]) / 255.0f,
					static_cast<float>(image.palette[index][2]) / 255.0f
				};
			}
			material.layers.push_back(layer);
		}
		if (image.hasPalette)
		{
			for (std::size_t i = 0; i < required; ++i)
			{
				material.layers[i].color = {
					static_cast<float>(image.palette[i][0]) / 255.0f,
					static_cast<float>(image.palette[i][1]) / 255.0f,
					static_cast<float>(image.palette[i][2]) / 255.0f
				};
			}
		}

		for (int y = 0; y <= terrain.cellsY(); ++y)
		{
			for (int x = 0; x <= terrain.cellsX(); ++x)
			{
				const int row = terrain.cellsY() - y;
				terrain.setLayer(x, y, image.indices[static_cast<std::size_t>(row) * static_cast<std::size_t>(image.width) + static_cast<std::size_t>(x)]);
			}
		}
		return true;
	}
}
