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

add_executable(${PROJECT_NAME}_unit_tests
    annotations_required_test.cpp
    converter_bool_test.cpp
    converter_integral_test.cpp
    converter_path_test.cpp
    converter_floating_point_test.cpp
    converter_double_test.cpp
    range_integral_test.cpp
    range_double_test.cpp
    range_floating_point_test.cpp
    constraints_test.cpp
    secret_redaction_test.cpp
    env_file_test.cpp
    converter_enum_test.cpp
    converter_duration_test.cpp
)

target_link_libraries(${PROJECT_NAME}_unit_tests
    PRIVATE
        ${PROJECT_NAMESPACE}::${PROJECT_NAME}
        GTest::gtest_main
)

apply_project_warnings(${PROJECT_NAME}_unit_tests)

gtest_discover_tests(${PROJECT_NAME}_unit_tests)
