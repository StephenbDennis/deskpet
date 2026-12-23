// Asks a website something the way the pet does, for tests/secure.mjs.
//
//   program <host> <port> <path> [now] [certificate name in the test]
#include <netdb.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#include <chrono>
#include <fstream>
#include <vector>

#include "../secure.h"

namespace {

class Socket : public Pipe {
 public:
  Socket(const char* host, const char* port) {
    addrinfo hints = {}, *found = nullptr;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, port, &hints, &found)) return;
    for (addrinfo* a = found; a && fd_ < 0; a = a->ai_next) {
      fd_ = socket(a->ai_family, SOCK_STREAM, 0);
      timeval patience = {3, 0};
      setsockopt(fd_, SOL_SOCKET, SO_RCVTIMEO, &patience, sizeof(patience));
      if (connect(fd_, a->ai_addr, a->ai_addrlen)) close(fd_), fd_ = -1;
    }
    freeaddrinfo(found);
  }
  ~Socket() override { close(fd_); }
  bool open() const { return fd_ >= 0; }
  int read(uint8_t* to, size_t most) override {
    int n = recv(fd_, to, most, 0);
    if (n <= 0) return -1;
    if (n > largest) largest = n;
    got += n;
    return n;
  }
  int write(const uint8_t* from, size_t count) override {
    int n = send(fd_, from, count, MSG_NOSIGNAL);
    return n > 0 ? n : -1;
  }
  int got = 0, largest = 0;

 private:
  int fd_ = -1;
};

struct Question {
  char** words;
  int count, result = 0;
} question;

// A root for the tests: "name.dn" and "name.key", as made by the test.
std::vector<uint8_t> load(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

void* ask(void*) {
  char** w = question.words;
  Socket pipe(w[1], w[2]);
  if (!pipe.open()) return printf("no connection\n"), nullptr;
  static std::vector<uint8_t> dn, key;
  static br_x509_trust_anchor mine = {};
  Roots roots = LETS_ENCRYPT;
  if (question.count > 5) {
    dn = load(std::string(w[5]) + ".dn"), key = load(std::string(w[5]) + ".key");
    mine.dn = {dn.data(), dn.size()};
    mine.flags = BR_X509_TA_CA;
    mine.pkey.key_type = BR_KEYTYPE_EC;
    mine.pkey.key.ec = {BR_EC_secp384r1, key.data(), key.size()};
    roots = {&mine, 1};
  }
  uint8_t random[32];
  std::ifstream("/dev/urandom", std::ios::binary).read((char*)random, sizeof(random));
  std::string answer, request = std::string("GET ") + w[3] + " HTTP/1.0\r\nHost: " + w[1] + "\r\nConnection: close\r\n\r\n";
  auto start = std::chrono::steady_clock::now();
  question.result = askSecurely(pipe, w[1], request, random, question.count > 4 && *w[4] ? atoll(w[4]) : time(nullptr), roots, answer, 6000);
  auto took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
  printf("result %d\ntook %d ms\nreceived %d bytes\nmemory %zu bytes\nanswer %zu bytes\n%s\n", question.result, (int)took, pipe.got, secureMemory(), answer.size(), answer.c_str());
  return nullptr;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 4) return fprintf(stderr, "usage: %s host port path [now] [root]\n", argv[0]), 2;
  question.words = argv, question.count = argc;
  // On a stack of its own that starts out painted, to see how much of it gets used.
  constexpr size_t STACK = 256 << 10;
  uint8_t* stack = (uint8_t*)aligned_alloc(4096, STACK);
  memset(stack, 0xA5, STACK);
  pthread_attr_t how;
  pthread_attr_init(&how);
  pthread_attr_setstack(&how, stack, STACK);
  pthread_t thread;
  pthread_create(&thread, &how, ask, nullptr);
  pthread_join(thread, nullptr);
  size_t unused = 0;
  while (unused < STACK && stack[unused] == 0xA5) unused++;
  fprintf(stderr, "stack %zu bytes\n", STACK - unused);
  return question.result ? 1 : 0;
}
