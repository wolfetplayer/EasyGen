#include "easygen/core/map_parser.hpp"
#include "easygen/core/map_report.hpp"

#include <algorithm>
#include <fstream>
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

	std::size_t index = 0;
	if (args[0] == "report" || args[0] == "import")
	{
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
