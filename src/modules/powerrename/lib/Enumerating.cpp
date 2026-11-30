#include <pch.h>

#include "Enumerating.h"

#include <charconv>
#include <system_error>
#include <common\utils\string_utils.h>

namespace
{
    template<typename T>
    std::optional<T> ParseEnumInteger(const std::wstring& value)
    {
        for (wchar_t ch : value)
        {
            if (ch > 127)
            {
                return std::nullopt;
            }
        }

        const std::string narrow = unwide(value);
        T result{};
        const auto [end, error] = std::from_chars(narrow.data(), narrow.data() + narrow.size(), result);
        if (error != std::errc{} || end != narrow.data() + narrow.size())
        {
            return std::nullopt;
        }
        return result;
    }
}

std::vector<EnumOptions> parseEnumOptions(const std::wstring& replaceWith)
{
    static const std::wregex enumStartRegex(LR"(start=(-?\d+))");
    static const std::wregex enumIncrementRegex(LR"(increment=(-?\d+))");
    static const std::wregex enumPaddingRegex(LR"(padding=(\d+))");

    std::vector<EnumOptions> options;
    std::wregex enumGroupRegex(LR"(\$\{.*?\})");
    for (std::wsregex_iterator i{ begin(replaceWith), end(replaceWith), enumGroupRegex }, end; i != end; ++i)
    {
        std::wsmatch match = *i;
        std::wstring matchString = match.str();

        EnumOptions option;
        option.replaceStrSpan.offset = match.position();
        option.replaceStrSpan.length = match.length();

        std::wsmatch subMatch;
        if (std::regex_search(matchString, subMatch, enumStartRegex))
        {
            option.start = ParseEnumInteger<int>(subMatch[1].str());
        }
        if (std::regex_search(matchString, subMatch, enumIncrementRegex))
        {
            option.increment = ParseEnumInteger<int>(subMatch[1].str());
        }
        if (std::regex_search(matchString, subMatch, enumPaddingRegex))
        {
            option.padding = ParseEnumInteger<uint32_t>(subMatch[1].str());
        }

        options.emplace_back(std::move(option));
    }

    return options;
}
