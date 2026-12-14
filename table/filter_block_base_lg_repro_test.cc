#include <cstdint>
#include <iostream>
#include <string>

#include "leveldb/filter_policy.h"
#include "leveldb/slice.h"
#include "table/filter_block.h"

int main() {
    const leveldb::FilterPolicy *policy = leveldb::NewBloomFilterPolicy(10);

    // Corrupt filter block with base_lg = 0x40 (64) and 0xFF (-1 as signed char).
    // Per table/filter_block.cc, errors in a filter block must safely return true
    // (potential match) without shift-exponent UB (block_offset >> base_lg_).
    // Layout: [filter_data (0 bytes)] [offset[0] = 0 (4 bytes)] [last_word = 0 (4 bytes)] [base_lg (1 byte)]
    for (uint8_t bad_lg : {uint8_t(64), uint8_t(128), uint8_t(255)}) {
        std::string corrupt(9, '\0');
        corrupt[8] = static_cast<char>(bad_lg);
        leveldb::FilterBlockReader reader(policy, leveldb::Slice(corrupt));
        // Must not invoke shift-exponent UB and must safely return true (error fallback),
        // NOT false (false negative data loss!).
        bool may_match = reader.KeyMayMatch(0, "existing_key");
        if (!may_match) {
            std::cerr << "FALSE NEGATIVE on corrupt base_lg=" << (int)bad_lg << "\n";
            delete policy;
            return 1;
        }
    }
    delete policy;
    return 0;
}
