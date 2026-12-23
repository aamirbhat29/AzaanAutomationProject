#ifndef DFPlayerManager_h
#define DFPlayerManager_h

#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>
#include <HardwareSerial.h>

#define RX_PIN 16     // RX pin connected to DFPlayer TX
#define TX_PIN 17     // TX pin connected to DFPlayer RX
#define ADKEY1_PIN 25 // GPIO pin connected to ADKEY1 of DFPlayer Mini

void setupDFPlayer();
void playAzaan(int trackNumber);
void stopPlayback();
int getVolumeLevel();         // 0-30
void setVolumeLevel(int vol); // applies immediately and saves it

extern HardwareSerial FPSerial;
extern DFRobotDFPlayerMini myDFPlayer;

#endif
