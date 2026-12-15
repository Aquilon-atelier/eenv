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

cmake_minimum_required(VERSION 4.0.0)

project(eenv_consumer LANGUAGES CXX)

find_package(eenv CONFIG REQUIRED)

get_target_property(options eenv::eenv INTERFACE_COMPILE_OPTIONS)
if(options MATCHES "-W")
    message(FATAL_ERROR "eenv::eenv imposes warning options: ${options}")
endif()

add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE eenv::eenv)
