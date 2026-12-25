#pragma once

/**
 * Host-side reader for the static JSON manifest of an isolated plugin (ADR 0018, doc/16).
 *
 * Header-only, C++11, no dependency beyond the standard library. A host without the plugin's
 * headers parses manifest_json() into a ManifestDocument and can list the widgets, their slot kinds
 * and arity, the capabilities and the requirements.
 *
 * The parser accepts standard JSON (objects, arrays, strings with escapes, numbers, true/false/null)
 * and is deliberately small: the manifest is trusted only as data, never as code.
 */

#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace distimgui
{
namespace manifest
{
struct Widget
{
    std::string module;
    std::string name;
    std::vector<std::string> slots;
    int min_args = 0;
    int max_args = 0;
    std::string returns;
    std::string description;
};

struct Document
{
    std::string schema;
    std::string module_id;
    std::string display_name;
    std::string version;
    std::string compiler;
    std::string isolation;
    int services_min = 0;
    int services_max = 0;
    std::vector<Widget> widgets;
    std::vector<std::pair<std::string, std::string>> capabilities;
    std::vector<std::pair<std::string, std::string>> requirements;

    const Widget* find(const std::string& module_name, const std::string& widget_name) const
    {
        for (size_t i = 0; i < widgets.size(); i++)
        {
            if (widgets[i].module == module_name && widgets[i].name == widget_name)
            {
                return &widgets[i];
            }
        }
        return nullptr;
    }

    const std::string* capability(const std::string& key) const
    {
        return Lookup(capabilities, key);
    }
    const std::string* requirement(const std::string& key) const
    {
        return Lookup(requirements, key);
    }

private:
    static const std::string* Lookup(const std::vector<std::pair<std::string, std::string>>& list, const std::string& key)
    {
        for (size_t i = 0; i < list.size(); i++)
        {
            if (list[i].first == key)
            {
                return &list[i].second;
            }
        }
        return nullptr;
    }
};

namespace detail
{
class Parser
{
public:
    Parser(const char* text, size_t length)
        : text_(text)
        , length_(length)
        , position_(0)
        , error_("")
    {
    }

    bool Parse(Document& document)
    {
        SkipSpace();
        if (!Expect('{'))
        {
            return false;
        }
        SkipSpace();
        if (Peek() == '}')
        {
            position_++;
            return true;
        }
        while (true)
        {
            std::string key;
            SkipSpace();
            if (!ParseString(key))
            {
                return false;
            }
            SkipSpace();
            if (!Expect(':'))
            {
                return false;
            }
            SkipSpace();
            if (key == "schema")
            {
                if (!ParseString(document.schema))
                {
                    return false;
                }
            }
            else if (key == "module_id")
            {
                if (!ParseString(document.module_id))
                {
                    return false;
                }
            }
            else if (key == "display_name")
            {
                if (!ParseString(document.display_name))
                {
                    return false;
                }
            }
            else if (key == "version")
            {
                if (!ParseString(document.version))
                {
                    return false;
                }
            }
            else if (key == "compiler")
            {
                if (!ParseString(document.compiler))
                {
                    return false;
                }
            }
            else if (key == "isolation")
            {
                if (!ParseString(document.isolation))
                {
                    return false;
                }
            }
            else if (key == "services")
            {
                if (!ParseServices(document))
                {
                    return false;
                }
            }
            else if (key == "capabilities")
            {
                if (!ParsePairs(document.capabilities))
                {
                    return false;
                }
            }
            else if (key == "requirements")
            {
                if (!ParsePairs(document.requirements))
                {
                    return false;
                }
            }
            else if (key == "widgets")
            {
                if (!ParseWidgets(document))
                {
                    return false;
                }
            }
            else if (!SkipValue())
            {
                return false;
            }
            SkipSpace();
            if (Peek() == ',')
            {
                position_++;
                continue;
            }
            if (Peek() == '}')
            {
                position_++;
                break;
            }
            return Fail("expected ',' or '}'");
        }
        SkipSpace();
        if (position_ != length_)
        {
            return Fail("trailing characters after the manifest");
        }
        return true;
    }

    const std::string& error() const
    {
        return error_;
    }

private:
    char Peek() const
    {
        return position_ < length_ ? text_[position_] : '\0';
    }
    bool Expect(char c)
    {
        if (Peek() != c)
        {
            return Fail(std::string("expected '") + c + "'");
        }
        position_++;
        return true;
    }
    bool Fail(const std::string& message)
    {
        if (error_.empty())
        {
            error_ = message + " at offset " + std::to_string(position_);
        }
        return false;
    }
    void SkipSpace()
    {
        while (position_ < length_ && (text_[position_] == ' ' || text_[position_] == '\t' || text_[position_] == '\n' || text_[position_] == '\r'))
        {
            position_++;
        }
    }

    bool ParseString(std::string& out)
    {
        out.clear();
        if (!Expect('"'))
        {
            return false;
        }
        while (position_ < length_)
        {
            const char c = text_[position_++];
            if (c == '"')
            {
                return true;
            }
            if (c == '\\')
            {
                if (position_ >= length_)
                {
                    return Fail("unterminated escape");
                }
                const char escaped = text_[position_++];
                switch (escaped)
                {
                    case '"':
                        out += '"';
                        break;
                    case '\\':
                        out += '\\';
                        break;
                    case '/':
                        out += '/';
                        break;
                    case 'b':
                        out += '\b';
                        break;
                    case 'f':
                        out += '\f';
                        break;
                    case 'n':
                        out += '\n';
                        break;
                    case 'r':
                        out += '\r';
                        break;
                    case 't':
                        out += '\t';
                        break;
                    case 'u':
                    {
                        if (position_ + 4 > length_)
                        {
                            return Fail("short \\u escape");
                        }
                        unsigned int code = 0;
                        for (int i = 0; i < 4; i++)
                        {
                            const char digit = text_[position_++];
                            code <<= 4;
                            if (digit >= '0' && digit <= '9')
                            {
                                code |= static_cast<unsigned int>(digit - '0');
                            }
                            else if (digit >= 'a' && digit <= 'f')
                            {
                                code |= static_cast<unsigned int>(digit - 'a' + 10);
                            }
                            else if (digit >= 'A' && digit <= 'F')
                            {
                                code |= static_cast<unsigned int>(digit - 'A' + 10);
                            }
                            else
                            {
                                return Fail("bad \\u digit");
                            }
                        }
                        if (code < 0x80)
                        {
                            out += static_cast<char>(code);
                        }
                        else if (code < 0x800)
                        {
                            out += static_cast<char>(0xC0 | (code >> 6));
                            out += static_cast<char>(0x80 | (code & 0x3F));
                        }
                        else
                        {
                            out += static_cast<char>(0xE0 | (code >> 12));
                            out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                            out += static_cast<char>(0x80 | (code & 0x3F));
                        }
                        break;
                    }
                    default:
                        return Fail("unknown escape");
                }
                continue;
            }
            out += c;
        }
        return Fail("unterminated string");
    }

    bool ParseNumber(double& out)
    {
        const size_t start = position_;
        if (Peek() == '-')
        {
            position_++;
        }
        while (position_ < length_ && ((text_[position_] >= '0' && text_[position_] <= '9') || text_[position_] == '.' || text_[position_] == 'e' ||
                                       text_[position_] == 'E' || text_[position_] == '+' || text_[position_] == '-'))
        {
            position_++;
        }
        if (position_ == start)
        {
            return Fail("expected a number");
        }
        const std::string token(text_ + start, position_ - start);
        out = std::strtod(token.c_str(), nullptr);
        return true;
    }

    bool ParseInteger(int& out)
    {
        double value = 0.0;
        if (!ParseNumber(value))
        {
            return false;
        }
        out = static_cast<int>(value);
        return true;
    }

    bool ParseBoolOrNull()
    {
        if (position_ + 4 <= length_ && std::string(text_ + position_, 4) == "true")
        {
            position_ += 4;
            return true;
        }
        if (position_ + 5 <= length_ && std::string(text_ + position_, 5) == "false")
        {
            position_ += 5;
            return true;
        }
        if (position_ + 4 <= length_ && std::string(text_ + position_, 4) == "null")
        {
            position_ += 4;
            return true;
        }
        return Fail("expected true, false or null");
    }

    bool SkipValue()
    {
        SkipSpace();
        const char c = Peek();
        if (c == '"')
        {
            std::string ignored;
            return ParseString(ignored);
        }
        if (c == '{')
        {
            position_++;
            SkipSpace();
            if (Peek() == '}')
            {
                position_++;
                return true;
            }
            while (true)
            {
                std::string key;
                SkipSpace();
                if (!ParseString(key))
                {
                    return false;
                }
                SkipSpace();
                if (!Expect(':'))
                {
                    return false;
                }
                if (!SkipValue())
                {
                    return false;
                }
                SkipSpace();
                if (Peek() == ',')
                {
                    position_++;
                    continue;
                }
                if (Peek() == '}')
                {
                    position_++;
                    return true;
                }
                return Fail("expected ',' or '}'");
            }
        }
        if (c == '[')
        {
            position_++;
            SkipSpace();
            if (Peek() == ']')
            {
                position_++;
                return true;
            }
            while (true)
            {
                if (!SkipValue())
                {
                    return false;
                }
                SkipSpace();
                if (Peek() == ',')
                {
                    position_++;
                    continue;
                }
                if (Peek() == ']')
                {
                    position_++;
                    return true;
                }
                return Fail("expected ',' or ']'");
            }
        }
        if (c == 't' || c == 'f' || c == 'n')
        {
            return ParseBoolOrNull();
        }
        double number = 0.0;
        return ParseNumber(number);
    }

    bool ParseStringArray(std::vector<std::string>& out)
    {
        out.clear();
        SkipSpace();
        if (!Expect('['))
        {
            return false;
        }
        SkipSpace();
        if (Peek() == ']')
        {
            position_++;
            return true;
        }
        while (true)
        {
            std::string item;
            SkipSpace();
            if (!ParseString(item))
            {
                return false;
            }
            out.push_back(item);
            SkipSpace();
            if (Peek() == ',')
            {
                position_++;
                continue;
            }
            if (Peek() == ']')
            {
                position_++;
                return true;
            }
            return Fail("expected ',' or ']'");
        }
    }

    bool ParseServices(Document& document)
    {
        SkipSpace();
        if (!Expect('{'))
        {
            return false;
        }
        SkipSpace();
        if (Peek() == '}')
        {
            position_++;
            return true;
        }
        while (true)
        {
            std::string key;
            SkipSpace();
            if (!ParseString(key))
            {
                return false;
            }
            SkipSpace();
            if (!Expect(':'))
            {
                return false;
            }
            SkipSpace();
            if (key == "min")
            {
                if (!ParseInteger(document.services_min))
                {
                    return false;
                }
            }
            else if (key == "max")
            {
                if (!ParseInteger(document.services_max))
                {
                    return false;
                }
            }
            else if (!SkipValue())
            {
                return false;
            }
            SkipSpace();
            if (Peek() == ',')
            {
                position_++;
                continue;
            }
            if (Peek() == '}')
            {
                position_++;
                return true;
            }
            return Fail("expected ',' or '}'");
        }
    }

    bool ParsePairs(std::vector<std::pair<std::string, std::string>>& out)
    {
        out.clear();
        SkipSpace();
        if (!Expect('{'))
        {
            return false;
        }
        SkipSpace();
        if (Peek() == '}')
        {
            position_++;
            return true;
        }
        while (true)
        {
            std::string key;
            SkipSpace();
            if (!ParseString(key))
            {
                return false;
            }
            SkipSpace();
            if (!Expect(':'))
            {
                return false;
            }
            SkipSpace();
            std::string value;
            if (Peek() == '"')
            {
                if (!ParseString(value))
                {
                    return false;
                }
            }
            else
            {
                const size_t start = position_;
                if (!SkipValue())
                {
                    return false;
                }
                value.assign(text_ + start, position_ - start);
            }
            out.push_back(std::make_pair(key, value));
            SkipSpace();
            if (Peek() == ',')
            {
                position_++;
                continue;
            }
            if (Peek() == '}')
            {
                position_++;
                return true;
            }
            return Fail("expected ',' or '}'");
        }
    }

    bool ParseWidgets(Document& document)
    {
        document.widgets.clear();
        SkipSpace();
        if (!Expect('['))
        {
            return false;
        }
        SkipSpace();
        if (Peek() == ']')
        {
            position_++;
            return true;
        }
        while (true)
        {
            Widget widget;
            SkipSpace();
            if (!Expect('{'))
            {
                return false;
            }
            SkipSpace();
            if (Peek() == '}')
            {
                position_++;
            }
            else
            {
                while (true)
                {
                    std::string key;
                    SkipSpace();
                    if (!ParseString(key))
                    {
                        return false;
                    }
                    SkipSpace();
                    if (!Expect(':'))
                    {
                        return false;
                    }
                    SkipSpace();
                    if (key == "module")
                    {
                        if (!ParseString(widget.module))
                        {
                            return false;
                        }
                    }
                    else if (key == "name")
                    {
                        if (!ParseString(widget.name))
                        {
                            return false;
                        }
                    }
                    else if (key == "slots")
                    {
                        if (!ParseStringArray(widget.slots))
                        {
                            return false;
                        }
                    }
                    else if (key == "min_args")
                    {
                        if (!ParseInteger(widget.min_args))
                        {
                            return false;
                        }
                    }
                    else if (key == "max_args")
                    {
                        if (!ParseInteger(widget.max_args))
                        {
                            return false;
                        }
                    }
                    else if (key == "returns")
                    {
                        if (!ParseString(widget.returns))
                        {
                            return false;
                        }
                    }
                    else if (key == "description")
                    {
                        if (!ParseString(widget.description))
                        {
                            return false;
                        }
                    }
                    else if (!SkipValue())
                    {
                        return false;
                    }
                    SkipSpace();
                    if (Peek() == ',')
                    {
                        position_++;
                        continue;
                    }
                    if (Peek() == '}')
                    {
                        position_++;
                        break;
                    }
                    return Fail("expected ',' or '}' in a widget");
                }
            }
            document.widgets.push_back(widget);
            SkipSpace();
            if (Peek() == ',')
            {
                position_++;
                continue;
            }
            if (Peek() == ']')
            {
                position_++;
                return true;
            }
            return Fail("expected ',' or ']' in widgets");
        }
    }

    const char* text_;
    size_t length_;
    size_t position_;
    std::string error_;
};
}  // namespace detail

/* Parses a manifest. Returns true and fills `document`; on failure returns false and sets `error`. */
inline bool parse(const char* json, Document& document, std::string* error = nullptr)
{
    if (error != nullptr)
    {
        error->clear();
    }
    if (json == nullptr)
    {
        if (error != nullptr)
        {
            *error = "manifest is null";
        }
        return false;
    }
    size_t length = 0;
    while (json[length] != '\0')
    {
        length++;
    }
    detail::Parser parser(json, length);
    if (!parser.Parse(document))
    {
        if (error != nullptr)
        {
            *error = parser.error();
        }
        return false;
    }
    return true;
}
}  // namespace manifest
}  // namespace distimgui
