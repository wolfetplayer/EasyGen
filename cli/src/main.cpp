#include "easygen/core/map_parser.hpp"
#include "easygen/core/map_report.hpp"
#include "easygen/core/reference_mesh.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	void usage(std::ostream& out)
	{
		out << "Usage:\n";
		out << "  easygen-cli report <map> [--json]\n";
		out << "  easygen-cli import <map> [--report] [--json]\n";
		out << "  easygen-cli mesh <map> [--json]\n";
	}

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

	std::string jsonEscape(const std::string& value)
	{
		std::ostringstream out;
		for (const unsigned char c : value)
		{
			switch (c)
			{
			case '"': out << "\\\""; break;
			case '\\': out << "\\\\"; break;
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

	std::string formatMesh(const easygen::ReferenceMesh& mesh, const std::string& path)
	{
		std::ostringstream out;
		out << "File: " << path << '\n';
		out << "Triangles: " << mesh.triangles.size() << '\n';
		out << "  brush: " << mesh.brushTriangles << '\n';
		out << "  patch: " << mesh.patchTriangles << '\n';
		out << "Bounds: (" << mesh.minBounds.x << ", " << mesh.minBounds.y << ", " << mesh.minBounds.z << ") - ("
		    << mesh.maxBounds.x << ", " << mesh.maxBounds.y << ", " << mesh.maxBounds.z << ")\n";
		out << "Ground bounds: (" << mesh.groundMinBounds.x << ", " << mesh.groundMinBounds.y << ", " << mesh.groundMinBounds.z << ") - ("
		    << mesh.groundMaxBounds.x << ", " << mesh.groundMaxBounds.y << ", " << mesh.groundMaxBounds.z << ")\n";
		out << "Floor height: " << mesh.floorHeight << '\n';
		out << "Skipped brushes: " << mesh.skippedBrushes << '\n';
		out << "Skipped patches: " << mesh.skippedPatches << '\n';
		out << "Utility triangles: " << mesh.utilityTriangles << '\n';
		return out.str();
	}

	std::string formatMeshJson(const easygen::ReferenceMesh& mesh, const std::string& path)
	{
		std::ostringstream out;
		out << "{\n";
		out << "  \"file\": \"" << jsonEscape(path) << "\",\n";
		out << "  \"triangles\": " << mesh.triangles.size() << ",\n";
		out << "  \"brush_triangles\": " << mesh.brushTriangles << ",\n";
		out << "  \"patch_triangles\": " << mesh.patchTriangles << ",\n";
		out << "  \"bounds\": {\n";
		out << "    \"min\": [" << mesh.minBounds.x << ", " << mesh.minBounds.y << ", " << mesh.minBounds.z << "],\n";
		out << "    \"max\": [" << mesh.maxBounds.x << ", " << mesh.maxBounds.y << ", " << mesh.maxBounds.z << "]\n";
		out << "  },\n";
		out << "  \"ground_bounds\": {\n";
		out << "    \"min\": [" << mesh.groundMinBounds.x << ", " << mesh.groundMinBounds.y << ", " << mesh.groundMinBounds.z << "],\n";
		out << "    \"max\": [" << mesh.groundMaxBounds.x << ", " << mesh.groundMaxBounds.y << ", " << mesh.groundMaxBounds.z << "]\n";
		out << "  },\n";
		out << "  \"floor_height\": " << mesh.floorHeight << ",\n";
		out << "  \"skipped_brushes\": " << mesh.skippedBrushes << ",\n";
		out << "  \"skipped_patches\": " << mesh.skippedPatches << ",\n";
		out << "  \"utility_triangles\": " << mesh.utilityTriangles << "\n";
		out << "}\n";
		return out.str();
	}
}

int main(int argc, char** argv)
{
	std::vector<std::string> args;
	for (int i = 1; i < argc; ++i)
	{
		args.emplace_back(argv[i]);
	}

	if (args.empty())
	{
		usage(std::cerr);
		return 2;
	}

	std::string command = "report";
	std::size_t index = 0;
	if (args[0] == "report" || args[0] == "import" || args[0] == "mesh")
	{
		command = args[0];
		index = 1;
	}

	bool        json = false;
	std::string path;
	for (; index < args.size(); ++index)
	{
		const std::string& arg = args[index];
		if (arg == "--json")
		{
			json = true;
		}
		else if (arg == "--report")
		{
			continue;
		}
		else if (arg == "--help" || arg == "-h")
		{
			usage(std::cout);
			return 0;
		}
		else if (!arg.empty() && arg[0] == '-')
		{
			std::cerr << "unknown option: " << arg << '\n';
			return 2;
		}
		else if (path.empty())
		{
			path = arg;
		}
		else
		{
			std::cerr << "unexpected argument: " << arg << '\n';
			return 2;
		}
	}

	if (path.empty())
	{
		usage(std::cerr);
		return 2;
	}

	try
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
		{
			std::cerr << "cannot open map file: " << path << '\n';
			return 1;
		}

		std::ostringstream buffer;
		buffer << file.rdbuf();
		const std::string text = buffer.str();
		const easygen::Map map = easygen::parseMap(text, path);

		if (command == "mesh")
		{
			const easygen::ReferenceMesh mesh = easygen::buildReferenceMesh(map);
			if (json)
			{
				std::cout << formatMeshJson(mesh, path);
			}
			else
			{
				std::cout << formatMesh(mesh, path);
			}
			return 0;
		}

		const easygen::MapReport report = easygen::buildReport(map, path, text.size(), countLines(text));

		if (json)
		{
			std::cout << easygen::formatReportJson(report);
		}
		else
		{
			std::cout << easygen::formatReport(report);
		}
		return 0;
	}
	catch (const easygen::MapParseError& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
	catch (const std::exception& error)
	{
		std::cerr << path << ": " << error.what() << '\n';
		return 1;
	}
}
