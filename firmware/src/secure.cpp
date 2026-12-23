#include "secure.h"

#include <memory>
#include <new>

#include "roots.h"

const Roots LETS_ENCRYPT = {TAs, TAs_NUM};

namespace {

// It asks for pieces of 512 bytes, the size of `out`. Should a website not listen, `in`
// has room for larger ones.
struct Session {
  br_ssl_client_context client;
  br_x509_minimal_context judge;
  br_sslio_context io;
  uint8_t in[4096 + 325], out[512 + 85];   // with what the encryption adds
};

int readPipe(void* pipe, unsigned char* to, size_t most) { return static_cast<Pipe*>(pipe)->read(to, most); }
int writePipe(void* pipe, const unsigned char* from, size_t count) { return static_cast<Pipe*>(pipe)->write(from, count); }

int inDate(void* now, uint32_t fromDay, uint32_t fromSecond, uint32_t toDay, uint32_t toSecond) {
  constexpr int64_t DAY = 86400, UNTIL_1970 = 719528;   // days in the years from 0 to 1969
  const int64_t t = *static_cast<int64_t*>(now) + UNTIL_1970 * DAY;
  if (*static_cast<int64_t*>(now) < 0) return 0;
  if (t < fromDay * DAY + fromSecond - DAY) return -1;
  return t > toDay * DAY + toSecond + DAY ? 1 : 0;
}

void prepare(Session& s, const Roots& roots, int64_t* now) {
  static const uint16_t CIPHERS[] = {
      BR_TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256, BR_TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256,
      BR_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256,       BR_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,
      BR_TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384,       BR_TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384,
  };
  br_ssl_engine_context& e = s.client.eng;
  br_ssl_client_zero(&s.client);
  br_ssl_engine_set_versions(&e, BR_TLS12, BR_TLS12);
  br_ssl_engine_set_suites(&e, CIPHERS, sizeof(CIPHERS) / sizeof(CIPHERS[0]));
  br_ssl_engine_set_default_ec(&e);
  br_ssl_engine_set_default_ecdsa(&e);
  br_ssl_engine_set_default_rsavrfy(&e);
  br_ssl_engine_set_default_chapol(&e);
  br_ssl_engine_set_default_aes_gcm(&e);
  br_ssl_engine_set_prf_sha256(&e, &br_tls12_sha256_prf);
  br_ssl_engine_set_prf_sha384(&e, &br_tls12_sha384_prf);

  br_x509_minimal_init(&s.judge, &br_sha256_vtable, roots.list, roots.count);
  br_x509_minimal_set_rsa(&s.judge, br_rsa_pkcs1_vrfy_get_default());
  br_x509_minimal_set_ecdsa(&s.judge, br_ec_get_default(), br_ecdsa_vrfy_asn1_get_default());
  br_x509_minimal_set_minrsa(&s.judge, 256);
  br_x509_minimal_set_time_callback(&s.judge, now, inDate);
  static const struct { int id; const br_hash_class* hash; } HASHES[] = {{br_sha256_ID, &br_sha256_vtable}, {br_sha384_ID, &br_sha384_vtable}, {br_sha512_ID, &br_sha512_vtable}};
  for (auto& h : HASHES) {
    br_ssl_engine_set_hash(&e, h.id, h.hash);
    br_x509_minimal_set_hash(&s.judge, h.id, h.hash);
  }
  br_ssl_engine_set_x509(&e, &s.judge.vtable);
  br_ssl_engine_set_buffers_bidi(&e, s.in, sizeof(s.in), s.out, sizeof(s.out));
}

}  // namespace

size_t secureMemory() { return sizeof(Session); }

int askSecurely(Pipe& pipe, const char* host, const std::string& request, const uint8_t (&random)[32], int64_t now, const Roots& roots, std::string& answer, size_t most) {
  std::unique_ptr<Session> s(new (std::nothrow) Session);
  if (!s) return SECURE_NO_MEMORY;
  prepare(*s, roots, &now);
  br_ssl_engine_context& e = s->client.eng;
  br_ssl_engine_inject_entropy(&e, random, sizeof(random));
  if (!br_ssl_client_reset(&s->client, host, 0)) return br_ssl_engine_last_error(&e);
  br_sslio_init(&s->io, &e, readPipe, &pipe, writePipe, &pipe);
  if (br_sslio_write_all(&s->io, request.data(), request.size()) < 0 || br_sslio_flush(&s->io) < 0) {
    int why = br_ssl_engine_last_error(&e);
    return why ? why : BR_ERR_IO;
  }
  uint8_t some[256];
  while (answer.size() < most) {
    int n = br_sslio_read(&s->io, some, sizeof(some));
    if (n < 0) break;
    answer.append(reinterpret_cast<char*>(some), n);
  }
  int why = br_ssl_engine_last_error(&e);   // 0 after a proper goodbye
  return why == BR_ERR_IO && !answer.empty() ? 0 : why;   // many websites just hang up
}
