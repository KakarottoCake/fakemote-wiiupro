// From vWii Compat Installer (https://github.com/Xpl0itU/vwii-compat-installer,
// commit dfae4ac), GPLv2: this file is a part of its include/ios_common.h, cut down
// to what installing one cIOS needs. See README.md.
#pragma once

#include "title.h"
#include <coreinit/filesystem_fsa.h>
#include <memory>
#include <string>
#include <vector>
#include <stdint.h>

struct MemContent {
    uint32_t cid;
    uint32_t size;
    uint8_t* data;
};

struct MemIOS {
    TitleTmd* tmd = nullptr;
    uint32_t tmdSize = 0;
    TitleTicket* ticket = nullptr;
    uint32_t ticketSize = 0;
    MemContent* contents = nullptr;
    uint32_t numContents = 0;
    uint32_t maxContents = 0;

    ~MemIOS();
    MemIOS() = default;
    MemIOS(const MemIOS&) = delete;
    MemIOS& operator=(const MemIOS&) = delete;
};

void Patcher_Log(const std::string& msg);
std::string ToHexString(uint32_t val, int width = 8);

std::unique_ptr<MemIOS> ReadBaseIOS(uint32_t baseIos);
bool WritePatchedIOS(uint32_t titleIdLow, MemIOS& ios);
