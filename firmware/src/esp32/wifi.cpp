// Wi-Fi, for looking one thing up. It is on only for as long as that takes, and has its
// own task, so the pet carries on meanwhile.
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include <atomic>

#include "../board.h"
#include "../http.h"

namespace {

// Let's Encrypt's two root certificates, ISRG Root X1 (until 2035) and X2 (until 2040)
const char ROOTS[] = R"(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIICGzCCAaGgAwIBAgIQQdKd0XLq7qeAwSxs6S+HUjAKBggqhkjOPQQDAzBPMQsw
CQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJuZXQgU2VjdXJpdHkgUmVzZWFyY2gg
R3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBYMjAeFw0yMDA5MDQwMDAwMDBaFw00
MDA5MTcxNjAwMDBaME8xCzAJBgNVBAYTAlVTMSkwJwYDVQQKEyBJbnRlcm5ldCBT
ZWN1cml0eSBSZXNlYXJjaCBHcm91cDEVMBMGA1UEAxMMSVNSRyBSb290IFgyMHYw
EAYHKoZIzj0CAQYFK4EEACIDYgAEzZvVn4CDCuwJSvMWSj5cz3es3mcFDR0HttwW
+1qLFNvicWDEukWVEYmO6gbf9yoWHKS5xcUy4APgHoIYOIvXRdgKam7mAHf7AlF9
ItgKbppbd9/w+kHsOdx1ymgHDB/qo0IwQDAOBgNVHQ8BAf8EBAMCAQYwDwYDVR0T
AQH/BAUwAwEB/zAdBgNVHQ4EFgQUfEKWrt5LSDv6kviejM9ti6lyN5UwCgYIKoZI
zj0EAwMDaAAwZQIwe3lORlCEwkSHRhtFcP9Ymd70/aTSVaYgLXTWNLxBo1BfASdW
tL4ndQavEi51mI38AjEAi/V3bNTIZargCyzuFJ0nN6T5U6VR5CmD1/iQMVtCnwr1
/q4AaOeMSQ+2b1tbFfLn
-----END CERTIFICATE-----
)";

constexpr uint32_t JOINS = 9000, ANSWERS = 9000;   // the longest wait for each, in ms
constexpr size_t LONGEST = 6000;                   // answer
constexpr uint32_t ROOM = 90 << 10;                // free memory it needs to begin
constexpr uint32_t SECURE_ROOM = 60 << 10, BLOCK = 17 << 10;   // and once joined, so that the pet itself never runs out

struct Job {
  std::string network, password, host, path, body;
  int64_t utc = -1;
  board::Lookup result = board::Lookup::None;
} job;                                             // the task's own while `busy`
std::atomic<bool> busy(false);
std::atomic<int> refusals(0), reason(0);
uint32_t leastFree = 0;

void measure() {
  uint32_t now = ESP.getFreeHeap();
  if (now < leastFree) leastFree = now;
}

board::Lookup join() {
  static bool listening = false;
  if (!listening)
    WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
      reason = info.wifi_sta_disconnected.reason;
      refusals++;
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  listening = true;
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  if (!WiFi.mode(WIFI_STA)) return board::Lookup::NoMemory;
  refusals = reason = 0;
  auto begin = [] { WiFi.begin(job.network.c_str(), job.password.empty() ? nullptr : job.password.c_str()); };
  begin();
  int tried = 1;
  for (uint32_t start = millis(); WiFi.status() != WL_CONNECTED; delay(20)) {
    measure();
    if (refusals < tried && millis() - start < JOINS) continue;
    if (tried++ == 1 && millis() - start < JOINS / 2) {   // the first try can fail for no reason
      begin();
      continue;
    }
    int r = reason;
    bool key = r == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || r == WIFI_REASON_HANDSHAKE_TIMEOUT || r == WIFI_REASON_AUTH_FAIL || r == WIFI_REASON_MIC_FAILURE;
    board::log("wifi: couldn't join, reason %d", r);
    return key ? board::Lookup::WrongPassword : board::Lookup::NoNetwork;
  }
  return board::Lookup::Fine;
}

board::Lookup ask() {
  if (ESP.getFreeHeap() < SECURE_ROOM || ESP.getMaxAllocHeap() < BLOCK) {
    board::log("wifi: only %u KB free, in blocks of up to %u KB", (unsigned)(ESP.getFreeHeap() >> 10), (unsigned)(ESP.getMaxAllocHeap() >> 10));
    return board::Lookup::NoMemory;
  }
  WiFiClientSecure client;
  client.setCACert(ROOTS);
  client.setHandshakeTimeout(ANSWERS / 1000);
  if (!client.connect(job.host.c_str(), 443, ANSWERS)) {
    char why[80] = "";
    int code = client.lastError(why, sizeof(why));
    board::log("wifi: no secure connection, %d %s", code, why);
    return code == MBEDTLS_ERR_SSL_ALLOC_FAILED || code == -0x7F00 ? board::Lookup::NoMemory : board::Lookup::NoAnswer;
  }
  measure();
  client.print(("GET " + job.path + " HTTP/1.0\r\nHost: " + job.host + "\r\nConnection: close\r\n\r\n").c_str());
  std::string raw;
  uint8_t some[256];
  for (uint32_t start = millis(); millis() - start < ANSWERS && raw.size() < LONGEST;) {
    int n = client.available() ? client.read(some, sizeof(some)) : 0;
    if (n > 0) raw.append((const char*)some, n);
    else if (!client.connected()) break;
    else delay(10);
  }
  client.stop();
  return readAnswer(raw, job.body, job.utc) ? board::Lookup::Fine : board::Lookup::NoAnswer;
}

void lookTask(void*) {
  const uint32_t start = millis();
  leastFree = ESP.getFreeHeap();
  board::Lookup r = join();
  uint32_t joined = millis() - start;
  if (r == board::Lookup::Fine) r = ask();
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  job.result = r;
  board::log("wifi: joined in %u ms, off after %u ms, least free RAM %u KB, now %u KB, stack left %u bytes", (unsigned)joined, (unsigned)(millis() - start),
             (unsigned)(leastFree >> 10), (unsigned)(ESP.getFreeHeap() >> 10), (unsigned)uxTaskGetStackHighWaterMark(nullptr));
  busy = false;
  vTaskDelete(nullptr);
}

}  // namespace

namespace board {

void lookUp(const std::string& network, const std::string& password, const std::string& host, const std::string& path) {
  if (busy) return;
  job.network = network, job.password = password, job.host = host, job.path = path;
  job.body.clear();
  job.utc = -1;
  job.result = Lookup::NoMemory;
  if (ESP.getFreeHeap() < ROOM) return log("wifi: only %u KB free, so not now", (unsigned)(ESP.getFreeHeap() >> 10));
  busy = true;
  // On the pet's own core, as the other one must keep Bluetooth going.
  if (xTaskCreatePinnedToCore(lookTask, "wifi", 9216, nullptr, 1, nullptr, 1) != pdPASS) busy = false;
}

Lookup lookedUp(std::string& body, int64_t& utc) {
  if (busy) return Lookup::Busy;
  Lookup r = job.result;
  job.result = Lookup::None;
  if (r == Lookup::Fine) body.swap(job.body), utc = job.utc;
  job.password.clear();
  return r;
}

}  // namespace board
