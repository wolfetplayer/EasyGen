#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace easygen
{
	struct TextureImage
	{
		int                        width = 0;
		int                        height = 0;
		std::string                source;
		std::vector<unsigned char> rgba;
	};

	class TextureLibrary
	{
	public:
		void clear();
		void addSearchRoot(const std::filesystem::path& root);
		std::shared_ptr<const TextureImage> load(const std::string& name);
		std::vector<std::string> listTextures() const;
		std::vector<std::string> listModels() const;
		bool loadModelData(const std::string& name, std::vector<unsigned char>& data);

	private:
		struct ZipEntry
		{
			std::uint16_t method = 0;
			std::uint32_t compressedSize = 0;
			std::uint32_t uncompressedSize = 0;
			std::uint32_t localOffset = 0;
		};

		struct ZipArchive
		{
			std::filesystem::path                             path;
			std::unordered_map<std::string, ZipEntry>         entries;
		};

		bool readArchive(const std::filesystem::path& path, ZipArchive& archive);
		bool readEntry(const ZipArchive& archive, const ZipEntry& entry, std::vector<unsigned char>& data);
		std::shared_ptr<TextureImage> decode(const std::vector<unsigned char>& data);

		std::vector<std::filesystem::path>                                  m_roots;
		std::vector<ZipArchive>                                             m_archives;
		std::unordered_map<std::string, std::shared_ptr<const TextureImage>> m_cache;
	};
}
