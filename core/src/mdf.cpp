#include "easygen/core/mdf.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include <unordered_map>

namespace easygen
{
	namespace
	{
		enum Opcode
		{
			OpNop,
			OpHlt,
			OpAbort,
			OpAbs,
			OpSqr,
			OpSqrt,
			OpRand,
			OpInv,
			OpOpp,
			OpSin,
			OpCos,
			OpAcos,
			OpMov,
			OpAdd,
			OpSub,
			OpMul,
			OpDiv,
			OpSusq,
			OpMax,
			OpMin,
			OpCmp,
			OpJmp,
			OpJe,
			OpJl,
			OpJg,
			OpJle,
			OpJge,
			OpExDist,
			OpExDist2
		};

		const char* const kReserved[] = {
			"PX", "PY", "PZ", "MX", "MY", "MR", "MH", "MAXZ", "MINZ", "PI", "NEWZ"
		};

		std::string trim(const std::string& value)
		{
			const std::size_t start = value.find_first_not_of(" \t\r\n");
			if (start == std::string::npos)
			{
				return {};
			}
			const std::size_t end = value.find_last_not_of(" \t\r\n");
			return value.substr(start, end - start + 1);
		}

		std::string stripComment(const std::string& value)
		{
			const std::size_t comment = value.find("//");
			return comment == std::string::npos ? value : value.substr(0, comment);
		}

		bool parseBool(const std::string& value)
		{
			return value != "0" && !value.empty();
		}

		bool parseNumber(const std::string& text, double& value)
		{
			char* end = nullptr;
			value = std::strtod(text.c_str(), &end);
			return end != text.c_str() && *end == '\0';
		}

		int variableIndex(const std::string& name, std::unordered_map<std::string, int>& userVariables, int& variableCount)
		{
			for (int i = 0; i < static_cast<int>(sizeof(kReserved) / sizeof(kReserved[0])); ++i)
			{
				if (name == kReserved[i])
				{
					return i;
				}
			}
			const auto found = userVariables.find(name);
			if (found != userVariables.end())
			{
				return found->second;
			}
			const int index = 11 + static_cast<int>(userVariables.size());
			userVariables.emplace(name, index);
			variableCount = std::max(variableCount, index + 1);
			return index;
		}

		int parseOpcode(const std::string& name)
		{
			static const std::unordered_map<std::string, int> opcodes = {
				{ "nop", OpNop }, { "hlt", OpHlt }, { "abort", OpAbort },
				{ "abs", OpAbs }, { "sqr", OpSqr }, { "sqrt", OpSqrt }, { "rand", OpRand },
				{ "inv", OpInv }, { "opp", OpOpp }, { "sin", OpSin }, { "cos", OpCos }, { "acos", OpAcos },
				{ "mov", OpMov }, { "add", OpAdd }, { "sub", OpSub }, { "mul", OpMul }, { "div", OpDiv },
				{ "susq", OpSusq }, { "max", OpMax }, { "min", OpMin }, { "cmp", OpCmp },
				{ "jmp", OpJmp }, { "je", OpJe }, { "jl", OpJl }, { "jg", OpJg }, { "jle", OpJle }, { "jge", OpJge },
				{ "ex_dist", OpExDist }, { "ex_dist2", OpExDist2 }
			};
			const auto found = opcodes.find(name);
			return found == opcodes.end() ? -1 : found->second;
		}

		bool isUnary(int op)
		{
			return op >= OpAbs && op <= OpAcos;
		}

		bool isBinary(int op)
		{
			return op >= OpMov && op <= OpCmp;
		}

		bool isJump(int op)
		{
			return op >= OpJmp && op <= OpJge;
		}

		void applyMode(int mode, double& current, double value)
		{
			if (mode == 0)
			{
				current += value;
			}
			else if (mode == 1)
			{
				current = std::max(current, value);
			}
			else
			{
				current = value;
			}
		}
	}

	bool loadMdf(const std::string& path, MdfProgram& program, std::string& error)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
		{
			error = "cannot open MDF script: " + path;
			return false;
		}
		std::vector<std::string> lines;
		std::string line;
		while (std::getline(file, line))
		{
			lines.push_back(line);
		}

		program = MdfProgram{};
		program.name = std::filesystem::path(path).stem().string();
		std::string section;
		std::vector<std::string> codeLines;
		for (const std::string& raw : lines)
		{
			const std::string text = trim(stripComment(raw));
			if (text.rfind("beginSETUP", 0) == 0)
			{
				section = "setup";
				continue;
			}
			if (text.rfind("endSETUP", 0) == 0)
			{
				section.clear();
				continue;
			}
			if (text.rfind("beginCODE", 0) == 0)
			{
				section = "code";
				continue;
			}
			if (text.rfind("endCODE", 0) == 0)
			{
				section.clear();
				continue;
			}
			if (section == "setup")
			{
				const std::size_t equals = text.find('=');
				if (equals == std::string::npos)
				{
					continue;
				}
				const std::string key = trim(text.substr(0, equals));
				const std::string value = trim(text.substr(equals + 1));
				if (key == "fl_modeAdd") program.modeAdd = parseBool(value);
				else if (key == "fl_modeCompare") program.modeCompare = parseBool(value);
				else if (key == "fl_modeForce") program.modeForce = parseBool(value);
				else if (key == "fl_squareRadius") program.squareRadius = parseBool(value);
				else if (key == "fl_Radius") program.radius = parseBool(value);
				else if (key == "fl_positiveHeight") program.positiveHeight = parseBool(value);
				else if (key == "description")
				{
					program.description = value;
					std::size_t position = 0;
					while ((position = program.description.find("\\n", position)) != std::string::npos)
					{
						program.description.replace(position, 2, "\n");
					}
				}
			}
			else if (section == "code" && !text.empty())
			{
				codeLines.push_back(text);
			}
		}

		std::unordered_map<std::string, int> userVariables;
		std::unordered_map<std::string, int> labels;
		for (const std::string& codeLine : codeLines)
		{
			if (!codeLine.empty() && codeLine.back() == ':')
			{
				const std::string label = trim(codeLine.substr(0, codeLine.size() - 1));
				if (label.empty())
				{
					error = "empty label in MDF script";
					return false;
				}
				labels[label] = static_cast<int>(program.code.size());
				continue;
			}

			std::string normalized = codeLine;
			std::replace(normalized.begin(), normalized.end(), ',', ' ');
			std::istringstream stream(normalized);
			std::vector<std::string> tokens;
			std::string token;
			while (stream >> token)
			{
				tokens.push_back(token);
			}
			if (tokens.empty())
			{
				continue;
			}

			MdfInstruction instruction;
			instruction.op = parseOpcode(tokens[0]);
			if (instruction.op < 0)
			{
				error = "unknown MDF opcode: " + tokens[0];
				return false;
			}
			if (isUnary(instruction.op))
			{
				if (tokens.size() < 2)
				{
					error = "missing MDF operand for " + tokens[0];
					return false;
				}
				instruction.dst = variableIndex(tokens[1], userVariables, program.variableCount);
			}
			else if (isBinary(instruction.op))
			{
				if (tokens.size() < 3)
				{
					error = "missing MDF operand for " + tokens[0];
					return false;
				}
				instruction.dst = variableIndex(tokens[1], userVariables, program.variableCount);
				double constant = 0.0;
				if (parseNumber(tokens[2], constant))
				{
					instruction.src = -1;
					instruction.constant = constant;
				}
				else
				{
					instruction.src = variableIndex(tokens[2], userVariables, program.variableCount);
				}
			}
			else if (isJump(instruction.op))
			{
				if (tokens.size() < 2)
				{
					error = "missing MDF jump target";
					return false;
				}
				instruction.label = tokens[1];
			}
			else if (instruction.op == OpExDist || instruction.op == OpExDist2)
			{
				if (tokens.size() < 6)
				{
					error = "missing MDF distance operands";
					return false;
				}
				instruction.dst = variableIndex(tokens[1], userVariables, program.variableCount);
				for (int i = 0; i < 4; ++i)
				{
					instruction.args[i] = variableIndex(tokens[2 + static_cast<std::size_t>(i)], userVariables, program.variableCount);
				}
			}
			program.code.push_back(instruction);
		}
		for (MdfInstruction& instruction : program.code)
		{
			if (!instruction.label.empty())
			{
				const auto found = labels.find(instruction.label);
				if (found == labels.end())
				{
					error = "unknown MDF label: " + instruction.label;
					return false;
				}
				instruction.jump = found->second;
			}
		}
		if (program.code.empty())
		{
			error = "MDF script has no code";
			return false;
		}
		program.variableCount = std::max(program.variableCount, 11);
		return true;
	}

	bool applyMdfModifier(Terrain& terrain, const MdfProgram& program, double x, double y, double radius, double height, int mode, std::string& error)
	{
		if (!terrain.valid() || !program.loaded())
		{
			error = "MDF modifier is not initialized";
			return false;
		}
		if ((mode == 0 && !program.modeAdd) || (mode == 1 && !program.modeCompare) || (mode == 2 && !program.modeForce))
		{
			error = "MDF script does not support the selected mode";
			return false;
		}
		if ((program.radius || program.squareRadius) && radius <= 0.0)
		{
			error = "MDF modifier radius must be positive";
			return false;
		}

		const double maxHeight = terrain.maxHeight();
		const double minHeight = terrain.minHeight();
		const int cellsX = terrain.cellsX();
		const int cellsY = terrain.cellsY();
		std::vector<double> memory(static_cast<std::size_t>(program.variableCount), 0.0);
		std::mt19937 random(static_cast<std::uint32_t>(std::llround(x * 31.0 + y * 17.0)) ^ 0x9e3779b9u);
		std::uniform_real_distribution<double> distribution(0.0, 1.0);
		constexpr double pi = 3.14159265358979323846;

		for (int iy = 0; iy <= cellsY; ++iy)
		{
			for (int ix = 0; ix <= cellsX; ++ix)
			{
				const double worldX = terrain.minX() + static_cast<double>(ix) * terrain.cellWidth();
				const double worldY = terrain.minY() + static_cast<double>(iy) * terrain.cellHeight();
				const double dx = worldX - x;
				const double dy = worldY - y;
				const double distance = std::sqrt(dx * dx + dy * dy);
				if (program.squareRadius && (std::fabs(dx) > radius || std::fabs(dy) > radius))
				{
					continue;
				}
				if (program.radius && distance > radius)
				{
					continue;
				}

				std::fill(memory.begin(), memory.end(), 0.0);
				memory[0] = worldX;
				memory[1] = worldY;
				memory[2] = terrain.heightAt(ix, iy);
				memory[3] = x;
				memory[4] = y;
				memory[5] = radius;
				memory[6] = height;
				memory[7] = maxHeight;
				memory[8] = minHeight;
				memory[9] = pi;
				memory[10] = 0.0;

				int ip = 0;
				int comparison = 0;
				int steps = 0;
				bool apply = true;
				while (ip >= 0 && ip < static_cast<int>(program.code.size()) && steps++ < 8192)
				{
					const MdfInstruction& instruction = program.code[static_cast<std::size_t>(ip++)];
					const double source = instruction.src >= 0 ? memory[static_cast<std::size_t>(instruction.src)] : instruction.constant;
					switch (instruction.op)
					{
					case OpNop:
						break;
					case OpHlt:
						ip = static_cast<int>(program.code.size());
						break;
					case OpAbort:
						apply = false;
						ip = static_cast<int>(program.code.size());
						break;
					case OpAbs:
						memory[static_cast<std::size_t>(instruction.dst)] = std::fabs(memory[static_cast<std::size_t>(instruction.dst)]);
						break;
					case OpSqr:
						memory[static_cast<std::size_t>(instruction.dst)] *= memory[static_cast<std::size_t>(instruction.dst)];
						break;
					case OpSqrt:
						memory[static_cast<std::size_t>(instruction.dst)] = std::sqrt(std::max(0.0, memory[static_cast<std::size_t>(instruction.dst)]));
						break;
					case OpRand:
						memory[static_cast<std::size_t>(instruction.dst)] = distribution(random);
						break;
					case OpInv:
						memory[static_cast<std::size_t>(instruction.dst)] = std::fabs(memory[static_cast<std::size_t>(instruction.dst)]) > 1e-12 ? 1.0 / memory[static_cast<std::size_t>(instruction.dst)] : 0.0;
						break;
					case OpOpp:
						memory[static_cast<std::size_t>(instruction.dst)] = -memory[static_cast<std::size_t>(instruction.dst)];
						break;
					case OpSin:
						memory[static_cast<std::size_t>(instruction.dst)] = std::sin(memory[static_cast<std::size_t>(instruction.dst)]);
						break;
					case OpCos:
						memory[static_cast<std::size_t>(instruction.dst)] = std::cos(memory[static_cast<std::size_t>(instruction.dst)]);
						break;
					case OpAcos:
						memory[static_cast<std::size_t>(instruction.dst)] = std::acos(std::clamp(memory[static_cast<std::size_t>(instruction.dst)], -1.0, 1.0));
						break;
					case OpMov:
						memory[static_cast<std::size_t>(instruction.dst)] = source;
						break;
					case OpAdd:
						memory[static_cast<std::size_t>(instruction.dst)] += source;
						break;
					case OpSub:
						memory[static_cast<std::size_t>(instruction.dst)] -= source;
						break;
					case OpMul:
						memory[static_cast<std::size_t>(instruction.dst)] *= source;
						break;
					case OpDiv:
						memory[static_cast<std::size_t>(instruction.dst)] = std::fabs(source) > 1e-12 ? memory[static_cast<std::size_t>(instruction.dst)] / source : 0.0;
						break;
					case OpSusq:
					{
						const double difference = memory[static_cast<std::size_t>(instruction.dst)] - source;
						memory[static_cast<std::size_t>(instruction.dst)] = difference * difference;
						break;
					}
					case OpMax:
						memory[static_cast<std::size_t>(instruction.dst)] = std::max(memory[static_cast<std::size_t>(instruction.dst)], source);
						break;
					case OpMin:
						memory[static_cast<std::size_t>(instruction.dst)] = std::min(memory[static_cast<std::size_t>(instruction.dst)], source);
						break;
					case OpCmp:
					{
						const double left = memory[static_cast<std::size_t>(instruction.dst)];
						comparison = left > source ? 1 : (left < source ? -1 : 0);
						break;
					}
					case OpJmp:
						ip = instruction.jump;
						break;
					case OpJe:
						if (comparison == 0) ip = instruction.jump;
						break;
					case OpJl:
						if (comparison < 0) ip = instruction.jump;
						break;
					case OpJg:
						if (comparison > 0) ip = instruction.jump;
						break;
					case OpJle:
						if (comparison <= 0) ip = instruction.jump;
						break;
					case OpJge:
						if (comparison >= 0) ip = instruction.jump;
						break;
					case OpExDist:
					case OpExDist2:
					{
						const double x0 = memory[static_cast<std::size_t>(instruction.args[0])];
						const double y0 = memory[static_cast<std::size_t>(instruction.args[1])];
						const double x1 = memory[static_cast<std::size_t>(instruction.args[2])];
						const double y1 = memory[static_cast<std::size_t>(instruction.args[3])];
						const double squared = (x0 - x1) * (x0 - x1) + (y0 - y1) * (y0 - y1);
						memory[static_cast<std::size_t>(instruction.dst)] = instruction.op == OpExDist ? std::sqrt(squared) : squared;
						break;
					}
					}
				}
				if (!apply)
				{
					continue;
				}
				double value = memory[2];
				applyMode(mode, value, memory[10]);
				if (program.positiveHeight && value < 0.4)
				{
					value = 0.0;
				}
				terrain.setHeight(ix, iy, value);
			}
		}
		return true;
	}
}
