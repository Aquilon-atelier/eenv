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

#pragma once

//
// Type-directed conversion from a raw environment-variable string to a
// scalar C++ value. Every converter is "fail loud": ambiguous or partial
// parses (e.g. atoi("bonjour") == 0) are rejected rather than silently
// coerced.
//
// Unsupported types are a compile error (primary template left
// undefined) rather than a silent no-op, so adding a new field type to a
// Settings struct without teaching env_settings how to parse it fails at
// build time, not at runtime.
//
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <meta>
#include <optional>
#include <ratio>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>

#include "eenv/errors.hpp"

namespace eenv {

// consteval-safe integer-to-string. std::to_string is not constexpr, even
// under GCC 16 / C++26 libstdc++, so anything that needs to format a
// number inside a consteval context (compile-time diagnostics, static
// assertions on default values, etc.) should reach for this instead of
// std::to_string. Runtime-only code (like Range::set below) can still use
// std::to_string directly -- this helper only exists for the consteval
// case.
constexpr std::string to_chars_string(long long value) {
    char buf[32];
    auto res = std::to_chars(buf, buf + sizeof(buf), value);
    return std::string(buf, res.ptr);
}

namespace detail {

// ASCII case-insensitive comparison, independent of the locale.
inline bool equals_ignoring_case(std::string_view lhs, std::string_view rhs) {
    const auto lower = [](char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; };
    if (lhs.size() != rhs.size()) {
        return false;
    }
    for (std::size_t i = 0; i < lhs.size(); ++i) {
        if (lower(lhs[i]) != lower(rhs[i])) {
            return false;
        }
    }
    return true;
}

// A scoped enumeration with at least one enumerator. std::byte has none and is
// therefore excluded.
template <typename T>
concept NamedEnum = std::is_scoped_enum_v<T> && !std::meta::enumerators_of(^^T).empty();

} // namespace detail

// Primary template: intentionally undefined. Specialize for each
// supported field type.
template <typename T> struct Converter;

template <> struct Converter<std::string> {
    static std::string convert([[maybe_unused]] std::string_view field, std::string_view raw) {
        return std::string(raw);
    }
};

template <typename T>
    requires std::integral<T> && (!std::same_as<T, bool>)
struct Converter<T> {
    static T convert([[maybe_unused]] std::string_view field, std::string_view raw) {
        T value{};
        const auto *begin = raw.data();
        const auto *end = raw.data() + raw.size();
        auto [ptr, ec] = std::from_chars(begin, end, value);
        if (ec != std::errc{} || ptr != end) {
            throw ConversionError("cannot convert '" + std::string(raw) + "' to an integral value");
        }
        return value;
    }
};

template <> struct Converter<double> {
    static double convert([[maybe_unused]] std::string_view field, std::string_view raw) {
        double value{};
        const auto *begin = raw.data();
        const auto *end = raw.data() + raw.size();
        auto [ptr, ec] = std::from_chars(begin, end, value);
        if (ec != std::errc{} || ptr != end) {
            throw ConversionError("cannot convert '" + std::string(raw) + "' to double");
        }
        return value;
    }
};

template <> struct Converter<float> {
    static float convert([[maybe_unused]] std::string_view field, std::string_view raw) {
        float value{};
        const auto *begin = raw.data();
        const auto *end = raw.data() + raw.size();
        auto [ptr, ec] = std::from_chars(begin, end, value);
        if (ec != std::errc{} || ptr != end) {
            throw ConversionError("cannot convert '" + std::string(raw) + "' to float");
        }
        return value;
    }
};

template <> struct Converter<bool> {
    static bool convert([[maybe_unused]] std::string_view field, std::string_view raw) {
        std::string lower(raw);
        std::ranges::transform(lower, lower.begin(), [](unsigned char c) { return std::tolower(c); });
        if (lower == "1" || lower == "true" || lower == "yes" || lower == "on") {
            return true;
        }
        if (lower == "0" || lower == "false" || lower == "no" || lower == "off") {
            return false;
        }
        throw ConversionError("cannot convert '" + std::string(raw) + "' to bool");
    }
};

// Durations are a count immediately followed by a unit: ns, us, ms, s, min, h
// or d, as in "250ms". The unit is mandatory and case-sensitive.
//
// With an integral representation, the count is an integer and the value must be
// exactly representable in the target period: nothing is truncated or rounded.
// With a floating-point representation, the count may have a decimal part.
template <typename Rep, typename Period>
    requires(std::integral<Rep> && !std::same_as<Rep, bool>) || std::floating_point<Rep>
struct Converter<std::chrono::duration<Rep, Period>> {
    using Duration = std::chrono::duration<Rep, Period>;

    static Duration convert([[maybe_unused]] std::string_view field, std::string_view raw) {
        const auto split = raw.find_first_of("abcdefghijklmnopqrstuvwxyz");
        if (split == std::string_view::npos) {
            fail(raw, "missing unit, expected one of: ns, us, ms, s, min, h, d");
        }
        const std::string_view count = raw.substr(0, split);
        const std::string_view unit = raw.substr(split);

        if (unit == "ns") {
            return scale<std::nano>(count, raw);
        }
        if (unit == "us") {
            return scale<std::micro>(count, raw);
        }
        if (unit == "ms") {
            return scale<std::milli>(count, raw);
        }
        if (unit == "s") {
            return scale<std::ratio<1>>(count, raw);
        }
        if (unit == "min") {
            return scale<std::chrono::minutes::period>(count, raw);
        }
        if (unit == "h") {
            return scale<std::chrono::hours::period>(count, raw);
        }
        if (unit == "d") {
            return scale<std::ratio<86400>>(count, raw);
        }
        fail(raw, "unknown unit, expected one of: ns, us, ms, s, min, h, d");
    }

  private:
    [[noreturn]] static void fail(std::string_view raw, std::string_view reason) {
        throw ConversionError("cannot convert '" + std::string(raw) + "' to a duration: " + std::string(reason));
    }

    // Converts `count`, expressed in Unit, to the target period.
    template <typename Unit> static Duration scale(std::string_view count, std::string_view raw) {
        // Target ticks per Unit, as a reduced fraction.
        using Factor = std::ratio_divide<Unit, Period>;
        using Count = std::conditional_t<std::floating_point<Rep>, Rep, std::intmax_t>;

        Count value{};
        const auto *end = count.data() + count.size();
        const auto [ptr, ec] = std::from_chars(count.data(), end, value);
        if (ec == std::errc::result_out_of_range) {
            fail(raw, "value out of range");
        }
        if (ec != std::errc{} || ptr != end) {
            fail(raw, "invalid number");
        }

        if constexpr (std::floating_point<Rep>) {
            const Rep ticks = value * static_cast<Rep>(Factor::num) / static_cast<Rep>(Factor::den);
            if (!std::isfinite(ticks)) {
                fail(raw, "value out of range");
            }
            return Duration{ticks};
        } else {
            // The fraction is reduced: the result is whole only if the count is
            // a multiple of the denominator.
            if (value % Factor::den != 0) {
                fail(raw, "value would lose precision");
            }
            Rep ticks{};
            if (__builtin_mul_overflow(value / Factor::den, Factor::num, &ticks)) {
                fail(raw, "value out of range");
            }
            return Duration{ticks};
        }
    }
};

template <> struct Converter<std::filesystem::path> {
    static std::filesystem::path convert([[maybe_unused]] std::string_view field, std::string_view raw) {
        return std::filesystem::path(std::string(raw));
    }
};

// Scoped enumerations are read by enumerator name. The name matching exactly
// wins; otherwise the case is ignored, provided that all the names matching this
// way denote the same value. Numeric values are not accepted.
template <detail::NamedEnum T> struct Converter<T> {
    static T convert([[maybe_unused]] std::string_view field, std::string_view raw) {
        static constexpr auto enumerators = std::define_static_array(std::meta::enumerators_of(^^T));

        std::optional<T> match;
        bool ambiguous = false;
        std::string expected;

        template for (constexpr auto enumerator : enumerators) {
            constexpr std::string_view name = std::meta::identifier_of(enumerator);
            if (raw == name) {
                return [:enumerator:];
            }
            if (detail::equals_ignoring_case(raw, name)) {
                ambiguous = ambiguous || (match && *match != [:enumerator:]);
                match = [:enumerator:];
            }
            if (!expected.empty()) {
                expected += ", ";
            }
            expected += name;
        }

        if (match && !ambiguous) {
            return *match;
        }
        throw ConversionError("cannot convert '" + std::string(raw) + "' to " +
                              std::string(std::meta::identifier_of(^^T)) + ", expected one of: " + expected);
    }
};

// std::optional<T>: an empty environment variable (VAR=) resets the field
// to nullopt instead of trying to parse an empty string as T. An
// *absent* variable is handled one level up, in from_env, by simply not
// touching the member -- so a defaulted optional stays at its default.
template <typename T> struct Converter<std::optional<T>> {
    static std::optional<T> convert(std::string_view field, std::string_view raw) {
        if (raw.empty()) {
            return std::nullopt;
        }
        return Converter<T>::convert(field, raw);
    }
};

} // namespace eenv
