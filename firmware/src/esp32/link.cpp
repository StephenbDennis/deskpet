// The pet's Bluetooth side, plus the same messages over the USB cable.
//
// Windows pairs with it like any mouse and keyboard. The web page talks to a
// separate service on the same connection. Two choices matter:
//  - The pet keeps announcing itself after Windows connects. Otherwise the
//    browser's device list can't find it any more.
//  - Messages are only accepted from paired devices, and pairing needs the code
//    on the pet's screen. Nothing is sent to a page before it says hello.
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>

#include <mutex>

#include "../board.h"
#include "../peers.h"

namespace {

constexpr char SERVICE[] = "7e5a0001-6b1d-4c0e-9f43-2d1c8a5b0e11";
constexpr char TO_PET[] = "7e5a0002-6b1d-4c0e-9f43-2d1c8a5b0e11";
constexpr char FROM_PET[] = "7e5a0003-6b1d-4c0e-9f43-2d1c8a5b0e11";
constexpr size_t LONGEST = 4096;          // of one message
constexpr uint32_t PASSKEY_SHOWN = 60000;


// Keyboard, mouse and media keys. All three are declared from the start, because
// Windows remembers this list from the day it paired.
constexpr uint8_t KEYBOARD = 1, MOUSE = 2, MEDIA = 3;
const uint8_t REPORT_MAP[] = {
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, KEYBOARD,                                  // keyboard
    0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,   // modifier keys
    0x95, 0x01, 0x75, 0x08, 0x81, 0x01,                                                  // one spare byte
    0x95, 0x05, 0x75, 0x01, 0x05, 0x08, 0x19, 0x01, 0x29, 0x05, 0x91, 0x02,              // Caps Lock and friends, from the computer
    0x95, 0x01, 0x75, 0x03, 0x91, 0x01,
    0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x25, 0x65, 0x05, 0x07, 0x19, 0x00, 0x29, 0x65, 0x81, 0x00,   // six keys
    0xC0,
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, MOUSE, 0x09, 0x01, 0xA1, 0x00,             // mouse
    0x05, 0x09, 0x19, 0x01, 0x29, 0x03, 0x15, 0x00, 0x25, 0x01, 0x95, 0x03, 0x75, 0x01, 0x81, 0x02,   // three buttons
    0x95, 0x01, 0x75, 0x05, 0x81, 0x01,
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03, 0x81, 0x06,   // x, y, wheel
    0xC0, 0xC0,
    0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, MEDIA,                                     // media keys
    0x15, 0x00, 0x26, 0xFF, 0x03, 0x19, 0x00, 0x2A, 0xFF, 0x03, 0x75, 0x10, 0x95, 0x01, 0x81, 0x00,
    0xC0,
};

// Bluetooth calls back on its own task, so everything below is shared.
std::mutex shared;
Peers peers;
struct Message {
  std::string text;
  uint16_t from;             // nobody, if it came over the cable
};
std::vector<Message> inbox;
uint16_t lastComputer = Peer::NOBODY;   // that sent something
uint32_t passkey = 0, passkeyAt = 0;

bool cablePage = false;      // a page said hello over USB
NimBLECharacteristic *fromPet = nullptr, *keyInput = nullptr, *mouseInput = nullptr, *mediaInput = nullptr;

void take(std::string& buffer, const char* data, size_t n, Peer* from) {   // splits text into lines
  for (size_t i = 0; i < n; i++) {
    if (data[i] != '\n') {
      if (buffer.size() < LONGEST) buffer += data[i];
      continue;
    }
    if (from && buffer.find("\"hello\"") != std::string::npos) from->page = true;
    if (!buffer.empty() && inbox.size() < 16) inbox.push_back({buffer, from ? from->handle : Peer::NOBODY});
    buffer.clear();
  }
}

struct Server : NimBLEServerCallbacks {
  void onConnect(NimBLEServer* server, NimBLEConnInfo& info) override {
    {
      std::lock_guard<std::mutex> lock(shared);
      if (Peer* p = peers.meet(info.getConnHandle(), millis())) p->trusted |= info.isAuthenticated();
    }
    board::log("bluetooth: a device joined, %d here", server->getConnectedCount());
    if (server->getConnectedCount() < Peers::MOST) NimBLEDevice::startAdvertising();
  }

  void onDisconnect(NimBLEServer*, NimBLEConnInfo& info, int reason) override {
    {
      std::lock_guard<std::mutex> lock(shared);
      peers.forget(info.getConnHandle());
      passkey = 0;
    }
    NimBLEDevice::startAdvertising();
    board::log("bluetooth: a device left, reason %d", reason);
  }

  uint32_t onPassKeyDisplay() override {
    std::lock_guard<std::mutex> lock(shared);
    passkey = 100000 + esp_random() % 900000;
    passkeyAt = millis();
    return passkey;
  }

  void onAuthenticationComplete(NimBLEConnInfo& info) override {
    {
      std::lock_guard<std::mutex> lock(shared);
      passkey = 0;
      if (Peer* p = peers.meet(info.getConnHandle(), millis())) p->trusted = info.isAuthenticated();
    }
    board::log("bluetooth: pairing %s", info.isAuthenticated() ? "recognised" : info.isEncrypted() ? "without the code, refused" : "check failed");
    if (info.isAuthenticated()) return;
    // A device can claim it has no keypad and pair without the code. Refuse and forget it.
    // If it isn't even encrypted, reconnecting just failed, so keep the pairing.
    if (info.isEncrypted()) NimBLEDevice::deleteBond(info.getIdAddress());
    NimBLEDevice::getServer()->disconnect(info.getConnHandle());
  }
} serverCallbacks;

struct Incoming : NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo& info) override {
    NimBLEAttValue value = c->getValue();
    std::lock_guard<std::mutex> lock(shared);
    if (Peer* p = peers.meet(info.getConnHandle(), millis())) take(p->in, (const char*)value.data(), value.size(), p);
  }
} incoming;

struct Outgoing : NimBLECharacteristicCallbacks {
  void onSubscribe(NimBLECharacteristic*, NimBLEConnInfo& info, uint16_t value) override {
    board::log("bluetooth: web page %s", value ? "opened" : "closed");
    std::lock_guard<std::mutex> lock(shared);
    if (Peer* p = peers.meet(info.getConnHandle(), millis())) p->pageListens(value != 0);
  }
} outgoing;

struct HidInput : NimBLECharacteristicCallbacks {   // only a computer listens for key presses
  void onSubscribe(NimBLECharacteristic*, NimBLEConnInfo& info, uint16_t value) override {
    board::log("bluetooth: %s to keys", value ? "listening" : "not listening");
    std::lock_guard<std::mutex> lock(shared);
    if (Peer* p = peers.meet(info.getConnHandle(), millis())) {
      p->listens = value != 0;
      p->trusted |= info.isAuthenticated();
    }
  }
} hidInput;

struct HidOutput : NimBLECharacteristicCallbacks {   // the computer says which lock lights are on
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo& info) override {
    NimBLEAttValue value = c->getValue();
    std::lock_guard<std::mutex> lock(shared);
    Peer* p = peers.meet(info.getConnHandle(), millis());
    if (p && value.size()) p->capsLock = value.data()[0] & 2;
  }
} hidOutput;

bool report(NimBLECharacteristic* kind, const uint8_t* bytes, size_t n) {
  uint16_t to = Peer::NOBODY;
  {
    std::lock_guard<std::mutex> lock(shared);
    if (const Peer* p = peers.computer()) to = p->handle;
  }
  return to != Peer::NOBODY && kind && kind->notify(bytes, n, to);
}

void readCable() {
  static std::string line;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n' && line.find("\"hello\"") != std::string::npos) cablePage = true;
    std::lock_guard<std::mutex> lock(shared);
    take(line, &c, 1, nullptr);
  }
}

// Sends what is waiting for each page, a packet at a time, until Bluetooth is full.
void pump() {
  for (Peer& p : peers) {
    for (;;) {
      uint8_t packet[244];
      uint16_t handle;
      size_t size;
      {
        std::lock_guard<std::mutex> lock(shared);
        if (!p.page || p.out.empty()) break;
        handle = p.handle;
        size = p.out.copy((char*)packet, sizeof(packet));
      }
      size_t mtu = NimBLEDevice::getServer()->getPeerMTU(handle), room = mtu > 23 ? mtu - 3 : 20;
      if (size > room) size = room;
      if (!fromPet->notify(packet, size, handle)) break;   // full, so try again later
      std::lock_guard<std::mutex> lock(shared);
      if (p.handle == handle) p.out.erase(0, size);
    }
  }
}

}  // namespace

namespace board {

void beginLink(const std::string& name) {
  NimBLEDevice::init(name);
  NimBLEDevice::setMTU(247);
  NimBLEDevice::setSecurityAuth(true, true, true);   // remember the pairing, require the code, modern encryption
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
  NimBLEServer* server = NimBLEDevice::createServer();
  server->setCallbacks(&serverCallbacks, false);

  NimBLEService* service = server->createService(SERVICE);
  NimBLECharacteristic* toPet =
      service->createCharacteristic(TO_PET, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC | NIMBLE_PROPERTY::WRITE_AUTHEN, 512);
  toPet->setCallbacks(&incoming);
  fromPet = service->createCharacteristic(FROM_PET, NIMBLE_PROPERTY::NOTIFY, 512);
  fromPet->setCallbacks(&outgoing);

  static NimBLEHIDDevice hid(server);
  hid.setManufacturer("Deskpet");
  hid.setPnp(0x02, 0x1209, 0x0001, 0x0100);   // pid.codes numbers for private open-source projects
  hid.setHidInfo(0x00, 0x02);
  hid.setReportMap((uint8_t*)REPORT_MAP, sizeof(REPORT_MAP));
  keyInput = hid.getInputReport(KEYBOARD);
  keyInput->setCallbacks(&hidInput);
  hid.getOutputReport(KEYBOARD)->setCallbacks(&hidOutput);
  mouseInput = hid.getInputReport(MOUSE);
  mediaInput = hid.getInputReport(MEDIA);
  hid.setBatteryLevel(100);   // the board can't measure its battery
  server->start();

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->setAppearance(0x03C0);   // a human interface device
  adv->addServiceUUID(hid.getHidService()->getUUID());
  adv->addServiceUUID(SERVICE);
  adv->enableScanResponse(true);
  adv->setName(name);
  adv->start();
  log("bluetooth: on as %s, %d paired, free RAM %u KB", name.c_str(), NimBLEDevice::getNumBonds(), (unsigned)(ESP.getFreeHeap() >> 10));
}

void setName(const std::string& name) {
  NimBLEDevice::setDeviceName(name);
  NimBLEAdvertisementData answer;   // the name is all it holds; the rest is in the announcement itself
  answer.setName(name);
  NimBLEDevice::getAdvertising()->setScanResponseData(answer);
}

bool mouse(int8_t dx, int8_t dy, int8_t wheel, bool left, bool right) {
  const uint8_t bytes[] = {(uint8_t)(left | right << 1), (uint8_t)dx, (uint8_t)dy, (uint8_t)wheel};
  return report(mouseInput, bytes, sizeof(bytes));
}

bool keyboard(uint8_t modifiers, uint8_t code) {
  const uint8_t bytes[] = {modifiers, 0, code, 0, 0, 0, 0, 0};
  return report(keyInput, bytes, sizeof(bytes));
}

bool mediaKey(uint16_t code) {
  const uint8_t bytes[] = {(uint8_t)code, (uint8_t)(code >> 8)};
  return report(mediaInput, bytes, sizeof(bytes));
}

void quickLink(bool quick) {
  uint16_t to = Peer::NOBODY;
  {
    std::lock_guard<std::mutex> lock(shared);
    if (const Peer* p = peers.computer()) to = p->handle;
  }
  if (to == Peer::NOBODY) return;
  // Between messages: 7.5 to 15 ms, or 30 to 50 ms. Lost after 4 seconds of silence.
  NimBLEDevice::getServer()->updateConnParams(to, quick ? 6 : 24, quick ? 12 : 40, 0, 400);
}

void aimAtSender(bool on) {
  std::lock_guard<std::mutex> lock(shared);
  peers.aim(on ? lastComputer : Peer::NOBODY);
}

void dropComputer() {
  uint16_t to = Peer::NOBODY;
  {
    std::lock_guard<std::mutex> lock(shared);
    if (const Peer* p = peers.computer()) to = p->handle;
  }
  if (to != Peer::NOBODY) NimBLEDevice::getServer()->disconnect(to);
}

std::string linkReport() {
  std::string text;
  std::lock_guard<std::mutex> lock(shared);
  for (Peer& p : peers) {
    if (p.handle == Peer::NOBODY) continue;
    if (!text.empty()) text += ", ";
    text += p.trusted ? "paired" : "stranger";
    if (p.listens) text += "+keys";
    if (p.page) text += "+page";
  }
  return text.empty() ? "nobody" : text;
}

Link link() {
  std::lock_guard<std::mutex> lock(shared);
  if (passkey && millis() - passkeyAt > PASSKEY_SHOWN) passkey = 0;
  const Peer* p = peers.computer();
  return {p != nullptr, passkey, p && p->capsLock};
}

bool receive(std::string& message, bool& fromComputer) {
  readCable();
  pump();
  static uint32_t checked = 0;
  std::lock_guard<std::mutex> lock(shared);
  if (millis() - checked >= 1000) {
    checked = millis();
    peers.forgetGone([](uint16_t handle) { return ble_gap_conn_find(handle, nullptr) == 0; });
  }
  if (inbox.empty()) return false;
  message = inbox.front().text;
  fromComputer = peers.mayPull(inbox.front().from);
  if (fromComputer) lastComputer = inbox.front().from;
  inbox.erase(inbox.begin());
  return true;
}

void send(const std::string& message) {
  if (cablePage) Serial.println(message.c_str());
  {
    std::lock_guard<std::mutex> lock(shared);
    for (Peer& p : peers)
      if (p.page && p.out.size() < 2 * LONGEST) p.out += message + "\n";
  }
  pump();
}

}  // namespace board
