#include <cstdint>
#include <iostream>
#include <string>

#include "leveldb/comparator.h"
#include "leveldb/iterator.h"
#include "table/block.h"
#include "table/format.h"
#include "util/coding.h"

int main() {
    // Craft a corrupt block with 2 restart points where restart[1] = 0xFFFFFFFF (> restarts_).
    // Block layout: [1 valid entry: shared=0, non_shared=1, val_len=1, "a", "1" (5 bytes)]
    //               [restart[0]=0 (4B)] [restart[1]=0xFFFFFFFF (4B)] [num_restarts=2 (4B)]
    std::string raw;
    raw.push_back(0); raw.push_back(1); raw.push_back(1); raw.push_back('a'); raw.push_back('1');
    leveldb::PutFixed32(&raw, 0);
    leveldb::PutFixed32(&raw, 0xFFFFFFFFu);
    leveldb::PutFixed32(&raw, 2);

    leveldb::BlockContents contents;
    contents.data = leveldb::Slice(raw);
    contents.cachable = false;
    contents.heap_allocated = false;

    leveldb::Block block(contents);
    leveldb::Iterator *it = block.NewIterator(leveldb::BytewiseComparator());

    // Seek("z") binary-searches restart[1] = 0xFFFFFFFF -> data_ + 0xFFFFFFFF pointer overflow UB!
    it->Seek("z");
    if (it->Valid() || !it->status().IsCorruption()) {
        std::cerr << "Expected Corruption on corrupt restart point in Seek(), got valid="
                  << it->Valid() << " status=" << it->status().ToString() << "\n";
        delete it;
        return 1;
    }

    // SeekToLast() jumps directly to restart[num_restarts - 1] = 0xFFFFFFFF -> pointer overflow UB!
    delete it; it = block.NewIterator(leveldb::BytewiseComparator()); it->SeekToLast();
    if (it->Valid() || !it->status().IsCorruption()) {
        std::cerr << "Expected Corruption on corrupt restart point in SeekToLast(), got valid="
                  << it->Valid() << " status=" << it->status().ToString() << "\n";
        delete it;
        return 1;
    }

    delete it;
    return 0;
}
