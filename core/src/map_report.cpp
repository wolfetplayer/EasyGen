#include "easygen/core/map_report.hpp"

#include <iomanip>
#include <sstream>

namespace easygen
{
	namespace
	{
		std::string jsonEscape(std::string_view value)
		{
			std::ostringstream out;
			for (const unsigned char c : value)
			{
				switch (c)
				{
				case '"': out << "\\\""; break;
				case '\\': out << "\\\\"; break;
				case '\b': out << "\\b"; break;
				case '\f': out << "\\f"; break;
				case '\n': out << "\\n"; break;
				case '\r': out << "\\r"; break;
				case '\t': out << "\\t"; break;
				default:
					if (c < 0x20)
					{
						out << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(c) << std::dec;
					}
					else
					{
						out << static_cast<char>(c);
					}
					break;
				}
			}
			return out.str();
		}

		void writeCountMap(std::ostringstream& out, const std::map<std::string, std::size_t>& values, const std::string& indent, bool trailingComma)
		{
			bool first = true;
			for (const auto& entry : values)
			{
				if (!first && !trailingComma)
				{
					out << ",\n";
				}
				else if (!first)
				{
					out << '\n';
				}
				first = false;
				out << indent << '"' << jsonEscape(entry.first) << "\": " << entry.second;
				if (trailingComma)
				{
					out << ',';
				}
			}
			if (!values.empty())
			{
				out << '\n';
			}
		}
	}

	MapReport buildReport(const Map& map, std::string source, std::size_t bytes, std::size_t lines)
	{
		MapReport report;
		report.source = std::move(source);
		report.bytes = bytes;
		report.lines = lines;
		report.warnings = map.warnings;

		for (const auto& entity : map.entities)
		{
			++report.entities;
			const std::string classname = entity.classname();
			++report.classnames[classname];

			if (classname == "worldspawn")
			{
				++report.worldspawn;
			}
			if (classname == "func_group")
			{
				const std::string *terrain = entity.find("terrain");
				if (terrain && *terrain == "1")
				{
					++report.terrainEntities;
				}
			}
			if (classname == "misc_model" || classname == "misc_gamemodel")
			{
				++report.modelEntities;
				++report.modelClassnames[classname];
			}

			for (const auto& brush : entity.brushes)
			{
				switch (brush.syntax)
				{
				case BrushSyntax::Classic: ++report.classicBrushes; break;
				case BrushSyntax::BrushDef: ++report.brushDefBrushes; break;
				case BrushSyntax::BrushDef2: ++report.brushDef2Brushes; break;
				case BrushSyntax::BrushDef3: ++report.brushDef3Brushes; break;
				}
			}

			for (const auto& patch : entity.patches)
			{
				switch (patch.syntax)
				{
				case PatchSyntax::PatchDef2: ++report.patchDef2; break;
				case PatchSyntax::PatchDef3: ++report.patchDef3; break;
				}
			}
		}

		return report;
	}

	std::string formatReport(const MapReport& report)
	{
		std::ostringstream out;
		out << "File: " << report.source << '\n';
		out << "Bytes: " << report.bytes << '\n';
		out << "Lines: " << report.lines << '\n';
		out << "Entities: " << report.entities << '\n';
		out << "Worldspawn: " << report.worldspawn << '\n';
		out << "Terrain entities: " << report.terrainEntities << '\n';

		const std::size_t brushes = report.classicBrushes + report.brushDefBrushes +
		                            report.brushDef2Brushes + report.brushDef3Brushes;
		out << "Brushes: " << brushes << '\n';
		out << "  classic: " << report.classicBrushes << '\n';
		out << "  brushDef: " << report.brushDefBrushes << '\n';
		out << "  brushDef2: " << report.brushDef2Brushes << '\n';
		out << "  brushDef3: " << report.brushDef3Brushes << '\n';

		out << "Patches: " << report.patchDef2 + report.patchDef3 << '\n';
		out << "  patchDef2: " << report.patchDef2 << '\n';
		out << "  patchDef3: " << report.patchDef3 << '\n';

		out << "Model entities: " << report.modelEntities << '\n';
		for (const auto& entry : report.modelClassnames)
		{
			out << "  " << entry.first << ": " << entry.second << '\n';
		}

		out << "Classnames:\n";
		for (const auto& entry : report.classnames)
		{
			out << "  " << entry.first << ": " << entry.second << '\n';
		}

		out << "Warnings: " << report.warnings.size() << '\n';
		for (const auto& warning : report.warnings)
		{
			out << "  " << warning << '\n';
		}

		return out.str();
	}

	std::string formatReportJson(const MapReport& report)
	{
		std::ostringstream out;
		out << "{\n";
		out << "  \"file\": \"" << jsonEscape(report.source) << "\",\n";
		out << "  \"bytes\": " << report.bytes << ",\n";
		out << "  \"lines\": " << report.lines << ",\n";
		out << "  \"entities\": " << report.entities << ",\n";
		out << "  \"worldspawn\": " << report.worldspawn << ",\n";
		out << "  \"terrain_entities\": " << report.terrainEntities << ",\n";
		out << "  \"brushes\": {\n";
		out << "    \"classic\": " << report.classicBrushes << ",\n";
		out << "    \"brushDef\": " << report.brushDefBrushes << ",\n";
		out << "    \"brushDef2\": " << report.brushDef2Brushes << ",\n";
		out << "    \"brushDef3\": " << report.brushDef3Brushes << ",\n";
		out << "    \"total\": " << report.classicBrushes + report.brushDefBrushes +
		                          report.brushDef2Brushes + report.brushDef3Brushes << "\n";
		out << "  },\n";
		out << "  \"patches\": {\n";
		out << "    \"patchDef2\": " << report.patchDef2 << ",\n";
		out << "    \"patchDef3\": " << report.patchDef3 << ",\n";
		out << "    \"total\": " << report.patchDef2 + report.patchDef3 << "\n";
		out << "  },\n";
		out << "  \"models\": {\n";
		writeCountMap(out, report.modelClassnames, "    ", true);
		out << "    \"total\": " << report.modelEntities << "\n";
		out << "  },\n";
		out << "  \"classnames\": {\n";
		writeCountMap(out, report.classnames, "    ", false);
		out << "  },\n";
		out << "  \"warnings\": [";
		if (!report.warnings.empty())
		{
			out << '\n';
			for (std::size_t i = 0; i < report.warnings.size(); ++i)
			{
				out << "    \"" << jsonEscape(report.warnings[i]) << '"';
				if (i + 1 != report.warnings.size())
				{
					out << ',';
				}
				out << '\n';
			}
			out << "  ";
		}
		out << "]\n";
		out << "}\n";
		return out.str();
	}
}
