// Mite syntax extension: class / struct declarations are expanded into plain
// Luau tables and metatables before the Luau parser sees the source.
#include "Luau/MiteSyntax.h"

#include <cctype>
#include <regex>
#include <string>
#include <vector>

namespace Mite
{

namespace
{

struct ScanState
{
    bool inBlockComment = false;
    bool inLongString = false;
    int equals = 0;
};

void blank(std::string& text, size_t from, size_t to)
{
    for (size_t i = from; i < to && i < text.size(); ++i)
    {
        if (text[i] != '\n' && text[i] != '\r')
            text[i] = ' ';
    }
}

// Replace strings and comments with spaces so that keyword scanning is not
// confused by text inside them. Line lengths and therefore line numbers stay
// identical.
std::string maskLine(const std::string& line, ScanState& state)
{
    std::string out = line;
    size_t i = 0;

    while (i < out.size())
    {
        if (state.inBlockComment || state.inLongString)
        {
            std::string close = "]" + std::string(state.equals, '=') + "]";
            size_t end = out.find(close, i);
            if (end == std::string::npos)
            {
                blank(out, i, out.size());
                break;
            }
            blank(out, i, end + close.size());
            i = end + close.size();
            state.inBlockComment = false;
            state.inLongString = false;
            continue;
        }

        if (out[i] == '-' && i + 1 < out.size() && out[i + 1] == '-')
        {
            size_t p = i + 2;
            int equals = 0;
            while (p < out.size() && out[p] == '=')
            {
                ++equals;
                ++p;
            }
            if (p < out.size() && out[p] == '[')
            {
                state.inBlockComment = true;
                state.equals = equals;
                blank(out, i, p + 1);
                i = p + 1;
                continue;
            }
            blank(out, i, out.size());
            break;
        }

        if (out[i] == '[')
        {
            size_t p = i + 1;
            int equals = 0;
            while (p < out.size() && out[p] == '=')
            {
                ++equals;
                ++p;
            }
            if (p < out.size() && out[p] == '[')
            {
                state.inLongString = true;
                state.equals = equals;
                blank(out, i, p + 1);
                i = p + 1;
                continue;
            }
        }

        if (out[i] == '\'' || out[i] == '"' || out[i] == '`')
        {
            char quote = out[i];
            blank(out, i, i + 1);
            ++i;
            while (i < out.size())
            {
                if (out[i] == '\\' && i + 1 < out.size())
                {
                    blank(out, i, i + 2);
                    i += 2;
                    continue;
                }
                char c = out[i];
                blank(out, i, i + 1);
                ++i;
                if (c == quote)
                    break;
            }
            continue;
        }

        ++i;
    }

    return out;
}

std::vector<std::string> tokens(const std::string& line)
{
    std::vector<std::string> result;
    size_t i = 0;
    while (i < line.size())
    {
        unsigned char c = static_cast<unsigned char>(line[i]);
        if (std::isalpha(c) || line[i] == '_')
        {
            size_t start = i++;
            while (i < line.size())
            {
                unsigned char d = static_cast<unsigned char>(line[i]);
                if (!std::isalnum(d) && line[i] != '_')
                    break;
                ++i;
            }
            result.push_back(line.substr(start, i - start));
        }
        else if (std::isdigit(c))
        {
            size_t start = i++;
            while (i < line.size() && std::isalnum(static_cast<unsigned char>(line[i])))
                ++i;
            result.push_back(line.substr(start, i - start));
        }
        else
        {
            result.push_back(std::string(1, line[i]));
            ++i;
        }
    }
    return result;
}

int blockDelta(const std::string& masked)
{
    std::vector<std::string> t = tokens(masked);
    int delta = 0;
    bool sawForOrWhile = false;

    for (const std::string& word : t)
    {
        if (word == "function" || word == "if" || word == "for" || word == "while")
        {
            ++delta;
            if (word == "for" || word == "while")
                sawForOrWhile = true;
        }
        else if (word == "do")
        {
            if (!sawForOrWhile)
                ++delta;
        }
        else if (word == "end")
        {
            --delta;
        }
    }
    return delta;
}

bool isReserved(const std::string& word)
{
    static const char* reserved[] = {
        "and", "break", "continue", "do", "else", "elseif", "end", "false",
        "for", "function", "if", "in", "local", "nil", "not", "or", "repeat",
        "return", "then", "true", "until", "while", "type", "export", "class",
        "struct", "public", "private", "protected"
    };
    for (const char* item : reserved)
    {
        if (word == item)
            return true;
    }
    return false;
}

std::vector<std::string> splitLines(const std::string& source)
{
    std::vector<std::string> lines;
    size_t start = 0;
    while (true)
    {
        size_t end = source.find('\n', start);
        if (end == std::string::npos)
        {
            std::string line = source.substr(start);
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            lines.push_back(line);
            break;
        }
        std::string line = source.substr(start, end - start);
        if (!line.empty() && line.back() == '\r')
            line.pop_back(); // Normalize CRLF so trailing patterns still match.
        lines.push_back(line);
        start = end + 1;
    }
    return lines;
}

std::string joinLines(const std::vector<std::string>& lines)
{
    std::string out;
    for (size_t i = 0; i < lines.size(); ++i)
    {
        if (i)
            out += '\n';
        out += lines[i];
    }
    return out;
}

std::string trim(const std::string& text)
{
    size_t a = 0;
    while (a < text.size() && std::isspace(static_cast<unsigned char>(text[a])))
        ++a;
    size_t b = text.size();
    while (b > a && std::isspace(static_cast<unsigned char>(text[b - 1])))
        --b;
    return text.substr(a, b - a);
}

std::string indentation(const std::string& line)
{
    size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t'))
        ++i;
    return line.substr(0, i);
}

// `super:method(args)` is sugar for calling a parent method on the current
// instance. Rewrite it to `super.method(self, args)` before the field patterns
// run: otherwise a bare `super:name(...)` line looks like a typed field and is
// silently replaced with a default of nil.
std::string rewriteSuperCalls(const std::string& line, const std::string& masked)
{
    std::string out;
    out.reserve(line.size() + 8);

    size_t i = 0;
    while (i < line.size())
    {
        bool boundary = i == 0 || !(std::isalnum(static_cast<unsigned char>(line[i - 1])) ||
                                    line[i - 1] == '_' || line[i - 1] == '.');
        if (masked[i] == line[i] && boundary && line.compare(i, 5, "super") == 0)
        {
            size_t p = i + 5;
            while (p < masked.size() && std::isspace(static_cast<unsigned char>(masked[p])))
                ++p;

            if (p < masked.size() && masked[p] == ':')
            {
                ++p;
                while (p < masked.size() && std::isspace(static_cast<unsigned char>(masked[p])))
                    ++p;

                size_t nameStart = p;
                while (p < masked.size() &&
                       (std::isalnum(static_cast<unsigned char>(masked[p])) || masked[p] == '_'))
                    ++p;

                if (p > nameStart)
                {
                    std::string method = masked.substr(nameStart, p - nameStart);
                    while (p < masked.size() && std::isspace(static_cast<unsigned char>(masked[p])))
                        ++p;

                    if (p < masked.size() && masked[p] == '(')
                    {
                        size_t open = p;
                        size_t close = std::string::npos;
                        int depth = 0;
                        for (size_t q = open; q < masked.size(); ++q)
                        {
                            if (masked[q] == '(')
                                ++depth;
                            else if (masked[q] == ')' && --depth == 0)
                            {
                                close = q;
                                break;
                            }
                        }

                        if (close != std::string::npos)
                        {
                            std::string args = trim(line.substr(open + 1, close - open - 1));
                            out += "super." + method + "(self";
                            if (!args.empty())
                                out += ", " + args;
                            out += ")";
                            i = close + 1;
                            continue;
                        }
                    }
                }
            }
        }

        out += line[i];
        ++i;
    }

    return out;
}

} // namespace

std::string applySyntax(const std::string& source)
{
    std::vector<std::string> lines = splitLines(source);
    std::vector<std::string> masked(lines.size());
    ScanState state;
    for (size_t i = 0; i < lines.size(); ++i)
        masked[i] = maskLine(lines[i], state);

    std::vector<std::string> out = lines;

    static const std::regex headerPattern(
        R"(^\s*(class|struct)\s+([A-Za-z_][A-Za-z0-9_.]*)\s*(?:<\s*([A-Za-z_][A-Za-z0-9_.]*)\s*)?$)"
    );
    static const std::regex accessPattern(R"(^\s*(public|private|protected)\s*:.*$)");
    static const std::regex defaultFieldPattern(
        R"(^\s*([A-Za-z_][A-Za-z0-9_]*)\s*(?::\s*[^=]+)?=\s*(.+?)\s*$)"
    );
    static const std::regex typedFieldPattern(
        R"(^\s*([A-Za-z_][A-Za-z0-9_]*)\s*:\s*[^=]+$)"
    );
    static const std::regex methodPattern(
        R"(^\s*function\s+([A-Za-z_][A-Za-z0-9_.]*)([:.])([A-Za-z_][A-Za-z0-9_]*)\s*\((.*?)\)\s*(.*)$)"
    );

    for (size_t i = 0; i < lines.size(); ++i)
    {
        std::smatch header;
        if (!std::regex_search(masked[i], header, headerPattern))
            continue;

        std::string keyword = header[1].str();
        std::string name = header[2].str();
        std::string base = header[3].matched ? header[3].str() : std::string();
        std::string indent = indentation(lines[i]);

        // Find the matching `end`, ignoring ends inside nested Luau blocks.
        size_t endLine = std::string::npos;
        int depth = 0;
        for (size_t j = i + 1; j < lines.size(); ++j)
        {
            depth += blockDelta(masked[j]);
            if (depth < 0)
            {
                endLine = j;
                break;
            }
        }
        if (endLine == std::string::npos)
            continue; // Leave invalid source for Luau to report normally.

        std::string kind = keyword == "struct" ? "struct" : "class";
        std::string headerCode =
            indent + "local " + name + " = { __name = \"" + name + "\", __kind = \"" + kind + "\", fields = {} }; " +
            name + ".__index = " + name;
        if (!base.empty())
        {
            headerCode += "; for k, v in pairs(" + base + ".fields or {}) do " + name + ".fields[k] = v end";
            headerCode += "; " + name + " = setmetatable(" + name + ", { __index = " + base +
                ", __call = function(_, ...) return " + name + ".new(...) end }) :: any";
        }
        else
        {
            headerCode += "; " + name + " = setmetatable(" + name +
                ", { __call = function(_, ...) return " + name + ".new(...) end }) :: any";
        }
        out[i] = headerCode;

        for (size_t j = i + 1; j < endLine; ++j)
        {
            std::string bodyIndent = indentation(lines[j]);
            std::string bodyLine = rewriteSuperCalls(lines[j], masked[j]);
            out[j] = bodyLine;

            if (std::regex_match(masked[j], accessPattern))
            {
                // Access labels are documentation only; emit them as a Luau comment.
                out[j] = bodyIndent + "-- " + trim(lines[j]);
                continue;
            }

            std::smatch method;
            if (std::regex_match(bodyLine, method, methodPattern))
            {
                std::string owner = method[1].str();
                std::string sep = method[2].str();
                std::string fname = method[3].str();
                std::string params = method[4].str();
                std::string trailing = method[5].str();
                std::string injected = base.empty() ? std::string() : " local super = " + base + ";";
                if (sep == ":")
                {
                    // Colon methods become dot functions with an explicit
                    // `self: any` so strict-mode analysis stays clean after
                    // the class table has been cast to `any` for callability.
                    std::string selfParam = params.empty() ? "self: any" : "self: any, " + params;
                    out[j] = bodyIndent + "function " + owner + "." + fname + "(" + selfParam + ")" + trailing + injected;
                }
                else
                {
                    out[j] = bodyIndent + "function " + owner + sep + fname + "(" + params + ")" + trailing + injected;
                }
                continue;
            }

            std::smatch field;
            if (std::regex_match(bodyLine, field, defaultFieldPattern))
            {
                std::string fname = field[1].str();
                std::string value = trim(field[2].str());
                if (!isReserved(fname))
                {
                    out[j] = bodyIndent + name + ".fields." + fname + " = " + value;
                    continue;
                }
            }

            if (std::regex_match(bodyLine, field, typedFieldPattern))
            {
                std::string fname = field[1].str();
                if (!isReserved(fname))
                {
                    out[j] = bodyIndent + name + ".fields." + fname + " = nil";
                    continue;
                }
            }
        }

        out[endLine] = indent +
            "function " + name + ".new(...) local self: any = setmetatable({}, " + name +
            "); for k, v in pairs(" + name + ".fields) do self[k] = v end; local init = " + name +
            ".init :: ((any, ...any) -> ())?; if init then init(self, ...) end; return self end";

        i = endLine;
    }

    return joinLines(out);
}

} // namespace Mite
