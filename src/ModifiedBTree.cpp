#include "ModifiedBTree.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {
constexpr int capacity = 5;
constexpr int minimum = 3;
constexpr int words = 11;
constexpr std::streamoff recordSize = words * sizeof(std::int32_t);
using Entry = std::pair<int, int>;
struct Node {
    int kind = -1;
    int next = -1;
    std::vector<Entry> entries;
};
struct NoSpace {};

// Only touched nodes are staged. A capacity failure discards all changes.
class Index {
    std::fstream file;
    int count;
    std::map<int, Node> changes;
public:
    explicit Index(const String& name) : file(name, std::ios::in | std::ios::out | std::ios::binary) {
        if (!file) throw std::runtime_error("Cannot open index file: " + name);
        file.seekg(0, std::ios::end);
        const auto size = static_cast<std::streamoff>(file.tellg());
        if (size < 2 * recordSize || size % recordSize != 0 || size / recordSize > std::numeric_limits<int>::max())
            throw std::runtime_error("Invalid index file size");
        count = static_cast<int>(size / recordSize);
    }
    int size() const { return count; }
    Node read(int id) {
        if (id < 0 || id >= count) throw std::runtime_error("Node index out of range");
        auto it = changes.find(id);
        if (it != changes.end()) return it->second;
        std::array<std::int32_t, words> raw{};
        file.seekg(static_cast<std::streamoff>(id) * recordSize);
        file.read(reinterpret_cast<char*>(raw.data()), recordSize);
        if (!file) throw std::runtime_error("Cannot read node");
        Node node;
        node.kind = raw[0];
        if (node.kind == -1) {
            node.next = raw[1];
            for (int i = 2; i < words; ++i)
                if (raw[i] != -1) throw std::runtime_error("Invalid free-node padding");
        } else {
            if (node.kind != 0 && node.kind != 1) throw std::runtime_error("Invalid node status");
            bool padding = false;
            for (int i = 1; i < words; i += 2) {
                if (raw[i] == -1 && raw[i + 1] == -1) { padding = true; continue; }
                if (padding || raw[i] < 0 || raw[i + 1] < 0)
                    throw std::runtime_error("Invalid node entry or padding");
                node.entries.emplace_back(raw[i], raw[i + 1]);
            }
        }
        return node;
    }
    void write(int id, const Node& node) { changes[id] = node; }
    int allocate() {
        Node header = read(0);
        if (header.kind != -1) throw std::runtime_error("Invalid header");
        int id = header.next;
        if (id == -1) throw NoSpace{};
        if (id <= 0) throw std::runtime_error("Invalid free list");
        Node free = read(id);
        if (free.kind != -1) throw std::runtime_error("Free list points to an active node");
        header.next = free.next;
        write(0, header);
        write(id, Node{0, -1, {}});
        return id;
    }
    void release(int id) {
        Node header = read(0);
        write(id, Node{-1, header.next, {}});
        header.next = id;
        write(0, header);
    }
    void commit() {
        for (const auto& [id, node] : changes) {
            if (node.entries.size() > capacity) throw std::runtime_error("Cannot store overflowing node");
            std::array<std::int32_t, words> raw;
            raw.fill(-1);
            raw[0] = node.kind;
            if (node.kind == -1) raw[1] = node.next;
            else for (std::size_t j = 0; j < node.entries.size(); ++j) {
                raw[1 + 2 * j] = node.entries[j].first;
                raw[2 + 2 * j] = node.entries[j].second;
            }
            file.seekp(static_cast<std::streamoff>(id) * recordSize);
            file.write(reinterpret_cast<const char*>(raw.data()), recordSize);
            if (!file) throw std::runtime_error("Cannot write node");
        }
        file.flush();
        if (!file) throw std::runtime_error("Cannot flush index file");
    }
};

int maximum(const Node& node) {
    if (node.entries.empty()) throw std::runtime_error("Empty active node");
    return node.entries.back().first;
}
int childPosition(const Node& node, int key) {
    auto it = std::lower_bound(node.entries.begin(), node.entries.end(), key,
        [](const Entry& entry, int value) { return entry.first < value; });
    if (it == node.entries.end()) return static_cast<int>(node.entries.size()) - 1;
    return static_cast<int>(it - node.entries.begin());
}
// Parent entries contain (maximum key in child subtree, child node index).
void refresh(Index& index, Node& parent) {
    for (auto& entry : parent.entries) entry.first = maximum(index.read(entry.second));
}
struct Step { int parent; int position; };
int findLeaf(Index& index, int key, std::vector<Step>& path) {
    int id = 1;
    for (int depth = 0; depth < index.size(); ++depth) {
        Node node = index.read(id);
        if (node.kind == 0) return id;
        if (node.kind != 1 || node.entries.empty()) throw std::runtime_error("Invalid search path");
        int pos = childPosition(node, key);
        path.push_back({id, pos});
        id = node.entries[pos].second;
    }
    throw std::runtime_error("Cycle in tree");
}
auto locate(Node& node, int key) {
    return std::lower_bound(node.entries.begin(), node.entries.end(), key,
        [](const Entry& e, int value) { return e.first < value; });
}
} // namespace

void CreateIndexFileFile(String filename, int numberOfRecords) {
    if (numberOfRecords < 2) throw std::invalid_argument("At least two nodes are required (header and root)");
    std::ofstream file(filename, std::ios::binary | std::ios::trunc);
    if (!file) throw std::runtime_error("Cannot create index file: " + filename);
    for (int i = 0; i < numberOfRecords; ++i) {
        std::array<std::int32_t, words> raw;
        raw.fill(-1);
        raw[1] = i + 1 < numberOfRecords ? i + 1 : -1;
        file.write(reinterpret_cast<const char*>(raw.data()), recordSize);
    }
    file.flush();
    if (!file) throw std::runtime_error("Cannot create complete index file");
}

int InsertNewRecordAtIndex(String filename, int Key, int ByteOffset) {
    if (Key < 0 || ByteOffset < 0) throw std::invalid_argument("Keys and byte offsets must be nonnegative");
    Index index(filename);
    try {
        if (index.read(1).kind == -1) {
            if (index.allocate() != 1) throw std::runtime_error("Empty tree must allocate root at node 1");
            index.write(1, Node{0, -1, {{Key, ByteOffset}}});
            index.commit();
            return 1;
        }
        std::vector<Step> path;
        int id = findLeaf(index, Key, path);
        Node node = index.read(id);
        auto it = locate(node, Key);
        if (it != node.entries.end() && it->first == Key) return -1;
        node.entries.insert(it, {Key, ByteOffset});
        index.write(id, node);

        while (true) {
            node = index.read(id);
            if (path.empty()) {
                if (node.entries.size() > capacity) {
                    const int left = index.allocate();
                    const int right = index.allocate();
                    Node a{node.kind, -1, {node.entries.begin(), node.entries.begin() + minimum}};
                    Node b{node.kind, -1, {node.entries.begin() + minimum, node.entries.end()}};
                    index.write(left, a);
                    index.write(right, b);
                    index.write(1, Node{1, -1, {{maximum(a), left}, {maximum(b), right}}});
                }
                break;
            }
            Step step = path.back();
            path.pop_back();
            Node parent = index.read(step.parent);
            if (node.entries.size() > capacity) {
                bool redistributed = false;
                if (step.position > 0) {
                    int leftId = parent.entries[step.position - 1].second;
                    Node left = index.read(leftId);
                    if (left.entries.size() < capacity) {
                        left.entries.push_back(node.entries.front());
                        node.entries.erase(node.entries.begin());
                        index.write(leftId, left);
                        redistributed = true;
                    }
                }
                if (!redistributed && step.position + 1 < static_cast<int>(parent.entries.size())) {
                    int rightId = parent.entries[step.position + 1].second;
                    Node right = index.read(rightId);
                    if (right.entries.size() < capacity) {
                        right.entries.insert(right.entries.begin(), node.entries.back());
                        node.entries.pop_back();
                        index.write(rightId, right);
                        redistributed = true;
                    }
                }
                if (redistributed) index.write(id, node);
                else {
                    int rightId = index.allocate();
                    Node right{node.kind, -1, {node.entries.begin() + minimum, node.entries.end()}};
                    node.entries.resize(minimum);
                    index.write(id, node);
                    index.write(rightId, right);
                    parent.entries.insert(parent.entries.begin() + step.position + 1, {maximum(right), rightId});
                }
            }
            refresh(index, parent);
            index.write(step.parent, parent);
            id = step.parent;
        }
        // Redistribution or a root split may have moved the newly inserted key.
        std::vector<Step> finalPath;
        int result = findLeaf(index, Key, finalPath);
        index.commit();
        return result;
    } catch (const NoSpace&) {
        return -1;
    }
}

int SearchARecord(String filename, int RecordID) {
    if (RecordID < 0) return -1;
    Index index(filename);
    if (index.read(1).kind == -1) return -1;
    std::vector<Step> path;
    Node leaf = index.read(findLeaf(index, RecordID, path));
    auto it = locate(leaf, RecordID);
    return it != leaf.entries.end() && it->first == RecordID ? it->second : -1;
}

int DeleteRecordFromIndex(String filename, int RecordID) {
    if (RecordID < 0) return -1;
    Index index(filename);
    if (index.read(1).kind == -1) return -1;
    std::vector<Step> path;
    int id = findLeaf(index, RecordID, path);
    Node node = index.read(id);
    auto it = locate(node, RecordID);
    if (it == node.entries.end() || it->first != RecordID) return -1;
    int offset = it->second;
    node.entries.erase(it);
    index.write(id, node);
    while (!path.empty()) {
        Step step = path.back();
        path.pop_back();
        Node parent = index.read(step.parent);
        node = index.read(id);
        if (node.entries.size() < minimum) {
            bool repaired = false;
            if (step.position > 0) {
                int leftId = parent.entries[step.position - 1].second;
                Node left = index.read(leftId);
                if (left.entries.size() > minimum) {
                    node.entries.insert(node.entries.begin(), left.entries.back());
                    left.entries.pop_back();
                    index.write(leftId, left);
                    repaired = true;
                }
            }
            if (!repaired && step.position + 1 < static_cast<int>(parent.entries.size())) {
                int rightId = parent.entries[step.position + 1].second;
                Node right = index.read(rightId);
                if (right.entries.size() > minimum) {
                    node.entries.push_back(right.entries.front());
                    right.entries.erase(right.entries.begin());
                    index.write(rightId, right);
                    repaired = true;
                }
            }
            if (repaired) index.write(id, node);
            else if (step.position > 0) {
                int leftId = parent.entries[step.position - 1].second;
                Node left = index.read(leftId);
                left.entries.insert(left.entries.end(), node.entries.begin(), node.entries.end());
                index.write(leftId, left);
                index.release(id);
                parent.entries.erase(parent.entries.begin() + step.position);
            } else {
                int rightId = parent.entries.at(1).second;
                Node right = index.read(rightId);
                node.entries.insert(node.entries.end(), right.entries.begin(), right.entries.end());
                index.write(id, node);
                index.release(rightId);
                parent.entries.erase(parent.entries.begin() + 1);
            }
        }
        refresh(index, parent);
        index.write(step.parent, parent);
        id = step.parent;
    }
    Node root = index.read(1);
    while (root.kind == 1 && root.entries.size() == 1) {
        int child = root.entries.front().second;
        root = index.read(child);
        index.write(1, root);
        index.release(child);
    }
    if (root.kind == 0 && root.entries.empty()) index.release(1);
    index.commit();
    return offset;
}

void DisplayIndexFileContent(String filename) {
    Index index(filename);
    for (int id = 0; id < index.size(); ++id) {
        Node node = index.read(id);
        std::cout << node.kind;
        if (node.kind == -1) {
            std::cout << ' ' << node.next;
            for (int i = 2; i < words; ++i) std::cout << " -1";
        } else {
            for (auto [key, ref] : node.entries) std::cout << ' ' << key << ' ' << ref;
            for (std::size_t i = node.entries.size(); i < capacity; ++i) std::cout << " -1 -1";
        }
        std::cout << '\n';
    }
}

namespace {
struct Range { int low; int high; };
Range validateSubtree(Index& index, int id, int depth, int& leafDepth, std::set<int>& used) {
    if (id <= 0 || !used.insert(id).second) throw std::runtime_error("Repeated node or invalid child");
    Node node = index.read(id);
    auto n = node.entries.size();
    if (node.kind == -1 || n == 0 || n > capacity || (id != 1 && n < minimum) || (node.kind == 1 && n < 2))
        throw std::runtime_error("Invalid node occupancy");
    for (std::size_t i = 1; i < n; ++i)
        if (node.entries[i - 1].first >= node.entries[i].first) throw std::runtime_error("Unsorted keys");
    if (node.kind == 0) {
        if (leafDepth == -1) leafDepth = depth;
        if (leafDepth != depth) throw std::runtime_error("Leaves have different depths");
        return {node.entries.front().first, node.entries.back().first};
    }
    Range result{};
    int previous = -1;
    for (std::size_t i = 0; i < n; ++i) {
        auto [key, child] = node.entries[i];
        Range range = validateSubtree(index, child, depth + 1, leafDepth, used);
        if (range.high != key || range.low <= previous) throw std::runtime_error("Invalid subtree maximum or overlapping ranges");
        if (i == 0) result.low = range.low;
        previous = result.high = range.high;
    }
    return result;
}
}

void ValidateIndexFile(String filename) {
    Index index(filename);
    Node header = index.read(0);
    if (header.kind != -1) throw std::runtime_error("Invalid header");
    std::set<int> free;
    int id = header.next;
    while (id != -1) {
        if (id <= 0 || !free.insert(id).second) throw std::runtime_error("Invalid or cyclic free list");
        Node node = index.read(id);
        if (node.kind != -1) throw std::runtime_error("Active node on free list");
        id = node.next;
    }
    std::set<int> used;
    if (index.read(1).kind != -1) {
        int depth = -1;
        validateSubtree(index, 1, 0, depth, used);
    } else if (header.next != 1) throw std::runtime_error("Empty tree must have root at free-list head");
    for (int i = 1; i < index.size(); ++i)
        if (used.count(i) + free.count(i) != 1) throw std::runtime_error("Orphaned node or free/active overlap");
}
