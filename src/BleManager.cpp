#include "BleManager.h"
#include <NimBLEDevice.h>
#include <string>
#include <deque>
#include <freertos/semphr.h>
#include "Api.h"
#include "config.h"
#include "secrets.h"

#ifndef BLE_REQUIRE_PAIRING
#define BLE_REQUIRE_PAIRING 1 // set to 0 only for bench testing without a PIN
#endif

static NimBLEServer *server = nullptr;
static NimBLECharacteristic *rpcChar = nullptr;
static volatile bool connected = false;
static volatile uint16_t connHandle = 0;

// Pairing: the PIN is shown on the LCD while a phone/computer is pairing.
static volatile bool pairing = false;
static volatile unsigned long pairingStarted = 0;
static const unsigned long PAIRING_SHOW_MS = 60000; // stop showing the PIN after 60 s

// Requests arrive on the NimBLE task and are queued for loop(). A mutex (not a
// spinlock) guards them, because building strings allocates memory.
static SemaphoreHandle_t rxLock = nullptr;
static std::string rxBuffer;
static std::deque<std::string> rxQueue;
static const size_t MAX_REQUEST = 1024;
static const size_t MAX_QUEUED = 4;

static void clearRx()
{
  xSemaphoreTake(rxLock, portMAX_DELAY);
  rxBuffer.clear();
  rxQueue.clear();
  xSemaphoreGive(rxLock);
}

class ServerCallbacks : public NimBLEServerCallbacks
{
  void onConnect(NimBLEServer *s, ble_gap_conn_desc *desc) override
  {
    connHandle = desc->conn_handle;
    connected = true;
    clearRx();
    Serial.println("Bluetooth: app connected");
  }

  void onDisconnect(NimBLEServer *s) override
  {
    connected = false;
    pairing = false;
    Serial.println("Bluetooth: app disconnected");
    NimBLEDevice::startAdvertising();
  }

  // Called when a new phone/computer starts pairing: it must enter this PIN,
  // which we show on the LCD (see isBlePairing()).
  uint32_t onPassKeyRequest() override
  {
    pairingStarted = millis();
    pairing = true;
    Serial.println("Bluetooth: pairing requested - PIN shown on LCD");
    return BLE_PASSKEY;
  }

  void onAuthenticationComplete(ble_gap_conn_desc *desc) override
  {
    pairing = false;
    if (!desc->sec_state.encrypted)
    {
      Serial.println("Bluetooth: pairing failed - disconnecting");
      NimBLEDevice::getServer()->disconnect(desc->conn_handle);
      return;
    }
    Serial.println("Bluetooth: paired");
  }
};

class RpcCallbacks : public NimBLECharacteristicCallbacks
{
  void onWrite(NimBLECharacteristic *c) override
  {
    std::string chunk = c->getValue();
    xSemaphoreTake(rxLock, portMAX_DELAY);
    rxBuffer += chunk;
    size_t nl;
    while ((nl = rxBuffer.find('\n')) != std::string::npos)
    {
      if (rxQueue.size() < MAX_QUEUED)
        rxQueue.push_back(rxBuffer.substr(0, nl)); // queued even while a previous request runs
      rxBuffer.erase(0, nl + 1);
    }
    if (rxBuffer.size() > MAX_REQUEST)
      rxBuffer.clear(); // garbage / too long
    xSemaphoreGive(rxLock);
  }
};

void setupBle()
{
  rxLock = xSemaphoreCreateMutex();
  NimBLEDevice::init(BLE_DEVICE_NAME);
  NimBLEDevice::setMTU(517); // allow large packets so replies need few notifications

#if BLE_REQUIRE_PAIRING
  NimBLEDevice::setSecurityAuth(true, true, true); // bonding, MITM protection, secure connections
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
  // No setSecurityPasskey(): leaving the library default makes NimBLE ask
  // onPassKeyRequest() for the PIN, which is how we know pairing has started.
  const uint32_t writeProps = NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC | NIMBLE_PROPERTY::WRITE_AUTHEN;
#else
  const uint32_t writeProps = NIMBLE_PROPERTY::WRITE;
  Serial.println("⚠ Bluetooth pairing DISABLED (test build)");
#endif

  server = NimBLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks());

  NimBLEService *service = server->createService(BLE_SERVICE_UUID);
  rpcChar = service->createCharacteristic(BLE_RPC_UUID, writeProps | NIMBLE_PROPERTY::NOTIFY);
  rpcChar->setCallbacks(new RpcCallbacks());
  service->start();

  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID(BLE_SERVICE_UUID);
  adv->setScanResponse(true); // device name goes in the scan response
  NimBLEDevice::startAdvertising();

  Serial.printf("Bluetooth ready as \"%s\"\n", BLE_DEVICE_NAME);
}

// Send one notification packet, retrying while the stack's buffers are full.
// (The library's notify() silently drops packets when out of buffers, which made
// replies arrive incomplete and the app time out.)
static bool notifyChunk(const uint8_t *data, size_t len)
{
  for (int attempt = 0; attempt < 100 && connected; attempt++)
  {
    os_mbuf *om = ble_hs_mbuf_from_flat(data, len);
    if (om != nullptr)
    {
      int rc = ble_gattc_notify_custom(connHandle, rpcChar->getHandle(), om); // frees om
      if (rc == 0)
        return true;
      if (rc != BLE_HS_ENOMEM)
      {
        Serial.printf("Bluetooth: notify failed (%d)\n", rc);
        return false;
      }
    }
    delay(5); // buffers full: wait for packets to go out
  }
  return false;
}

static void sendReply(const String &json)
{
  uint16_t mtu = server->getPeerMTU(connHandle);
  size_t chunk = (mtu > 3) ? mtu - 3 : 20;
  if (chunk > BLE_NOTIFY_CHUNK_MAX)
    chunk = BLE_NOTIFY_CHUNK_MAX;

  String msg = json + "\n";
  const uint8_t *data = (const uint8_t *)msg.c_str();
  size_t len = msg.length();
  for (size_t off = 0; off < len && connected; off += chunk)
  {
    size_t n = (len - off < chunk) ? len - off : chunk;
    if (!notifyChunk(data + off, n))
      return;
  }
}

void handleBle()
{
  std::string req;
  xSemaphoreTake(rxLock, portMAX_DELAY);
  bool have = !rxQueue.empty();
  if (have)
  {
    req = rxQueue.front();
    rxQueue.pop_front();
  }
  xSemaphoreGive(rxLock);
  if (!have)
    return;

  unsigned long t0 = millis();
  String reply = handleApiRequest(String(req.c_str()));
  if (connected)
    sendReply(reply);
  unsigned long took = millis() - t0;
  if (took > 500)
    Serial.printf("Bluetooth: slow request (%lu ms): %.40s\n", took, req.c_str());
}

bool isBleConnected()
{
  return connected;
}

bool isBlePairing()
{
  if (pairing && millis() - pairingStarted >= PAIRING_SHOW_MS)
    pairing = false;
  return pairing;
}

uint32_t getBlePin()
{
  return BLE_PASSKEY;
}
