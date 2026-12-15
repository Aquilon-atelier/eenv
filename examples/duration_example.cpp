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

#include <chrono>
#include <iostream>

#include "eenv/eenv.hpp"

//
// Reading durations.
//
// A duration is written as a number immediately followed by a unit (ns, us, ms, s, min, h, d). 
// The unit is mandatory.
//
// Try it:
//   ./eenv_duration_example            # defaults
//
//   export REQUEST_TIMEOUT=2s 
//   ./eenv_duration_example            # 2000 ms
//
//   export REQUEST_TIMEOUT=500ms 
//   export RETRY_DELAY=1.5s 
//   ./eenv_duration_example
//
//   export REQUEST_TIMEOUT=30 
//   ./eenv_duration_example            # error: missing unit
//
//   export REQUEST_TIMEOUT=1500us 
//   ./eenv_duration_example            # error: would lose precision
//
//   export RETRY_DELAY=2 
//   ./eenv_duration_example            # error: missing unit
//

struct Settings {
    // Integral representation: the value must convert exactly to milliseconds.
    std::chrono::milliseconds request_timeout{250};

    // Floating-point representation: decimals are accepted.
    std::chrono::duration<double> retry_delay{0.5};
};

int main() {
    try {
        const Settings settings = eenv::from_env<Settings>();

        std::cout << "request_timeout = " << settings.request_timeout.count() << " ms\n";
        std::cout << "retry_delay     = " << settings.retry_delay.count() << " s\n";
    } catch (const eenv::SettingsError &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }

    return 0;
}
