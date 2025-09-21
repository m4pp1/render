#[[
 Copyright (c) 2019, Arm Limited and Contributors

 SPDX-License-Identifier: Apache-2.0

 Licensed under the Apache License, Version 2.0 the "License";
 you may not use this file except in compliance with the License.
 You may obtain a copy of the License at

     http://www.apache.org/licenses/LICENSE-2.0

 Unless required by applicable law or agreed to in writing, software
 distributed under the License is distributed on an "AS IS" BASIS,
 WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 See the License for the specific language governing permissions and
 limitations under the License.

 ]]

set(CMAKE_MODULE_PATH
    ${CMAKE_MODULE_PATH}
    ${CMAKE_MODULE_PATH}/module)
set(FOLDER_DIR ${FOLDER_DIR})
set(DEVICE_DIR ${DEVICE_DIR})
set(SIMPLE false)

find_package(Adb 1.0.39 REQUIRED)

if ($SIMPLE)
    # legacy code path: copies unwanted .git directories, breaks on paths with spaces
    # still needs the retry hack i originated in the else path

    set(DONE, false)
    while(NOT DONE)
        # Ensure that directory exists in the target

        set(ADB_COMMAND ${ADB_EXECUTABLE} shell mkdir -p ${DEVICE_DIR})

        execute_process(
             COMMAND
             ${ADB_COMMAND}
             RESULT_VARIABLE
             ret_var
             OUTPUT_VARIABLE
             ret_msg)

        message(STATUS "Sync: Running ADB: ${ADB_COMMAND}")
        if(NOT "${ret_var}" STREQUAL "0")
            message(WARNING "Failed to create directory ${DEVICE_DIR}:\n${ret_msg}")
        else()
            message(STATUS "Created directory ${DEVICE_DIR}:\n${ret_msg}")
        endif()

        # Sync files

        set(ADB_COMMAND ${ADB_EXECUTABLE} push --sync ${FOLDER_DIR} ${DEVICE_DIR})

        message(STATUS "Sync: Running ADB ${ADB_COMMAND}")
        execute_process(
                COMMAND
                ${ADB_COMMAND}
                RESULT_VARIABLE
                ret_var
                OUTPUT_VARIABLE
                ret_msg
                OUTPUT_STRIP_TRAILING_WHITESPACE)

        set(DONE true)
        if(NOT "${ret_var}" STREQUAL "0")
            if (${ret_msg} MATCHES "remote secure_mkdirs failed: Operation not permitted")
                #message(STATUS "Retry adb push: ${ret_msg}")
                message(STATUS "Retry adb push")
                set(DONE false)
            else()
                message(WARNING "Could not sync ${FOLDER_DIR} to device:\n${ret_msg}")
            endif()
        else()
            message(STATUS "Updating ${FOLDER_DIR}:\n${ret_msg}")
        endif()

    endwhile()
else()
    # i now have
    # - old folders in the root starting . which i've left because i'm over-cautious
    # - folders within data which are other git repos, so have .git folders
    # however
    # - we don't want to sync these
    # - possibly independently of this 'git push' seems a bit broken
    # so we have this code path, which
    # - recursively visits subdirectories, skipping those with dots in, uploading files
    # - has a separate pass at the end for the root
    set(COPY_DEBUG false)

    string(REGEX REPLACE "\\.$" "" CLEAN_FOLDER_DIR ${FOLDER_DIR}) # remove /.

    message(STATUS "Scanning: ${FOLDER_DIR}")
    file(GLOB_RECURSE V_DIRS LIST_DIRECTORIES true RELATIVE ${FOLDER_DIR} ${FOLDER_DIR})
    message(STATUS "Out: ${V_DIRS}")
    # skip directories in the root with paths starting '.'
    #list(FILTER V_DIRS EXCLUDE REGEX "^\\.")
    # skip deeper things with /. in their path
    #list(FILTER V_DIRS EXCLUDE REGEX "/\\.")
    foreach(ii ${V_DIRS})
        # skip directories in the root with paths starting '.'
        if(${ii} MATCHES "^\\.")
            if (${COPY_DEBUG})
                message(STATUS "SKIP: ${ii}")
            endif()
        # skip deeper things with /. in their path
        elseif(${ii} MATCHES "/\\.")
            if (${COPY_DEBUG})
                message(STATUS "SKIP: ${ii}")
            endif()
        else()
            if (${COPY_DEBUG})
                message(STATUS "ADD:  ${ii}")
            endif()

            set(          V_FOLDER_DIR ${CLEAN_FOLDER_DIR})
            string(REGEX  REPLACE "/\\.$" "" V_FOLDER_DIR ${V_FOLDER_DIR})
            string(APPEND V_FOLDER_DIR ${ii})
            string(APPEND V_FOLDER_DIR "/.") # add /.

            set(          V_DEVICE_DIR ${DEVICE_DIR})
            string(APPEND V_DEVICE_DIR ${ii})

            if (${COPY_DEBUG})
                message(STATUS "V_FOLDER_DIR: ${V_FOLDER_DIR}")
                message(STATUS "V_DEVICE_DIR: ${V_DEVICE_DIR}")
            endif()

            if (false)
            else() # comment this line out to disable copy logic ('if(true)' is not valid in cmake)

                # Ensure that directory exists in the target
                set(ADB_COMMAND ${ADB_EXECUTABLE} shell mkdir -p "\"${V_DEVICE_DIR}\"")

                message(STATUS "Sync: Running ADB: ${ADB_COMMAND}")
                execute_process(
                       COMMAND
                       ${ADB_COMMAND}
                       RESULT_VARIABLE
                       ret_var
                       OUTPUT_VARIABLE
                       ret_msg)

                if(NOT "${ret_var}" STREQUAL "0")
                    message(WARNING "Failed to create directory ${V_DEVICE_DIR}:\n${ret_msg}")
                else()
                    message(STATUS "Created directory ${V_DEVICE_DIR}:\n${ret_msg}")
                endif()

                # Sync files (in a loop, to workaround bug)

                set(ADB_COMMAND ${ADB_EXECUTABLE} push --sync "${V_FOLDER_DIR}" "${V_DEVICE_DIR}")

                set(DONE false)
                while(NOT DONE)
                    message(STATUS "Sync: Running ADB ${ADB_COMMAND}")
                    execute_process(
                           COMMAND
                           ${ADB_COMMAND}
                           RESULT_VARIABLE
                           ret_var
                           OUTPUT_VARIABLE
                           ret_msg
                           OUTPUT_STRIP_TRAILING_WHITESPACE)

                    set(DONE true)
                    if(NOT "${ret_var}" STREQUAL "0")
                        if (${ret_msg} MATCHES "remote secure_mkdirs failed: Operation not permitted")
                            #message(STATUS "Retry adb push: ${ret_msg}")
                            message(STATUS "Retry adb push")
                            set(DONE false)
                        else()
                            message(WARNING "Could not sync ${V_FOLDER_DIR} to device:\n[[${ret_msg}]]")
                        endif()
                    else()
                        message(STATUS "Updating ${V_FOLDER_DIR}:\n${ret_msg}")
                    endif()
                endwhile()
            endif()
        endif()
    endforeach()

    # now copy files in the root
    message(STATUS "FOLDER_DIR: ${FOLDER_DIR}")
    file(GLOB V_FILES LIST_DIRECTORIES false RELATIVE ${FOLDER_DIR} "${FOLDER_DIR}/*")
    message(STATUS "FILES: ${V_FILES}")

    foreach(ii ${V_FILES})
        set(ADB_COMMAND ${ADB_EXECUTABLE} push --sync "${FOLDER_DIR}/${ii}" "${DEVICE_DIR}")

        message(STATUS "Sync: Running ADB ${ADB_COMMAND}")
        execute_process(
                COMMAND
                ${ADB_COMMAND}
                RESULT_VARIABLE
                ret_var
                OUTPUT_VARIABLE
                ret_msg
                OUTPUT_STRIP_TRAILING_WHITESPACE)
    endforeach()

endif()

# thanks: https://github.com/KhronosGroup/Vulkan-Samples/commit/5e565b24cb1b483868dd089e0ed410fa1e58ec05
# Ensure file permissions

set(ADB_COMMAND ${ADB_EXECUTABLE} shell chmod 777 -R ${DEVICE_DIR})
message(STATUS "chmod: Running ADB ${ADB_COMMAND}")

execute_process(
        COMMAND
        ${ADB_COMMAND})
