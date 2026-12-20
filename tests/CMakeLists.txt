# Unit tests (acutest). Enabled with -DMIRU_BUILD_TESTS=ON
#
# acutest.h is used from tests/acutest.h when it exists (vendored copy),
# otherwise it is downloaded once at configure time.
set(ACUTEST_DIR ${CMAKE_CURRENT_SOURCE_DIR})
if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/acutest.h)
  set(ACUTEST_DIR ${CMAKE_BINARY_DIR}/acutest)
  if(NOT EXISTS ${ACUTEST_DIR}/acutest.h)
    message(STATUS "tests: downloading acutest.h")
    file(
      DOWNLOAD https://raw.githubusercontent.com/mity/acutest/master/include/acutest.h ${ACUTEST_DIR}/acutest.h
      STATUS ACUTEST_STATUS
      TLS_VERIFY ON
    )
    list(GET ACUTEST_STATUS 0 ACUTEST_CODE)
    if(NOT ACUTEST_CODE EQUAL 0)
      file(REMOVE ${ACUTEST_DIR}/acutest.h)
      message(FATAL_ERROR "Could not download acutest.h (${ACUTEST_STATUS}). Place it in tests/ manually.")
    endif()
  endif()
endif()

function(miru_add_test name)
  add_executable(${name} ${ARGN})
  target_include_directories(${name} PRIVATE ${ACUTEST_DIR} ${CMAKE_SOURCE_DIR}/src)
  target_link_libraries(${name} PRIVATE m)
  add_test(NAME ${name} COMMAND ${name})
endfunction()

miru_add_test(test_annotations test_annotations.c ${CMAKE_SOURCE_DIR}/src/annotations.c)
miru_add_test(test_keybinds test_keybinds.c ${CMAKE_SOURCE_DIR}/src/keybinds.c)
miru_add_test(test_toml test_toml.c)
