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

#include <cstdint>
#include <meta>
#include <new>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include "eenv/eenv.hpp"
#include "eenv/secret.hpp"
#include "scoped_env.hpp"

namespace {

// Types served by user-provided converters, one per failure mode.
struct RejectsWithConversionError {};
struct RejectsWithRuntimeError {};
struct RunsOutOfMemory {};

} // namespace

template <> struct eenv::Converter<RejectsWithConversionError> {
    static RejectsWithConversionError convert(std::string_view, std::string_view raw) {
        throw ConversionError("bad token " + std::string(raw));
    }
};

template <> struct eenv::Converter<RejectsWithRuntimeError> {
    static RejectsWithRuntimeError convert(std::string_view, std::string_view raw) {
        throw std::runtime_error("bad token " + std::string(raw));
    }
};

template <> struct eenv::Converter<RunsOutOfMemory> {
    static RunsOutOfMemory convert(std::string_view, std::string_view) { throw std::bad_alloc(); }
};

namespace {

constexpr std::string_view kVariable = "EENV_TEST_SECRET";
constexpr std::string_view kValue = "s3cr3t-4f9a";

template <typename T> struct SecretSettings {
    [[= env::alias{"EENV_TEST_SECRET"}]] eenv::Secret<T> token;
};

struct PlainSettings {
    [[= env::alias{"EENV_TEST_SECRET"}]] int token{};
};

struct PlainCustomSettings {
    [[= env::alias{"EENV_TEST_SECRET"}]] RejectsWithRuntimeError token{};
};

struct DefaultedSettings {
    [[= env::alias{"EENV_TEST_SECRET_UNSET"}, = env::default_value{"s3cr3t-4f9a"}]] eenv::Secret<int> token;
};

template <typename T> consteval const char *type_name() {
    return std::define_static_string(std::meta::display_string_of(^^T));
}

// Loads Settings and checks that the single error names the field and the
// expected type, and that the value appears nowhere.
template <typename Settings, typename Expected> void expect_redacted() {
    static constexpr const char *expected_type = type_name<Expected>();
    try {
        static_cast<void>(eenv::from_env<Settings>());
        FAIL() << "from_env() did not throw";
    } catch (const eenv::SettingsError &e) {
        ASSERT_EQ(e.errors().size(), 1u);
        EXPECT_EQ(e.errors()[0].field, "token");
        EXPECT_EQ(e.errors()[0].message, std::string("cannot convert secret value to ") + expected_type);
        EXPECT_EQ(std::string_view(e.what()).find(kValue), std::string_view::npos) << e.what();
    }
}

template <typename T, typename Expected = T> void expect_redacted_secret() {
    const ScopedEnvVar var{std::string(kVariable), kValue};
    expect_redacted<SecretSettings<T>, Expected>();
}

TEST(SecretRedaction, SignedIntegral) { expect_redacted_secret<int>(); }

TEST(SecretRedaction, UnsignedIntegral) { expect_redacted_secret<std::uint16_t>(); }

TEST(SecretRedaction, Double) { expect_redacted_secret<double>(); }

TEST(SecretRedaction, Float) { expect_redacted_secret<float>(); }

TEST(SecretRedaction, Bool) { expect_redacted_secret<bool>(); }

TEST(SecretRedaction, OptionalReportsInnerType) { expect_redacted_secret<std::optional<int>, int>(); }

TEST(SecretRedaction, CustomConverterConversionError) { expect_redacted_secret<RejectsWithConversionError>(); }

TEST(SecretRedaction, CustomConverterOtherException) { expect_redacted_secret<RejectsWithRuntimeError>(); }

TEST(SecretRedaction, DefaultValue) { expect_redacted<DefaultedSettings, int>(); }

TEST(SecretRedaction, BadAllocPropagates) {
    const ScopedEnvVar var{std::string(kVariable), kValue};
    EXPECT_THROW(static_cast<void>(eenv::from_env<SecretSettings<RunsOutOfMemory>>()), std::bad_alloc);
}

TEST(SecretRedaction, PlainFieldKeepsConverterMessage) {
    const ScopedEnvVar var{std::string(kVariable), kValue};
    try {
        static_cast<void>(eenv::from_env<PlainSettings>());
        FAIL() << "from_env() did not throw";
    } catch (const eenv::SettingsError &e) {
        ASSERT_EQ(e.errors().size(), 1u);
        EXPECT_NE(e.errors()[0].message.find(kValue), std::string::npos);
    }
}

TEST(SecretRedaction, PlainFieldLetsOtherExceptionsPropagate) {
    const ScopedEnvVar var{std::string(kVariable), kValue};
    EXPECT_THROW(static_cast<void>(eenv::from_env<PlainCustomSettings>()), std::runtime_error);
}

} // namespace
