add_executable(easygen-core-tests test_main.cpp)
target_link_libraries(easygen-core-tests PRIVATE easygen-core)
target_compile_definitions(easygen-core-tests PRIVATE EASYGEN_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
easygen_copy_runtime_dlls(easygen-core-tests)

if(MSVC)
	target_compile_options(easygen-core-tests PRIVATE /W4)
else()
	target_compile_options(easygen-core-tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME core-tests COMMAND easygen-core-tests)

if(TARGET easygen-cli)
	add_test(NAME cli-report COMMAND $<TARGET_FILE:easygen-cli> report "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/classic.map")
	set_tests_properties(cli-report PROPERTIES PASS_REGULAR_EXPRESSION "Entities: 4")

	add_test(NAME cli-report-json COMMAND $<TARGET_FILE:easygen-cli> report "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/classic.map" --json)
	set_tests_properties(cli-report-json PROPERTIES PASS_REGULAR_EXPRESSION "\"entities\": 4")

	add_test(NAME cli-mesh COMMAND $<TARGET_FILE:easygen-cli> mesh "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/cube.map")
	set_tests_properties(cli-mesh PROPERTIES PASS_REGULAR_EXPRESSION "Triangles: 12")
endif()

set(EASYGEN_SVBARN_MAP "" CACHE FILEPATH "Optional path to sv_barn.map for an integration test")

if(EASYGEN_SVBARN_MAP AND EXISTS "${EASYGEN_SVBARN_MAP}" AND TARGET easygen-cli)
	add_test(NAME sv-barn-report COMMAND $<TARGET_FILE:easygen-cli> report "${EASYGEN_SVBARN_MAP}")
	set_tests_properties(sv-barn-report PROPERTIES PASS_REGULAR_EXPRESSION "brushDef: 1945")

	add_test(NAME sv-barn-mesh COMMAND $<TARGET_FILE:easygen-cli> mesh "${EASYGEN_SVBARN_MAP}")
	set_tests_properties(sv-barn-mesh PROPERTIES PASS_REGULAR_EXPRESSION "Triangles: [1-9]")
endif()
