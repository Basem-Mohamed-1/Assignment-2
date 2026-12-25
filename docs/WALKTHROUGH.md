# Implementation walkthrough

## 1. Why this is a modified B-tree

This assignment's internal entries store one maximum key per child. Data offsets remain in the leaves. For example:

```text
Node 1: 1 10 2 24 3 -1 -1 -1 -1 -1 -1
```

The root is internal. Keys at most 10 go to node 2; keys greater than 10 go to node 3. The maximum in node 3 is 24. When inserting a key above 24, take the last child and then update the maximum afterward. Internal maximum keys are routing metadata; they do not represent additional data records.

A conventional textbook B-tree with promoted median records would not reproduce these tables. Here, splitting preserves all key/offset pairs in leaves and adds child maxima to the parent.

## 2. How a record reaches disk

`CreateIndexFileFile` writes one array of eleven `int32_t` integers per node. It avoids writing a C++ struct directly, which could add padding or attempt to serialize the vector's memory address.

The private `Index` class opens the file in binary read/write mode. To load node `i`, it seeks to `i * 44`, reads eleven integers, and converts them into an in-memory `Node`:

```text
kind    -1 = free, 0 = leaf, 1 = internal
next    next free-node index, used only when kind == -1
entries sorted vector of at most five (key, reference) pairs on disk
```

A vector can temporarily hold six entries while insertion resolves overflow. `commit` refuses to serialize more than five pairs.

## 3. The free list

A new 10-node file links `0 -> 1 -> 2 -> ... -> 9 -> -1`, with node 0 acting only as the head holder. Allocation removes the head's next node, updates node 0, and stages an active empty node at that index. Release writes a free node pointing to the previous head and updates node 0 to point to the released index.

No active data is placed in node 0. Root growth keeps node 1 active; root shrinking copies a child into node 1. After the last deletion, node 1 becomes free and is placed at the head, so the next insertion gets node 1 again.

## 4. Trace the first split

After inserting `3, 7, 10, 24, 14`, node 1 holds five sorted pairs:

```text
(3,12) (7,24) (10,48) (14,72) (24,60)
```

Inserting `(19,84)` makes six pairs. Since this is the root, allocate nodes 2 and 3:

```text
node 2: (3,12) (7,24) (10,48)
node 3: (14,72) (19,84) (24,60)
root:   (10,2) (24,3)
```

The returned insertion result is 3, the final leaf containing 19. The free-list head becomes 4.

## 5. Trace the redistribution of key 6

Before inserting `(6,180)`, the root's ordered children are nodes 2, 4, and 3. Node 4 contains `5,7,8,9,10`; node 2 contains `1,2,3`. Inserting 6 temporarily gives node 4 six entries:

```text
5,6,7,8,9,10
```

Its left sibling has room. Move the smallest entry, `(5,132)`, to node 2. Node 4 now contains `6,7,8,9,10`. Update node 2's maximum in the root from 3 to 5. No new node is allocated.

Siblings are adjacent children in the parent vector. Node indices themselves need not be consecutive or sorted.

## 6. Trace the final root growth

Before inserting key 0, the root already has five children. Its first leaf is full and the adjacent sibling is full. Split the overflowing leaf, keeping `0,1,2` in node 2 and allocating node 7 for `3,4,5`.

The root now temporarily has six child references. Allocate nodes 8 and 9 to hold three references each, then rewrite node 1:

```text
root 1: (10,8) (30,9)
node 8: (2,2) (5,7) (10,4)
node 9: (15,3) (18,5) (30,6)
```

All nine available nodes are now active. The header's free-list head is `-1`. Key 0's final location is node 2.

## 7. Deletion repair

Start with keys 1 through 7. The leaves contain `[1,2,3]` and `[4,5,6,7]`. Deleting 1 leaves only two entries in the left leaf. The right sibling can lend its smallest entry, 4. The leaves become `[2,3,4]` and `[5,6,7]`; update the left maximum in the parent to 4.

Deleting 2 next leaves `[3,4]`. The right sibling has exactly the minimum of three entries, so it cannot lend. Merge them into `[3,4,5,6,7]`, free the right node, and remove its parent reference. The root now has one child. Copy that child's contents into node 1 and free the child node.

Internal underflow uses the same operations on `(subtree maximum, child index)` entries. Moving an internal entry moves the reference to an entire subtree; no data records need to be rewritten in its descendants.

## 8. Why failed insertion is safe

Consider a root with five keys and only one free node. Splitting it needs two free nodes. The first allocation changes only the in-memory staging map. When the second allocation throws `NoSpace`, the insert function returns `-1` without calling `commit`. Neither the header nor any record was written, so even the first allocation is undone.

This guarantee covers insufficient-capacity failures. The program does not use a journal for hardware failures during disk writes.

## 9. Complexity

Let `h` be the tree height. Each node contains at most five entries, so scanning, inserting, or shifting entries within a node has constant cost.

Search reads at most one node per level. Insertion and deletion visit the search path and at most a constant number of siblings per level. Their node I/O is `O(h)`, with `h = O(log n)` for a balanced tree. The staging map uses `O(h)` nodes and adds `O(log h)` lookup overhead per staged access. The validator scans the whole file/tree and is intended for checking and testing, not normal lookup.

## 10. Questions to be ready to explain

1. Why does an internal key equal the maximum in its child subtree?
2. Why do root splits allocate two nodes, while ordinary splits allocate one?
3. Why can insertion succeed when the free-list head is `-1`?
4. Why must ancestor maxima change even when no split occurs?
5. Why does the insert function search again before returning its leaf index?
6. Why can an underfull two-entry node merge with a three-entry sibling?
7. How is node 1 preserved as the root after deleting many records?
8. How does staging prevent a half-completed allocation on capacity failure?
9. What is the difference between a data-file byte offset and an index-file node index?
10. Why is `-1` reserved, while a key or offset of zero is valid?
