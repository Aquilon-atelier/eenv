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

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>

#include <unistd.h>

#include "eenv/eenv.hpp"
#include "eenv/env_file.hpp"
#include "eenv/secret.hpp"
#include "scoped_env.hpp"

namespace {

// Uniquely named file, removed on destruction.
class TempFile {
  public:
    explicit TempFile(std::string_view content) {
        std::string pattern = (std::filesystem::path(::testing::TempDir()) / "eenv-XXXXXX").string();
        const int fd = ::mkstemp(pattern.data());
        EXPECT_NE(fd, -1);
        ::close(fd);
        path_ = pattern;
        std::ofstream(path_, std::ios::binary) << content;
    }

    ~TempFile() {
        std::error_code ec;
        std::filesystem::remove(path_, ec);
    }

    TempFile(const TempFile &) = delete;
    TempFile &operator=(const TempFile &) = delete;

    eenv::EnvFile env_file() const { return eenv::EnvFile{path_}; }

  private:
    std::filesystem::path path_;
};

struct Settings {
    [[= env::alias{"EENV_FILE_NAME"}]] std::string name{"initial"};
};

struct Defaulted {
    [[= env::alias{"EENV_FILE_NAME"}, = env::default_value{"from-default"}]] std::string name;
};

struct Required {
    [[= env::alias{"EENV_FILE_NAME"}, = env::required]] std::string name;
};

struct CaseSensitive {
    [[= env::alias{"EENV_FILE_NAME"}, = env::case_sensitive]] std::string name{"initial"};
};

struct SecretPin {
    [[= env::alias{"EENV_FILE_PIN"}]] eenv::Secret<int> pin;
};

std::string load_name(std::string_view content) {
    const TempFile file{content};
    return eenv::from_env<Settings>(file.env_file()).name;
}

// Expects `content` to be rejected at `line` without quoting it.
void expect_rejected(std::string_view content, std::size_t line) {
    const TempFile file{content};
    try {
        static_cast<void>(eenv::from_env<Settings>(file.env_file()));
        FAIL() << "from_env() did not throw";
    } catch (const eenv::EnvFileError &e) {
        EXPECT_EQ(e.line(), line) << e.what();
        EXPECT_EQ(std::string_view(e.what()).find("s3cr3t"), std::string_view::npos) << e.what();
    }
}

// --- precedence ------------------------------------------------------------

TEST(EnvFile, SuppliesAbsentVariable) { EXPECT_EQ(load_name("EENV_FILE_NAME=from-file\n"), "from-file"); }

TEST(EnvFile, EnvironmentWins) {
    const ScopedEnvVar var{"EENV_FILE_NAME", "from-environment"};
    EXPECT_EQ(load_name("EENV_FILE_NAME=from-file\n"), "from-environment");
}

TEST(EnvFile, EmptyEnvironmentVariableWins) {
    const ScopedEnvVar var{"EENV_FILE_NAME", ""};
    EXPECT_EQ(load_name("EENV_FILE_NAME=from-file\n"), "");
}

TEST(EnvFile, FileWinsOverDefaultValue) {
    const TempFile file{"EENV_FILE_NAME=from-file\n"};
    EXPECT_EQ(eenv::from_env<Defaulted>(file.env_file()).name, "from-file");
}

TEST(EnvFile, DefaultValueWhenNeitherDefines) {
    const TempFile file{""};
    EXPECT_EQ(eenv::from_env<Defaulted>(file.env_file()).name, "from-default");
}

TEST(EnvFile, InitializerWhenNeitherDefines) { EXPECT_EQ(load_name("OTHER=1\n"), "initial"); }

TEST(EnvFile, SatisfiesRequired) {
    const TempFile file{"EENV_FILE_NAME=from-file\n"};
    EXPECT_EQ(eenv::from_env<Required>(file.env_file()).name, "from-file");
}

TEST(EnvFile, MissingRequiredIsReported) {
    const TempFile file{""};
    EXPECT_THROW(static_cast<void>(eenv::from_env<Required>(file.env_file())), eenv::SettingsError);
}

TEST(EnvFile, DoesNotModifyEnvironment) {
    static_cast<void>(load_name("EENV_FILE_NAME=from-file\n"));
    EXPECT_EQ(std::getenv("EENV_FILE_NAME"), nullptr);
}

TEST(EnvFile, IgnoredByPlainFromEnv) {
    const TempFile file{"EENV_FILE_NAME=from-file\n"};
    EXPECT_EQ(eenv::from_env<Settings>().name, "initial");
}

// --- case ------------------------------------------------------------------

TEST(EnvFile, KeyMatchesIgnoringCaseByDefault) { EXPECT_EQ(load_name("eenv_file_name=x\n"), "x"); }

TEST(EnvFile, CaseSensitiveFieldRequiresExactKey) {
    const TempFile file{"eenv_file_name=x\n"};
    EXPECT_EQ(eenv::from_env<CaseSensitive>(file.env_file()).name, "initial");
}

TEST(EnvFile, KeysDifferingOnlyByCaseAreAmbiguous) {
    const TempFile file{"EENV_FILE_NAME=a\neenv_file_name=b\n"};
    EXPECT_THROW(static_cast<void>(eenv::from_env<Settings>(file.env_file())), eenv::SettingsError);
    EXPECT_EQ(eenv::from_env<CaseSensitive>(file.env_file()).name, "a");
}

// --- syntax ----------------------------------------------------------------

struct SyntaxCase {
    std::string content;
    std::string expected;
};

class EnvFileValue : public ::testing::TestWithParam<SyntaxCase> {};

TEST_P(EnvFileValue, IsDecoded) { EXPECT_EQ(load_name(GetParam().content), GetParam().expected); }

INSTANTIATE_TEST_SUITE_P(
    Syntax, EnvFileValue,
    ::testing::Values(SyntaxCase{"EENV_FILE_NAME=a b\n", "a b"}, SyntaxCase{"EENV_FILE_NAME=  a  \n", "a"},
                      SyntaxCase{"EENV_FILE_NAME=\n", ""}, SyntaxCase{"EENV_FILE_NAME=a", "a"},
                      SyntaxCase{"  # comment\n\n  EENV_FILE_NAME=a\n", "a"}, SyntaxCase{"EENV_FILE_NAME=a#b\n", "a#b"},
                      SyntaxCase{"EENV_FILE_NAME=a=b\n", "a=b"}, SyntaxCase{"EENV_FILE_NAME=\" a # b \"\n", " a # b "},
                      SyntaxCase{"EENV_FILE_NAME='say \"hi\"'  \n", "say \"hi\""},
                      SyntaxCase{"EENV_FILE_NAME=$HOME\\n\n", "$HOME\\n"}, SyntaxCase{"EENV_FILE_NAME=a\r\n", "a"},
                      SyntaxCase{"\xEF\xBB\xBF"
                                 "EENV_FILE_NAME=a\n",
                                 "a"}));

class EnvFileInvalidLine : public ::testing::TestWithParam<std::string> {};

TEST_P(EnvFileInvalidLine, IsRejectedWithItsNumber) { expect_rejected("# first\n" + GetParam() + "\n", 2); }

INSTANTIATE_TEST_SUITE_P(Syntax, EnvFileInvalidLine,
                         ::testing::Values(std::string("s3cr3t"), std::string("=s3cr3t"),
                                           std::string("export KEY=s3cr3t"), std::string("KEY =s3cr3t"),
                                           std::string("1KEY=s3cr3t"), std::string("KEY=\"s3cr3t"),
                                           std::string("KEY='s3cr3t' tail"), std::string("KEY=s3cr3t # comment"),
                                           std::string("KEY= #s3cr3t"), std::string("KEY=s3cr3t\\"),
                                           std::string("KEY=s3cr3t\0x", 12)));

TEST(EnvFile, DuplicateKeyIsRejected) { expect_rejected("KEY=s3cr3t\nKEY=s3cr3t\n", 2); }

// --- errors ----------------------------------------------------------------

TEST(EnvFile, MissingFileThrows) {
    const eenv::EnvFile file{std::filesystem::path(::testing::TempDir()) / "eenv-no-such-directory" / ".env"};
    try {
        static_cast<void>(eenv::from_env<Settings>(file));
        FAIL() << "from_env() did not throw";
    } catch (const eenv::EnvFileError &e) {
        EXPECT_EQ(e.line(), 0u);
    }
}

TEST(EnvFile, DirectoryThrows) {
    const eenv::EnvFile file{std::filesystem::path(::testing::TempDir())};
    EXPECT_THROW(static_cast<void>(eenv::from_env<Settings>(file)), eenv::EnvFileError);
}

TEST(EnvFile, SecretValueFromFileIsRedacted) {
    const TempFile file{"EENV_FILE_PIN=s3cr3t\n"};
    try {
        static_cast<void>(eenv::from_env<SecretPin>(file.env_file()));
        FAIL() << "from_env() did not throw";
    } catch (const eenv::SettingsError &e) {
        EXPECT_EQ(std::string_view(e.what()).find("s3cr3t"), std::string_view::npos) << e.what();
    }
}

} // namespace
