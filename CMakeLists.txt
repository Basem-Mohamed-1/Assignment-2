cmake_minimum_required(VERSION 3.16)
project(ModifiedBTreeAssignment LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(modified_btree src/ModifiedBTree.cpp)
target_include_directories(modified_btree PUBLIC include)
if(MSVC)
    target_compile_options(modified_btree PRIVATE /W4)
else()
    target_compile_options(modified_btree PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(btree src/main.cpp)
target_link_libraries(btree PRIVATE modified_btree)

include(CTest)
if(BUILD_TESTING)
    add_executable(btree_tests tests/test_btree.cpp)
    target_link_libraries(btree_tests PRIVATE modified_btree)
    add_test(NAME btree_tests COMMAND btree_tests)
endif()
