// App Store backend: browse GitHub repositories and download files (IR remote libraries, themes,
// notes, anything) straight to the SD card, or to flash when no card is present.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "Storage/Storage.h"
#include "Store/JsonScan.h"

namespace Store {

struct Source {
  char label[28];
  char owner[32];
  char repo[40];
  char path[60];       // start folder inside the repository ("" = root)
  char destBase[40];   // where downloads go, e.g. "/NOU/ir"
};

enum class Err : uint8_t { None, NoWifi, Http, Parse, Storage, TooLarge, Other };

const Source& irdbSource();                    // Lucaslhm/Flipper-IRDB -> /NOU/ir
int loadUserSources(Source* out, int max);     // /NOU/store/sources.txt, one "owner/repo[/path]" per line
bool addUserSource(const char* spec);          // appends a line (validated); false if malformed

// Lists a folder of the repository. Returns the entry count, -1 on error.
int listFolder(const Source& s, const char* subPath, RepoEntry* out, int max, Err& err, int* httpCode);
// Downloads one file of the repository; the saved path is written to savedPath.
bool downloadFile(const Source& s, const char* subPath, const char* name, char* savedPath, size_t cap, Err& err, int* httpCode);
// Downloads any https URL into /NOU/downloads.
bool downloadUrl(const char* url, char* savedPath, size_t cap, Err& err, int* httpCode);

const char* errText(Err e, int httpCode);

}  // namespace Store
