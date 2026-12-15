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

#include <chrono>
#include <cstdint>
#include <optional>
#include <ratio>
#include <string>
#include <string_view>

#include "eenv/eenv.hpp"
#include "eenv/secret.hpp"
#include "scoped_env.hpp"

namespace {

using namespace std::chrono_literals;

template <typename T> T parse(std::string_view raw) { return eenv::Converter<T>::convert("field", raw); }

// Expects `raw` to be rejected for `reason`.
template <typename T> void expect_rejected(std::string_view raw, std::string_view reason) {
    try {
        static_cast<void>(parse<T>(raw));
        FAIL() << "'" << raw << "' was accepted";
    } catch (const eenv::ConversionError &e) {
        EXPECT_NE(std::string_view(e.what()).find(reason), std::string_view::npos) << e.what();
    }
}

struct Settings {
    [[= env::alias{"EENV_TEST_TIMEOUT"}, = env::default_value{"250ms"}]] std::chrono::milliseconds timeout{};
    [[= env::alias{"EENV_TEST_PERIOD"}]] std::optional<std::chrono::seconds> period;
};

struct SecretSettings {
    [[= env::alias{"EENV_TEST_TIMEOUT"}]] eenv::Secret<std::chrono::seconds> delay;
};

TEST(DurationConverter, AcceptsEveryUnit) {
    EXPECT_EQ(parse<std::chrono::nanoseconds>("7ns"), 7ns);
    EXPECT_EQ(parse<std::chrono::nanoseconds>("7us"), 7us);
    EXPECT_EQ(parse<std::chrono::nanoseconds>("7ms"), 7ms);
    EXPECT_EQ(parse<std::chrono::nanoseconds>("7s"), 7s);
    EXPECT_EQ(parse<std::chrono::nanoseconds>("7min"), 7min);
    EXPECT_EQ(parse<std::chrono::nanoseconds>("7h"), 7h);
    EXPECT_EQ(parse<std::chrono::nanoseconds>("7d"), 168h);
}

TEST(DurationConverter, ConvertsWhenExact) {
    EXPECT_EQ(parse<std::chrono::milliseconds>("2000us"), 2ms);
    EXPECT_EQ(parse<std::chrono::minutes>("120s"), 2min);
    EXPECT_EQ(parse<std::chrono::seconds>("-3min"), -180s);
    EXPECT_EQ(parse<std::chrono::seconds>("0s"), 0s);
}

TEST(DurationConverter, SupportsCustomPeriod) {
    using Frames = std::chrono::duration<std::int32_t, std::ratio<1, 60>>;
    EXPECT_EQ(parse<Frames>("500ms").count(), 30);
    expect_rejected<Frames>("1ms", "lose precision");
}

TEST(DurationConverter, RequiresAKnownUnit) {
    for (const std::string_view raw : {"", "0", "30", "5S", "5MS"}) {
        expect_rejected<std::chrono::seconds>(raw, "missing unit");
    }
    for (const std::string_view raw : {"5m", "5sec", "5s ", "1h30min", "1e3s"}) {
        expect_rejected<std::chrono::seconds>(raw, "unknown unit");
    }
}

TEST(DurationConverter, RejectsInvalidNumbers) {
    for (const std::string_view raw : {"ms", " 5s", "5 s", "+5s", "1.5s", "--1s"}) {
        expect_rejected<std::chrono::milliseconds>(raw, "invalid number");
    }
}

TEST(DurationConverter, RejectsPrecisionLoss) {
    expect_rejected<std::chrono::milliseconds>("1500us", "lose precision");
    expect_rejected<std::chrono::minutes>("-90s", "lose precision");
}

TEST(DurationConverter, RejectsOverflow) {
    expect_rejected<std::chrono::seconds>("99999999999999999999s", "out of range");
    expect_rejected<std::chrono::nanoseconds>("9223372036854775807s", "out of range");
    expect_rejected<std::chrono::duration<std::int16_t>>("40000s", "out of range");
    expect_rejected<std::chrono::duration<std::uint32_t>>("-1s", "out of range");
}

TEST(DurationConverter, FloatingRepresentationAcceptsDecimals) {
    using Seconds = std::chrono::duration<double>;
    EXPECT_DOUBLE_EQ(parse<Seconds>("1.5s").count(), 1.5);
    EXPECT_DOUBLE_EQ(parse<Seconds>("250ms").count(), 0.25);
    expect_rejected<Seconds>("infs", "unknown unit");
    expect_rejected<Seconds>("nans", "unknown unit");
    expect_rejected<std::chrono::duration<float, std::nano>>("340000000000000000000000000000000000000d",
                                                            "out of range");
}

TEST(DurationConverter, LoadsDefaultAndOptionalFields) {
    const ScopedEnvVar var{"EENV_TEST_PERIOD", "2min"};
    const auto settings = eenv::from_env<Settings>();
    EXPECT_EQ(settings.timeout, 250ms);
    EXPECT_EQ(settings.period, 120s);
}

TEST(DurationConverter, SecretValueIsRedacted) {
    const ScopedEnvVar var{"EENV_TEST_TIMEOUT", "s3cr3t"};
    try {
        static_cast<void>(eenv::from_env<SecretSettings>());
        FAIL() << "from_env() did not throw";
    } catch (const eenv::SettingsError &e) {
        EXPECT_EQ(std::string_view(e.what()).find("s3cr3t"), std::string_view::npos) << e.what();
    }
}

} // namespace
