#include "DHT11Sensor.h"
#include "LCDManager.h"

DHT dht(DHTPIN, DHTTYPE);

static const unsigned long READ_INTERVAL_MS = 5000;     // DHT11 needs >= 1-2s between reads
static const unsigned long OFFLINE_RETRY_MS = 30000;    // retry interval after repeated failures
static const int MAX_CONSECUTIVE_FAILURES = 3;

static bool dhtWorking = false;
static int consecutiveFailures = 0;
static unsigned long lastReadTime = 0;

static bool readOnce()
{
  float humidity = dht.readHumidity();
  float temperature = dht.readTemperature();
  if (isnan(humidity) || isnan(temperature))
  {
    return false;
  }
  updateDHTValues(temperature, humidity);
  return true;
}

void initializeDHT()
{
  dht.begin();
  delay(1000); // DHT11 needs a moment after power-up
  lastReadTime = millis();

  dhtWorking = readOnce();
  Serial.println(dhtWorking ? "✓ DHT11 sensor detected and working"
                            : "⚠ DHT11 sensor not responding - will keep retrying");
}

void displayDHT11Data()
{
  unsigned long interval = dhtWorking ? READ_INTERVAL_MS : OFFLINE_RETRY_MS;
  if (millis() - lastReadTime < interval)
  {
    return;
  }
  lastReadTime = millis();

  if (readOnce())
  {
    if (!dhtWorking)
    {
      Serial.println("✓ DHT11 sensor recovered");
    }
    dhtWorking = true;
    consecutiveFailures = 0;
    return;
  }

  consecutiveFailures++;
  if (dhtWorking && consecutiveFailures >= MAX_CONSECUTIVE_FAILURES)
  {
    dhtWorking = false;
    clearDHTValues();
    Serial.println("⚠ DHT11 sensor stopped responding - will keep retrying");
  }
}
