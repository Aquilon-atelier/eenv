#
# Copyright (c) 2026 Sylvain Ladoux
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     https://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#

# Installs eenv into a scratch prefix, then builds and runs a project which uses
# the installed package only.
add_test(NAME ${PROJECT_NAME}_install_consumer
    COMMAND ${CMAKE_COMMAND}
        "-DEENV_SOURCE_DIR=${PROJECT_SOURCE_DIR}"
        "-DEENV_BINARY_DIR=${PROJECT_BINARY_DIR}"
        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/work"
        "-DGENERATOR=${CMAKE_GENERATOR}"
        "-DMAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
        "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
        "-DBUILD_RPATH=${CMAKE_BUILD_RPATH}"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run_install_test.cmake
)
