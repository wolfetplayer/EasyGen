#include "easygen/core/texture_library.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <unordered_set>
#include <zlib.h>

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wstringop-overflow"
#endif
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace easygen
{
	namespace
	{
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

		std::string lower(std::string value)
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

		std::string normalizeName(const std::string& name)
		{
			std::string result = lower(name);
			std::replace(result.begin(), result.end(), '\\', '/');
			return result;
		}

		bool hasExtension(const std::string& name)
		{
			const std::size_t slash = name.find_last_of('/');
			return name.find('.', slash == std::string::npos ? 0 : slash) != std::string::npos;
		}

		bool isImageExtension(const std::string& extension)
		{
			return extension == ".tga" || extension == ".jpg" || extension == ".jpeg" || extension == ".png";
		}

		bool readFile(const std::filesystem::path& path, std::vector<unsigned char>& data)
		{
			std::ifstream file(path, std::ios::binary);
			if (!file)
			{
				return false;
			}
			data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
			return true;
		}
	}

	void TextureLibrary::clear()
	{
		m_roots.clear();
		m_archives.clear();
		m_cache.clear();
	}

	void TextureLibrary::addSearchRoot(const std::filesystem::path& root)
	{
		std::error_code code;
		auto addArchives = [&](const std::filesystem::path& directory) {
			std::error_code directoryCode;
			for (const auto& entry : std::filesystem::directory_iterator(directory, directoryCode))
			{
				if (!entry.is_regular_file())
				{
					continue;
				}
				if (lower(entry.path().extension().string()) != ".pk3")
				{
					continue;
				}
				ZipArchive archive;
				if (!readArchive(entry.path(), archive))
				{
					continue;
				}
				bool duplicate = false;
				for (const ZipArchive& existing : m_archives)
				{
					if (existing.path.lexically_normal() == archive.path.lexically_normal())
					{
						duplicate = true;
						break;
					}
				}
				if (!duplicate)
				{
					m_archives.push_back(std::move(archive));
				}
			}
		};
		if (std::filesystem::is_regular_file(root, code))
		{
			if (lower(root.extension().string()) == ".pk3")
			{
				ZipArchive archive;
				if (readArchive(root, archive))
				{
					m_archives.push_back(std::move(archive));
				}
			}
			return;
		}
		if (!std::filesystem::is_directory(root, code))
		{
			return;
		}
		m_roots.push_back(root);
		addArchives(root);
		for (const auto& entry : std::filesystem::directory_iterator(root, code))
		{
			if (entry.is_directory())
			{
				addArchives(entry.path());
			}
		}
		const std::string folderName = lower(root.filename().string());
		if ((folderName == "textures" || folderName == "models") && root.has_parent_path())
		{
			addArchives(root.parent_path());
		}
	}

	std::vector<std::string> TextureLibrary::listTextures() const
	{
		std::unordered_set<std::string> names;
		for (const auto& root : m_roots)
		{
			std::error_code code;
			std::filesystem::path scanRoot = root;
			std::string prefix;
			const std::filesystem::path texturesDir = root / "textures";
			if (std::filesystem::is_directory(texturesDir, code))
			{
				scanRoot = texturesDir;
				prefix = "textures/";
			}
			for (auto it = std::filesystem::recursive_directory_iterator(scanRoot, std::filesystem::directory_options::skip_permission_denied, code);
			     !code && it != std::filesystem::recursive_directory_iterator();
			     it.increment(code))
			{
				std::error_code fileCode;
				if (!it->is_regular_file(fileCode))
				{
					continue;
				}
				if (!isImageExtension(lower(it->path().extension().string())))
				{
					continue;
				}
				std::error_code relativeCode;
				const std::filesystem::path relative = std::filesystem::relative(it->path(), scanRoot, relativeCode);
				if (relativeCode || relative.empty())
				{
					continue;
				}
				std::string name = prefix + relative.generic_string();
				const std::size_t dot = name.find_last_of('.');
				if (dot != std::string::npos)
				{
					name.resize(dot);
				}
				names.insert(name);
			}
		}
		for (const auto& archive : m_archives)
		{
			for (const auto& entry : archive.entries)
			{
				if (entry.first.rfind("textures/", 0) != 0)
				{
					continue;
				}
				if (!isImageExtension(lower(std::filesystem::path(entry.first).extension().string())))
				{
					continue;
				}
				std::string name = entry.first;
				const std::size_t dot = name.find_last_of('.');
				if (dot != std::string::npos)
				{
					name.resize(dot);
				}
				names.insert(name);
			}
		}
		std::vector<std::string> result(names.begin(), names.end());
		std::sort(result.begin(), result.end());
		return result;
	}

	std::vector<std::string> TextureLibrary::listModels() const
	{
		std::unordered_set<std::string> names;
		for (const auto& root : m_roots)
		{
			std::error_code code;
			std::filesystem::path scanRoot = root;
			std::string prefix;
			std::filesystem::path modelsDir = root / "models";
			if (!std::filesystem::is_directory(modelsDir, code) && lower(root.filename().string()) == "textures" && root.has_parent_path())
			{
				modelsDir = root.parent_path() / "models";
			}
			if (std::filesystem::is_directory(modelsDir, code))
			{
				scanRoot = modelsDir;
				prefix = "models/";
			}
			else if (lower(root.filename().string()) == "models")
			{
				scanRoot = root;
				prefix.clear();
			}
			for (auto it = std::filesystem::recursive_directory_iterator(scanRoot, std::filesystem::directory_options::skip_permission_denied, code);
			     !code && it != std::filesystem::recursive_directory_iterator();
			     it.increment(code))
			{
				std::error_code fileCode;
				if (!it->is_regular_file(fileCode))
				{
					continue;
				}
				if (lower(it->path().extension().string()) != ".md3")
				{
					continue;
				}
				std::error_code relativeCode;
				const std::filesystem::path relative = std::filesystem::relative(it->path(), scanRoot, relativeCode);
				if (relativeCode || relative.empty())
				{
					continue;
				}
				names.insert(prefix + relative.generic_string());
			}
		}
		for (const auto& archive : m_archives)
		{
			for (const auto& entry : archive.entries)
			{
				if (lower(std::filesystem::path(entry.first).extension().string()) == ".md3")
				{
					names.insert(entry.first);
				}
			}
		}
		std::vector<std::string> result(names.begin(), names.end());
		std::sort(result.begin(), result.end());
		return result;
	}

	bool TextureLibrary::loadModelData(const std::string& name, std::vector<unsigned char>& data)
	{
		if (name.empty())
		{
			return false;
		}
		const std::string normalized = normalizeName(name);
		std::vector<std::string> bases;
		if (normalized.rfind("models/", 0) == 0)
		{
			bases.push_back(normalized);
			bases.push_back(normalized.substr(7));
		}
		else
		{
			bases.push_back(normalized);
			bases.push_back("models/" + normalized);
		}
		for (const std::string& base : bases)
		{
			for (const auto& root : m_roots)
			{
				if (readFile(root / base, data))
				{
					return true;
				}
				if (lower(root.filename().string()) == "textures" && root.has_parent_path() &&
				    readFile(root.parent_path() / base, data))
				{
					return true;
				}
			}
			for (const auto& archive : m_archives)
			{
				const auto entry = archive.entries.find(base);
				if (entry != archive.entries.end() && readEntry(archive, entry->second, data))
				{
					return true;
				}
			}
		}
		return false;
	}

	bool TextureLibrary::readArchive(const std::filesystem::path& path, ZipArchive& archive)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
		{
			return false;
		}
		file.seekg(0, std::ios::end);
		const std::streamoff size = file.tellg();
		if (size < 22)
		{
			return false;
		}
		const std::size_t tailSize = static_cast<std::size_t>(std::min<std::streamoff>(size, 65557));
		std::vector<unsigned char> tail(tailSize);
		file.seekg(size - static_cast<std::streamoff>(tailSize), std::ios::beg);
		file.read(reinterpret_cast<char*>(tail.data()), static_cast<std::streamsize>(tail.size()));
		if (!file)
		{
			return false;
		}

		std::size_t eocd = tail.size();
		for (std::size_t i = tail.size() - 4; i > 0; --i)
		{
			if (tail[i] == 0x50 && tail[i + 1] == 0x4B && tail[i + 2] == 0x05 && tail[i + 3] == 0x06)
			{
				eocd = i;
				break;
			}
		}
		if (eocd == tail.size() || eocd + 22 > tail.size())
		{
			return false;
		}

		const std::uint16_t entryCount = readU16(tail, eocd + 10);
		const std::uint32_t directorySize = readU32(tail, eocd + 12);
		const std::uint32_t directoryOffset = readU32(tail, eocd + 16);
		std::vector<unsigned char> directory(directorySize);
		file.seekg(directoryOffset, std::ios::beg);
		file.read(reinterpret_cast<char*>(directory.data()), static_cast<std::streamsize>(directory.size()));
		if (!file)
		{
			return false;
		}

		archive.path = path;
		std::size_t offset = 0;
		for (std::uint16_t i = 0; i < entryCount && offset + 46 <= directory.size(); ++i)
		{
			if (directory[offset] != 0x50 || directory[offset + 1] != 0x4B ||
			    directory[offset + 2] != 0x01 || directory[offset + 3] != 0x02)
			{
				break;
			}
			const std::uint16_t nameLength = readU16(directory, offset + 28);
			const std::uint16_t extraLength = readU16(directory, offset + 30);
			const std::uint16_t commentLength = readU16(directory, offset + 32);
			if (offset + 46 + nameLength > directory.size())
			{
				break;
			}
			const std::string name(reinterpret_cast<const char*>(directory.data() + offset + 46), nameLength);
			ZipEntry entry;
			entry.method = readU16(directory, offset + 10);
			entry.compressedSize = readU32(directory, offset + 20);
			entry.uncompressedSize = readU32(directory, offset + 24);
			entry.localOffset = readU32(directory, offset + 42);
			if (entry.compressedSize != 0xFFFFFFFFu && entry.uncompressedSize != 0xFFFFFFFFu)
			{
				archive.entries[lower(name)] = entry;
			}
			offset += 46 + nameLength + extraLength + commentLength;
		}
		return !archive.entries.empty();
	}

	bool TextureLibrary::readEntry(const ZipArchive& archive, const ZipEntry& entry, std::vector<unsigned char>& data)
	{
		std::ifstream file(archive.path, std::ios::binary);
		if (!file)
		{
			return false;
		}
		std::vector<unsigned char> header(30);
		file.seekg(entry.localOffset, std::ios::beg);
		file.read(reinterpret_cast<char*>(header.data()), 30);
		if (!file || header[0] != 0x50 || header[1] != 0x4B || header[2] != 0x03 || header[3] != 0x04)
		{
			return false;
		}
		const std::uint16_t nameLength = readU16(header, 26);
		const std::uint16_t extraLength = readU16(header, 28);
		const std::streamoff dataOffset = static_cast<std::streamoff>(entry.localOffset) + 30 + nameLength + extraLength;
		file.seekg(dataOffset, std::ios::beg);
		std::vector<unsigned char> compressed(entry.compressedSize);
		file.read(reinterpret_cast<char*>(compressed.data()), static_cast<std::streamsize>(compressed.size()));
		if (!file)
		{
			return false;
		}

		if (entry.method == 0)
		{
			data = std::move(compressed);
			return true;
		}
		if (entry.method != 8)
		{
			return false;
		}

		data.resize(entry.uncompressedSize);
		z_stream stream{};
		stream.next_in = compressed.data();
		stream.avail_in = static_cast<uInt>(compressed.size());
		stream.next_out = data.data();
		stream.avail_out = static_cast<uInt>(data.size());
		if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
		{
			return false;
		}
		const int result = inflate(&stream, Z_FINISH);
		inflateEnd(&stream);
		return result == Z_STREAM_END;
	}

	std::shared_ptr<TextureImage> TextureLibrary::decode(const std::vector<unsigned char>& data)
	{
		int width = 0;
		int height = 0;
		int channels = 0;
		stbi_set_flip_vertically_on_load(1);
		unsigned char* pixels = stbi_load_from_memory(
			data.data(),
			static_cast<int>(data.size()),
			&width,
			&height,
			&channels,
			4);
		if (!pixels)
		{
			return nullptr;
		}
		auto image = std::make_shared<TextureImage>();
		image->width = width;
		image->height = height;
		image->rgba.assign(pixels, pixels + static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);
		stbi_image_free(pixels);
		return image;
	}

	std::shared_ptr<const TextureImage> TextureLibrary::load(const std::string& name)
	{
		if (name.empty())
		{
			return nullptr;
		}
		const std::string normalized = normalizeName(name);
		const auto cached = m_cache.find(normalized);
		if (cached != m_cache.end())
		{
			return cached->second;
		}

		std::vector<std::string> bases;
		if (normalized.rfind("textures/", 0) == 0)
		{
			bases.push_back(normalized);
			bases.push_back(normalized.substr(9));
		}
		else if (normalized.rfind("models/", 0) == 0)
		{
			bases.push_back(normalized);
			bases.push_back("textures/" + normalized);
		}
		else
		{
			bases.push_back("textures/" + normalized);
			bases.push_back(normalized);
		}
		std::vector<std::string> candidates;
		for (const std::string& base : bases)
		{
			if (hasExtension(base))
			{
				candidates.push_back(base);
			}
			else
			{
				for (const char* extension : { ".tga", ".jpg", ".jpeg", ".png" })
				{
					candidates.push_back(base + extension);
				}
			}
		}

		for (const std::string& candidate : candidates)
		{
			std::vector<unsigned char> data;
			for (const auto& root : m_roots)
			{
				if (readFile(root / candidate, data))
				{
					auto image = decode(data);
					if (image)
					{
						image->source = candidate;
						m_cache[normalized] = image;
						return image;
					}
				}
			}
			for (const auto& archive : m_archives)
			{
				const auto entry = archive.entries.find(candidate);
				if (entry != archive.entries.end() && readEntry(archive, entry->second, data))
				{
					auto image = decode(data);
					if (image)
					{
						image->source = candidate;
						m_cache[normalized] = image;
						return image;
					}
				}
			}
		}
		return nullptr;
	}
}
