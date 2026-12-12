// Chunk-boundary test for the GitHub listing scanner: every chunk size from 1 to 60 must give the same result.
#include <stdio.h>
#include <string>
#include <vector>
#include "Store/JsonScan.h"
using namespace Store;
static std::vector<std::string> gOut;
static void emit(void*, const RepoEntry& e) { char b[96]; snprintf(b, sizeof b, "%s|%d|%u", e.name, e.dir ? 1 : 0, (unsigned)e.size); gOut.push_back(b); }
int main() {
  const std::string json =
    "[{\"name\":\"Samsung TV (2019)\",\"path\":\"TVs/Samsung TV (2019)\",\"sha\":\"a1\",\"size\":0,\"url\":\"https://api.github.com/x?ref=main\",\"html_url\":\"h\",\"git_url\":\"g\",\"download_url\":null,\"type\":\"dir\",\"_links\":{\"self\":\"s\",\"git\":\"g\",\"html\":\"h\"}},\n"
    " {\"name\":\"Re\\\"mote\\\\x.ir\",\"path\":\"a\",\"sha\":\"b\",\"size\":123456,\"url\":\"u\",\"html_url\":\"h\",\"git_url\":\"g\",\"download_url\":\"https://raw.githubusercontent.com/o/r/main/a.ir\",\"type\":\"file\",\"_links\":{\"self\":\"s\"}},\n"
    " {\"type\":\"file\",\"size\":42,\"name\":\"order_swapped.ir\"},\n"
    " {\"name\":\"unicode_\\u00e9.ir\",\"type\":\"file\",\"size\":7,\"extra\":{\"deep\":[1,2,{\"name\":\"IGNORED\",\"size\":999}]}}]";
  std::vector<std::string> ref;
  for (size_t chunk = 1; chunk <= 60; chunk++) {
    gOut.clear();
    JsonScan scan(emit, nullptr);
    for (size_t i = 0; i < json.size(); i += chunk) scan.feed(json.data() + i, json.size() - i < chunk ? json.size() - i : chunk);
    if (chunk == 1) ref = gOut;
    if (gOut != ref) { printf("MISMATCH at chunk %zu\n", chunk); return 1; }
    if (!scan.sawArray()) { printf("no array seen\n"); return 1; }
  }
  for (auto& s : ref) printf("  %s\n", s.c_str());
  printf("entries=%zu, all chunk sizes agree\n", ref.size());
  return ref.size() == 4 ? 0 : 1;
}
