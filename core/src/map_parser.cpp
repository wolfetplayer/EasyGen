#include "easygen/core/map_parser.hpp"

#include <cstdlib>
#include <fstream>
#include <optional>
#include <sstream>
#include <utility>

namespace easygen
{
	namespace
	{
		enum class TokenKind
		{
			End,
			Newline,
			LBrace,
			RBrace,
			LParen,
			RParen,
			String,
			Word
		};

		struct Token
		{
			TokenKind   kind = TokenKind::End;
			std::string text;
			std::size_t line = 0;
			std::size_t column = 0;
		};

		class Lexer
		{
		public:
			Lexer(std::string_view text, std::string_view source)
				: m_text(text), m_source(source)
			{
				if (m_text.size() >= 3 &&
				    static_cast<unsigned char>(m_text[0]) == 0xEF &&
				    static_cast<unsigned char>(m_text[1]) == 0xBB &&
				    static_cast<unsigned char>(m_text[2]) == 0xBF)
				{
					m_pos = 3;
				}
			}

			Token next()
			{
				while (!eof())
				{
					const std::size_t line = m_line;
					const std::size_t column = m_column;
					const char        c = peek();

					if (c == ' ' || c == '\t')
					{
						get();
						continue;
					}

					if (c == '\r')
					{
						get();
						if (peek() == '\n')
						{
							get();
						}
						return Token{ TokenKind::Newline, {}, line, column };
					}

					if (c == '\n')
					{
						get();
						return Token{ TokenKind::Newline, {}, line, column };
					}

					if (c == '/' && peek(1) == '/')
					{
						get();
						get();
						while (!eof() && peek() != '\n' && peek() != '\r')
						{
							get();
						}
						continue;
					}

					if (c == '/' && peek(1) == '*')
					{
						get();
						get();
						while (!eof() && !(peek() == '*' && peek(1) == '/'))
						{
							get();
						}
						if (eof())
						{
							error(line, column, "unterminated block comment");
						}
						get();
						get();
						continue;
					}

					if (c == '"')
					{
						return stringToken();
					}

					if (c == '{')
					{
						get();
						return Token{ TokenKind::LBrace, "{", line, column };
					}

					if (c == '}')
					{
						get();
						return Token{ TokenKind::RBrace, "}", line, column };
					}

					if (c == '(')
					{
						get();
						return Token{ TokenKind::LParen, "(", line, column };
					}

					if (c == ')')
					{
						get();
						return Token{ TokenKind::RParen, ")", line, column };
					}

					return wordToken();
				}

				return Token{ TokenKind::End, {}, m_line, m_column };
			}

		private:
			bool eof() const
			{
				return m_pos >= m_text.size();
			}

			char peek(std::size_t offset = 0) const
			{
				return m_pos + offset < m_text.size() ? m_text[m_pos + offset] : '\0';
			}

			char get()
			{
				const char c = m_text[m_pos++];
				if (c == '\n')
				{
					++m_line;
					m_column = 1;
				}
				else
				{
					++m_column;
				}
				return c;
			}

			[[noreturn]] void error(std::size_t line, std::size_t column, const std::string& message) const
			{
				throw MapParseError(std::string(m_source), line, column, message);
			}

			Token stringToken()
			{
				const std::size_t line = m_line;
				const std::size_t column = m_column;
				get();

				std::string value;
				while (!eof())
				{
					const char c = get();
					if (c == '"')
					{
						return Token{ TokenKind::String, std::move(value), line, column };
					}

					if (c == '\\' && !eof())
					{
						const char escaped = get();
						if (escaped == '"' || escaped == '\\')
						{
							value.push_back(escaped);
						}
						else
						{
							value.push_back('\\');
							value.push_back(escaped);
						}
						continue;
					}

					value.push_back(c);
				}

				error(line, column, "unterminated string");
			}

			Token wordToken()
			{
				const std::size_t line = m_line;
				const std::size_t column = m_column;
				std::string       value;

				while (!eof())
				{
					const char c = peek();
					if (c == ' ' || c == '\t' || c == '\r' || c == '\n' ||
					    c == '{' || c == '}' || c == '(' || c == ')' || c == '"')
					{
						break;
					}
					if (c == '/' && (peek(1) == '/' || peek(1) == '*'))
					{
						break;
					}
					value.push_back(get());
				}

				if (value.empty())
				{
					value.push_back(get());
				}

				return Token{ TokenKind::Word, std::move(value), line, column };
			}

			std::string_view m_text;
			std::string_view m_source;
			std::size_t      m_pos = 0;
			std::size_t      m_line = 1;
			std::size_t      m_column = 1;
		};

		bool isBrushDef(std::string_view name)
		{
			return name == "brushDef" || name == "brushDef2" || name == "brushDef3";
		}

		bool isPatchDef(std::string_view name)
		{
			return name == "patchDef2" || name == "patchDef3";
		}

		class Parser
		{
		public:
			Parser(std::string_view text, std::string_view source)
				: m_lexer(text, source), m_source(source), m_current(m_lexer.next())
			{
			}

			Map parse()
			{
				skipNewlines();
				while (m_current.kind != TokenKind::End)
				{
					if (m_current.kind != TokenKind::LBrace)
					{
						error(m_current, "expected entity");
					}
					parseEntity();
					skipNewlines();
				}
				return std::move(m_map);
			}

		private:
			void skipNewlines()
			{
				while (m_current.kind == TokenKind::Newline)
				{
					advance();
				}
			}

			const Token& peek()
			{
				if (!m_lookahead)
				{
					m_lookahead = m_lexer.next();
				}
				return *m_lookahead;
			}

			void advance()
			{
				if (m_lookahead)
				{
					m_current = std::move(*m_lookahead);
					m_lookahead.reset();
					return;
				}
				m_current = m_lexer.next();
			}

			[[noreturn]] void error(const Token& token, const std::string& message) const
			{
				throw MapParseError(std::string(m_source), token.line, token.column, message);
			}

			void warning(const Token& token, const std::string& message)
			{
				std::ostringstream out;
				if (!m_source.empty())
				{
					out << m_source << ':';
				}
				out << token.line << ':' << token.column << ": " << message;
				m_map.warnings.push_back(out.str());
			}

			void expect(TokenKind kind, const std::string& message)
			{
				if (m_current.kind != kind)
				{
					error(m_current, message);
				}
				advance();
			}

			void skipToLineEnd()
			{
				while (m_current.kind != TokenKind::Newline &&
				       m_current.kind != TokenKind::End &&
				       m_current.kind != TokenKind::RBrace)
				{
					advance();
				}
				if (m_current.kind == TokenKind::Newline)
				{
					advance();
				}
			}

			void consumeBalancedBlock()
			{
				const Token start = m_current;
				if (m_current.kind != TokenKind::LBrace)
				{
					error(m_current, "expected '{'");
				}

				int depth = 0;
				while (m_current.kind != TokenKind::End)
				{
					if (m_current.kind == TokenKind::LBrace)
					{
						++depth;
					}
					else if (m_current.kind == TokenKind::RBrace)
					{
						--depth;
						if (depth == 0)
						{
							advance();
							return;
						}
					}
					advance();
				}
				error(start, "unterminated block");
			}

			void consumeBalancedParens()
			{
				const Token start = m_current;
				if (m_current.kind != TokenKind::LParen)
				{
					error(m_current, "expected '('");
				}

				int depth = 0;
				while (m_current.kind != TokenKind::End)
				{
					if (m_current.kind == TokenKind::LParen)
					{
						++depth;
					}
					else if (m_current.kind == TokenKind::RParen)
					{
						--depth;
						if (depth == 0)
						{
							advance();
							return;
						}
					}
					advance();
				}
				error(start, "unterminated parenthesized group");
			}

			double parseNumber()
			{
				const Token token = m_current;
				if (token.kind != TokenKind::Word && token.kind != TokenKind::String)
				{
					error(token, "expected number");
				}

				char*       end = nullptr;
				const double value = std::strtod(token.text.c_str(), &end);
				if (end != token.text.c_str() + token.text.size() || token.text.empty())
				{
					error(token, "invalid number '" + token.text + "'");
				}
				advance();
				return value;
			}

			Vec3 parsePoint()
			{
				expect(TokenKind::LParen, "expected '('");
				Vec3 point;
				point.x = parseNumber();
				point.y = parseNumber();
				point.z = parseNumber();
				expect(TokenKind::RParen, "expected ')'");
				return point;
			}

			void parsePlane(Brush& brush)
			{
				const std::size_t line = m_current.line;
				BrushPlane        plane;
				plane.points[0] = parsePoint();
				plane.points[1] = parsePoint();
				plane.points[2] = parsePoint();

				if (m_current.kind == TokenKind::LParen)
				{
					consumeBalancedParens();
				}

				if (m_current.kind == TokenKind::String || m_current.kind == TokenKind::Word)
				{
					plane.texture = m_current.text;
					advance();
				}
				else
				{
					warning(Token{ TokenKind::Word, {}, line, 1 }, "brush plane has no texture");
				}

				while (m_current.kind != TokenKind::Newline &&
				       m_current.kind != TokenKind::End &&
				       m_current.kind != TokenKind::RBrace &&
				       m_current.kind != TokenKind::LParen)
				{
					advance();
				}
				if (m_current.kind == TokenKind::Newline)
				{
					advance();
				}

				brush.planes.push_back(std::move(plane));
			}

			void parseClassicBrush(Entity& entity)
			{
				const std::size_t line = m_current.line;
				advance();
				skipNewlines();

				if (m_current.kind == TokenKind::Word && isBrushDef(m_current.text))
				{
					parseBrushDef(entity);
					skipNewlines();
					expect(TokenKind::RBrace, "expected '}' after brushDef block");
					return;
				}

				if (m_current.kind == TokenKind::Word && isPatchDef(m_current.text))
				{
					parsePatch(entity);
					skipNewlines();
					expect(TokenKind::RBrace, "expected '}' after patch block");
					return;
				}

				if (m_current.kind != TokenKind::LParen)
				{
					if (m_current.kind == TokenKind::RBrace)
					{
						warning(m_current, "empty brush block");
						advance();
						return;
					}

					const Token name = m_current;
					warning(name, "unsupported block '" + name.text + "' skipped");
					int depth = 1;
					while (m_current.kind != TokenKind::End)
					{
						if (m_current.kind == TokenKind::LBrace)
						{
							++depth;
						}
						else if (m_current.kind == TokenKind::RBrace)
						{
							--depth;
							if (depth == 0)
							{
								advance();
								return;
							}
						}
						advance();
					}
					error(name, "unterminated block");
				}

				Brush brush;
				brush.syntax = BrushSyntax::Classic;
				brush.line = line;

				skipNewlines();
				while (m_current.kind != TokenKind::RBrace && m_current.kind != TokenKind::End)
				{
					if (m_current.kind == TokenKind::LParen)
					{
						parsePlane(brush);
					}
					else
					{
						warning(m_current, "unexpected token in classic brush");
						skipToLineEnd();
					}
					skipNewlines();
				}

				if (m_current.kind == TokenKind::End)
				{
					error(m_current, "unterminated brush");
				}
				advance();
				entity.brushes.push_back(std::move(brush));
			}

			void parseBrushDef(Entity& entity)
			{
				const std::size_t line = m_current.line;
				Brush             brush;
				brush.line = line;
				if (m_current.text == "brushDef")
				{
					brush.syntax = BrushSyntax::BrushDef;
				}
				else if (m_current.text == "brushDef2")
				{
					brush.syntax = BrushSyntax::BrushDef2;
				}
				else
				{
					brush.syntax = BrushSyntax::BrushDef3;
				}
				advance();
				skipNewlines();
				expect(TokenKind::LBrace, "expected '{' after " + brushSyntaxName(brush.syntax));

				skipNewlines();
				while (m_current.kind != TokenKind::RBrace && m_current.kind != TokenKind::End)
				{
					if (m_current.kind == TokenKind::LParen)
					{
						parsePlane(brush);
					}
					else
					{
						warning(m_current, "unexpected token in " + brushSyntaxName(brush.syntax));
						skipToLineEnd();
					}
					skipNewlines();
				}

				if (m_current.kind == TokenKind::End)
				{
					error(m_current, "unterminated " + brushSyntaxName(brush.syntax));
				}
				advance();
				entity.brushes.push_back(std::move(brush));
			}

			static std::string brushSyntaxName(BrushSyntax syntax)
			{
				switch (syntax)
				{
				case BrushSyntax::Classic: return "brush";
				case BrushSyntax::BrushDef: return "brushDef";
				case BrushSyntax::BrushDef2: return "brushDef2";
				case BrushSyntax::BrushDef3: return "brushDef3";
				}
				return "brush";
			}

			void parsePatch(Entity& entity)
			{
				const std::size_t line = m_current.line;
				Patch             patch;
				patch.line = line;
				patch.syntax = m_current.text == "patchDef2" ? PatchSyntax::PatchDef2 : PatchSyntax::PatchDef3;
				advance();
				skipNewlines();
				expect(TokenKind::LBrace, "expected '{' after patch");

				skipNewlines();
				if (m_current.kind != TokenKind::String && m_current.kind != TokenKind::Word)
				{
					error(m_current, "expected patch shader");
				}
				patch.shader = m_current.text;
				advance();
				skipNewlines();
				expect(TokenKind::LParen, "expected patch size");

				std::vector<double> header;
				while (m_current.kind != TokenKind::RParen && m_current.kind != TokenKind::End)
				{
					if (m_current.kind == TokenKind::Newline)
					{
						advance();
					}
					else if (m_current.kind == TokenKind::Word || m_current.kind == TokenKind::String)
					{
						header.push_back(parseNumber());
					}
					else if (m_current.kind == TokenKind::LParen)
					{
						consumeBalancedParens();
					}
					else
					{
						error(m_current, "invalid patch size");
					}
				}
				expect(TokenKind::RParen, "expected ')' after patch size");

				if (header.size() >= 2)
				{
					patch.width = static_cast<int>(header[0]);
					patch.height = static_cast<int>(header[1]);
				}
				else
				{
					warning(Token{ TokenKind::Word, {}, line, 1 }, "patch has no width/height");
				}

				skipNewlines();
				expect(TokenKind::LParen, "expected patch control points");
				skipNewlines();

				while (m_current.kind != TokenKind::RParen && m_current.kind != TokenKind::End)
				{
					if (m_current.kind != TokenKind::LParen)
					{
						warning(m_current, "unexpected token in patch");
						advance();
						continue;
					}
					advance();
					skipNewlines();

					while (m_current.kind != TokenKind::RParen && m_current.kind != TokenKind::End)
					{
						if (m_current.kind != TokenKind::LParen)
						{
							warning(m_current, "unexpected token in patch row");
							advance();
							continue;
						}
						advance();

						PatchControlPoint point;
						point.position.x = parseNumber();
						point.position.y = parseNumber();
						point.position.z = parseNumber();
						point.u = parseNumber();
						point.v = parseNumber();
						expect(TokenKind::RParen, "expected ')' after patch point");
						patch.controlPoints.push_back(point);
						skipNewlines();
					}

					expect(TokenKind::RParen, "expected ')' after patch row");
					skipNewlines();
				}

				expect(TokenKind::RParen, "expected ')' after patch control points");
				skipNewlines();

				if (m_current.kind != TokenKind::RBrace)
				{
					warning(m_current, "unexpected tokens after patch");
					while (m_current.kind != TokenKind::RBrace && m_current.kind != TokenKind::End)
					{
						advance();
					}
				}
				expect(TokenKind::RBrace, "expected '}' after patch");

				if (patch.width > 0 && patch.height > 0 &&
				    patch.controlPoints.size() != static_cast<std::size_t>(patch.width) * static_cast<std::size_t>(patch.height))
				{
					warning(Token{ TokenKind::Word, {}, line, 1 }, "patch control point count does not match width * height");
				}

				entity.patches.push_back(std::move(patch));
			}

			void parseProperty(Entity& entity)
			{
				const Token key = m_current;
				advance();
				if (m_current.kind != TokenKind::String && m_current.kind != TokenKind::Word)
				{
					warning(key, "entity key '" + key.text + "' has no value");
					skipToLineEnd();
					return;
				}
				entity.properties.push_back(EntityProperty{ key.text, m_current.text });
				advance();
			}

			void parseUnknown(Entity& entity)
			{
				(void)entity;
				const Token name = m_current;
				advance();
				if (m_current.kind == TokenKind::LBrace)
				{
					warning(name, "unsupported block '" + name.text + "' skipped");
					consumeBalancedBlock();
					return;
				}
				warning(name, "unexpected token '" + name.text + "'");
				skipToLineEnd();
			}

			void parseEntity()
			{
				const std::size_t line = m_current.line;
				expect(TokenKind::LBrace, "expected '{'");

				Entity entity;
				entity.line = line;

				while (true)
				{
					skipNewlines();
					if (m_current.kind == TokenKind::RBrace)
					{
						advance();
						break;
					}
					if (m_current.kind == TokenKind::End)
					{
						error(m_current, "unterminated entity");
					}

					if (m_current.kind == TokenKind::String)
					{
						parseProperty(entity);
						continue;
					}

					if (m_current.kind == TokenKind::Word)
					{
						if (isBrushDef(m_current.text))
						{
							parseBrushDef(entity);
						}
						else if (isPatchDef(m_current.text))
						{
							parsePatch(entity);
						}
						else
						{
							parseUnknown(entity);
						}
						continue;
					}

					if (m_current.kind == TokenKind::LBrace)
					{
						parseClassicBrush(entity);
						continue;
					}

					warning(m_current, "unexpected token in entity");
					skipToLineEnd();
				}

				m_map.entities.push_back(std::move(entity));
			}

			Lexer                m_lexer;
			std::string_view     m_source;
			Token                m_current;
			std::optional<Token> m_lookahead;
			Map                  m_map;
		};
	}

	MapParseError::MapParseError(std::string source, std::size_t line, std::size_t column, const std::string& message)
		: std::runtime_error([&]() {
			std::ostringstream out;
			if (!source.empty())
			{
				out << source << ':';
			}
			out << line << ':' << column << ": " << message;
			return out.str();
		}()),
		  m_source(std::move(source)),
		  m_line(line),
		  m_column(column)
	{
	}

	Map parseMap(std::string_view text, std::string_view source)
	{
		return Parser(text, source).parse();
	}

	Map parseMapFile(const std::filesystem::path& path)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
		{
			throw std::runtime_error("cannot open map file: " + path.string());
		}

		std::ostringstream buffer;
		buffer << file.rdbuf();
		return parseMap(buffer.str(), path.string());
	}
}
