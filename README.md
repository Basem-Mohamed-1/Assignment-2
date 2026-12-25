# Modified B-Tree — Assignment 2

A C++17 implementation of the **File Management and Processing, Fall 2026** assignment. Records live in a fixed-size binary index file. The program supplies the four required function headers, plus deletion, an interactive menu, a command-line interface, and automated tests.

## Build and run

No external libraries are required. Use a C++17 compiler (GCC, Clang, or MSVC).

```sh
make
./btree
```

Or compile directly:

```sh
c++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/main.cpp src/ModifiedBTree.cpp -o btree
```

CMake works on Windows, macOS, and Linux:

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/btree
```

For a multi-configuration Windows build, run `cmake --build build --config Release`, `ctest --test-dir build -C Release --output-on-failure`, and `build\Release\btree.exe`.

## Reproduce the assignment

```sh
./btree demo demo.bin
```

This creates a 10-node file and prints the initial file plus the file after each of the PDF's 22 insertions. **`create` and `demo` overwrite their named output file.** The interactive menu asks before creating or overwriting a file.

The PDF inserts `(30, 96)` on page 2 but displays `(30, 196)` from page 3 onward. This implementation retains **96**, the explicitly inserted offset. Every other value and the node allocation order match the supplied checkpoints.

Try individual operations across separate process runs:

```sh
./btree create index.bin 10
./btree insert index.bin 3 12
./btree insert index.bin 7 24
./btree search index.bin 7
./btree display index.bin
./btree delete index.bin 3
./btree validate index.bin
```

Insertion prints the final leaf's node index. Search prints the data-file byte offset. Deletion prints the old offset. These commands print `-1` and exit with code 2 for an absent key or rejected insertion; errors exit with code 1. `./btree --help` lists the commands.

## Required API

Declared in `include/ModifiedBTree.h`; implemented in `src/ModifiedBTree.cpp`:

```cpp
using String = std::string;

void CreateIndexFileFile(String filename, int numberOfRecords);
int InsertNewRecordAtIndex(String filename, int Key, int ByteOffset);
void DisplayIndexFileContent(String filename);
int SearchARecord(String filename, int RecordID);
```

The assignment's spelling `CreateIndexFileFile` is preserved. The additional functions are:

```cpp
int DeleteRecordFromIndex(String filename, int RecordID);
void ValidateIndexFile(String filename);
```

`InsertNewRecordAtIndex` returns `-1` on insufficient space or duplicate keys; successful insertion returns the node containing the key **after** splitting or redistribution. Duplicate keys retain their existing offset. `SearchARecord` and `DeleteRecordFromIndex` return `-1` when absent. Invalid arguments or file errors throw standard C++ exceptions, which the menu and CLI handle.

## Binary layout

Each node contains **11 signed 32-bit integers (44 bytes)**, with no extra header or serialization metadata:

```text
status key1 ref1 key2 ref2 key3 ref3 key4 ref4 key5 ref5
```

| Status | Meaning of the remaining integers |
| --- | --- |
| `-1` | Free node: the second integer is the next free node index; all others are `-1` |
| `0` | Leaf: each pair is `(record key, data-file byte offset)` |
| `1` | Internal node: each pair is `(maximum key in child subtree, child node index)` |

- Node 0 is permanently reserved for the free-list head in its second integer.
- Node 1 is always the root while the tree is nonempty.
- A reference in an internal node is a **node index**, not a byte offset. Its file position is `index * 44`.
- `numberOfRecords` includes node 0: a value of 10 creates exactly 440 bytes and 9 allocatable nodes.
- Unused key/reference slots are `-1 -1`. Keys and data offsets must be nonnegative, including zero; `INT_MAX` is supported.
- Integers use the host's native byte order (little endian on the tested macOS system). Use the same byte order when moving binary files between systems.

Only key/offset pairs are stored. The assignment provides offsets into a separate data file; no record schema or data-file contents are specified, so the program does not create or dereference that file.

## Algorithms and design choices

Search follows the first child whose stored maximum is at least the key. A key greater than every maximum follows the last child, where search will report it missing and insertion can extend the range.

Insertion saves the visited parent indices and child positions in a vector, as suggested in the PDF. It inserts in sorted order at the leaf, then walks back up the saved path. An overflowing nonroot node first moves an entry to its immediate left sibling if that sibling has space, then tries the right sibling. If neither has space, six entries split into two groups of three. The old node keeps the lower group; a new node holds the upper group. Parent maximum keys are refreshed on every upward step, including when no split occurred.

An overflowing root allocates two children and rewrites node 1 as their parent. This applies both when the original root is a leaf and when the tree gains another internal level. The file never grows automatically. An insertion may still succeed with an empty free list if the existing nodes have space.

Deletion uses a minimum occupancy of three entries in nonroot nodes, consistent with splitting six entries into groups of three. A leaf root may hold one to five entries; an internal root holds two to five children. After deleting, an underfull node borrows from an immediate sibling with more than three entries, preferring the left. Otherwise it merges with a sibling and removes one parent entry. Underflow can propagate upward. A root with one child copies that child into node 1 and frees the child. Deleting the final key frees node 1 and places it at the free-list head.

Freed nodes are pushed onto the free list and reused before the next free node. Only touched nodes are staged in memory. If a split runs out of nodes, the staging map is discarded and the binary file stays byte-for-byte unchanged. Successful operations flush staged records to disk. This is a single-process assignment implementation: it does not provide concurrent-writer locking or recovery from a crash or I/O failure during a commit.

## Verification

```sh
make test
```

The tests independently inspect the raw 44-byte records and check:

- The initial free list and all 11 subsequent PDF checkpoints, correcting only the documented offset typo.
- Returned leaf indices and persisted search results after every sample insertion.
- Exact display shape: all nodes, 11 integers per line.
- Zero and maximum integer keys/offsets, duplicate keys, missing records, invalid input, and malformed files.
- Capacity failures, including partial allocation during a root split, with byte-for-byte rollback checks.
- Left/right borrowing, merging, root collapse, and reuse after the tree becomes empty.
- 10,000 deterministic randomized operations against `std::map`, across four file capacities.
- Three 1,500-key trees built in ascending, descending, and shuffled order, then deleted in shuffled order.

`ValidateIndexFile` checks occupancy, sorted entries, child maxima, disjoint subtree ranges, equal leaf depth, free-list cycles, shared children, and orphaned nodes. Tests invoke it after each mutation.

## Project files

| File | Purpose |
| --- | --- |
| `include/ModifiedBTree.h` | Required public function headers |
| `src/ModifiedBTree.cpp` | Binary storage, free list, and tree algorithms |
| `src/main.cpp` | Menu, CLI, and PDF demonstration |
| `tests/test_btree.cpp` | Examples, edge cases, and randomized checks |
| `docs/WALKTHROUGH.md` | Explanation for studying and discussing the implementation |
| `docs/TESTING.md` | Build environment, test results, and sanitizer verification |
| `examples/demo-output.txt` | Output of all supplied insertions |
| `CMakeLists.txt`, `Makefile` | Two build options |

The PDF says assessment includes understanding the code and requires students' own code. Review and adapt this implementation under your course's rules, and use the walkthrough to prepare to explain the algorithms.
# Assignment-2
