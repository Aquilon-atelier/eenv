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

function(run)
    execute_process(COMMAND ${ARGV} RESULT_VARIABLE result)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "command failed (${result}): ${ARGV}")
    endif()
endfunction()

file(REMOVE_RECURSE "${WORK_DIR}")

run("${CMAKE_COMMAND}" --install "${EENV_BINARY_DIR}" --prefix "${WORK_DIR}/prefix")

# Every public header of the source tree must have been installed.
file(GLOB_RECURSE headers RELATIVE "${EENV_SOURCE_DIR}/include" "${EENV_SOURCE_DIR}/include/*.hpp")
foreach(header IN LISTS headers)
    if(NOT EXISTS "${WORK_DIR}/prefix/include/${header}")
        message(FATAL_ERROR "header not installed: ${header}")
    endif()
endforeach()

run("${CMAKE_COMMAND}"
    -S "${EENV_SOURCE_DIR}/tests/install/consumer"
    -B "${WORK_DIR}/build"
    -G "${GENERATOR}"
    "-DCMAKE_MAKE_PROGRAM=${MAKE_PROGRAM}"
    "-DCMAKE_CXX_COMPILER=${CXX_COMPILER}"
    "-DCMAKE_BUILD_RPATH=${BUILD_RPATH}"
    "-DCMAKE_PREFIX_PATH=${WORK_DIR}/prefix"
)
run("${CMAKE_COMMAND}" --build "${WORK_DIR}/build")
run("${WORK_DIR}/build/consumer")
