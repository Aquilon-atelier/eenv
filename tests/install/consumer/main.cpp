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

#include <eenv/eenv.hpp>
#include <eenv/env_file.hpp>

struct Settings {
    eenv::Secret<int> pin;
    eenv::Range<int, 1, 10> level{1};
};

int main() {
    const Settings settings = eenv::from_env<Settings>();
    return settings.level.value() >= 1 ? 0 : 1;
}
