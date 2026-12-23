// The real board: Guition JC2432W328, capacitive version. The pins and colour
// settings follow the manufacturer's sample code.
#include <Arduino.h>
#include <Preferences.h>
#include <SD.h>
#include <SPI.h>
#include <Wire.h>
#include <driver/dac_common.h>
#include <driver/i2s.h>
#include <driver/rtc_io.h>
#include <esp_timer.h>
#include <nvs_flash.h>
#include <stdarg.h>

#include "../board.h"

namespace {

constexpr int SCREEN_SCK = 14, SCREEN_MOSI = 13, SCREEN_MISO = 12, SCREEN_CS = 15, SCREEN_DC = 2, SCREEN_LIGHT = 27;
constexpr int TOUCH_SDA = 33, TOUCH_SCL = 32, TOUCH_RESET = 25;
constexpr int LED_PINS[] = {4, 16, 17};   // red, green, blue; lit when low
constexpr int LIGHT_SENSOR = 34, BOOT_BUTTON = 0;
constexpr int SPEAKER = 26;
constexpr int SD_CS = 5, SD_SCK = 18, SD_MISO = 19, SD_MOSI = 23;

// PWM channels 0 and 1 share a timer, as do 2 and 3, and 6 and 7.
constexpr int LED_CHANNELS[] = {0, 1, 2}, LIGHT_CHANNEL = 7;
constexpr int LED_BITS = 8, LIGHT_BITS = 9;   // steps of dimming; LovyanGFX uses 9 for the backlight
constexpr int DIMMING = 25000;   // times a second; slower than 20000 can be heard in the speaker

class Screen : public lgfx::LGFX_Device {
 public:
  Screen() {
    auto b = bus_.config();
    b.spi_host = SPI2_HOST;
    b.freq_write = 40000000;
    b.pin_sclk = SCREEN_SCK;
    b.pin_mosi = SCREEN_MOSI;
    b.pin_miso = SCREEN_MISO;
    b.pin_dc = SCREEN_DC;
    bus_.config(b);
    panel_.setBus(&bus_);

    auto p = panel_.config();
    p.pin_cs = SCREEN_CS;
    p.pin_rst = -1;
    p.pin_busy = -1;
    p.panel_width = 240;
    p.panel_height = 320;
    p.readable = false;     // the panel's data output isn't wired up
    p.bus_shared = false;
    panel_.config(p);

    auto l = light_.config();
    l.pin_bl = SCREEN_LIGHT;
    l.freq = DIMMING;
    l.pwm_channel = LIGHT_CHANNEL;
    light_.config(l);
    panel_.setLight(&light_);
    setPanel(&panel_);
  }

  void colours(bool invert, bool rgb) {
    auto p = panel_.config();
    p.invert = invert;
    p.rgb_order = rgb;
    panel_.config(p);
    invertDisplay(false);          // relative to the setting above
    setRotation(getRotation());    // resends the colour order
  }

 private:
  lgfx::Bus_SPI bus_;
  lgfx::Panel_ST7789 panel_;
  lgfx::Light_PWM light_;
} display;

// The touch chip is a CST820, which uses the same registers as the CST816.
// Its interrupt pin (21) is left alone, because others report trouble with it.
constexpr uint8_t TOUCH_ADDRESS = 0x15;
bool touchOk = false;

bool touchRead(uint8_t reg, uint8_t* data, size_t n) {
  Wire.beginTransmission(TOUCH_ADDRESS);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(TOUCH_ADDRESS, n) != n) return false;
  for (size_t i = 0; i < n; i++) data[i] = Wire.read();
  return true;
}

void touchBegin() {
  pinMode(TOUCH_RESET, OUTPUT);
  digitalWrite(TOUCH_RESET, LOW);
  delay(10);
  digitalWrite(TOUCH_RESET, HIGH);
  delay(300);
  Wire.begin(TOUCH_SDA, TOUCH_SCL, 100000);
  Wire.setTimeOut(20);
  uint8_t id = 0;
  for (int i = 0; i < 5 && !touchOk; i++) {
    touchOk = touchRead(0xA7, &id, 1);
    if (!touchOk) delay(20);
  }
  if (touchOk) {
    Wire.beginTransmission(TOUCH_ADDRESS);   // stay awake instead of sleeping after a few seconds
    Wire.write(0xFE);
    Wire.write(0xFF);
    Wire.endTransmission();
  }
  board::log("touch chip: %s, id 0x%02X", touchOk ? "found" : "NOT FOUND", id);
}

// The speaker's amplifier is on pin 26, one of the chip's two analogue outputs. The
// other is pin 25, which resets the touch chip here, so only the left channel may ever
// be switched on: never call i2s_set_pin(port, NULL) or use both channels.
struct Request {
  const Note* notes;
  int count, volume;
};
QueueHandle_t requests = nullptr;
constexpr i2s_port_t SPEAKER_PORT = I2S_NUM_0;   // the only one that reaches the analogue outputs
constexpr int SOUND_BLOCK = 64;                  // samples
constexpr int DMA_FRAMES = SOUND_BLOCK * Stepper::STEPS, DMA_BUFFERS = 5;

// Between sounds the pin is let go. Holding it at ground passes the board's own
// electrical noise on to the amplifier, which can be heard as a faint buzz.
void letGoOfSpeaker() {
  dac_output_disable(DAC_CHANNEL_2);
  rtc_gpio_deinit((gpio_num_t)SPEAKER);
  pinMode(SPEAKER, INPUT);
}

void soundTask(void*) {
  static Voice voice;
  static uint32_t frames[DMA_FRAMES];
  Request r;
  bool running = false;
  int flushed = 0;
  for (;;) {
    if (xQueueReceive(requests, &r, running ? 0 : portMAX_DELAY)) {
      voice.start(r.notes, r.count, r.volume);
      flushed = 0;
      if (!running) {
        i2s_zero_dma_buffer(SPEAKER_PORT);
        i2s_set_dac_mode(I2S_DAC_CHANNEL_LEFT_EN);
        i2s_start(SPEAKER_PORT);
      }
      running = true;
    }
    for (int i = 0; i < SOUND_BLOCK; i++) {
      uint8_t steps[Stepper::STEPS];
      voice.next(steps);
      for (int j = 0; j < Stepper::STEPS; j++) {
        uint32_t word = steps[j] << 8;
        frames[i * Stepper::STEPS + j] = word << 16 | word;   // the same on both sides, since the driver may swap them
      }
    }
    size_t written;
    i2s_write(SPEAKER_PORT, frames, sizeof(frames), &written, portMAX_DELAY);
    if (!voice.busy() && ++flushed > DMA_BUFFERS + 2) {   // the buffers now hold only ground
      i2s_stop(SPEAKER_PORT);
      letGoOfSpeaker();
      running = false;
    }
  }
}

void speakerBegin() {
  i2s_config_t c = {};
  c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_DAC_BUILT_IN);
  c.sample_rate = Synth::RATE * Stepper::STEPS;
  c.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  c.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  c.communication_format = I2S_COMM_FORMAT_STAND_MSB;
  c.dma_buf_count = DMA_BUFFERS;
  c.dma_buf_len = DMA_FRAMES;
  c.tx_desc_auto_clear = false;
  bool ok = i2s_driver_install(SPEAKER_PORT, &c, 0, nullptr) == ESP_OK;
  if (ok) {
    i2s_stop(SPEAKER_PORT);
    letGoOfSpeaker();
    requests = xQueueCreate(2, sizeof(Request));
    ok = requests && xTaskCreatePinnedToCore(soundTask, "sound", 3072, nullptr, 3, nullptr, 1) == pdPASS;
  }
  if (!ok) requests = nullptr;
  board::log("speaker: %s", ok ? "ready" : "NOT READY");
}

Preferences saved;
int64_t clockSetAt = -1;   // microseconds since start
int64_t clockBase = 0;     // what the clock said then, in seconds since 1970

SPIClass sdBus(VSPI);
bool cardOk = false;

bool mountCard() {
  SD.end();
  return SD.begin(SD_CS, sdBus, 20000000) || SD.begin(SD_CS, sdBus, 4000000);
}

constexpr char TEST_FILE[] = "/deskpet-board-test.tmp";
constexpr size_t TEST_BLOCK = 4096, TEST_BLOCKS = 32;
uint8_t block[TEST_BLOCK];

uint8_t pattern(size_t blockNumber, size_t i) { return (blockNumber * 31 + i * 7 + (i >> 8)) & 0xFF; }

bool writeTestFile() {
  File f = SD.open(TEST_FILE, FILE_WRITE);
  if (!f) return false;
  bool ok = true;
  for (size_t b = 0; ok && b < TEST_BLOCKS; b++) {
    for (size_t i = 0; i < TEST_BLOCK; i++) block[i] = pattern(b, i);
    ok = f.write(block, TEST_BLOCK) == TEST_BLOCK;
  }
  f.close();
  return ok;
}

bool readTestFile(uint32_t& kbPerSecond) {
  File f = SD.open(TEST_FILE, FILE_READ);
  if (!f) return false;
  bool ok = true;
  uint32_t reading = 0;
  for (size_t b = 0; ok && b < TEST_BLOCKS; b++) {
    uint32_t t = ::micros();
    ok = f.read(block, TEST_BLOCK) == TEST_BLOCK;
    reading += ::micros() - t;
    for (size_t i = 0; ok && i < TEST_BLOCK; i++) ok = block[i] == pattern(b, i);
  }
  f.close();
  if (ok && reading) kbPerSecond = (uint64_t)TEST_BLOCK * TEST_BLOCKS * 1000000 / 1024 / reading;
  return ok;
}

}  // namespace

namespace board {

void begin() {
  Serial.begin(115200);
  log("\ndeskpet, built " __DATE__ " " __TIME__);
  log("chip %s rev %d, flash %u MB, PSRAM %u KB, free RAM %u KB", ESP.getChipModel(), ESP.getChipRevision(),
      (unsigned)(ESP.getFlashChipSize() >> 20), (unsigned)(ESP.getPsramSize() >> 10), (unsigned)(ESP.getFreeHeap() >> 10));

  for (int i = 0; i < 3; i++) {
    ledcSetup(LED_CHANNELS[i], DIMMING, LED_BITS);
    ledcWrite(LED_CHANNELS[i], 255);   // high is off
    ledcAttachPin(LED_PINS[i], LED_CHANNELS[i]);
  }
  pinMode(BOOT_BUTTON, INPUT_PULLUP);
  pinMode(SPEAKER, INPUT);   // quiet from the start

  display.init();
  display.setRotation(0);
  backlight(255);
  touchBegin();
  sdBus.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  cardOk = mountCard();
  log("SD card: %s", cardOk ? "found" : "none");
  saved.begin("deskpet");
  speakerBegin();
  log("ready, free RAM %u KB", (unsigned)(ESP.getFreeHeap() >> 10));
}

uint32_t now() { return ::millis(); }
uint32_t micros() { return ::micros(); }
void wait(uint32_t ms) { delay(ms); }

void log(const char* format, ...) {
  char line[300];
  va_list args;
  va_start(args, format);
  vsnprintf(line, sizeof(line), format, args);
  va_end(args);
  Serial.println(line);
}

lgfx::LGFXBase& screen() { return display; }
void backlight(uint8_t level) { display.setBrightness(level); }

void panelColours(bool invert, bool rgb) {
  display.colours(invert, rgb);
  log("panel colours: invert %d, rgb %d", invert, rgb);
}

bool touchFound() {
  uint8_t id;
  return touchOk && touchRead(0xA7, &id, 1);
}

bool touch(Point& p) {
  uint8_t d[5];   // finger count, then x and y, high byte first
  if (!touchOk || !touchRead(0x02, d, sizeof(d)) || d[0] == 0 || d[0] > 5) return false;
  p.x = (d[1] & 0x0F) << 8 | d[2];
  p.y = (d[3] & 0x0F) << 8 | d[4];
  return p.x < 240 && p.y < 320;
}

bool bootPressed() { return digitalRead(BOOT_BUTTON) == LOW; }

void led(uint8_t r, uint8_t g, uint8_t b) {
  const uint8_t level[] = {r, g, b};
  for (int i = 0; i < 3; i++) ledcWrite(LED_CHANNELS[i], 255 - level[i]);
}

bool ledLit() {
  for (int channel : LED_CHANNELS)
    if (ledcRead(channel) < 255) return true;
  return false;
}

void play(const Note* notes, int count, int volume) {
  Request r = {notes, count, volume};
  if (requests) xQueueSend(requests, &r, 0);
}

int lightSensor() {
  int sum = 0;
  for (int i = 0; i < 8; i++) sum += analogRead(LIGHT_SENSOR);
  return sum / 8;
}

int64_t localTime() { return clockSetAt < 0 ? -1 : clockBase + (esp_timer_get_time() - clockSetAt) / 1000000; }

void setLocalTime(int64_t seconds) {
  clockSetAt = esp_timer_get_time();
  clockBase = seconds;
}

int loadNumber(const char* key, int fallback) { return saved.getInt(key, fallback); }
void saveNumber(const char* key, int value) { saved.putInt(key, value); }

std::string loadText(const char* key) { return saved.getString(key, "").c_str(); }
void saveText(const char* key, const std::string& text) { saved.putString(key, text.c_str()); }

void startFresh() {
  delay(500);          // for the last message to go out
  // The whole partition, which also holds the pairings. Removing the entries one by one would
  // leave the Wi-Fi password readable in the chip.
  const esp_err_t failed = nvs_flash_erase();
  log(failed ? "couldn't clear the storage: %d" : "cleared, restarting", (int)failed);
  delay(50);
  ESP.restart();
}

bool cardReady() { return cardOk; }
bool retryCard() { return cardOk = mountCard(); }

bool readFile(const char* path, std::vector<uint8_t>& data) {
  if (!cardOk || !SD.exists(path)) return false;
  File f = SD.open(path, FILE_READ);
  if (!f || f.isDirectory() || f.size() > 65536) return false;
  data.resize(f.size());
  bool ok = f.read(data.data(), data.size()) == data.size();
  f.close();
  return ok;
}

bool writeFile(const char* path, const std::vector<uint8_t>& data) {
  if (!cardOk) return false;
  for (const char* p = strchr(path + 1, '/'); p; p = strchr(p + 1, '/')) {
    String folder = String(path).substring(0, p - path);
    if (!SD.exists(folder) && !SD.mkdir(folder)) return false;
  }
  // Written under another name first, so losing power never leaves half a file.
  String part = String(path) + ".tmp";
  File f = SD.open(part, FILE_WRITE);
  if (!f) return false;
  bool ok = f.write(data.data(), data.size()) == data.size();
  f.close();
  if (ok && SD.exists(path)) SD.remove(path);
  ok = ok && SD.rename(part, path);
  if (!ok) SD.remove(part);
  return ok;
}

uint32_t freeMemory() { return ESP.getFreeHeap(); }
uint32_t leastStack() { return uxTaskGetStackHighWaterMark(nullptr); }

SdReport checkSd() {
  SdReport r = {};
  cardOk = mountCard();
  if (!cardOk) return r;
  r.mounted = true;
  r.sizeMB = SD.cardSize() >> 20;
  r.verified = writeTestFile() && readTestFile(r.readKBs);
  SD.remove(TEST_FILE);
  return r;
}

}  // namespace board
