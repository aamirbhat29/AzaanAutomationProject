#include "BleManager.h"
#include <NimBLEDevice.h>
#include <string>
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

// Requests arrive on the NimBLE task; they are handed to loop() through this buffer.
static portMUX_TYPE rxMux = portMUX_INITIALIZER_UNLOCKED;
static std::string rxBuffer;
static std::string pendingRequest;
static volatile bool requestReady = false;
static const size_t MAX_REQUEST = 1024;

class ServerCallbacks : public NimBLEServerCallbacks
{
  void onConnect(NimBLEServer *s, ble_gap_conn_desc *desc) override
  {
    connHandle = desc->conn_handle;
    connected = true;
    portENTER_CRITICAL(&rxMux);
    rxBuffer.clear();
    portEXIT_CRITICAL(&rxMux);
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
    portENTER_CRITICAL(&rxMux);
    if (requestReady)
    {
      portEXIT_CRITICAL(&rxMux);
      return; // still busy with the previous request; the app sends one at a time
    }
    rxBuffer += chunk;
    size_t nl = rxBuffer.find('\n');
    if (nl != std::string::npos)
    {
      pendingRequest = rxBuffer.substr(0, nl);
      rxBuffer.clear();
      requestReady = true;
    }
    else if (rxBuffer.size() > MAX_REQUEST)
    {
      rxBuffer.clear(); // garbage / too long
    }
    portEXIT_CRITICAL(&rxMux);
  }
};

void setupBle()
{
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

static void sendReply(const String &json)
{
  uint16_t mtu = server->getPeerMTU(connHandle);
  size_t chunk = (mtu > 3) ? mtu - 3 : 20;
  if (chunk > 500)
    chunk = 500;

  String msg = json + "\n";
  const uint8_t *data = (const uint8_t *)msg.c_str();
  size_t len = msg.length();
  for (size_t off = 0; off < len && connected; off += chunk)
  {
    size_t n = (len - off < chunk) ? len - off : chunk;
    rpcChar->setValue(data + off, n);
    rpcChar->notify();
    delay(8); // give the stack time to send before queueing the next packet
  }
}

void handleBle()
{
  if (!requestReady)
    return;

  portENTER_CRITICAL(&rxMux);
  std::string req = pendingRequest;
  pendingRequest.clear();
  portEXIT_CRITICAL(&rxMux);

  String reply = handleApiRequest(String(req.c_str()));
  if (connected)
    sendReply(reply);

  portENTER_CRITICAL(&rxMux);
  requestReady = false;
  portEXIT_CRITICAL(&rxMux);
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
