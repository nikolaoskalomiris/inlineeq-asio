#include "PresetLoader.h"

#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <cstring>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace
{
struct JsonValue
{
    enum class Type
    {
        Null,
        Boolean,
        Number,
        String,
        Array,
        Object
    };

    Type type = Type::Null;
    bool boolean = false;
    double number = 0.0;
    std::string string;
    std::vector<JsonValue> array;
    std::map<std::string, JsonValue> object;
};

class JsonParser
{
public:
    explicit JsonParser(const std::string& text) : text_(text) {}

    bool parse(JsonValue& value, std::string& error)
    {
        skipWhitespace();
        if (!parseValue(value, 0))
        {
            error = error_;
            return false;
        }

        skipWhitespace();
        if (pos_ != text_.size())
        {
            fail("unexpected trailing data");
            error = error_;
            return false;
        }

        return true;
    }

private:
    bool parseValue(JsonValue& value, int depth)
    {
        if (depth > 32)
            return fail("JSON nesting exceeds 32 levels");

        skipWhitespace();
        if (pos_ >= text_.size())
            return fail("unexpected end of JSON");

        const char c = text_[pos_];
        if (c == '{')
            return parseObject(value, depth + 1);
        if (c == '[')
            return parseArray(value, depth + 1);
        if (c == '"')
        {
            value.type = JsonValue::Type::String;
            return parseString(value.string);
        }
        if (c == '-' || (c >= '0' && c <= '9'))
            return parseNumber(value);
        if (matchLiteral("true"))
        {
            value.type = JsonValue::Type::Boolean;
            value.boolean = true;
            return true;
        }
        if (matchLiteral("false"))
        {
            value.type = JsonValue::Type::Boolean;
            value.boolean = false;
            return true;
        }
        if (matchLiteral("null"))
        {
            value.type = JsonValue::Type::Null;
            return true;
        }

        return fail("unexpected token");
    }

    bool parseObject(JsonValue& value, int depth)
    {
        if (!consume('{'))
            return false;

        value = JsonValue{};
        value.type = JsonValue::Type::Object;
        skipWhitespace();

        if (consume('}'))
            return true;

        for (;;)
        {
            skipWhitespace();
            std::string key;
            if (!parseString(key))
                return false;

            skipWhitespace();
            if (!consume(':'))
                return fail("expected ':' after object key");

            JsonValue child;
            if (!parseValue(child, depth))
                return false;

            if (!value.object.emplace(std::move(key), std::move(child)).second)
                return fail("duplicate object key");

            skipWhitespace();
            if (consume('}'))
                return true;
            if (!consume(','))
                return fail("expected ',' or '}' in object");
        }
    }

    bool parseArray(JsonValue& value, int depth)
    {
        if (!consume('['))
            return false;

        value = JsonValue{};
        value.type = JsonValue::Type::Array;
        skipWhitespace();

        if (consume(']'))
            return true;

        for (;;)
        {
            JsonValue child;
            if (!parseValue(child, depth))
                return false;
            value.array.push_back(std::move(child));

            skipWhitespace();
            if (consume(']'))
                return true;
            if (!consume(','))
                return fail("expected ',' or ']' in array");
        }
    }

    bool parseString(std::string& output)
    {
        if (!consume('"'))
            return fail("expected JSON string");

        output.clear();

        while (pos_ < text_.size())
        {
            const unsigned char c =
                static_cast<unsigned char>(text_[pos_++]);

            if (c == '"')
                return true;

            if (c < 0x20)
                return fail("control character in JSON string");

            if (c != '\\')
            {
                output.push_back(static_cast<char>(c));
                continue;
            }

            if (pos_ >= text_.size())
                return fail("unterminated JSON escape");

            const char escaped = text_[pos_++];
            switch (escaped)
            {
            case '"': output.push_back('"'); break;
            case '\\': output.push_back('\\'); break;
            case '/': output.push_back('/'); break;
            case 'b': output.push_back('\b'); break;
            case 'f': output.push_back('\f'); break;
            case 'n': output.push_back('\n'); break;
            case 'r': output.push_back('\r'); break;
            case 't': output.push_back('\t'); break;
            case 'u':
                return fail("JSON unicode escapes are not supported in schema 1");
            default:
                return fail("invalid JSON escape");
            }
        }

        return fail("unterminated JSON string");
    }

    bool parseNumber(JsonValue& value)
    {
        const std::size_t start = pos_;

        if (text_[pos_] == '-')
            ++pos_;

        if (pos_ >= text_.size())
            return fail("invalid JSON number");

        if (text_[pos_] == '0')
        {
            ++pos_;
        }
        else
        {
            if (text_[pos_] < '1' || text_[pos_] > '9')
                return fail("invalid JSON number");

            while (pos_ < text_.size() &&
                   text_[pos_] >= '0' && text_[pos_] <= '9')
            {
                ++pos_;
            }
        }

        if (pos_ < text_.size() && text_[pos_] == '.')
        {
            ++pos_;
            const std::size_t fractionalStart = pos_;
            while (pos_ < text_.size() &&
                   text_[pos_] >= '0' && text_[pos_] <= '9')
            {
                ++pos_;
            }
            if (pos_ == fractionalStart)
                return fail("invalid JSON fractional number");
        }

        if (pos_ < text_.size() &&
            (text_[pos_] == 'e' || text_[pos_] == 'E'))
        {
            ++pos_;
            if (pos_ < text_.size() &&
                (text_[pos_] == '+' || text_[pos_] == '-'))
            {
                ++pos_;
            }

            const std::size_t exponentStart = pos_;
            while (pos_ < text_.size() &&
                   text_[pos_] >= '0' && text_[pos_] <= '9')
            {
                ++pos_;
            }
            if (pos_ == exponentStart)
                return fail("invalid JSON exponent");
        }

        const std::string token = text_.substr(start, pos_ - start);
        char* end = nullptr;
        errno = 0;
        const double number = std::strtod(token.c_str(), &end);
        if (errno == ERANGE || !end || *end != '\0' || !std::isfinite(number))
            return fail("JSON number is not finite");

        value = JsonValue{};
        value.type = JsonValue::Type::Number;
        value.number = number;
        return true;
    }

    bool matchLiteral(const char* literal)
    {
        const std::size_t length = std::strlen(literal);
        if (text_.compare(pos_, length, literal) != 0)
            return false;

        pos_ += length;
        return true;
    }

    bool consume(char c)
    {
        if (pos_ < text_.size() && text_[pos_] == c)
        {
            ++pos_;
            return true;
        }
        return false;
    }

    void skipWhitespace()
    {
        while (pos_ < text_.size())
        {
            const char c = text_[pos_];
            if (c != ' ' && c != '\t' && c != '\r' && c != '\n')
                break;
            ++pos_;
        }
    }

    bool fail(const char* message)
    {
        if (error_.empty())
        {
            error_ = message;
            error_ += " at byte ";
            error_ += std::to_string(pos_);
        }
        return false;
    }

    const std::string& text_;
    std::size_t pos_ = 0;
    std::string error_;
};

bool readWholeFile(
    const std::wstring& path,
    std::string& text,
    std::uint64_t& fnv1a64,
    std::string& error)
{
    HANDLE file = CreateFileW(
        path.c_str(), GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);

    if (file == INVALID_HANDLE_VALUE)
    {
        error = "preset file could not be opened";
        return false;
    }

    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) ||
        size.QuadPart <= 0 ||
        size.QuadPart > 1024 * 1024)
    {
        CloseHandle(file);
        error = "preset file size is invalid";
        return false;
    }

    text.resize(static_cast<std::size_t>(size.QuadPart));
    DWORD read = 0;
    const BOOL ok = ReadFile(
        file, text.data(), static_cast<DWORD>(text.size()), &read, nullptr);
    CloseHandle(file);

    if (!ok || read != text.size())
    {
        error = "preset file could not be read completely";
        return false;
    }

    fnv1a64 = 14695981039346656037ull;
    for (const unsigned char byte : text)
    {
        fnv1a64 ^= static_cast<std::uint64_t>(byte);
        fnv1a64 *= 1099511628211ull;
    }

    if (text.size() >= 3 &&
        static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB &&
        static_cast<unsigned char>(text[2]) == 0xBF)
    {
        text.erase(0, 3);
    }

    return true;
}

const JsonValue* member(const JsonValue& object, const char* key)
{
    if (object.type != JsonValue::Type::Object)
        return nullptr;

    const auto it = object.object.find(key);
    return it == object.object.end() ? nullptr : &it->second;
}

bool exactKeys(
    const JsonValue& object,
    std::initializer_list<const char*> expected,
    std::string& error,
    const char* context)
{
    if (object.type != JsonValue::Type::Object)
    {
        error = std::string(context) + " must be an object";
        return false;
    }

    if (object.object.size() != expected.size())
    {
        error = std::string(context) + " has unexpected/missing keys";
        return false;
    }

    for (const char* key : expected)
    {
        if (object.object.find(key) == object.object.end())
        {
            error = std::string(context) + " is missing key: " + key;
            return false;
        }
    }

    return true;
}

bool stringValue(
    const JsonValue& object,
    const char* key,
    std::string& value,
    std::string& error)
{
    const JsonValue* v = member(object, key);
    if (!v || v->type != JsonValue::Type::String || v->string.empty())
    {
        error = std::string("invalid string field: ") + key;
        return false;
    }

    value = v->string;
    return true;
}

bool numberValue(
    const JsonValue& object,
    const char* key,
    double& value,
    std::string& error)
{
    const JsonValue* v = member(object, key);
    if (!v || v->type != JsonValue::Type::Number ||
        !std::isfinite(v->number))
    {
        error = std::string("invalid numeric field: ") + key;
        return false;
    }

    value = v->number;
    return true;
}

bool validatePreset(
    const JsonValue& root,
    InlineEqPreset::PresetDefinition& preset,
    std::string& error)
{
    if (!exactKeys(
            root,
            {"schema", "name", "description", "channels", "preampDb", "filters"},
            error, "preset"))
    {
        return false;
    }

    double schema = 0.0;
    if (!numberValue(root, "schema", schema, error) ||
        schema != 1.0)
    {
        error = "preset schema must be exactly 1";
        return false;
    }
    preset.schema = 1;

    if (!stringValue(root, "name", preset.name, error) ||
        !stringValue(root, "description", preset.description, error))
    {
        return false;
    }

    const JsonValue* channels = member(root, "channels");
    if (!channels || channels->type != JsonValue::Type::Array ||
        channels->array.size() != 2 ||
        channels->array[0].type != JsonValue::Type::Number ||
        channels->array[1].type != JsonValue::Type::Number ||
        channels->array[0].number != 0.0 ||
        channels->array[1].number != 1.0)
    {
        error = "schema 1 currently requires channels [0,1]";
        return false;
    }
    preset.channels = {0, 1};

    if (!numberValue(root, "preampDb", preset.preampDb, error) ||
        preset.preampDb < -120.0 || preset.preampDb > 24.0)
    {
        error = "preampDb is outside the accepted schema-1 range";
        return false;
    }

    const JsonValue* filters = member(root, "filters");
    if (!filters || filters->type != JsonValue::Type::Array ||
        filters->array.size() != InlineEqPreset::kFilterCount)
    {
        error = "schema 1 currently requires exactly 10 filters";
        return false;
    }

    for (std::size_t i = 0; i < filters->array.size(); ++i)
    {
        const JsonValue& source = filters->array[i];
        if (!exactKeys(
                source, {"type", "frequencyHz", "gainDb", "q"},
                error, "filter"))
        {
            return false;
        }

        std::string type;
        if (!stringValue(source, "type", type, error))
            return false;

        auto& target = preset.filters[i];
        if (type == "PK")
            target.type = InlineEqPreset::FilterType::Peaking;
        else if (type == "LSC")
            target.type = InlineEqPreset::FilterType::LowShelf;
        else if (type == "HSC")
            target.type = InlineEqPreset::FilterType::HighShelf;
        else
        {
            error = "unsupported filter type at index " + std::to_string(i);
            return false;
        }

        if (!numberValue(source, "frequencyHz", target.frequencyHz, error) ||
            !numberValue(source, "gainDb", target.gainDb, error) ||
            !numberValue(source, "q", target.q, error))
        {
            return false;
        }

        if (target.frequencyHz <= 0.0 || target.frequencyHz > 100000.0)
        {
            error = "filter frequencyHz is outside the accepted schema-1 range";
            return false;
        }
        if (target.gainDb < -60.0 || target.gainDb > 60.0)
        {
            error = "filter gainDb is outside the accepted schema-1 range";
            return false;
        }
        if (target.q <= 0.0 || target.q > 100.0)
        {
            error = "filter q is outside the accepted schema-1 range";
            return false;
        }
    }

    return true;
}
} // namespace

namespace InlineEqPreset
{
const char* filterTypeName(FilterType type)
{
    switch (type)
    {
    case FilterType::Peaking: return "PK";
    case FilterType::LowShelf: return "LSC";
    case FilterType::HighShelf: return "HSC";
    }
    return "UNKNOWN";
}

bool loadPresetFile(
    const std::wstring& path,
    PresetDefinition& preset,
    std::string& error)
{
    std::string text;
    std::uint64_t fnv1a64 = 0;
    if (!readWholeFile(path, text, fnv1a64, error))
        return false;

    JsonValue root;
    JsonParser parser(text);
    if (!parser.parse(root, error))
        return false;

    PresetDefinition candidate;
    if (!validatePreset(root, candidate, error))
        return false;

    candidate.sourcePath = path;
    candidate.sourceFnv1a64 = fnv1a64;
    preset = std::move(candidate);
    error.clear();
    return true;
}

bool loadPresetNextToModule(
    HMODULE module,
    const wchar_t* relativePath,
    PresetDefinition& preset,
    std::string& error)
{
    if (!module || !relativePath || !*relativePath)
    {
        error = "preset module/path input is invalid";
        return false;
    }

    wchar_t modulePath[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(
        module, modulePath, static_cast<DWORD>(std::size(modulePath)));

    if (length == 0 || length >= std::size(modulePath))
    {
        error = "could not resolve InlineEQ module path";
        return false;
    }

    std::wstring path(modulePath, length);
    const std::size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos)
    {
        error = "InlineEQ module path has no parent directory";
        return false;
    }

    path.resize(slash + 1);
    path += relativePath;
    return loadPresetFile(path, preset, error);
}
} // namespace InlineEqPreset
