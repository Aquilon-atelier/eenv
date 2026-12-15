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

#include <iostream>
#include <string>

#include "eenv/eenv.hpp"
#include "eenv/env_file.hpp"

//
// Loads settings from the environment, completed by a file named on the command
// line:
//
//   printf 'SERVICE_HOST=localhost\nSERVICE_PORT=8080\n' > dev.env
//   ./eenv_env_file_example dev.env
//   export SERVICE_PORT=9000 
//   ./eenv_env_file_example dev.env   # the environment wins
//

struct Settings {
    std::string service_host{"0.0.0.0"};
    eenv::Range<int, 1, 65535> service_port{80};
};

int main(int argc, char **argv) {
    try {
        const Settings settings =
            argc > 1 ? eenv::from_env<Settings>(eenv::EnvFile{argv[1]}) : eenv::from_env<Settings>();

        std::cout << "service_host = " << settings.service_host << '\n';
        std::cout << "service_port = " << settings.service_port.value() << '\n';
    } catch (const eenv::EnvFileError &e) {
        std::cerr << e.what() << '\n';
        return 1;
    } catch (const eenv::SettingsError &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }

    return 0;
}
