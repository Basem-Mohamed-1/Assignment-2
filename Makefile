CXX = c++
CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -O2
CPPFLAGS = -Iinclude

.PHONY: all test clean demo
all: btree

btree: src/main.cpp src/ModifiedBTree.cpp include/ModifiedBTree.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/main.cpp src/ModifiedBTree.cpp -o $@

btree_tests: tests/test_btree.cpp src/ModifiedBTree.cpp include/ModifiedBTree.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_btree.cpp src/ModifiedBTree.cpp -o $@

test: btree_tests
	./btree_tests

demo: btree
	./btree demo demo.bin

clean:
	$(RM) btree btree_tests
