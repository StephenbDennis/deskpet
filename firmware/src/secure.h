// Asks a website one question over a secure connection, in about 13 KB of memory.
#pragma once
#include <bearssl.h>
#include <stdint.h>

#include <string>

class Pipe {   // the plain connection underneath
 public:
  virtual ~Pipe() {}
  virtual int read(uint8_t* to, size_t most) = 0;           // waits for at least one byte; -1 at the end, or after too long
  virtual int write(const uint8_t* from, size_t count) = 0; // at least one; -1 if it can't
};

struct Roots {   // whose word to take for who somebody is
  const br_x509_trust_anchor* list;
  size_t count;
};
extern const Roots LETS_ENCRYPT;

// Sends the request and collects the answer, up to `most` bytes, until the website closes.
// `now` is in seconds since 1970, give or take a day, or -1 if nobody knows. Then expired
// certificates pass too, because the answer is what sets the clock.
// Returns 0, SECURE_NO_MEMORY, or one of BearSSL's errors (BR_ERR_...).
constexpr int SECURE_NO_MEMORY = -1;
int askSecurely(Pipe& pipe, const char* host, const std::string& request, const uint8_t (&random)[32], int64_t now, const Roots& roots, std::string& answer, size_t most);
size_t secureMemory();   // what it takes besides the stack, in one block
