if(BUILD_TESTS)
    set(CATCH2_DIR "${CMAKE_CURRENT_SOURCE_DIR}/catch2")

    if(EXISTS "${CATCH2_DIR}/CMakeLists.txt")
        add_subdirectory(${CATCH2_DIR})
        add_executable(tests
            main.cpp
            coloring-tests/coloring-tests.cpp
            decision-tree-tests/decision-tree-tests.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/bayes-tests/bayes-tests.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/search-tests/heap-tests.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/search-tests/dijkstra-tests.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/search-tests/heuristics-tests.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/search-tests/grid-tests.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/search-tests/grid-playback-tests.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/search-tests/graph-playback-tests.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/search-tests/benchmark-tests.cpp
        )
        target_enable_clang_tidy(tests)
        target_enable_sanitizers(tests)
        target_include_directories(tests PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
        target_link_libraries(tests PRIVATE search_core coloring_core decision_tree_core)
        target_compile_definitions(tests PRIVATE
            COLORING_DATA_DIR="${PROJECT_SOURCE_DIR}/data/coloring"
            DECISION_TREE_DATA_DIR="${PROJECT_SOURCE_DIR}/data/decision tree"
        )

        if(BUILD_TESTS_WITH_MAIN)
            target_link_libraries(tests
                PRIVATE Catch2::Catch2WithMain
                PRIVATE bayes_core
            )
            target_compile_definitions(tests PRIVATE
                BAYES_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data/bayes"
            )
        else()
            target_link_libraries(tests PUBLIC Catch2::Catch2)
        endif()

        include(Catch)
        catch_discover_tests(tests)
    else()
        message(FATAL_ERROR
            "Catch2 submodule not found at ${CATCH2_DIR}. "
            "Run: git submodule update --init --recursive"
        )
    endif()
endif()
