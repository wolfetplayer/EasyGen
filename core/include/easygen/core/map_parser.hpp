#pragma once

#include "easygen/core/map.hpp"

#include <cstddef>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>

namespace easygen
{
	class MapParseError : public std::runtime_error
	{
	public:
		MapParseError(std::string source, std::size_t line, std::size_t column, const std::string& message);

		const std::string &source() const noexcept { return m_source; }
		std::size_t        line() const noexcept { return m_line; }
		std::size_t        column() const noexcept { return m_column; }

	private:
		std::string m_source;
		std::size_t m_line;
		std::size_t m_column;
	};

	Map parseMap(std::string_view text, std::string_view source = {});
	Map parseMapFile(const std::filesystem::path& path);
}
