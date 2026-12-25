#include "ModifiedBTree.h"

#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
int integer(const std::string& value) {
    std::size_t end = 0;
    long long result = std::stoll(value, &end);
    if (end != value.size() || result < std::numeric_limits<int>::min() || result > std::numeric_limits<int>::max())
        throw std::invalid_argument("Expected a 32-bit integer: " + value);
    return static_cast<int>(result);
}
std::string prompt(const std::string& label) {
    std::cout << label << std::flush;
    std::string result;
    if (!std::getline(std::cin, result)) throw std::runtime_error("Input ended");
    return result;
}
void usage() {
    std::cout << "Modified B-tree index (C++17)\n"
              << "  btree                         Interactive menu\n"
              << "  btree create FILE N           Create N nodes, including header (overwrites FILE)\n"
              << "  btree insert FILE KEY OFFSET  Insert a unique nonnegative key and offset\n"
              << "  btree search FILE KEY         Print record byte offset\n"
              << "  btree delete FILE KEY         Delete key and print its old byte offset\n"
              << "  btree display FILE            Print 11 integers per node\n"
              << "  btree validate FILE           Check tree and free-list invariants\n"
              << "  btree demo FILE               Reproduce PDF insertions in a new 10-node file\n"
              << "Exit codes: 0 = success, 1 = error, 2 = absent/duplicate/no space.\n";
}
void demo(const String& name) {
    const std::vector<std::pair<int, int>> records = {
        {3,12},{7,24},{10,48},{24,60},{14,72},{19,84},{30,96},
        {15,108},{1,120},{5,132},{2,144},{8,156},{9,168},{6,180},
        {4,192},{11,204},{12,216},{13,228},{17,240},{18,252},{16,264},{0,276}
    };
    CreateIndexFileFile(name, 10);
    std::cout << "Initial file:\n";
    DisplayIndexFileContent(name);
    for (auto [key, offset] : records) {
        int node = InsertNewRecordAtIndex(name, key, offset);
        if (node == -1) throw std::runtime_error("Demo insertion failed");
        ValidateIndexFile(name);
        std::cout << "\nInsert: " << key << ", " << offset << " (node " << node << ")\n";
        DisplayIndexFileContent(name);
    }
}
void menu() {
    std::cout << "Modified B-tree binary index\n";
    String name = prompt("Index filename [index.bin]: ");
    if (name.empty()) name = "index.bin";
    while (std::cin) {
        std::cout << "\nFile: " << name << "\n"
                  << "1. Create index (overwrites file)\n2. Insert\n3. Search\n4. Delete\n"
                  << "5. Display\n6. Validate\n7. Change file\n8. Assignment demo (overwrites file)\n0. Exit\n";
        try {
            int choice = integer(prompt("Choice: "));
            if (choice == 0) return;
            switch (choice) {
            case 1: {
                int count = integer(prompt("Number of nodes, including header: "));
                if (prompt("Create/overwrite " + name + "? Type yes: ") == "yes") {
                    CreateIndexFileFile(name, count);
                    std::cout << "Index created.\n";
                }
                break;
            }
            case 2: {
                int key = integer(prompt("Key: "));
                int offset = integer(prompt("Data-file byte offset: "));
                int node = InsertNewRecordAtIndex(name, key, offset);
                if (node == -1) std::cout << "Insertion failed: duplicate key or insufficient free nodes.\n";
                else std::cout << "Inserted in node " << node << ".\n";
                break;
            }
            case 3: {
                int result = SearchARecord(name, integer(prompt("Key: ")));
                if (result == -1) std::cout << "Key not found.\n";
                else std::cout << "Byte offset: " << result << '\n';
                break;
            }
            case 4: {
                int result = DeleteRecordFromIndex(name, integer(prompt("Key: ")));
                if (result == -1) std::cout << "Key not found.\n";
                else std::cout << "Deleted. Previous byte offset: " << result << '\n';
                break;
            }
            case 5: DisplayIndexFileContent(name); break;
            case 6: ValidateIndexFile(name); std::cout << "Index is valid.\n"; break;
            case 7: {
                String next = prompt("Index filename: ");
                if (next.empty()) throw std::invalid_argument("Filename cannot be empty");
                name = next;
                break;
            }
            case 8:
                if (prompt("Run demo and overwrite " + name + "? Type yes: ") == "yes") demo(name);
                break;
            default: std::cout << "Choose a listed menu option.\n";
            }
        } catch (const std::exception& e) {
            if (!std::cin) return;
            std::cerr << "Error: " << e.what() << '\n';
        }
    }
}
}

int main(int argc, char* argv[]) {
    try {
        if (argc == 1) { menu(); return 0; }
        const std::string command = argv[1];
        if (command == "--help" || command == "-h") { usage(); return 0; }
        if (command == "create" && argc == 4) {
            CreateIndexFileFile(argv[2], integer(argv[3]));
            std::cout << "Index created.\n";
        } else if (command == "insert" && argc == 5) {
            int result = InsertNewRecordAtIndex(argv[2], integer(argv[3]), integer(argv[4]));
            std::cout << result << '\n';
            return result == -1 ? 2 : 0;
        } else if ((command == "search" || command == "delete") && argc == 4) {
            int key = integer(argv[3]);
            int result = command == "search" ? SearchARecord(argv[2], key) : DeleteRecordFromIndex(argv[2], key);
            std::cout << result << '\n';
            return result == -1 ? 2 : 0;
        } else if (command == "display" && argc == 3) DisplayIndexFileContent(argv[2]);
        else if (command == "validate" && argc == 3) { ValidateIndexFile(argv[2]); std::cout << "Index is valid.\n"; }
        else if (command == "demo" && argc == 3) demo(argv[2]);
        else { usage(); return 1; }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }
}
