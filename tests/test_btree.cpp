#include "ModifiedBTree.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <random>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace {
std::filesystem::path directory;
int checks = 0;
void require(bool condition, const std::string& message) {
    ++checks;
    if (!condition) throw std::runtime_error(message);
}
std::string path(const std::string& name) { return (directory / name).string(); }
std::vector<char> bytes(const String& filename) {
    std::ifstream file(filename, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}
using Row = std::array<std::int32_t, 11>;
Row rawNode(const String& name, int id) {
    std::ifstream file(name, std::ios::binary);
    Row row{};
    file.seekg(static_cast<std::streamoff>(id) * 44);
    file.read(reinterpret_cast<char*>(row.data()), 44);
    require(static_cast<bool>(file), "Read node");
    return row;
}
void snapshot(const String& name, const std::vector<std::vector<int>>& active) {
    const int next = static_cast<int>(active.size()) + 1;
    for (int id = 0; id < 10; ++id) {
        Row expected;
        expected.fill(-1);
        if (id == 0) expected[1] = next < 10 ? next : -1;
        else if (id < next) std::copy(active[id - 1].begin(), active[id - 1].end(), expected.begin());
        else expected[1] = id + 1 < 10 ? id + 1 : -1;
        require(rawNode(name, id) == expected, "PDF snapshot mismatch at node " + std::to_string(id));
    }
    ValidateIndexFile(name);
}
const std::vector<std::pair<int, int>> sample = {
    {3,12},{7,24},{10,48},{24,60},{14,72},{19,84},{30,96},
    {15,108},{1,120},{5,132},{2,144},{8,156},{9,168},{6,180},
    {4,192},{11,204},{12,216},{13,228},{17,240},{18,252},{16,264},{0,276}
};
void pdfExamples() {
    String name = path("pdf.bin");
    CreateIndexFileFile(name, 10);
    snapshot(name, {});
    for (std::size_t i = 0; i < sample.size(); ++i) {
        auto [key, offset] = sample[i];
        int inserted = InsertNewRecordAtIndex(name, key, offset);
        require(inserted > 0, "PDF insert succeeded");
        Row row = rawNode(name, inserted);
        bool found = false;
        for (int j = 1; j < 11; j += 2) if (row[j] == key && row[j + 1] == offset) found = true;
        require(row[0] == 0 && found, "Insert must return actual final leaf");
        for (std::size_t j = 0; j <= i; ++j)
            require(SearchARecord(name, sample[j].first) == sample[j].second, "PDF search offset");
        ValidateIndexFile(name);
        switch (i + 1) {
        case 5: snapshot(name, {{0,3,12,7,24,10,48,14,72,24,60}}); break;
        case 6: snapshot(name, {{1,10,2,24,3},{0,3,12,7,24,10,48},{0,14,72,19,84,24,60}}); break;
        case 10: snapshot(name, {{1,10,2,30,3},{0,1,120,3,12,5,132,7,24,10,48},{0,14,72,15,108,19,84,24,60,30,96}}); break;
        case 11: snapshot(name, {{1,3,2,10,4,30,3},{0,1,120,2,144,3,12},{0,14,72,15,108,19,84,24,60,30,96},{0,5,132,7,24,10,48}}); break;
        case 13: snapshot(name, {{1,3,2,10,4,30,3},{0,1,120,2,144,3,12},{0,14,72,15,108,19,84,24,60,30,96},{0,5,132,7,24,8,156,9,168,10,48}}); break;
        case 14: snapshot(name, {{1,5,2,10,4,30,3},{0,1,120,2,144,3,12,5,132},{0,14,72,15,108,19,84,24,60,30,96},{0,6,180,7,24,8,156,9,168,10,48}}); break;
        case 15: snapshot(name, {{1,5,2,10,4,30,3},{0,1,120,2,144,3,12,4,192,5,132},{0,14,72,15,108,19,84,24,60,30,96},{0,6,180,7,24,8,156,9,168,10,48}}); break;
        case 16: snapshot(name, {{1,5,2,10,4,15,3,30,5},{0,1,120,2,144,3,12,4,192,5,132},{0,11,204,14,72,15,108},{0,6,180,7,24,8,156,9,168,10,48},{0,19,84,24,60,30,96}}); break;
        case 20: snapshot(name, {{1,5,2,10,4,15,3,30,5},{0,1,120,2,144,3,12,4,192,5,132},{0,11,204,12,216,13,228,14,72,15,108},{0,6,180,7,24,8,156,9,168,10,48},{0,17,240,18,252,19,84,24,60,30,96}}); break;
        case 21: snapshot(name, {{1,5,2,10,4,15,3,18,5,30,6},{0,1,120,2,144,3,12,4,192,5,132},{0,11,204,12,216,13,228,14,72,15,108},{0,6,180,7,24,8,156,9,168,10,48},{0,16,264,17,240,18,252},{0,19,84,24,60,30,96}}); break;
        case 22: snapshot(name, {{1,10,8,30,9},{0,0,276,1,120,2,144},{0,11,204,12,216,13,228,14,72,15,108},{0,6,180,7,24,8,156,9,168,10,48},{0,16,264,17,240,18,252},{0,19,84,24,60,30,96},{0,3,12,4,192,5,132},{1,2,2,5,7,10,4},{1,15,3,18,5,30,6}}); break;
        }
    }
    require(bytes(name).size() == 440, "Ten nodes must occupy exactly 440 bytes");
    require(SearchARecord(name, 999) == -1, "Absent key");
    auto before = bytes(name);
    require(InsertNewRecordAtIndex(name, 3, 999) == -1, "Duplicate rejected");
    require(bytes(name) == before, "Duplicate must preserve file");
    std::ostringstream output;
    auto* original = std::cout.rdbuf(output.rdbuf());
    DisplayIndexFileContent(name);
    std::cout.rdbuf(original);
    std::istringstream lines(output.str());
    std::string line;
    int rows = 0;
    while (std::getline(lines, line)) {
        std::istringstream values(line);
        int value, n = 0;
        while (values >> value) ++n;
        require(n == 11, "Display has eleven integers per line");
        ++rows;
    }
    require(rows == 10, "Display includes all nodes");
}
template<class Function> void mustThrow(Function fn) {
    bool threw = false;
    try { fn(); } catch (const std::exception&) { threw = true; }
    require(threw, "Expected an exception");
}
void edgeCases() {
    String name = path("edge.bin");
    mustThrow([&] { CreateIndexFileFile(name, 1); });
    mustThrow([&] { SearchARecord(path("missing.bin"), 5); });
    CreateIndexFileFile(name, 2);
    require(SearchARecord(name, 0) == -1, "Empty search");
    require(DeleteRecordFromIndex(name, 0) == -1, "Empty delete");
    require(InsertNewRecordAtIndex(name, 0, 0) == 1, "Zero key and offset");
    require(SearchARecord(name, 0) == 0, "Zero offset is valid");
    mustThrow([&] { InsertNewRecordAtIndex(name, -1, 1); });
    mustThrow([&] { InsertNewRecordAtIndex(name, 1, -1); });
    for (int key = 1; key < 5; ++key) require(InsertNewRecordAtIndex(name, key, key) == 1, "Fill root");
    auto before = bytes(name);
    require(InsertNewRecordAtIndex(name, 5, 5) == -1, "Full index fails");
    require(bytes(name) == before, "Failed root split leaves file unchanged");
    for (int key = 0; key < 5; ++key) require(DeleteRecordFromIndex(name, key) == key, "Delete root records");
    ValidateIndexFile(name);
    require(rawNode(name, 0)[1] == 1, "Root is first free node after emptying");
    int large = std::numeric_limits<int>::max();
    require(InsertNewRecordAtIndex(name, large, large) == 1, "INT_MAX accepted");
    require(SearchARecord(name, large) == large, "INT_MAX found");

    // One remaining free node is insufficient for a two-node root split.
    CreateIndexFileFile(name, 3);
    for (int i = 0; i < 5; ++i) InsertNewRecordAtIndex(name, i, i);
    before = bytes(name);
    require(InsertNewRecordAtIndex(name, 5, 5) == -1, "Partly allocated split fails");
    require(bytes(name) == before, "Partial allocation rolls back header and nodes");

    // No free nodes, but available leaf slots can still accept records.
    CreateIndexFileFile(name, 4);
    for (int i = 0; i < 10; ++i) require(InsertNewRecordAtIndex(name, i, i) > 0, "Use existing leaf capacity");
    before = bytes(name);
    require(InsertNewRecordAtIndex(name, 10, 10) == -1, "Full leaves cannot split");
    require(bytes(name) == before, "Non-root split rollback");
    ValidateIndexFile(name);

    String corrupt = path("corrupt.bin");
    { std::ofstream out(corrupt, std::ios::binary); out << "bad"; }
    mustThrow([&] { ValidateIndexFile(corrupt); });
    CreateIndexFileFile(corrupt, 3);
    { std::fstream out(corrupt, std::ios::in | std::ios::out | std::ios::binary);
      std::int32_t self = 1; out.seekp(44 + 4); out.write(reinterpret_cast<char*>(&self), 4); }
    mustThrow([&] { ValidateIndexFile(corrupt); });
}
void deletionCases() {
    String name = path("delete.bin");
    // Borrow from the right, and then merge and collapse the root.
    CreateIndexFileFile(name, 10);
    for (int key = 1; key <= 7; ++key) InsertNewRecordAtIndex(name, key, key * 10);
    require(DeleteRecordFromIndex(name, 1) == 10, "Right borrow deletion");
    require(rawNode(name, 2)[1] == 2 && rawNode(name, 2)[5] == 4, "Borrowed smallest right entry");
    ValidateIndexFile(name);
    require(DeleteRecordFromIndex(name, 2) == 20, "Merge deletion");
    require(rawNode(name, 1)[0] == 0, "Root collapses to leaf");
    ValidateIndexFile(name);
    // Borrow from left sibling.
    CreateIndexFileFile(name, 10);
    for (int key = 1; key <= 6; ++key) InsertNewRecordAtIndex(name, key, key * 10);
    InsertNewRecordAtIndex(name, 0, 0);
    require(DeleteRecordFromIndex(name, 6) == 60, "Left borrow deletion");
    require(rawNode(name, 3)[1] == 3, "Borrowed largest left entry");
    ValidateIndexFile(name);
}
void randomized() {
    std::mt19937 rng(20261225);
    for (int nodes : {4, 10, 23, 80}) {
        String name = path("random-" + std::to_string(nodes) + ".bin");
        CreateIndexFileFile(name, nodes);
        std::map<int, int> expected;
        for (int op = 0; op < 2500; ++op) {
            int key = static_cast<int>(rng() % 300);
            if (rng() % 100 < 62) {
                int offset = static_cast<int>(rng() % 100000);
                auto before = bytes(name);
                int result = InsertNewRecordAtIndex(name, key, offset);
                if (result == -1) require(bytes(name) == before, "Rejected randomized insertion unchanged");
                else {
                    require(expected.count(key) == 0, "Unique randomized insert");
                    expected[key] = offset;
                    Row row = rawNode(name, result);
                    bool found = false;
                    for (int i = 1; i < 11; i += 2) if (row[i] == key && row[i+1] == offset) found = true;
                    require(row[0] == 0 && found, "Random insert returns final leaf");
                }
            } else {
                auto it = expected.find(key);
                int result = DeleteRecordFromIndex(name, key);
                require(result == (it == expected.end() ? -1 : it->second), "Random deletion matches reference map");
                if (it != expected.end()) expected.erase(it);
            }
            ValidateIndexFile(name);
            require(SearchARecord(name, key) == (expected.count(key) ? expected.at(key) : -1), "Random search matches map");
            if (op % 100 == 0) for (int k = 0; k < 300; ++k)
                require(SearchARecord(name, k) == (expected.count(k) ? expected.at(k) : -1), "Full reference-map comparison");
        }
        std::vector<int> keys;
        for (auto [key, unused] : expected) keys.push_back(key);
        std::shuffle(keys.begin(), keys.end(), rng);
        for (int key : keys) {
            require(DeleteRecordFromIndex(name, key) == expected.at(key), "Drain randomized tree");
            ValidateIndexFile(name);
        }
        require(rawNode(name, 0)[1] == 1, "Drained root is reusable");
        require(InsertNewRecordAtIndex(name, 1000, 0) == 1, "Reuse after emptying");
        ValidateIndexFile(name);
    }
}
void deepTrees() {
    String name = path("deep.bin");
    std::mt19937 rng(41);
    for (int order = 0; order < 3; ++order) {
        CreateIndexFileFile(name, 600);
        std::vector<int> keys(1500);
        std::iota(keys.begin(), keys.end(), 0);
        if (order == 1) std::reverse(keys.begin(), keys.end());
        if (order == 2) std::shuffle(keys.begin(), keys.end(), rng);
        for (int key : keys) {
            require(InsertNewRecordAtIndex(name, key, key * 12) > 0, "Deep insertion");
            ValidateIndexFile(name);
        }
        for (int key : keys) require(SearchARecord(name, key) == key * 12, "Deep search");
        std::shuffle(keys.begin(), keys.end(), rng);
        for (int key : keys) {
            require(DeleteRecordFromIndex(name, key) == key * 12, "Deep deletion");
            ValidateIndexFile(name);
        }
        require(rawNode(name, 0)[1] == 1, "Deep tree empties correctly");
    }
}
}

int main() {
    try {
        directory = std::filesystem::temp_directory_path() /
            ("modified-btree-tests-" + std::to_string(std::random_device{}()));
        std::filesystem::create_directories(directory);
        pdfExamples(); std::cout << "PASS: all 11 PDF checkpoints and persistence\n";
        edgeCases(); std::cout << "PASS: capacity rollback, boundaries, invalid files\n";
        deletionCases(); std::cout << "PASS: left/right borrowing, merge, root collapse\n";
        randomized(); std::cout << "PASS: 10,000 randomized operations against std::map\n";
        deepTrees(); std::cout << "PASS: 1,500-key trees in ascending, descending, shuffled order\n";
        std::filesystem::remove_all(directory);
        std::cout << "All tests passed (" << checks << " assertions).\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << "\nTest files: " << directory << '\n';
        return 1;
    }
}
