// HTTPS download helper (streams into a sink, never buffers a whole file in RAM).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace Net {

class Sink {
 public:
  virtual ~Sink() {}
  virtual bool write(const uint8_t* data, size_t len) = 0;   // false aborts the transfer
};

enum class Result : uint8_t { Ok, NoWifi, BadUrl, Http, Connect, TooLarge, SinkFailed };

// https:// only. maxBytes protects flash and time; httpCode receives the HTTP status if known.
Result get(const char* url, Sink& sink, size_t maxBytes, int* httpCode);
const char* resultText(Result r, int httpCode);
bool tlsVerified();   // true when the certificate bundle is available and used

}  // namespace Net
