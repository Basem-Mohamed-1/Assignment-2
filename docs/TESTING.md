# Verification record

Verified on December 25, 2026, using macOS and Apple Clang 17.0.0, with C++17.

## Optimized build

```sh
make -j2 btree btree_tests
./btree_tests
```

The build completed without warnings. Test output:

```text
PASS: all 11 PDF checkpoints and persistence
PASS: capacity rollback, boundaries, invalid files
PASS: left/right borrowing, merge, root collapse
PASS: 10,000 randomized operations against std::map
PASS: 1,500-key trees in ascending, descending, shuffled order
All tests passed (66921 assertions).
```

The initial file layout is tested in addition to the eleven insertion checkpoints. Tests use independent raw-record reads and a reference map; they also validate the full tree/free-list structure after each mutation.

## Command-line and menu checks

Separate process invocations verified creation, insertion, search, deletion, and validation. The checks confirmed:

- A filename containing spaces works.
- Inserted records persist across process invocations.
- Key 0 and byte offset 0 work.
- Duplicate insertion and unsuccessful search return `-1` with exit code 2.
- Invalid numeric input exits with code 1 in the CLI.
- The interactive menu reports invalid numeric input and accepts the next operation.
- The menu can search and validate an existing index.

## Assignment example artifact

```sh
./btree demo examples/demo.bin > examples/demo-output.txt
./btree validate examples/demo.bin
./btree search examples/demo.bin 30
```

The complete demonstration succeeds. The final file is valid, contains ten 44-byte nodes, and returns 96 for key 30, preserving the supplied insertion offset rather than the PDF's later typo.

## AddressSanitizer and UndefinedBehaviorSanitizer

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug \
  '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer'
cmake --build build -j2
ctest --test-dir build --output-on-failure
```

The complete test suite passed with both sanitizers enabled, with no sanitizer findings. CTest reported 1/1 tests passed in 57.36 seconds.

Windows and Linux builds have not been executed in this workspace.
