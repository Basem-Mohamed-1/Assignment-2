#pragma once

#include <string>

// The assignment uses String in its required function headers.
using String = std::string;

void CreateIndexFileFile(String filename, int numberOfRecords);
int InsertNewRecordAtIndex(String filename, int Key, int ByteOffset);
void DisplayIndexFileContent(String filename);
int SearchARecord(String filename, int RecordID);

// Deletion returns the deleted record's offset, or -1 when absent.
int DeleteRecordFromIndex(String filename, int RecordID);

// Throws std::runtime_error if the tree, file layout, or free list is invalid.
void ValidateIndexFile(String filename);
