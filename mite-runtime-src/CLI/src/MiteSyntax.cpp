// Mite syntax extension: class / struct declarations are expanded into plain
// Luau tables and metatables before the Luau parser sees the source.
#include "Luau/MiteSyntax.h"

#include <algorithm>
#include <cctype>
#include <exception>
#include <map>
#include <regex>
#include <stdexcept>
#include <string>
#include <unordered_map>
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

void replaceToken(std::string& text, const std::string& token, const std::string& value)
{
    size_t pos = 0;
    while ((pos = text.find(token, pos)) != std::string::npos)
    {
        text.replace(pos, token.size(), value);
        pos += value.size();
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

bool passCanPrecede(const std::string& token)
{
    return token == "then" || token == "do" || token == "else" || token == "repeat" ||
           token == ";" || token == ")" || token == "}";
}

bool passCanFollow(const std::string& token)
{
    return token == "end" || token == "else" || token == "elseif" || token == "until" ||
           token == ";" || token == ")" || token == "}";
}

// Blank `pass` only when it sits at a statement boundary in unmasked code.
// Strings and comments are already spaces in `masked`, and token boundaries
// keep `password`, `bypass`, and `obj.pass` untouched.
void stripPassStatements(const std::string& masked, std::string& out)
{
    struct Token
    {
        std::string text;
        size_t start;
        size_t end;
    };

    std::vector<Token> toks;
    for (size_t i = 0; i < masked.size();)
    {
        unsigned char c = static_cast<unsigned char>(masked[i]);
        if (std::isalpha(c) || masked[i] == '_')
        {
            size_t start = i++;
            while (i < masked.size())
            {
                unsigned char d = static_cast<unsigned char>(masked[i]);
                if (!std::isalnum(d) && masked[i] != '_')
                    break;
                ++i;
            }
            toks.push_back({masked.substr(start, i - start), start, i});
        }
        else if (!std::isspace(c))
        {
            toks.push_back({std::string(1, masked[i]), i, i + 1});
            ++i;
        }
        else
        {
            ++i;
        }
    }

    for (size_t k = 0; k < toks.size(); ++k)
    {
        if (toks[k].text != "pass")
            continue;
        bool beforeOk = k == 0 || passCanPrecede(toks[k - 1].text);
        bool afterOk = k + 1 == toks.size() || passCanFollow(toks[k + 1].text);
        if (beforeOk && afterOk)
            blank(out, toks[k].start, toks[k].end);
    }
}

int blockDelta(const std::string& masked)
{
    std::vector<std::string> t = tokens(masked);
    int delta = 0;
    bool sawForOrWhile = false;

    std::string previousWord;
    for (size_t index = 0; index < t.size(); ++index)
    {
        const std::string& word = t[index];
        if (word.size() == 1 && std::isspace(static_cast<unsigned char>(word[0])))
            continue;
        // An abstract method is a declaration, not a block; it has no `end`.
        if (word == "function" && previousWord == "abstract")
        {
            previousWord = word;
            continue;
        }
        previousWord = word;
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
        "struct", "public", "private", "protected", "abstract", "static",
        "virtual", "override"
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

std::string safeGeneratedName(const std::string& name)
{
    std::string safe = name;
    for (char& c : safe)
    {
        if (c == '.')
            c = '_';
    }
    return safe;
}

std::string selfTypeAlias(const std::string& name)
{
    return "__MiteSelf_" + safeGeneratedName(name);
}

std::string classTypeAlias(const std::string& name)
{
    return "__MiteClass_" + safeGeneratedName(name);
}

std::string staticsTableAlias(const std::string& name)
{
    return "__MiteStatics_" + safeGeneratedName(name);
}

std::string buildClassAlias(const std::string& name)
{
    return "__MiteBuild_" + safeGeneratedName(name);
}

std::string stripTrailingComment(const std::string& text)
{
    size_t p = text.find("--");
    return trim(p == std::string::npos ? text : text.substr(0, p));
}

std::string declaredFieldType(const std::string& line)
{
    static const std::regex typedDefault(R"(^\s*[A-Za-z_][A-Za-z0-9_]*\s*:\s*([^=]+?)\s*=\s*.*$)");
    static const std::regex typedOnly(R"(^\s*[A-Za-z_][A-Za-z0-9_]*\s*:\s*([^=]+)$)");
    std::smatch m;
    if (std::regex_match(line, m, typedDefault))
        return trim(stripTrailingComment(m[1].str()));
    if (std::regex_match(line, m, typedOnly))
        return trim(stripTrailingComment(m[1].str()));
    return "any";
}

std::string declaredStaticFieldType(const std::string& line)
{
    static const std::regex prefix(R"(^\s*static\s+)");
    std::smatch m;
    if (std::regex_search(line, m, prefix))
        return declaredFieldType(line.substr(m.position(0) + m.length(0)));
    return declaredFieldType(line);
}

std::string methodReturnType(const std::string& trailing)
{
    std::string text = stripTrailingComment(trailing);
    if (text.empty())
        return "any";
    if (text[0] == ':')
        text = trim(text.substr(1));
    return text.empty() ? "any" : text;
}

// Luau raw-gets metamethods from the metatable, so __index chaining is not
// enough for a subclass to see a parent's operators. These are copied into the
// subclass table in the emitted header; the same list is given to the
// generated self type so `--!strict` accepts operator use inside methods.
const std::vector<std::string>& operatorNames()
{
    static const std::vector<std::string> names = {
        "__add", "__sub", "__mul", "__div", "__mod", "__idiv", "__pow", "__unm",
        "__concat", "__eq", "__lt", "__le", "__tostring", "__len", "__call"
    };
    return names;
}

bool isOperatorName(const std::string& name)
{
    const std::vector<std::string>& names = operatorNames();
    return std::find(names.begin(), names.end(), name) != names.end();
}

std::string operatorNamesLiteral()
{
    std::string out;
    const std::vector<std::string>& names = operatorNames();
    for (size_t i = 0; i < names.size(); ++i)
    {
        if (i)
            out += ", ";
        out += "\"" + names[i] + "\"";
    }
    return out;
}

std::string operatorMetatableType()
{
    std::string out = "{";
    const std::vector<std::string>& names = operatorNames();
    for (size_t i = 0; i < names.size(); ++i)
    {
        if (i)
            out += ", ";
        out += names[i] + ": (any, ...any) -> any";
    }
    return out + "}";
}

// Expand `for x of list do` / `for i, x of list do` into Luau generalized
// iteration over a Mite helper. The helper keeps the element type visible to
// `--!strict` and turns bad operands into a readable Mite error.
std::string rewriteForOf(const std::string& line, const std::string& masked, size_t lineNumber)
{
    static const std::regex pattern(
        R"(^(\s*)for\s+([A-Za-z_][A-Za-z0-9_]*)\s*(?:,\s*([A-Za-z_][A-Za-z0-9_]*)\s*)?of\b(\s+)(.*?)(?:(\s*)\bdo\b(.*))?$)"
    );

    std::smatch match;
    if (!std::regex_match(masked, match, pattern))
        return line;

    std::string first = match[2].str();
    std::string second = match[3].matched ? match[3].str() : std::string();
    if (isReserved(first) || (!second.empty() && isReserved(second)))
        return line;

    // Start at the whitespace after `of` and end before `do`. Taking the span
    // from the original line keeps string literals intact after masking.
    size_t exprStart = static_cast<size_t>(match.position(4));
    size_t exprEnd = match[6].matched ? static_cast<size_t>(match.position(6)) : line.size();
    std::string expression = trim(line.substr(exprStart, exprEnd - exprStart));
    if (expression.empty())
        return line;

    std::string variables = second.empty() ? "_, " + first : first + ", " + second;
    std::string tail = match[7].matched ? " do" + match[7].str() : "";

    return match[1].str() + "for " + variables + " in __MiteForOf(" + expression + ", " +
           std::to_string(lineNumber) + ")" + tail;
}

struct EnumMember
{
    std::string name;
    std::string value;
    size_t line;
};

// Expand a multi-line `enum Name { ... }` into a frozen Luau table plus a
// read-only type annotation. The caller blanks every line after the first so
// diagnostics keep pointing at the original Mite line numbers.
bool rewriteEnum(const std::vector<std::string>& lines, const std::vector<std::string>& masked,
                 std::vector<std::string>& out, size_t start)
{
    static const std::regex header(R"(^(\s*)enum\s+([A-Za-z_][A-Za-z0-9_]*)\s*\{(.*)$)");

    std::smatch match;
    if (!std::regex_match(masked[start], match, header))
        return false;

    std::string indent = match[1].str();
    std::string name = match[2].str();
    if (isReserved(name))
        return false;

    size_t bodyStart = static_cast<size_t>(match.position(3));
    size_t closeLine = std::string::npos;
    size_t closePos = 0;
    int depth = 1;

    for (size_t j = start; j < lines.size() && closeLine == std::string::npos; ++j)
    {
        size_t from = j == start ? bodyStart : 0;
        for (size_t p = from; p < masked[j].size(); ++p)
        {
            if (masked[j][p] == '{')
                ++depth;
            else if (masked[j][p] == '}')
            {
                --depth;
                if (depth == 0)
                {
                    closeLine = j;
                    closePos = p;
                    break;
                }
            }
        }
    }
    if (closeLine == std::string::npos)
        return false; // Leave malformed source for Luau to report normally.

    std::string mb;
    std::string ob;
    std::vector<size_t> lineOf;
    auto appendRange = [&](size_t line, size_t from, size_t to) {
        for (size_t p = from; p < to; ++p)
        {
            mb += masked[line][p];
            ob += lines[line][p];
            lineOf.push_back(line);
        }
    };

    appendRange(start, bodyStart, closeLine == start ? closePos : masked[start].size());
    for (size_t j = start + 1; j < closeLine; ++j)
    {
        mb += '\n';
        ob += '\n';
        lineOf.push_back(j);
        appendRange(j, 0, masked[j].size());
    }
    if (closeLine != start)
    {
        mb += '\n';
        ob += '\n';
        lineOf.push_back(closeLine);
        appendRange(closeLine, 0, closePos);
    }

    std::vector<EnumMember> members;
    std::map<std::string, bool> seen;
    long long nextValue = 0;
    std::string errorText;
    size_t p = 0;

    while (p < mb.size())
    {
        while (p < mb.size() && (std::isspace(static_cast<unsigned char>(mb[p])) || mb[p] == ','))
            ++p;
        if (p >= mb.size())
            break;

        if (!std::isalpha(static_cast<unsigned char>(mb[p])) && mb[p] != '_')
        {
            errorText = "Mite: expected an enum member name in '" + name + "' (line " +
                        std::to_string(lineOf[p] + 1) + ")";
            break;
        }

        size_t nameStart = p;
        while (p < mb.size() &&
               (std::isalnum(static_cast<unsigned char>(mb[p])) || mb[p] == '_'))
            ++p;
        std::string memberName = mb.substr(nameStart, p - nameStart);
        size_t memberLine = lineOf[nameStart] + 1;

        if (isReserved(memberName))
        {
            errorText = "Mite: enum member '" + memberName + "' in '" + name +
                        "' uses a reserved word (line " + std::to_string(memberLine) + ")";
            break;
        }
        if (seen.find(memberName) != seen.end())
        {
            errorText = "Mite: duplicate enum member '" + memberName + "' in '" + name +
                        "' (line " + std::to_string(memberLine) + ")";
            break;
        }
        seen[memberName] = true;

        while (p < mb.size() && std::isspace(static_cast<unsigned char>(mb[p])))
            ++p;

        std::string value;
        if (p < mb.size() && mb[p] == '=')
        {
            ++p;
            while (p < mb.size() && std::isspace(static_cast<unsigned char>(mb[p])))
                ++p;
            size_t valueStart = p;
            while (p < mb.size() && mb[p] != ',' && mb[p] != '\n' && mb[p] != '}')
                ++p;
            value = trim(ob.substr(valueStart, p - valueStart));

            try
            {
                size_t consumed = 0;
                long long parsed = std::stoll(value, &consumed);
                if (consumed != value.size())
                    throw std::invalid_argument("trailing text");
                nextValue = parsed + 1;
            }
            catch (const std::exception&)
            {
                errorText = "Mite: enum values must be integer literals in '" + name +
                            "' (line " + std::to_string(memberLine) + ")";
                break;
            }
        }
        else
        {
            value = std::to_string(nextValue++);
        }

        members.push_back({memberName, value, memberLine});
    }

    if (errorText.empty() && members.empty())
        errorText = "Mite: enum '" + name + "' needs at least one member (line " +
                    std::to_string(start + 1) + ")";

    if (!errorText.empty())
    {
        out[start] = indent + "error(\"" + errorText + "\")";
    }
    else
    {
        std::string alias = "__MiteEnum_" + safeGeneratedName(name);
        std::string fieldTypes;
        std::string fieldValues;
        for (size_t i = 0; i < members.size(); ++i)
        {
            if (i)
            {
                fieldTypes += ", ";
                fieldValues += ", ";
            }
            fieldTypes += "read " + members[i].name + ": " + alias;
            fieldValues += members[i].name + " = " + members[i].value;
        }
        out[start] = indent + "type " + alias + " = number; type " + name + " = " + alias +
                     "; local " + name + ": {" + fieldTypes + "} = table.freeze({" + fieldValues + "})";
    }

    for (size_t j = start + 1; j <= closeLine; ++j)
        out[j].clear();

    return true;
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

    // Generated self types. Subclasses start from a copy of their parent's
    // members because Luau type aliases have no inheritance.
    std::unordered_map<std::string, std::map<std::string, std::string>> selfTypes;
    std::unordered_map<std::string, bool> hasOperators;
    std::unordered_map<std::string, std::map<std::string, std::string>> classMembers;
    std::unordered_map<std::string, bool> hasStatics;
    std::unordered_map<std::string, bool> abstractFlags;
    std::unordered_map<std::string, std::map<std::string, bool>> abstractMethods;
    std::unordered_map<std::string, std::map<std::string, bool>> instanceMethods;
    std::unordered_map<std::string, bool> hasDestroy;

    static const std::regex headerPattern(
        R"(^\s*(abstract\s+)?(class|struct)\s+([A-Za-z_][A-Za-z0-9_.]*)\s*(?:<\s*([A-Za-z_][A-Za-z0-9_.]*)\s*)?$)"
    );
    static const std::regex accessPattern(R"(^\s*(public|private|protected)\s*:.*$)");
    static const std::regex defaultFieldPattern(
        R"(^\s*([A-Za-z_][A-Za-z0-9_]*)\s*(?::\s*[^=]+)?=\s*(.+?)\s*$)"
    );
    static const std::regex typedFieldPattern(
        R"(^\s*([A-Za-z_][A-Za-z0-9_]*)\s*:\s*[^=]+$)"
    );
    static const std::regex colonCallPattern(
        R"(^\s*[A-Za-z_][A-Za-z0-9_]*\s*:\s*[A-Za-z_][A-Za-z0-9_]*\s*\(.*\)\s*$)"
    );
    static const std::regex methodPattern(
        R"(^\s*function\s+([A-Za-z_][A-Za-z0-9_.]*)([:.])([A-Za-z_][A-Za-z0-9_]*)\s*\((.*?)\)\s*(.*)$)"
    );
    static const std::regex qualifiedMethodPattern(
        R"(^\s*(virtual|override)\s+(function)\s+([A-Za-z_][A-Za-z0-9_.]*)([:.])([A-Za-z_][A-Za-z0-9_]*)\s*\((.*?)\)\s*(.*)$)"
    );
    static const std::regex abstractMethodPattern(
        R"(^\s*abstract\s+function\s+([A-Za-z_][A-Za-z0-9_.]*)([:.])([A-Za-z_][A-Za-z0-9_]*)\s*\((.*?)\)\s*(.*)$)"
    );
    static const std::regex staticMethodPattern(
        R"(^\s*static\s+function\s+([A-Za-z_][A-Za-z0-9_.]*)([:.])([A-Za-z_][A-Za-z0-9_]*)\s*\((.*?)\)\s*(.*)$)"
    );
    static const std::regex staticFieldPattern(
        R"(^\s*static\s+([A-Za-z_][A-Za-z0-9_]*)\s*(?::\s*[^=]+)?=\s*(.+?)\s*$)"
    );
    static const std::regex staticTypedFieldPattern(
        R"(^\s*static\s+([A-Za-z_][A-Za-z0-9_]*)\s*:\s*[^=]+$)"
    );
    static const std::regex anyStaticPattern(R"(^\s*static\b.*$)");

    for (size_t i = 0; i < lines.size(); ++i)
    {
        std::smatch header;
        if (!std::regex_search(masked[i], header, headerPattern))
            continue;

        bool isAbstractClass = header[1].matched;
        std::string keyword = header[2].str();
        std::string name = header[3].str();
        std::string base = header[4].matched ? header[4].str() : std::string();
        std::string indent = indentation(lines[i]);
        std::string alias = selfTypeAlias(name);

        std::map<std::string, std::string> members;
        auto parent = selfTypes.find(base);
        if (!base.empty() && parent != selfTypes.end())
            members = parent->second;
        bool hasOps = !base.empty() && hasOperators[base];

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

        std::map<std::string, std::string> cmembers;
        auto classParent = classMembers.find(base);
        if (!base.empty() && classParent != classMembers.end())
            cmembers = classParent->second;
        cmembers["fields"] = "fields: any";
        cmembers["new"] = "new: (...any) -> any";
        cmembers["init"] = "init: any";

        std::map<std::string, bool> methods;
        auto methodParent = instanceMethods.find(base);
        if (!base.empty() && methodParent != instanceMethods.end())
            methods = methodParent->second;
        bool declaresDestroy = false;
        bool hasDestroyMethod = !base.empty() && hasDestroy[base];

        std::map<std::string, bool> unresolved;
        auto abstractParent = abstractMethods.find(base);
        if (!base.empty() && abstractParent != abstractMethods.end())
            unresolved = abstractParent->second;
        bool needsAbstract = isAbstractClass ||
            (!base.empty() && (abstractFlags[base] || !unresolved.empty()));

        bool hasStats = !base.empty() && hasStatics[base];
        for (size_t j = i + 1; j < endLine; ++j)
        {
            if (std::regex_match(masked[j], anyStaticPattern))
                hasStats = true;
        }

        std::string statics = "local " + staticsTableAlias(name) + " = {}";
        if (!base.empty())
        {
            statics += "; for __k, __v in pairs(" + staticsTableAlias(base) + ") do " +
                staticsTableAlias(name) + "[__k] = true end";
        }

        std::string kind = keyword == "struct" ? "struct" : "class";
        std::string buildName = hasStats ? buildClassAlias(name) : name;
        std::string headerCode;

        if (hasStats)
        {
            std::string instanceLookup = "(rawget(" + buildName + ", __k) :: any)";
            if (!base.empty())
                instanceLookup += " or (" + base + " :: any)[__k]";
            headerCode = indent + statics + "; local " + buildName +
                " = { __name = \"" + name + "\", __kind = \"" + kind + "\", fields = {}@MITE_ABSTRACT@ }; " +
                buildName + ".__index = function(_, __k: any): any if " + staticsTableAlias(name) +
                "[__k] ~= nil then return nil end; return " + instanceLookup + " end";
            if (!base.empty())
            {
                headerCode += "; for k, v in pairs((" + base + " :: any).fields or {}) do " + buildName + ".fields[k] = v end";
                headerCode += "; " + buildName + " = setmetatable(" + buildName + ", { __index = (" + base +
                    " :: any), __call = function(_, ...) return " + buildName + ".new(...) end }) :: any";
                headerCode += "; for _, __miteOp in ipairs({" + operatorNamesLiteral() +
                    "}) do if rawget(" + buildName + ", __miteOp) == nil then local __miteOpFn = rawget((" +
                    base + " :: any), __miteOp); if __miteOpFn ~= nil then " + buildName +
                    "[__miteOp] = __miteOpFn end end end";
            }
            else
            {
                headerCode += "; " + buildName + " = setmetatable(" + buildName +
                    ", { __call = function(_, ...) return " + buildName + ".new(...) end }) :: any";
            }
            headerCode += "; local " + name + ": " + classTypeAlias(name) + " = " + buildName + " :: any";
        }
        else
        {
            headerCode = indent + "local " + name + " = { __name = \"" + name + "\", __kind = \"" +
                kind + "\", fields = {}@MITE_ABSTRACT@ }; " + name + ".__index = " + name;
            if (!base.empty())
            {
                headerCode += "; for k, v in pairs(" + base + ".fields or {}) do " + name + ".fields[k] = v end";
                headerCode += "; " + name + " = setmetatable(" + name + ", { __index = " + base +
                    ", __call = function(_, ...) return " + name + ".new(...) end }) :: any";
                headerCode += "; for _, __miteOp in ipairs({" + operatorNamesLiteral() +
                    "}) do if rawget(" + name + ", __miteOp) == nil then local __miteOpFn = rawget(" +
                    base + ", __miteOp); if __miteOpFn ~= nil then " + name +
                    "[__miteOp] = __miteOpFn end end end";
            }
            else
            {
                headerCode += "; " + name + " = setmetatable(" + name +
                    ", { __call = function(_, ...) return " + name + ".new(...) end }) :: any";
            }
        }
        out[i] = headerCode;

        // Only inject `super` into methods that reference it; an unused local
        // would be reported by strict analysis of otherwise valid code.
        auto methodUsesSuper = [&](size_t start) {
            if (base.empty())
                return false;
            int depth = 1;
            for (size_t k = start + 1; k < endLine && depth > 0; ++k)
            {
                depth += blockDelta(masked[k]);
                if (masked[k].find("super") != std::string::npos)
                    return true;
            }
            return false;
        };

        for (size_t j = i + 1; j < endLine; ++j)
        {
            std::string bodyIndent = indentation(lines[j]);
            std::string bodyLine = rewriteSuperCalls(lines[j], masked[j]);
            out[j] = bodyLine;

            std::smatch qualifiedMethod;
            if (std::regex_match(bodyLine, qualifiedMethod, qualifiedMethodPattern))
            {
                std::string qualifier = qualifiedMethod[1].str();
                std::string owner = qualifiedMethod[3].str();
                std::string sep = qualifiedMethod[4].str();
                std::string fname = qualifiedMethod[5].str();
                if (qualifier == "override")
                {
                    if (owner != name || sep != ":")
                    {
                        out[j] = bodyIndent + "error(\"Mite: override method '" + owner + "." + fname +
                            "' in '" + name + "' must be 'override function " + name + ":" + fname +
                            "(...)' (line " + std::to_string(j + 1) + ")\"); do";
                        continue;
                    }
                    if (base.empty() || methods.find(fname) == methods.end())
                    {
                        out[j] = bodyIndent + "error(\"Mite: override method '" + name + "." + fname +
                            "' in '" + name + "' does not override any parent method (line " +
                            std::to_string(j + 1) + ")\"); do";
                        continue;
                    }
                }
                size_t functionPos = qualifiedMethod.position(2);
                if (functionPos > bodyIndent.size())
                    bodyLine.erase(bodyIndent.size(), functionPos - bodyIndent.size());
            }

            if (std::regex_match(masked[j], accessPattern))
            {
                // Access labels are documentation only; emit them as a Luau comment.
                out[j] = bodyIndent + "-- " + trim(lines[j]);
                continue;
            }

            std::smatch abstractMethod;
            if (std::regex_match(bodyLine, abstractMethod, abstractMethodPattern))
            {
                std::string owner = abstractMethod[1].str();
                std::string sep = abstractMethod[2].str();
                std::string fname = abstractMethod[3].str();
                std::string params = abstractMethod[4].str();
                std::string trailing = abstractMethod[5].str();
                if (owner != name || sep != ":")
                {
                    out[j] = bodyIndent + "error(\"Mite: abstract method '" + owner + "." + fname +
                        "' in '" + name + "' must be 'abstract function " + name + ":" + fname +
                        "(...)' (line " + std::to_string(j + 1) + ")\")";
                    continue;
                }
                if (!isAbstractClass)
                {
                    out[j] = bodyIndent + "error(\"Mite: abstract method '" + name + "." + fname +
                        "' requires an abstract class (line " + std::to_string(j + 1) + ")\")";
                }
                else
                {
                    out[j] = bodyIndent + "-- abstract method " + trim(lines[j]);
                }
                unresolved[fname] = true;
                methods[fname] = true;
                if (fname == "destroy")
                {
                    declaresDestroy = true;
                    hasDestroyMethod = true;
                }
                members[fname] = fname + ": (" + alias +
                    (params.empty() ? std::string() : ", " + stripTrailingComment(params)) +
                    ") -> " + methodReturnType(trailing);
                continue;
            }

            std::smatch staticMethod;
            if (std::regex_match(bodyLine, staticMethod, staticMethodPattern))
            {
                std::string owner = staticMethod[1].str();
                std::string sep = staticMethod[2].str();
                std::string fname = staticMethod[3].str();
                std::string params = staticMethod[4].str();
                std::string trailing = staticMethod[5].str();
                if (owner != name || sep == ":")
                {
                    out[j] = bodyIndent + "error(\"Mite: static method '" + owner + "." + fname +
                        "' in '" + name + "' must be 'static function " + name + "." + fname +
                        "' (line " + std::to_string(j + 1) + ")\"); do";
                    continue;
                }
                std::string target = owner == name ? buildName : owner;
                out[j] = bodyIndent + staticsTableAlias(name) + "." + fname +
                    " = true; function " + target + "." + fname + "(" + params + ")" + trailing;
                cmembers[fname] = fname + ": (" + stripTrailingComment(params) + ") -> " +
                    methodReturnType(trailing);
                continue;
            }

            std::smatch staticField;
            if (std::regex_match(bodyLine, staticField, staticFieldPattern))
            {
                std::string fname = staticField[1].str();
                std::string value = trim(staticField[2].str());
                if (!isReserved(fname))
                {
                    out[j] = bodyIndent + staticsTableAlias(name) + "." + fname +
                        " = true; " + buildName + "." + fname + " = " + value;
                    cmembers[fname] = fname + ": " + declaredStaticFieldType(bodyLine);
                    continue;
                }
            }

            if (std::regex_match(bodyLine, staticField, staticTypedFieldPattern))
            {
                std::string fname = staticField[1].str();
                if (!isReserved(fname))
                {
                    out[j] = bodyIndent + staticsTableAlias(name) + "." + fname +
                        " = true; " + buildName + "." + fname + " = nil";
                    cmembers[fname] = fname + ": " + declaredStaticFieldType(bodyLine);
                    continue;
                }
            }

            if (std::regex_match(masked[j], anyStaticPattern))
            {
                out[j] = bodyIndent + "error(\"Mite: unsupported static declaration in '" + name +
                    "' (line " + std::to_string(j + 1) + ")\")";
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
                if (isOperatorName(fname))
                    hasOps = true;
                std::string injected = methodUsesSuper(j) ? " local super = " + base + ";" : std::string();
                std::string target = owner == name ? buildName : owner;
                if (sep == ":")
                {
                    if (owner == name)
                    {
                        unresolved.erase(fname);
                        methods[fname] = true;
                        if (fname == "destroy")
                        {
                            declaresDestroy = true;
                            hasDestroyMethod = true;
                        }
                    }
                    // Colon methods are instance methods: give `self` the
                    // generated type so strict mode can check field names.
                    std::string selfParam = params.empty() ? "self: " + alias : "self: " + alias + ", " + params;
                    out[j] = bodyIndent + "function " + target + "." + fname + "(" + selfParam + ")" + trailing + injected;
                    std::string signature = "(" + alias + (params.empty() ? std::string() : ", " + stripTrailingComment(params)) +
                                            ") -> " + methodReturnType(trailing);
                    members[fname] = fname + ": " + signature;
                }
                else
                {
                    out[j] = bodyIndent + "function " + target + sep + fname + "(" + params + ")" + trailing + injected;
                }
                continue;
            }

            bool isCall = std::regex_match(bodyLine, colonCallPattern);

            std::smatch field;
            if (!isCall && std::regex_match(bodyLine, field, defaultFieldPattern))
            {
                std::string fname = field[1].str();
                std::string value = trim(field[2].str());
                if (!isReserved(fname))
                {
                    out[j] = bodyIndent + buildName + ".fields." + fname + " = " + value;
                    members[fname] = fname + ": " + declaredFieldType(bodyLine);
                    continue;
                }
            }

            if (!isCall && std::regex_match(bodyLine, field, typedFieldPattern))
            {
                std::string fname = field[1].str();
                if (!isReserved(fname))
                {
                    out[j] = bodyIndent + buildName + ".fields." + fname + " = nil";
                    members[fname] = fname + ": " + declaredFieldType(bodyLine);
                    continue;
                }
            }
        }

        needsAbstract = needsAbstract || !unresolved.empty();
        abstractFlags[name] = isAbstractClass;
        abstractMethods[name] = unresolved;

        std::string abstractFields;
        std::string missingNames;
        for (const auto& item : unresolved)
        {
            if (!missingNames.empty())
                missingNames += ", ";
            missingNames += "\"" + item.first + "\"";
        }
        if (needsAbstract)
        {
            std::string methodFields;
            for (const auto& item : unresolved)
            {
                if (!methodFields.empty())
                    methodFields += ", ";
                methodFields += "[\"" + item.first + "\"] = true";
            }
            abstractFields = ", __abstract = " + std::string(isAbstractClass ? "true" : "false") +
                ", __abstractMethods = { " + methodFields + " }";
        }
        replaceToken(headerCode, "@MITE_ABSTRACT@", abstractFields);

        std::string newGuard;
        if (isAbstractClass)
        {
            newGuard = "if (rawget(" + buildName + ", \"__abstract\") :: any) then error(\"Mite: cannot instantiate abstract class '" +
                name + "' (line " + std::to_string(i + 1) + ")\") end; ";
        }
        else if (!unresolved.empty())
        {
            newGuard = "local __miteMissing = {" + missingNames +
                "}; if #__miteMissing > 0 then error(\"Mite: cannot instantiate class '" + name +
                "' with missing abstract methods: \" .. table.concat(__miteMissing, \", \")) end; ";
        }

        hasDestroy[name] = hasDestroyMethod;

        std::string destroyCode;
        if (hasDestroyMethod)
        {
            std::string safe = safeGeneratedName(name);
            std::string destroyed = "__MiteDestroyed_" + safe;
            std::string previous = "__mitePrevDestroy_" + safe;
            std::string message = "Mite: attempt to use destroyed object '" + name + "'";
            destroyCode = "local " + destroyed + " = { __miteDestroyed = \"" + name +
                "\", __index = function(_, __k) error(\"" + message + "\", 2) end, __newindex = function(_, __k, __v) error(\"" + message + "\", 2) end }; local " +
                previous + ": any = (" + buildName + " :: any).destroy; (" + buildName +
                " :: any).destroy = function(self: any, ...: any): any local __miteMt: any = getmetatable(self); if __miteMt ~= nil and rawget(__miteMt, \"__miteDestroyed\") ~= nil then error(\"" +
                message + "\", 2) end; local __miteResult: any = nil; if " + previous + " ~= nil then __miteResult = (" + previous + " :: any)(self, ...) end; ";
            if (!base.empty() && declaresDestroy)
            {
                destroyCode += "local __miteParentDestroy: any = (" + base + " :: any).destroy; if __miteParentDestroy ~= nil then (__miteParentDestroy :: any)(self, ...) end; ";
            }
            destroyCode += "for __miteKey in pairs(self) do rawset(self, __miteKey, nil) end; setmetatable(self, " + destroyed +
                "); return __miteResult end; ";
        }

        selfTypes[name] = members;
        hasOperators[name] = hasOps;
        classMembers[name] = cmembers;
        hasStatics[name] = hasStats;
        instanceMethods[name] = methods;

        std::string typeText = "{";
        bool firstMember = true;
        for (const auto& member : members)
        {
            if (!firstMember)
                typeText += ", ";
            firstMember = false;
            typeText += member.second;
        }
        typeText += "}";
        if (hasOps)
            typeText = "typeof(setmetatable({} :: " + typeText + ", {} :: " + operatorMetatableType() + "))";
        std::string declarations = "type " + alias + " = " + typeText + "; ";
        if (hasStats)
        {
            std::string classText = "{";
            bool firstClassMember = true;
            for (const auto& member : cmembers)
            {
                if (!firstClassMember)
                    classText += ", ";
                firstClassMember = false;
                classText += member.second;
            }
            classText += "}";
            declarations = "type " + classTypeAlias(name) + " = typeof(setmetatable({} :: " + classText +
                ", {} :: { __call: (any, ...any) -> any })); " + declarations;
        }
        out[i] = indent + declarations + headerCode.substr(indent.size());

        out[endLine] = indent + destroyCode +
            "function " + buildName + ".new(...) " + newGuard + "local self: any = setmetatable({}, " + name +
            "); for k, v in pairs(" + buildName + ".fields) do self[k] = v end; local init = " + buildName +
            ".init :: ((any, ...any) -> ())?; if init then init(self, ...) end; return self end";

        i = endLine;
    }

    // `enum` is applied after class expansion. It emits one Luau line and
    // blanks the rest of the declaration so every later diagnostic keeps the
    // original line number.
    for (size_t i = 0; i < lines.size(); ++i)
        rewriteEnum(lines, masked, out, i);

    // `for ... of` is applied after class expansion so method bodies rewritten
    // above are included. It replaces one line with one line, keeping line
    // numbers intact even when `do` is on the following line.
    for (size_t i = 0; i < lines.size(); ++i)
        out[i] = rewriteForOf(out[i], masked[i], i + 1);

    // `pass` is a no-op statement. Applied last so class/struct bodies cannot
    // reintroduce it; masked lines protect strings and comments.
    for (size_t i = 0; i < lines.size(); ++i)
        stripPassStatements(masked[i], out[i]);

    return joinLines(out);
}

} // namespace Mite
