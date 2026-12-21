// Copyright (c) 2026, Ampere Computing LLC
// SPDX-License-Identifier: BSD-3-Clause

#include "memory_stream/memory_stream.h"

#include <cstdint>
#include <cstdlib>
#include <fcntl.h>
#include <fmt/format.h>
#include <iostream>
#include <set>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

// FIXME: remove
using namespace perf_streams::memory_stream;

static long data_count{0}, inst_count{0}, access_count{0}, bytes_count{0}, read_count{0}, bytes_read_count{0},
    write_count{0}, bytes_write_count{0}, readunique_count{0}, bytes_readunique_count{0};
static bool summary_only{false};

std::set<uint64_t> unique_lines;

/* isolate access print so different versions can use */
void access_process(Access& access)
{
    access_count++;
    bytes_count += access.size();

    switch (access.source()) {
    case Access_Source_DATA:
        data_count++;
        if (!summary_only)
            std::cout << "DATA ";
        break;
    case Access_Source_INSTRUCTION:
        inst_count++;
        if (!summary_only)
            std::cout << "CODE ";
        break;
    default:
        if (!summary_only)
            std::cout << "OTHR ";
        break;
    }

    switch (access.type()) {
    case Access_Type_READ:
        if (!summary_only)
            std::cout << "READ      : ";
        read_count++;
        bytes_read_count += access.size();
        break;
    case Access_Type_WRITE:
        if (!summary_only)
            std::cout << "WRITE     : ";
        write_count++;
        bytes_write_count += access.size();
        break;
    case Access_Type_READUNIQUE:
        if (!summary_only)
            std::cout << "READUNIQUE: ";
        readunique_count++;
        bytes_readunique_count += access.size();
        break;
    default:
        if (!summary_only)
            std::cout << "UNKNOWN  : ";
        break;
    }

    if (!summary_only) {
        std::cout << "physical address: 0x" << std::hex << access.physical_address() << " ";
        std::cout << "virtual address: 0x" << std::hex << access.virtual_address() << " ";
        std::cout << "size: " << std::dec << access.size() << " ";
        std::cout << "offset: " << std::dec << access.offset() << " ";
        std::cout << "originator id: " << std::dec << access.originator_id() << " ";
        std::cout << "program counter: 0x" << std::hex << access.program_counter() << " " << '\n';
    }

    unique_lines.insert(access.physical_address());

    access.Clear();
}

/* main parsing algorithm */
int main(int argc, char** argv)
{
    if (argc < 2) {
        std::cout << "memory_stream_viewer [--summary] [memory stream]" << '\n';
        exit(EXIT_FAILURE);
    }

    const char* stream_path = argv[1];
    if (std::string(argv[1]) == "-s" || std::string(argv[1]) == "--summary") {
        if (argc < 3) {
            std::cout << "memory_stream_viewer [--summary] [memory stream]" << '\n';
            exit(EXIT_FAILURE);
        }
        summary_only = true;
        stream_path = argv[2];
    } else if (argc != 2) {
        std::cout << "memory_stream_viewer [--summary] [memory stream]" << '\n';
        exit(EXIT_FAILURE);
    }

    MemoryStreamReader reader(stream_path);
    Access access;
    Event event;

    bool parsing{true};

    std::cout << "Memory stream is version " << reader.version() << "\n" << '\n';

    while (parsing) {
        switch (reader.version()) {
        case 1:
            // if version 1, read access
            if (reader.read(access)) {
                access_process(access);
            } else {
                parsing = false;
            }
            break;
        default:
            // if version 2 or higher, read event
            if (reader.read(event)) {
                if (event.has_access()) {
                    access = event.access();
                    access_process(access);

                } else if (event.has_control()) {
                    const auto& control = event.control();
                    if (!summary_only)
                        std::cout << "CONTROL: ";

                    if (!summary_only) {
                        switch (control.type()) {
                        case Control_Type_START_MEMORY:
                            std::cout << "START_MEMORY";
                            break;
                        case Control_Type_END_MEMORY:
                            std::cout << "END_MEMORY";
                            break;
                        case Control_Type_START_CACHE_FLUSH:
                            std::cout << "START_CACHE_FLUSH";
                            break;
                        case Control_Type_END_CACHE_FLUSH:
                            std::cout << "END_CACHE_FLUSH";
                            break;
                        default:
                            std::cout << "UNKNOWN";
                            break;
                        }
                        std::cout << '\n';
                    }
                }

                event.Clear();

            } else {
                parsing = false;
            }
            break;
        }
    }

    std::cout << std::dec << '\n';
    if (reader.filter_was_unified()) {
        std::cout << "Note: Accesses filtered through unified " << reader.filter_dcache_size() << "-byte cache" << '\n'
                  << '\n';
    } else {
        std::cout << "Note: Accesses filtered through split " << reader.filter_dcache_size() << "-byte dcache and "
                  << reader.filter_icache_size() << "-byte icache." << '\n'
                  << '\n';
    }
    std::cout << "total access count = " << access_count << '\n';
    std::cout << "data count = " << data_count << '\n';
    std::cout << "code count = " << inst_count << '\n';
    std::cout << "read count = " << read_count << '\n';
    std::cout << "write count = " << write_count << '\n';
    std::cout << "readunique count = " << readunique_count << '\n';
    std::cout << "total bytes count = " << bytes_count << '\n';
    std::cout << "bytes read count = " << bytes_read_count << '\n';
    std::cout << "bytes write count = " << bytes_write_count << '\n';
    std::cout << "bytes readunique count = " << bytes_readunique_count << '\n';
    std::cout << "unique lines = " << unique_lines.size() << '\n';

    exit(EXIT_SUCCESS);
}
