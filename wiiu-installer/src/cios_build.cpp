// From vWii Compat Installer (https://github.com/Xpl0itU/vwii-compat-installer,
// commit dfae4ac), GPLv2: this file is a part of its src/d2x_patcher.cpp (itself adapted from d2x-cios-installer), cut down
// to what installing one cIOS needs. See README.md.
#include "cios_build.h"
#include "embedded.h"
#include "ios_common.h"
#include "installer.h"
#include "tinyxml2.h"
#include "FSAUtils.h"
#include "log.h"
#include "EndianUtils.h"
#include <malloc.h>
#include <string.h>
#include <unistd.h>
#include <vector>
#include <string>
#include <memory>

extern "C" {
#include "wad_tools/tools.h"
}

struct D2XConfig {
    int slot;
    int base;
};

static std::vector<uint8_t> ParseHexBytes(const std::string& str) {

    std::vector<uint8_t> bytes;
    if (str.empty()) return bytes;
    std::string s = str;
    size_t pos = 0;
    while ((pos = s.find(',')) != std::string::npos) {
        bytes.push_back((uint8_t)strtoul(s.substr(0, pos).c_str(), NULL, 16));
        s.erase(0, pos + 1);
    }
    if (!s.empty()) {
        bytes.push_back((uint8_t)strtoul(s.c_str(), NULL, 16));
    }
    return bytes;
}

static bool ApplyBinaryPatch(MemContent* content, int32_t offset, const std::vector<uint8_t>& origBytes, const std::vector<uint8_t>& newBytes) {
    if (origBytes.empty() || newBytes.empty()) return false;
    if (offset < 0 || (uint32_t)offset + origBytes.size() > content->size) return false;
    if ((uint32_t)offset + newBytes.size() > content->size) return false;
    
    if (memcmp(content->data + offset, origBytes.data(), origBytes.size()) == 0) {
        memcpy(content->data + offset, newBytes.data(), newBytes.size());
        return true;
    }
    
    return false;
}

// A file of a d2x version folder. A path under "embedded:" is one of
// the files built into the program (embedded.cpp), any other a file to read.
static bool ReadD2XFile(const std::string& path, uint8_t** outBuf, uint32_t* outSize) {
    if (path.rfind("embedded:", 0) == 0) {
        std::string name = path.substr(path.find_last_of('/') + 1);
        for (unsigned i = 0; i < embedded_count; i++) {
            if (name == embedded_files[i].name) {
                uint32_t size = embedded_files[i].size;
                uint8_t* buf = (uint8_t*)memalign(0x40, (size + 0x3F) & ~0x3F);
                if (!buf) return false;
                memcpy(buf, embedded_files[i].data, size);
                *outBuf = buf;
                *outSize = size;
                return true;
            }
        }
        return false;
    }
    return ReadFileToBuffer(path, outBuf, outSize);
}


static bool AppendModule(MemIOS& ios, const std::string& versionFolder, const std::string& moduleName, int tmdModuleId) {
    if (ios.numContents >= ios.maxContents) {
        Patcher_Log("Too many contents to append!\n");
        return false;
    }

    std::string path = versionFolder + "/" + moduleName + ".app";

    uint8_t* moduleData = NULL;
    uint32_t moduleSize = 0;

    if (!ReadD2XFile(path, &moduleData, &moduleSize)) {
        Patcher_Log("Failed to read module " + path + "\n");
        return false;
    }

    uint32_t maxCid = 0;
    for (uint32_t i = 0; i < ios.numContents; i++) {
        if (ios.contents[i].cid > maxCid) {
            maxCid = ios.contents[i].cid;
        }
    }
    uint32_t newContentId = maxCid + 1;

    // Update TMD record
    TitleContentRecord* records = ios.tmd->contents;

    if (tmdModuleId != -1) {
        // Move original content to end
        uint32_t oldIdx = ios.numContents++;
        ios.contents[oldIdx] = ios.contents[tmdModuleId];

        // Put new module at tmdModuleId
        uint32_t idx = tmdModuleId;
        ios.contents[idx].cid = newContentId;
        ios.contents[idx].size = moduleSize;
        ios.contents[idx].data = moduleData;

        // Copy original TMD record to end and update its index
        records[oldIdx] = records[tmdModuleId];
        records[oldIdx].index = ToBE16(oldIdx);

        // Overwrite tmdModuleId TMD record for the new module
        memset(&records[idx], 0, sizeof(TitleContentRecord));
        records[idx].contentId = ToBE32(newContentId);
        records[idx].index = ToBE16(idx);
        records[idx].type = ToBE16(1);
        records[idx].size = ToBE64(moduleSize);
        sha(moduleData, moduleSize, records[idx].hash.data());
    } else {
        // Just append new content
        uint32_t idx = ios.numContents++;
        ios.contents[idx].cid = newContentId;
        ios.contents[idx].size = moduleSize;
        ios.contents[idx].data = moduleData;

        memset(&records[idx], 0, sizeof(TitleContentRecord));
        records[idx].contentId = ToBE32(newContentId);
        records[idx].index = ToBE16(idx);
        records[idx].type = ToBE16(1);
        records[idx].size = ToBE64(moduleSize);
        sha(moduleData, moduleSize, records[idx].hash.data());
    }

    // Update numContents in TMD header
    ios.tmd->numContents = ToBE16(ios.numContents);
    ios.tmdSize += sizeof(TitleContentRecord);

    return true;
}

// Builds one cIOS from the map and the modules of versionFolder and writes it to
// config.slot. strict: a module that cannot be read or a patch that does not
// match the base IOS fails the slot (nothing is written), where the standard
// slots carry on as they always have.
static bool InstallD2XConfig(tinyxml2::XMLDocument& doc, const std::string& versionFolder, const D2XConfig& config, bool strict) {
    Patcher_Log("Installing cIOS slot " + std::to_string(config.slot) + " (base " + std::to_string(config.base) + ")...\n");
    
    tinyxml2::XMLElement* root = doc.RootElement();
    tinyxml2::XMLElement* group = root ? root->FirstChildElement("ciosgroup") : NULL;
    tinyxml2::XMLElement* baseEl = NULL;
    if (group) {
        for (tinyxml2::XMLElement* el = group->FirstChildElement("base"); el != NULL; el = el->NextSiblingElement("base")) {
            if (el->IntAttribute("ios") == config.base) {
                baseEl = el;
                break;
            }
        }
    }
    
    if (!baseEl) {
        Patcher_Log("Could not find configuration in XML.\n");
        sleep(1);
        return false;
    }
    
    auto ios = ReadBaseIOS(config.base);
    if (!ios) {
        sleep(1);
        return false;
    }
    
    bool slotFailed = false;
    for (tinyxml2::XMLElement* cEl = baseEl->FirstChildElement("content"); cEl != NULL; cEl = cEl->NextSiblingElement("content")) {
        int tmdModuleId = cEl->IntAttribute("tmdmoduleid", -1);
        int id = cEl->IntAttribute("id", -1);
        const char* moduleAttr = cEl->Attribute("module");
        
        if (moduleAttr) {
            if (!AppendModule(*ios, versionFolder, moduleAttr, tmdModuleId) && strict) {
                slotFailed = true;
                break;
            }
        } else {
            if (id == -1) {
                Patcher_Log("Missing id attribute for content patch in CIOSMAPS.xml\n");
                slotFailed = true;
                break;
            }
            MemContent* content = NULL;
            for (uint32_t j = 0; j < ios->numContents; j++) {
                if (ios->contents[j].cid == (uint32_t)id) {
                    content = &ios->contents[j];
                    break;
                }
            }
            if (!content) {
                Patcher_Log("Failed to find content ID " + std::to_string(id) + " for patching.\n");
                slotFailed = true;
                break;
            }
            
            bool patched = false;
            for (tinyxml2::XMLElement* pEl = cEl->FirstChildElement("patch"); pEl != NULL; pEl = pEl->NextSiblingElement("patch")) {
                int offset = pEl->IntAttribute("offset", 0);
                const char* orig = pEl->Attribute("originalbytes");
                const char* newb = pEl->Attribute("newbytes");
                if (orig && newb) {
                    if (ApplyBinaryPatch(content, offset, ParseHexBytes(orig), ParseHexBytes(newb))) {
                        patched = true;
                    } else if (strict) {
                        Patcher_Log("Patch at offset " + std::to_string(offset) + " of content " + std::to_string(id) + " does not match the base IOS.\n");
                        slotFailed = true;
                    }
                }
            }
            if (patched) {
                TitleContentRecord* records = ios->tmd->contents;
                for (uint32_t k = 0; k < ios->numContents; k++) {
                    if (FromBE32(records[k].contentId) == (uint32_t)id) {
                        uint16_t type = FromBE16(records[k].type);
                        if (type & 0x8000) {
                            records[k].type = ToBE16(type & ~0x8000);
                        }
                        sha(content->data, content->size, records[k].hash.data());
                        break;
                    }
                }
            }
        }
    }
    
    bool ok = false;
    if (!slotFailed) {
        ok = WritePatchedIOS(config.slot, *ios);
        if (ok) {
            Patcher_Log("Successfully installed slot " + std::to_string(config.slot) + ".\n");
        } else {
            Patcher_Log("Failed to write slot " + std::to_string(config.slot) + ".\n");
        }
    }
    sleep(1);
    return ok;
}

bool InstallD2XCustomSlot(const std::string& versionFolder, int slot, int base) {
    std::string parentDir = versionFolder;
    size_t lastSlash = parentDir.find_last_of('/');
    if (lastSlash != std::string::npos) {
        parentDir = parentDir.substr(0, lastSlash);
    }

    uint8_t* xmlData = NULL;
    uint32_t xmlSize = 0;
    if (!ReadD2XFile(parentDir + "/ciosmaps.xml", &xmlData, &xmlSize)) {
        Patcher_Log("Failed to read ciosmaps.xml\n");
        return false;
    }

    tinyxml2::XMLDocument doc;
    tinyxml2::XMLError parseResult = doc.Parse((const char*)xmlData, xmlSize);
    free(xmlData);
    if (parseResult != tinyxml2::XML_SUCCESS) {
        Patcher_Log("Failed to parse ciosmaps.xml\n");
        return false;
    }

    return InstallD2XConfig(doc, versionFolder, {slot, base}, true);
}
