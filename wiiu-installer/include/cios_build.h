#pragma once
#include <string>

// Builds one d2x cIOS from the map (ciosmaps.xml beside versionFolder) and the
// modules of versionFolder, on the console's own base IOS, and writes it to
// slot. A versionFolder under "embedded:" takes them from the files built in.
// Fails, writing nothing, if a module named by the map is missing or a patch
// does not match the base IOS.
bool InstallD2XCustomSlot(const std::string& versionFolder, int slot, int base);
