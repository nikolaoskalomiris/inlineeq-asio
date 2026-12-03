#include "PresetLoader.h"

#include <cerrno>
#include <charconv>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <cstring>
#include <iterator>
#include <limits>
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
                if (!parseUnicodeEscape(output))
                    return false;
                break;
            default:
                return fail("invalid JSON escape");
            }
        }

        return fail("unterminated JSON string");
    }

    static int hexDigit(char c)
    {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        return -1;
    }

    bool readHex4(std::uint32_t& value)
    {
        if (pos_ + 4 > text_.size())
            return false;

        value = 0;
        for (int i = 0; i < 4; ++i)
        {
            const int digit = hexDigit(text_[pos_++]);
            if (digit < 0)
                return false;
            value = (value << 4) | static_cast<std::uint32_t>(digit);
        }
        return true;
    }

    static void appendUtf8(std::uint32_t codePoint, std::string& output)
    {
        if (codePoint <= 0x7Fu)
        {
            output.push_back(static_cast<char>(codePoint));
        }
        else if (codePoint <= 0x7FFu)
        {
            output.push_back(static_cast<char>(0xC0u | (codePoint >> 6)));
            output.push_back(static_cast<char>(0x80u | (codePoint & 0x3Fu)));
        }
        else if (codePoint <= 0xFFFFu)
        {
            output.push_back(static_cast<char>(0xE0u | (codePoint >> 12)));
            output.push_back(static_cast<char>(
                0x80u | ((codePoint >> 6) & 0x3Fu)));
            output.push_back(static_cast<char>(0x80u | (codePoint & 0x3Fu)));
        }
        else
        {
            output.push_back(static_cast<char>(0xF0u | (codePoint >> 18)));
            output.push_back(static_cast<char>(
                0x80u | ((codePoint >> 12) & 0x3Fu)));
            output.push_back(static_cast<char>(
                0x80u | ((codePoint >> 6) & 0x3Fu)));
            output.push_back(static_cast<char>(0x80u | (codePoint & 0x3Fu)));
        }
    }

    bool parseUnicodeEscape(std::string& output)
    {
        std::uint32_t first = 0;
        if (!readHex4(first))
            return fail("invalid JSON unicode escape");

        std::uint32_t codePoint = first;
        if (first >= 0xD800u && first <= 0xDBFFu)
        {
            if (pos_ + 2 > text_.size() ||
                text_[pos_] != '\\' || text_[pos_ + 1] != 'u')
            {
                return fail("JSON high surrogate is missing low surrogate");
            }

            pos_ += 2;
            std::uint32_t second = 0;
            if (!readHex4(second) ||
                second < 0xDC00u || second > 0xDFFFu)
            {
                return fail("invalid JSON low surrogate");
            }

            codePoint =
                0x10000u +
                ((first - 0xD800u) << 10) +
                (second - 0xDC00u);
        }
        else if (first >= 0xDC00u && first <= 0xDFFFu)
        {
            return fail("unexpected JSON low surrogate");
        }

        appendUtf8(codePoint, output);
        return true;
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
        schema != static_cast<double>(InlineEqPreset::kSchemaVersion))
    {
        error = "unsupported preset schema version";
        return false;
    }
    preset.schema = InlineEqPreset::kSchemaVersion;

    if (!stringValue(root, "name", preset.name, error) ||
        !stringValue(root, "description", preset.description, error))
    {
        return false;
    }

    const JsonValue* channels = member(root, "channels");
    if (!channels || channels->type != JsonValue::Type::Array ||
        channels->array.size() != 2)
    {
        error = "schema 1 channels must contain exactly two output indices";
        return false;
    }

    for (std::size_t i = 0; i < 2; ++i)
    {
        const JsonValue& channel = channels->array[i];
        if (channel.type != JsonValue::Type::Number ||
            !std::isfinite(channel.number) ||
            std::floor(channel.number) != channel.number ||
            channel.number < 0.0 ||
            channel.number > static_cast<double>(LONG_MAX))
        {
            error = "schema 1 channel indices must be non-negative integers";
            return false;
        }
        preset.channels[i] = static_cast<long>(channel.number);
    }

    if (!numberValue(root, "preampDb", preset.preampDb, error))
        return false;

    const JsonValue* filters = member(root, "filters");
    if (!filters || filters->type != JsonValue::Type::Array)
    {
        error = "schema 1 filters must be an array";
        return false;
    }

    preset.filters.clear();
    preset.filters.reserve(filters->array.size());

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

        InlineEqPreset::FilterDefinition target{};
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

        preset.filters.push_back(target);
    }

    return InlineEqPreset::validatePresetDefinition(preset, error);
}


std::string jsonEscape(
    const std::string& value)
{
    static constexpr char kHex[] = "0123456789ABCDEF";

    std::string escaped;
    escaped.reserve(value.size() + 8);

    for (const unsigned char byte : value)
    {
        switch (byte)
        {
        case '"': escaped += "\\\""; break;
        case '\\': escaped += "\\\\"; break;
        case '\b': escaped += "\\b"; break;
        case '\f': escaped += "\\f"; break;
        case '\n': escaped += "\\n"; break;
        case '\r': escaped += "\\r"; break;
        case '\t': escaped += "\\t"; break;
        default:
            if (byte < 0x20)
            {
                escaped += "\\u00";
                escaped.push_back(kHex[(byte >> 4) & 0x0F]);
                escaped.push_back(kHex[byte & 0x0F]);
            }
            else
            {
                escaped.push_back(static_cast<char>(byte));
            }
            break;
        }
    }

    return escaped;
}

bool jsonNumber(
    double value,
    std::string& text)
{
    if (!std::isfinite(value))
        return false;

    if (value == 0.0)
    {
        text = "0";
        return true;
    }

    char buffer[128]{};
    const auto result =
        std::to_chars(
            std::begin(buffer),
            std::end(buffer),
            value,
            std::chars_format::general);

    if (result.ec != std::errc{})
        return false;

    text.assign(
        buffer,
        result.ptr);

    return true;
}

bool writeWholeFileAtomically(
    const std::wstring& path,
    const std::string& text,
    std::string& error)
{
    if (path.empty())
    {
        error = "preset save path is empty";
        return false;
    }

    if (text.empty() ||
        text.size() > 1024 * 1024)
    {
        error = "serialized preset size is invalid";
        return false;
    }

    const DWORD processId =
        GetCurrentProcessId();

    std::wstring tempPath;
    HANDLE file =
        INVALID_HANDLE_VALUE;

    for (int attempt = 0;
         attempt < 32;
         ++attempt)
    {
        tempPath =
            path +
            L".tmp." +
            std::to_wstring(processId) +
            L"." +
            std::to_wstring(attempt);

        file =
            CreateFileW(
                tempPath.c_str(),
                GENERIC_WRITE,
                0,
                nullptr,
                CREATE_NEW,
                FILE_ATTRIBUTE_NORMAL,
                nullptr);

        if (file != INVALID_HANDLE_VALUE)
            break;

        if (GetLastError() != ERROR_FILE_EXISTS)
        {
            error = "preset temporary file could not be created";
            return false;
        }
    }

    if (file == INVALID_HANDLE_VALUE)
    {
        error = "preset temporary file name could not be allocated";
        return false;
    }

    DWORD written = 0;
    const BOOL writeOk =
        WriteFile(
            file,
            text.data(),
            static_cast<DWORD>(text.size()),
            &written,
            nullptr);

    const BOOL flushOk =
        writeOk &&
        written ==
            static_cast<DWORD>(
                text.size()) &&
        FlushFileBuffers(file);

    CloseHandle(file);

    if (!flushOk)
    {
        DeleteFileW(tempPath.c_str());
        error = "preset file could not be written completely";
        return false;
    }

    if (!MoveFileExW(
            tempPath.c_str(),
            path.c_str(),
            MOVEFILE_REPLACE_EXISTING |
                MOVEFILE_WRITE_THROUGH))
    {
        DeleteFileW(tempPath.c_str());
        error = "preset file could not replace the destination";
        return false;
    }

    error.clear();
    return true;
}

} // namespace

namespace InlineEqPreset
{
bool validatePresetDefinition(
    const PresetDefinition& preset,
    std::string& error)
{
    if (preset.schema != kSchemaVersion)
    {
        error = "unsupported preset schema version";
        return false;
    }

    if (preset.name.empty())
    {
        error = "preset name must be non-empty";
        return false;
    }

    if (preset.description.empty())
    {
        error = "preset description must be non-empty";
        return false;
    }

    if (preset.channels[0] < 0 || preset.channels[1] < 0)
    {
        error = "schema 1 channel indices must be non-negative integers";
        return false;
    }

    if (preset.channels[0] == preset.channels[1])
    {
        error = "schema 1 channel indices must be distinct";
        return false;
    }

    if (!std::isfinite(preset.preampDb) ||
        preset.preampDb < -120.0 || preset.preampDb > 24.0)
    {
        error = "preampDb is outside the accepted schema-1 range";
        return false;
    }

    for (std::size_t i = 0; i < preset.filters.size(); ++i)
    {
        const FilterDefinition& filter = preset.filters[i];

        switch (filter.type)
        {
        case FilterType::Peaking:
        case FilterType::LowShelf:
        case FilterType::HighShelf:
            break;
        default:
            error = "unsupported filter type at index " + std::to_string(i);
            return false;
        }

        if (!std::isfinite(filter.frequencyHz) ||
            filter.frequencyHz <= 0.0 || filter.frequencyHz > 100000.0)
        {
            error =
                "filter frequencyHz is outside the accepted schema-1 range";
            return false;
        }

        if (!std::isfinite(filter.gainDb) ||
            filter.gainDb < -60.0 || filter.gainDb > 60.0)
        {
            error = "filter gainDb is outside the accepted schema-1 range";
            return false;
        }

        if (!std::isfinite(filter.q) ||
            filter.q <= 0.0 || filter.q > 100.0)
        {
            error = "filter q is outside the accepted schema-1 range";
            return false;
        }
    }

    error.clear();
    return true;
}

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


bool serializePresetJson(
    const PresetDefinition& preset,
    std::string& json,
    std::string& error)
{
    if (!validatePresetDefinition(
            preset,
            error))
    {
        return false;
    }

    std::string preamp;
    if (!jsonNumber(
            preset.preampDb,
            preamp))
    {
        error = "preampDb could not be serialized";
        return false;
    }

    json.clear();
    json.reserve(
        512 +
        preset.filters.size() * 96);

    json += "{\r\n";
    json += "  \"schema\": ";
    json += std::to_string(preset.schema);
    json += ",\r\n";
    json += "  \"name\": \"";
    json += jsonEscape(preset.name);
    json += "\",\r\n";
    json += "  \"description\": \"";
    json += jsonEscape(preset.description);
    json += "\",\r\n";
    json += "  \"channels\": [";
    json += std::to_string(preset.channels[0]);
    json += ", ";
    json += std::to_string(preset.channels[1]);
    json += "],\r\n";
    json += "  \"preampDb\": ";
    json += preamp;
    json += ",\r\n";
    json += "  \"filters\": [";

    if (!preset.filters.empty())
        json += "\r\n";

    for (std::size_t i = 0;
         i < preset.filters.size();
         ++i)
    {
        const auto& filter =
            preset.filters[i];

        std::string frequency;
        std::string gain;
        std::string q;

        if (!jsonNumber(
                filter.frequencyHz,
                frequency) ||
            !jsonNumber(
                filter.gainDb,
                gain) ||
            !jsonNumber(
                filter.q,
                q))
        {
            error =
                "filter could not be serialized at index " +
                std::to_string(i);
            json.clear();
            return false;
        }

        json += "    {\"type\": \"";
        json += filterTypeName(filter.type);
        json += "\", \"frequencyHz\": ";
        json += frequency;
        json += ", \"gainDb\": ";
        json += gain;
        json += ", \"q\": ";
        json += q;
        json += "}";

        if (i + 1 < preset.filters.size())
            json += ",";

        json += "\r\n";
    }

    json += "  ]\r\n";
    json += "}\r\n";

    error.clear();
    return true;
}

bool savePresetFile(
    const std::wstring& path,
    const PresetDefinition& preset,
    std::string& error)
{
    std::string json;
    if (!serializePresetJson(
            preset,
            json,
            error))
    {
        return false;
    }

    return writeWholeFileAtomically(
        path,
        json,
        error);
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
