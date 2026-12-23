// Wi-Fi, for looking one thing up. It is on only for as long as that takes, and has its
// own task, so the pet carries on meanwhile.
#include <WiFi.h>

#include <atomic>

#include "../board.h"
#include "../http.h"
#include "../secure.h"

namespace {

constexpr uint32_t JOINS = 9000, ANSWERS = 9000;   // the longest wait for each, in ms
constexpr size_t LONGEST = 6000;                   // answer
constexpr uint32_t ROOM = 85 << 10;                // free memory it needs to begin
constexpr uint32_t SECURE_ROOM = 32 << 10;         // and once joined, so that the pet itself never runs out

struct Job {
  std::string network, password, host, path, body;
  int64_t now = -1, utc = -1;                      // by the pet's clock before, and by the website's after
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

class Radio : public Pipe {
 public:
  explicit Radio(WiFiClient& client) : client_(client), ends_(millis() + ANSWERS) {}
  int read(uint8_t* to, size_t most) override {
    for (; (int32_t)(ends_ - millis()) > 0; delay(5)) {
      measure();
      if (client_.available()) return client_.read(to, most);
      if (!client_.connected()) break;
    }
    return -1;
  }
  int write(const uint8_t* from, size_t count) override {
    size_t n = client_.write(from, count);
    return n ? n : -1;
  }

 private:
  WiFiClient& client_;
  uint32_t ends_;   // for everything together
};

board::Lookup ask() {
  if (ESP.getFreeHeap() < SECURE_ROOM || ESP.getMaxAllocHeap() < secureMemory()) {
    board::log("wifi: only %u KB free, in blocks of up to %u KB", (unsigned)(ESP.getFreeHeap() >> 10), (unsigned)(ESP.getMaxAllocHeap() >> 10));
    return board::Lookup::NoMemory;
  }
  WiFiClient client;
  if (!client.connect(job.host.c_str(), 443, ANSWERS)) {
    board::log("wifi: couldn't reach the website");
    return board::Lookup::NoAnswer;
  }
  uint8_t random[32];
  esp_fill_random(random, sizeof(random));   // truly random while Wi-Fi is on
  Radio radio(client);
  std::string raw;
  const std::string request = "GET " + job.path + " HTTP/1.0\r\nHost: " + job.host + "\r\nConnection: close\r\n\r\n";
  int why = askSecurely(radio, job.host.c_str(), request, random, job.now, LETS_ENCRYPT, raw, LONGEST);
  client.stop();
  if (why) {
    board::log("wifi: no secure connection, error %d", why);
    return why == SECURE_NO_MEMORY ? board::Lookup::NoMemory : board::Lookup::NoAnswer;
  }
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
  job.now = localTime() > 1700000000 ? localTime() : -1;   // a clock set by hand has no date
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
