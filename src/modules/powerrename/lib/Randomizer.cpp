#include "pch.h"

#include "Randomizer.h"

#include <string_view>

namespace
{
    constexpr int MaxRandomTokenLength = 255;

    std::optional<int> ParseRandomLength(std::wstring_view text)
    {
        if (text.empty())
        {
            return std::nullopt;
        }

        int length = 0;
        for (const wchar_t ch : text)
        {
            if (ch < L'0' || ch > L'9')
            {
                return std::nullopt;
            }
            const int digit = ch - L'0';
            if (length > (MaxRandomTokenLength - digit) / 10)
            {
                return std::nullopt;
            }
            length = length * 10 + digit;
        }

        if (length == 0)
        {
            return std::nullopt;
        }
        return length;
    }
}

std::vector<RandomizerOptions> parseRandomizerOptions(const std::wstring& replaceWith)
{
    static const std::wregex randGroupRegex(LR"(\$\{.*?\})");
    std::vector<RandomizerOptions> options;

    for (std::wsregex_iterator i{ begin(replaceWith), end(replaceWith), randGroupRegex }, end; i != end; ++i)
    {
        const auto& match = *i;
        const std::wstring group = match.str();
        const std::wstring_view token{ group.data() + 2, group.size() - 3 };
        RandomizerOptions option;
        option.replaceStrSpan.offset = match.position();
        option.replaceStrSpan.length = match.length();

        if (token == L"ruuidv4")
        {
            option.uuid = true;
        }
        else
        {
            auto parseCategory = [&](std::wstring_view prefix, std::optional<boolean>& category) {
                if (!token.starts_with(prefix))
                {
                    return false;
                }
                const auto length = ParseRandomLength(token.substr(prefix.size()));
                if (!length)
                {
                    return false;
                }
                option.length = *length;
                category = true;
                return true;
            };

            if (!parseCategory(L"rstringalnum=", option.alnum) &&
                !parseCategory(L"rstringalpha=", option.alpha) &&
                !parseCategory(L"rstringdigit=", option.digit))
            {
                continue;
            }
        }

        options.push_back(option);
    }

    return options;
}
