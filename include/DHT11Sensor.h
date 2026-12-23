#ifndef DHT11SENSOR_H
#define DHT11SENSOR_H

#include <DHT.h>

#define DHTPIN 26 // GPIO26 for the DHT sensor
#define DHTTYPE DHT11

extern DHT dht;

void initializeDHT();
void displayDHT11Data(); // call from loop(): non-blocking periodic read, pushes values to the LCD

#endif // DHT11SENSOR_H
