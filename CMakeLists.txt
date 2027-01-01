# Fancy Pants Adventures (PS Vita) - builds the game data from the original APK.
#
# Put your own 1.0.53 APK next to this file, then run here:
#
#     cmake -B build
#     cmake --build build
#
# Or point to an APK somewhere else: cmake -B build -DAPK=path/to/game.apk
#
# Then copy the new "fancypants" folder to ux0:data/ on the Vita (keep your old
# "saves" folder when updating) and install fancypants.vpk. See README.md.
# Needs CMake 3.18 or newer. No compiler or VitaSDK is required.

cmake_minimum_required(VERSION 3.18)

# libmain.so from version 1.0.53, the only one the port works with
set(LIB_SHA256 53483fbe8e41953d525ec26d10018f5c9c810e6f145324c666cb5a9d929920d9)

# The build step runs this same file as a script to unpack the APK.
if (CMAKE_SCRIPT_MODE_FILE)
  if (NOT EXISTS "${APK}")
    message(FATAL_ERROR "APK not found: ${APK}")
  endif()

  file(REMOVE_RECURSE "${TMP}")
  file(MAKE_DIRECTORY "${TMP}")
  # Errors are ignored here because the checks below explain them better
  execute_process(COMMAND "${CMAKE_COMMAND}" -E tar xf "${APK}"
                          "lib/armeabi-v7a/libmain.so" "assets/DataAndroid/*"
                  WORKING_DIRECTORY "${TMP}" OUTPUT_QUIET ERROR_QUIET)
  set(lib "${TMP}/lib/armeabi-v7a/libmain.so")
  if (NOT EXISTS "${lib}" OR NOT EXISTS "${TMP}/assets/DataAndroid/ExpansionFile.pak")
    message(FATAL_ERROR "This APK is incomplete. Use the single, merged APK (about the size of "
                        "the whole game), not an XAPK or one of the split APKs inside it: ${APK}")
  endif()
  file(SHA256 "${lib}" sha)
  if (NOT sha STREQUAL LIB_SHA256)
    message(FATAL_ERROR "This is not version 1.0.53 of the game: ${APK}")
  endif()

  file(MAKE_DIRECTORY "${OUT}/saves")
  file(COPY "${lib}" "${TMP}/assets" DESTINATION "${OUT}")
  file(REMOVE_RECURSE "${TMP}")
  message("Done. Copy this folder to ux0:data/ on the Vita: ${OUT}")
  return()
endif()

project(fancypants_data NONE)

set(APK "" CACHE FILEPATH "1.0.53 APK (default: the .apk next to this file)")
if (APK)
  get_filename_component(apk "${APK}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
else()
  file(GLOB apk CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/*.apk")
  list(LENGTH apk count)
  if (NOT count EQUAL 1)
    message(FATAL_ERROR "Found ${count} .apk files next to CMakeLists.txt, expected 1. "
                        "Put the 1.0.53 APK there or use -DAPK=path/to/game.apk")
  endif()
endif()
if (NOT EXISTS "${apk}")
  message(FATAL_ERROR "APK not found: ${apk}")
endif()

add_custom_target(data ALL
                  COMMAND ${CMAKE_COMMAND} "-DAPK=${apk}" "-DOUT=${CMAKE_SOURCE_DIR}/fancypants"
                          "-DTMP=${CMAKE_BINARY_DIR}/unpacked" -P "${CMAKE_CURRENT_LIST_FILE}"
                  COMMENT "Preparing the game data"
                  VERBATIM)
