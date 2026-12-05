#include "EqApoText.h"

#include <charconv>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace
{
constexpr std::size_t kMaxTextBytes = 1024u * 1024u;

std::string_view trim(std::string_view value)
{
    while (!value.empty() &&
           (value.front() == ' ' || value.front() == '\t'))
    {
        value.remove_prefix(1);
    }

    while (!value.empty() &&
           (value.back() == ' ' || value.back() == '\t'))
    {
        value.remove_suffix(1);
    }

    return value;
}

std::vector<std::string_view> splitWhitespace(std::string_view value)
{
    std::vector<std::string_view> tokens;

    std::size_t pos = 0;
    while (pos < value.size())
    {
        while (pos < value.size() &&
               (value[pos] == ' ' || value[pos] == '\t'))
        {
            ++pos;
        }

        if (pos == value.size())
            break;

        const std::size_t start = pos;
        while (pos < value.size() &&
               value[pos] != ' ' && value[pos] != '\t')
        {
            ++pos;
        }

        tokens.push_back(value.substr(start, pos - start));
    }

    return tokens;
}

bool parseFiniteDouble(std::string_view token, double& value)
{
    if (token.empty())
        return false;

    if (token.front() == '+')
    {
        token.remove_prefix(1);
        if (token.empty())
            return false;
    }

    const char* first = token.data();
    const char* last = token.data() + token.size();

    double parsed = 0.0;
    const auto result =
        std::from_chars(first, last, parsed, std::chars_format::general);

    if (result.ec != std::errc{} || result.ptr != last ||
        !std::isfinite(parsed))
    {
        return false;
    }

    value = parsed;
    return true;
}

bool parseUnsignedInteger(std::string_view token)
{
    if (token.empty())
        return false;

    unsigned long long value = 0;
    const char* first = token.data();
    const char* last = token.data() + token.size();

    const auto result = std::from_chars(first, last, value, 10);
    return result.ec == std::errc{} && result.ptr == last;
}

bool isFilterCommand(std::string_view command)
{
    const std::vector<std::string_view> tokens = splitWhitespace(command);

    if (tokens.size() == 1)
        return tokens[0] == "Filter";

    if (tokens.size() == 2)
        return tokens[0] == "Filter" && parseUnsignedInteger(tokens[1]);

    return false;
}

bool failLine(
    std::string& error,
    std::size_t lineNumber,
    const char* message)
{
    error = "line ";
    error += std::to_string(lineNumber);
    error += ": ";
    error += message;
    return false;
}

bool parsePreamp(
    std::string_view parameters,
    double& preampDb,
    std::string& error,
    std::size_t lineNumber)
{
    const std::vector<std::string_view> tokens =
        splitWhitespace(parameters);

    if (tokens.size() != 2 || tokens[1] != "dB")
    {
        return failLine(
            error,
            lineNumber,
            "Preamp syntax must be '<value> dB'");
    }

    if (!parseFiniteDouble(tokens[0], preampDb))
    {
        return failLine(
            error,
            lineNumber,
            "Preamp value is not a finite number");
    }

    return true;
}

bool parseFilter(
    std::string_view parameters,
    InlineEqPreset::FilterDefinition& filter,
    std::string& error,
    std::size_t lineNumber)
{
    const std::vector<std::string_view> tokens =
        splitWhitespace(parameters);

    if (tokens.size() != 10 ||
        tokens[0] != "ON" ||
        tokens[2] != "Fc" ||
        tokens[4] != "Hz" ||
        tokens[5] != "Gain" ||
        tokens[7] != "dB" ||
        tokens[8] != "Q")
    {
        return failLine(
            error,
            lineNumber,
            "Filter must use 'ON <PK|LSC|HSC> Fc <Hz> Hz Gain <dB> dB Q <Q>'");
    }

    if (tokens[1] == "PK")
        filter.type = InlineEqPreset::FilterType::Peaking;
    else if (tokens[1] == "LSC")
        filter.type = InlineEqPreset::FilterType::LowShelf;
    else if (tokens[1] == "HSC")
        filter.type = InlineEqPreset::FilterType::HighShelf;
    else
    {
        return failLine(
            error,
            lineNumber,
            "unsupported Equalizer APO filter type");
    }

    if (!parseFiniteDouble(tokens[3], filter.frequencyHz) ||
        !parseFiniteDouble(tokens[6], filter.gainDb) ||
        !parseFiniteDouble(tokens[9], filter.q))
    {
        return failLine(
            error,
            lineNumber,
            "Filter frequency/gain/Q must be finite numbers");
    }

    return true;
}

bool appendNumber(double value, std::string& output)
{
    if (value == 0.0)
        value = 0.0;

    char buffer[128]{};
    const auto result =
        std::to_chars(buffer, buffer + sizeof(buffer), value);

    if (result.ec != std::errc{})
        return false;

    output.append(buffer, result.ptr);
    return true;
}
} // namespace

namespace InlineEqEqApo
{
bool importText(
    std::string_view text,
    const ImportContext& context,
    InlineEqPreset::PresetDefinition& preset,
    std::string& error)
{
    if (text.size() > kMaxTextBytes)
    {
        error = "Equalizer APO text exceeds 1 MiB";
        return false;
    }

    if (text.size() >= 3 &&
        static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB &&
        static_cast<unsigned char>(text[2]) == 0xBF)
    {
        text.remove_prefix(3);
    }

    InlineEqPreset::PresetDefinition candidate;
    candidate.schema = InlineEqPreset::kSchemaVersion;
    candidate.name = context.name;
    candidate.description = context.description;
    candidate.channels = context.channels;
    candidate.preampDb = 0.0;

    bool preampSeen = false;
    std::size_t lineNumber = 0;
    std::size_t offset = 0;

    while (offset <= text.size())
    {
        ++lineNumber;

        const std::size_t end = text.find('\n', offset);
        std::string_view line =
            end == std::string_view::npos
                ? text.substr(offset)
                : text.substr(offset, end - offset);

        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);

        line = trim(line);

        if (!line.empty() && line.front() != '#')
        {
            const std::size_t colon = line.find(':');
            if (colon == std::string_view::npos)
            {
                return failLine(
                    error,
                    lineNumber,
                    "expected Equalizer APO 'Command: Parameters' line");
            }

            const std::string_view command = trim(line.substr(0, colon));
            const std::string_view parameters =
                trim(line.substr(colon + 1));

            if (command == "Preamp")
            {
                if (preampSeen)
                {
                    return failLine(
                        error,
                        lineNumber,
                        "multiple Preamp commands are not supported");
                }

                if (!parsePreamp(
                        parameters,
                        candidate.preampDb,
                        error,
                        lineNumber))
                {
                    return false;
                }

                preampSeen = true;
            }
            else if (isFilterCommand(command))
            {
                InlineEqPreset::FilterDefinition filter;
                if (!parseFilter(parameters, filter, error, lineNumber))
                    return false;

                candidate.filters.push_back(filter);
            }
            else
            {
                return failLine(
                    error,
                    lineNumber,
                    "unsupported Equalizer APO command");
            }
        }

        if (end == std::string_view::npos)
            break;

        offset = end + 1;
    }

    if (!InlineEqPreset::validatePresetDefinition(candidate, error))
        return false;

    candidate.sourcePath.clear();
    candidate.sourceFnv1a64 = 0;

    preset = std::move(candidate);
    error.clear();
    return true;
}

bool exportText(
    const InlineEqPreset::PresetDefinition& preset,
    std::string& text,
    std::string& error)
{
    if (!InlineEqPreset::validatePresetDefinition(preset, error))
        return false;

    std::string output;
    output.reserve(64 + preset.filters.size() * 96);

    output += "Preamp: ";
    if (!appendNumber(preset.preampDb, output))
    {
        error = "could not format preamp value";
        return false;
    }
    output += " dB\n";

    for (std::size_t i = 0; i < preset.filters.size(); ++i)
    {
        const InlineEqPreset::FilterDefinition& filter = preset.filters[i];

        output += "Filter ";
        output += std::to_string(i + 1);
        output += ": ON ";
        output += InlineEqPreset::filterTypeName(filter.type);
        output += " Fc ";

        if (!appendNumber(filter.frequencyHz, output))
        {
            error = "could not format filter frequency";
            return false;
        }

        output += " Hz Gain ";
        if (!appendNumber(filter.gainDb, output))
        {
            error = "could not format filter gain";
            return false;
        }

        output += " dB Q ";
        if (!appendNumber(filter.q, output))
        {
            error = "could not format filter Q";
            return false;
        }

        output += '\n';
    }

    text = std::move(output);
    error.clear();
    return true;
}
} // namespace InlineEqEqApo
