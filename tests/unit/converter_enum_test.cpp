//
// Copyright (c) 2026 Sylvain Ladoux
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     https://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//

#include <gtest/gtest.h>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "eenv/eenv.hpp"
#include "eenv/secret.hpp"
#include "scoped_env.hpp"

namespace {

enum class LogLevel { debug, info, Warning };

// Names which differ only by case, and two names for one value.
enum class Mixed { value, Value, on = 7, enabled = 7 };

enum Unscoped { unscoped_value };

template <typename T>
concept Convertible = requires(std::string_view text) { eenv::Converter<T>::convert(text, text); };

static_assert(Convertible<LogLevel>);
static_assert(!Convertible<Unscoped>);
static_assert(!Convertible<std::byte>);

LogLevel level(std::string_view raw) { return eenv::Converter<LogLevel>::convert("field", raw); }
Mixed mixed(std::string_view raw) { return eenv::Converter<Mixed>::convert("field", raw); }

struct Settings {
    [[= env::alias{"EENV_TEST_LEVEL"}, = env::default_value{"info"}]] LogLevel level{LogLevel::debug};
    [[= env::alias{"EENV_TEST_OPTIONAL_LEVEL"}]] std::optional<LogLevel> optional_level;
};

struct SecretSettings {
    [[= env::alias{"EENV_TEST_LEVEL"}]] eenv::Secret<LogLevel> level;
};

TEST(EnumConverter, ParsesEnumeratorNames) {
    EXPECT_EQ(level("debug"), LogLevel::debug);
    EXPECT_EQ(level("info"), LogLevel::info);
    EXPECT_EQ(level("Warning"), LogLevel::Warning);
}

TEST(EnumConverter, IgnoresCase) {
    EXPECT_EQ(level("DEBUG"), LogLevel::debug);
    EXPECT_EQ(level("warning"), LogLevel::Warning);
}

TEST(EnumConverter, ExactNameWinsOverCaseInsensitiveMatch) {
    EXPECT_EQ(mixed("value"), Mixed::value);
    EXPECT_EQ(mixed("Value"), Mixed::Value);
    EXPECT_THROW(mixed("VALUE"), eenv::ConversionError);
}

TEST(EnumConverter, AcceptsEveryNameOfAValue) {
    EXPECT_EQ(mixed("ON"), Mixed::on);
    EXPECT_EQ(mixed("enabled"), Mixed::enabled);
}

TEST(EnumConverter, RejectsNumbersBlanksAndUnknownNames) {
    for (const std::string_view raw : {"0", "", " info", "info ", "trace"}) {
        EXPECT_THROW(level(raw), eenv::ConversionError) << '\'' << raw << '\'';
    }
}

TEST(EnumConverter, ErrorListsExpectedNames) {
    try {
        static_cast<void>(level("trace"));
        FAIL() << "convert() did not throw";
    } catch (const eenv::ConversionError &e) {
        EXPECT_STREQ(e.what(), "cannot convert 'trace' to LogLevel, expected one of: debug, info, Warning");
    }
}

TEST(EnumConverter, LoadsDefaultAndOptionalFields) {
    const ScopedEnvVar var{"EENV_TEST_OPTIONAL_LEVEL", "warning"};
    const auto settings = eenv::from_env<Settings>();
    EXPECT_EQ(settings.level, LogLevel::info);
    EXPECT_EQ(settings.optional_level, LogLevel::Warning);
}

TEST(EnumConverter, SecretValueIsRedacted) {
    const ScopedEnvVar var{"EENV_TEST_LEVEL", "s3cr3t-4f9a"};
    try {
        static_cast<void>(eenv::from_env<SecretSettings>());
        FAIL() << "from_env() did not throw";
    } catch (const eenv::SettingsError &e) {
        EXPECT_EQ(std::string_view(e.what()).find("s3cr3t"), std::string_view::npos) << e.what();
    }
}

} // namespace
