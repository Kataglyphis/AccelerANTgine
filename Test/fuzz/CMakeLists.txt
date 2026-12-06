include(${CMAKE_CURRENT_LIST_DIR}/../cmake/CommonTestBuild.cmake)

file(
  GLOB
  KataglyphisCppProject_FUZZ_TEST_FILTER
  CONFIGURE_DEPENDS
  "*.cpp")
# myproject_options carries the sanitizer and exception flags the library's module BMIs were built with.
kataglyphis_add_fuzz_suite(fuzzTestSuite SOURCES ${KataglyphisCppProject_FUZZ_TEST_FILTER} LINK myproject_options
                           ${PROJECT_NAME})
kataglyphis_configure_common_test_target(fuzzTestSuite "/../Resources/" "/../Src/")
kataglyphis_configure_library_test_target(fuzzTestSuite)
