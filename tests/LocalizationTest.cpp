#include "doctest.h"
#include "Tools/nlohmann/json.hpp"

#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <string_view>

namespace
{
    namespace fs = std::filesystem;
    const fs::path root = fs::path(__FILE__).parent_path().parent_path();

    struct LocalizationKeys
    {
        std::map<std::string, std::set<std::string>> locales;
        std::set<std::string> defined;
        std::set<std::string> used;
    };

    void ReadLocales(LocalizationKeys &keys)
    {
        for (const fs::directory_entry &entry : fs::directory_iterator(root / "localization"))
        {
            if (!entry.is_regular_file() || entry.path().extension() != ".json")
                continue;

            const std::string file = entry.path().filename().string();
            CAPTURE(file);
            std::ifstream input(entry.path());
            REQUIRE(input.is_open());
            const nlohmann::json data = nlohmann::json::parse(input, nullptr, false);
            REQUIRE(data.is_object());
            REQUIRE_FALSE(data.empty());
            for (const auto &[key, value] : data.items())
            {
                CHECK_MESSAGE(value.is_string(), file << " has a non-string value for " << key);
                keys.locales[file].insert(key);
                keys.defined.insert(key);
            }
        }
        REQUIRE_FALSE(keys.locales.empty());
    }

    void CollectKeys(std::string_view source, std::set<std::string> &used)
    {
        // Only the first argument is a key. Conditional expressions can contain several keys.
        bool readingKey = false;
        for (size_t i = 0; i < source.size(); ++i)
        {
            if (source[i] == '/' && i + 1 < source.size() && (source[i + 1] == '/' || source[i + 1] == '*'))
            {
                const bool block = source[i + 1] == '*';
                i = source.find(block ? "*/" : "\n", i + 2);
                if (i == source.npos)
                    return;
                if (block)
                    ++i;
            }
            else if (source[i] == '"')
            {
                const size_t start = i;
                while (++i < source.size() && source[i] != '"')
                    if (source[i] == '\\')
                        ++i;
                if (readingKey && start && source[start - 1] == 'L')
                    used.emplace(source.substr(start + 1, i - start - 1));
            }
            else if (source.substr(i, 10) == "setStatus(")
            {
                // The second argument is a translation key; an empty key completes the active step.
                const size_t comma = source.find_first_of(",)", i + 10);
                if (comma != source.npos && source[comma] == ',')
                {
                    i = comma;
                    const size_t key = source.find_first_not_of(" \t\r\n", comma + 1);
                    readingKey = key != source.npos && source.substr(key, 3) != "L\"\"";
                }
            }
            else if (source[i] == 'T' && source.substr(i, 9) == "Translate")
            {
                size_t next = i + 9;
                if (next < source.size() && source[next] == 'F')
                    ++next;
                next = source.find_first_not_of(" \t\r\n", next);
                readingKey = next != source.npos && source[next] == '(';
            }
            else if (source[i] == ',' || source[i] == ')' || source[i] == ';')
                readingKey = false;
        }
    }

    void ReadSourceKeys(LocalizationKeys &keys)
    {
        for (const fs::directory_entry &entry : fs::recursive_directory_iterator(root / "src"))
        {
            const fs::path extension = entry.path().extension();
            if (extension != ".cpp" && extension != ".hpp" && extension != ".h" && extension != ".tpp")
                continue;

            std::ifstream input(entry.path());
            REQUIRE_MESSAGE(input.is_open(), "Cannot read " << entry.path().string());
            std::ostringstream buffer;
            buffer << input.rdbuf();
            const std::string source = buffer.str();
            if (source.find("Translate") != std::string::npos || source.find("setStatus(") != std::string::npos)
                CollectKeys(source, keys.used);
        }
        // EnumerateLocales reads this metadata directly from the JSON map.
        keys.used.insert("language");
    }

    const LocalizationKeys &GetKeys()
    {
        static const LocalizationKeys keys = [] {
            LocalizationKeys result;
            ReadLocales(result);
            ReadSourceKeys(result);
            return result;
        }();
        return keys;
    }
}

TEST_CASE("Every locale contains all localization keys")
{
    const LocalizationKeys &keys = GetKeys();
    std::set<std::string> expected = keys.defined;
    expected.insert(keys.used.begin(), keys.used.end());
    for (const auto &[file, present] : keys.locales)
        for (const std::string &key : expected)
            CHECK_MESSAGE(present.count(key) != 0, file << " is missing key: " << key);
}

TEST_CASE("Every localization key is used")
{
    const LocalizationKeys &keys = GetKeys();
    for (const std::string &key : keys.defined)
        CHECK_MESSAGE(keys.used.count(key) != 0, "Unused localization key: " << key);
}
