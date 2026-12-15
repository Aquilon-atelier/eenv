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
// Opt-in reading of an environment file, meant to run a program during
// development without exporting every variable.
//
//     auto settings = eenv::from_env<Settings>(eenv::EnvFile{path});
//
// Each field takes the first value found in: the process environment, the file,
// env::default_value, the member initializer. A variable which is defined but
// empty in the environment still takes precedence over the file.
//
// The file is named by the caller and is never searched for. The process
// environment is never modified.
//
// SYNTAX
// ---------------------------------------------------------------------
//     KEY=value
//     KEY="value"        KEY='value'
//     # comment
//
// - KEY matches [A-Za-z_][A-Za-z0-9_]* and is immediately followed by '='.
// - An unquoted value is trimmed of surrounding spaces and tabs.
// - A quoted value is taken verbatim; only blanks may follow the closing quote.
// - '#' starts a comment only as the first non-blank character of a line. In an
//   unquoted value, '#' after a blank is rejected as ambiguous.
// - There is no escape sequence, substitution, 'export' keyword or multi-line
//   value. An unquoted value ending with a backslash is rejected.
// - A key may appear only once.
//
// As with eenv/settings.hpp, include "eenv/annotations.hpp" (or
// "eenv/eenv.hpp") BEFORE this header to enable annotations.
//

#include <cerrno>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <istream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "eenv/settings.hpp"

namespace eenv {

// Names the environment file read by from_env().
struct EnvFile {
    std::filesystem::path path;
};

// Thrown when an environment file cannot be read or contains an invalid line.
// The message never quotes the content of the file.
class EnvFileError : public std::runtime_error {
  public:
    EnvFileError(const std::filesystem::path &path, std::size_t line, const std::string &reason)
        : std::runtime_error(build_message(path, line, reason)), line_(line) {}

    // 1-based number of the rejected line, or 0 if the error concerns the whole
    // file.
    std::size_t line() const noexcept { return line_; }

  private:
    static std::string build_message(const std::filesystem::path &path, std::size_t line, const std::string &reason) {
        std::string msg = "environment file '" + path.string() + "'";
        if (line != 0) {
            msg += ", line " + std::to_string(line);
        }
        return msg + ": " + reason;
    }

    std::size_t line_;
};

namespace detail {

struct EnvFileEntry {
    std::string key;
    std::string value;
    std::size_t line;
};

inline constexpr std::string_view env_file_blanks = " \t";

inline bool is_env_file_key(std::string_view key) {
    const auto is_letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; };
    if (key.empty() || !is_letter(key.front())) {
        return false;
    }
    for (const char c : key) {
        if (!is_letter(c) && !(c >= '0' && c <= '9')) {
            return false;
        }
    }
    return true;
}

// ASCII case-insensitive comparison of two variable names.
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

// Decodes the text following '='.
inline std::string parse_env_file_value(std::string_view text, const std::filesystem::path &path, std::size_t line) {
    const auto first = text.find_first_not_of(env_file_blanks);
    if (first == std::string_view::npos) {
        return {};
    }
    const bool leading_blank = first != 0;
    text.remove_prefix(first);

    const char quote = text.front();
    if (quote == '"' || quote == '\'') {
        const auto closing = text.find(quote, 1);
        if (closing == std::string_view::npos) {
            throw EnvFileError(path, line, "unterminated quoted value");
        }
        if (text.find_first_not_of(env_file_blanks, closing + 1) != std::string_view::npos) {
            throw EnvFileError(path, line, "unexpected characters after the closing quote");
        }
        return std::string(text.substr(1, closing - 1));
    }

    text = text.substr(0, text.find_last_not_of(env_file_blanks) + 1);

    bool after_blank = leading_blank;
    for (const char c : text) {
        if (c == '#' && after_blank) {
            throw EnvFileError(path, line, "'#' after a blank is ambiguous, quote the value");
        }
        after_blank = env_file_blanks.find(c) != std::string_view::npos;
    }
    if (text.back() == '\\') {
        throw EnvFileError(path, line, "line continuation is not supported");
    }
    return std::string(text);
}

inline std::vector<EnvFileEntry> parse_env_file(std::istream &input, const std::filesystem::path &path) {
    std::vector<EnvFileEntry> entries;
    std::string buffer;

    for (std::size_t line = 1; std::getline(input, buffer); ++line) {
        std::string_view text(buffer);
        if (line == 1 && text.starts_with("\xEF\xBB\xBF")) {
            text.remove_prefix(3);
        }
        if (text.ends_with('\r')) {
            text.remove_suffix(1);
        }
        if (text.find('\0') != std::string_view::npos) {
            throw EnvFileError(path, line, "NUL character");
        }

        const auto first = text.find_first_not_of(env_file_blanks);
        if (first == std::string_view::npos || text[first] == '#') {
            continue;
        }
        text.remove_prefix(first);

        const auto separator = text.find('=');
        if (separator == std::string_view::npos) {
            throw EnvFileError(path, line, "expected KEY=value");
        }
        const std::string_view key = text.substr(0, separator);
        if (!is_env_file_key(key)) {
            throw EnvFileError(path, line, "invalid key");
        }
        for (const auto &entry : entries) {
            if (entry.key == key) {
                throw EnvFileError(path, line, "key already defined at line " + std::to_string(entry.line));
            }
        }

        entries.push_back(
            EnvFileEntry{std::string(key), parse_env_file_value(text.substr(separator + 1), path, line), line});
    }

    if (input.bad()) {
        throw EnvFileError(path, 0, "read error");
    }
    return entries;
}

inline std::vector<EnvFileEntry> read_env_file(const std::filesystem::path &path) {
    std::error_code ec;
    if (std::filesystem::is_directory(path, ec)) {
        throw EnvFileError(path, 0, "is a directory");
    }
    errno = 0;
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        const int error = errno;
        throw EnvFileError(path, 0, "cannot open: " + std::generic_category().message(error));
    }
    return parse_env_file(input, path);
}

// Returns the value of `name`. Throws ConversionError if a case-insensitive
// name matches several keys.
inline std::optional<std::string> find_in_env_file(const std::vector<EnvFileEntry> &entries, std::string_view name,
                                                   bool case_sensitive) {
    const EnvFileEntry *found = nullptr;
    for (const auto &entry : entries) {
        if (case_sensitive ? entry.key != name : !equals_ignoring_case(entry.key, name)) {
            continue;
        }
        if (found != nullptr) {
            throw ConversionError("ambiguous in environment file: keys at lines " + std::to_string(found->line) +
                                  " and " + std::to_string(entry.line) + " differ only by case");
        }
        found = &entry;
    }
    if (found == nullptr) {
        return std::nullopt;
    }
    return found->value;
}

} // namespace detail

// Same as from_env<T>(), reading from `file` the variables absent from the
// environment.
//
// The whole file is validated before any field is loaded: throws EnvFileError
// if it cannot be read or is malformed, SettingsError as from_env<T>() does.
template <typename T> T from_env(const EnvFile &file) {
    const auto entries = detail::read_env_file(file.path);
    return detail::load_settings<T>([&entries](const std::string &name, bool case_sensitive) {
        return detail::find_in_env_file(entries, name, case_sensitive);
    });
}

} // namespace eenv
